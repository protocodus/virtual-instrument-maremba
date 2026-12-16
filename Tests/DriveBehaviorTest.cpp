// Independent audible contracts for the complete Main preamp. Harmonic tests
// distinguish saturation from a gain knob; the naive target is an antialiasing
// negative control, never an alternative production processor.
#include "AnalogPreamp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {
using maremba::AnalogPreamp;
constexpr double pi = 3.14159265358979323846;
constexpr int nfft = 8192;
using Signal = std::vector<float>;
int checks = 0;
std::string context;
void require(bool condition, const char* message) {
    ++checks;
    if (!condition) { std::cerr << "FAIL " << context << ": " << message << '\n'; std::exit(1); }
}
double db(double amplitude) { return 20 * std::log10(std::max(amplitude, 1e-20)); }
double power(const Signal& x) { double p = 0; for (float v : x) p += double(v)*v; return p; }
double binPower(const Signal& x, int bin) {
    double real = 0, imaginary = 0;
    for (size_t i = 0; i < x.size(); ++i) {
        const double angle = 2*pi*bin*i/x.size();
        real += x[i]*std::cos(angle); imaginary += x[i]*std::sin(angle);
    }
    return 4*(real*real+imaginary*imaginary)/(x.size()*x.size());
}
struct Fit { double gain, residual; };
Fit fit(const Signal& reference, const Signal& actual) {
    double dot = 0;
    for (size_t i = 0; i < reference.size(); ++i) dot += double(reference[i])*actual[i];
    const double gain = dot/std::max(power(reference), 1e-30);
    double error = 0;
    for (size_t i = 0; i < reference.size(); ++i) {
        const double difference = actual[i]-gain*reference[i]; error += difference*difference;
    }
    return {gain, std::sqrt(error/std::max(power(actual), 1e-30))};
}
enum class Path { Production, Naive, GainOnly };
Signal tone(double rate, int bin, float amplitude, float drive, Path path = Path::Production) {
    AnalogPreamp preamp; preamp.SetSampleRate(rate); preamp.Reset();
    Signal result;
    // Four complete coherent periods settle the DC blocker at every rate.
    for (int i = 0; i < 5*nfft; ++i) {
        float input = amplitude*std::sin(2*pi*bin*i/nfft), left, right;
        const float control = path == Path::Production ? drive : 0;
        if (path == Path::Naive) input = AnalogPreamp::ApplyDrive(input, drive);
        if (path == Path::GainOnly) input *= 4;
        preamp.Process(input, 0, control, 0, left, right);
        require(std::isfinite(left) && right == 0, "nonfinite output or stereo crosstalk");
        if (i >= 4*nfft) result.push_back(left);
    }
    return result;
}
double thd(const Signal& x, int fundamental) {
    double harmonics = 0;
    for (int h = 2; h <= 12 && h*fundamental < nfft/2; ++h) harmonics += binPower(x, h*fundamental);
    return std::sqrt(harmonics/std::max(binPower(x, fundamental), 1e-30));
}
double foldedAlias(const Signal& x, int fundamental) {
    // An odd coherent fundamental makes the first 31 folded harmonics
    // distinct from each other and from all legitimate sub-Nyquist harmonics.
    double folded = 0;
    for (int h = nfft/(2*fundamental)+1; h <= 31; ++h) {
        int bin = (h*fundamental)%nfft;
        bin = std::min(bin, nfft-bin);
        folded += binPower(x, bin);
    }
    return std::sqrt(folded/std::max(binPower(x, fundamental), 1e-30));
}

void transfer() {
    context = "static target";
    for (float drive : {0.f,.1f,.3f,.6f,1.f}) {
        float previous = AnalogPreamp::ApplyDrive(-4, drive);
        const double linearGain = AnalogPreamp::ApplyDrive(.25f,drive)/.25;
        double maximumSlope = 0;
        for (int i = 1; i <= 16000; ++i) {
            const float x = -4.f+i*.0005f;
            const float value = AnalogPreamp::ApplyDrive(x, drive);
            require(std::isfinite(value) && value >= previous-1e-6f, "target is nonmonotonic or invalid");
            maximumSlope = std::max(maximumSlope, double(value-previous)/.0005);
            previous = value;
            if (drive == 0) require(value == x, "zero Drive is not exact unity");
            if (drive == .1f) require(std::abs(value-x*linearGain) < 2e-6,
                                     "default target is not linear across the full input range");
        }
        const double originSlope = (AnalogPreamp::ApplyDrive(.0001f,drive)
                                   - AnalogPreamp::ApplyDrive(-.0001f,drive))/.0002;
        require(maximumSlope < 1.025*originSlope,
                "soft-knee slope jumps upward into expansion");
        require(AnalogPreamp::ApplyDrive(0,drive) == 0, "static target produces silence DC");
    }
}

void spectra(double rate) {
    const int fundamental = static_cast<int>(std::round(1000*nfft/rate));
    context = "spectra rate="+std::to_string(rate);
    for (float amplitude : {.03f,.1f,.3f}) {
        const auto clean = tone(rate,fundamental,amplitude,0);
        const auto subtle = tone(rate,fundamental,amplitude,.1f);
        const auto soft = tone(rate,fundamental,amplitude,.3f);
        const auto medium = tone(rate,fundamental,amplitude,.6f);
        const auto strong = tone(rate,fundamental,amplitude,1);
        const Fit defaultFit = fit(clean,subtle), strongFit = fit(clean,strong);
        const double defaultThd = thd(subtle,fundamental), softThd = thd(soft,fundamental);
        const double mediumThd = thd(medium,fundamental), strongThd = thd(strong,fundamental);
        require(db(defaultFit.gain) > .05 && db(defaultFit.gain) < .2,
                "10% Drive is missing its subtle boost or boosts too much");
        require(defaultFit.residual < 3e-6 && defaultThd < 3e-6,
                "10% Drive adds nonlinear distortion");
        require(strongThd > .01 && strongFit.residual > .01,
                "full Drive is inaudible after matching gain");
        require(!(strongFit.residual < 3e-6 && strongThd < 3e-6),
                "clean-default oracle accepts the always-saturated negative control");
        require(mediumThd > softThd && strongThd > mediumThd,
                "turning up Drive does not progressively increase harmonic color");
        std::cout << "DRIVE rate=" << rate << " peak=" << amplitude
                  << " default_gain_db=" << db(defaultFit.gain)
                  << " default_residual_db=" << db(defaultFit.residual)
                  << " thd_db[.1,.3,.6,1]=" << db(defaultThd) << ',' << db(softThd)
                  << ',' << db(mediumThd) << ',' << db(strongThd)
                  << " full_gainfit_residual_db=" << db(strongFit.residual) << '\n';
    }
    // A gain-only or bypass implementation passes a simple output-difference
    // test. It must fail the independent harmonic and gain-fit requirements.
    const auto dry = tone(rate,fundamental,.1f,0);
    const auto gain = tone(rate,fundamental,.1f,1,Path::GainOnly);
    require(thd(gain,fundamental) < 3e-6 && fit(dry,gain).residual < 3e-6,
            "gain-only negative control unexpectedly looks nonlinear");
    require(!(thd(gain,fundamental) > .01 && fit(dry,gain).residual > .01),
            "audibility oracle accepts the gain-only negative control");

    int highBin = static_cast<int>(std::round(8000*nfft/rate));
    if (highBin%2 == 0) ++highBin; // Coprime with the power-of-two FFT length.
    for (float amplitude : {.1f,.3f}) {
        const auto antialiased = tone(rate,highBin,amplitude,1);
        const auto naive = tone(rate,highBin,amplitude,1,Path::Naive);
        const double actualAlias = foldedAlias(antialiased,highBin), naiveAlias = foldedAlias(naive,highBin);
        std::cout << "ALIAS rate=" << rate << " frequency=" << highBin*rate/nfft << " peak=" << amplitude
                  << " production_dbc=" << db(actualAlias) << " naive_dbc=" << db(naiveAlias)
                  << " reduction_db=" << db(naiveAlias/actualAlias) << '\n';
        require(naiveAlias > .01 && actualAlias < naiveAlias*.75,
                "production does not reduce folded harmonics versus the instantaneous target");
    }
}

double evalCubic4(double xm2, double xm1, double x0, double x1, double t) {
    const double tm1 = t - 1.0, tp1 = t + 1.0, tm2 = t - 2.0;
    const double wM1 = (-1.0 / 6.0) * t * tm1 * tm2;
    const double w0 = 0.5 * tp1 * tm1 * tm2;
    const double wP1 = -0.5 * tp1 * t * tm2;
    const double wP2 = (1.0 / 6.0) * tp1 * t * tm1;
    return wM1 * xm2 + w0 * xm1 + wP1 * x0 + wP2 * x1;
}

double averageTarget(double newest, double prior, double oldest, double oldest2, double oldest3, float drive, float prevDrive) {
    // Drive uses PolyADAA (Cubic4 centered Lagrange + 4-pt Gauss-Legendre with a
    // Bartlett kernel, exact 2-sample center delay, no droop compensator) on the
    // nonlinear residual, summed with clean = oldest * cleanGain (2-sample delay):
    //   y = oldest * cleanGain
    //     + integral_0^1 t r_{prevDrive}(p_prev(t)) dt
    //     + integral_0^1 (1 - t) r_{drive}(p_curr(t)) dt
    // where p_prev interpolates [oldest3, oldest2, oldest, prior] over [0, 1] and
    // p_curr interpolates [oldest2, oldest, prior, newest] over [0, 1], and
    // r_d(x) = ApplyDrive(x, d) - x * PrepareDrive(d).cleanGain.
    constexpr double kNodes[4] = {
        0.06943184420297371239, 0.33000947820757186760,
        0.66999052179242813240, 0.93056815579702628761
    };
    constexpr double kWeights[4] = {
        0.17392742256872692869, 0.32607257743127307131,
        0.32607257743127307131, 0.17392742256872692869
    };
    const float prevCleanGain = AnalogPreamp::PrepareDrive(prevDrive).cleanGain;
    const float currCleanGain = AnalogPreamp::PrepareDrive(drive).cleanGain;
    double sum = 0.0;
    for (int i = 0; i < 4; ++i) {
        const double t = kNodes[i];
        const double prevVal = evalCubic4(oldest3, oldest2, oldest, prior, t);
        const double currVal = evalCubic4(oldest2, oldest, prior, newest, t);
        const double rPrev = static_cast<double>(AnalogPreamp::ApplyDrive(static_cast<float>(prevVal), prevDrive))
                           - prevVal * static_cast<double>(prevCleanGain);
        const double rCurr = static_cast<double>(AnalogPreamp::ApplyDrive(static_cast<float>(currVal), drive))
                           - currVal * static_cast<double>(currCleanGain);
        sum += kWeights[i] * (t * rPrev + (1.0 - t) * rCurr);
    }
    return oldest * static_cast<double>(currCleanGain) + sum;
}

void stateAndAutomation(double rate) {
    context = "state rate="+std::to_string(rate);
    AnalogPreamp p; p.SetSampleRate(rate); p.Reset();
    float previousOut = 0; double previousSaturation = 0;
    std::array<double, 4> hist{};
    // DcBlocker uses Nyquist-normalized double coefficients: y = 0.5*(1+r)*(x - x1) + r*y1.
    const double dcPole = std::exp(-2*pi*20/rate);
    const double dcGain = 0.5 * (1.0 + dcPole);
    const std::array<float,9> input = {.17f,-.13f,.08f,.19f,-.23f,.04f,0,0,.1f};
    float prevDrive = .1f;
    for (size_t i = 0; i < input.size(); ++i) {
        const float drive = i < 3 ? .1f : i < 6 ? 1.f : .6f;
        const float halfDrive = (i == 3) ? drive : prevDrive;
        float left,right; p.Process(input[i],0,drive,0,left,right);
        const double recovered = (left-dcPole*previousOut)/dcGain+previousSaturation;
        const double expected = i < 3 ? AnalogPreamp::ApplyDrive(static_cast<float>(hist[1]),drive)
                                     : averageTarget(input[i],hist[0],hist[1],hist[2],hist[3],drive,halfDrive);
        require(std::abs(recovered-expected) < 3e-6,
                "live Drive resumes stale input history or disagrees with its averaged target");
        previousOut=left; previousSaturation=recovered;
        hist[3]=hist[2]; hist[2]=hist[1]; hist[1]=hist[0]; hist[0]=input[i];
        prevDrive = drive;
    }

    // Zero 0/0 singularity: constant DC and near-identical adjacent samples stay clean and finite.
    {
        p.Reset();
        float l0 = 0.f, r0 = 0.f;
        for (int i = 0; i < 16; ++i) {
            const float dc = (i & 1) ? 0.25f : (0.25f + 1e-12f);
            p.Process(dc, dc, 1.0f, 0.0f, l0, r0);
            require(std::isfinite(l0) && std::isfinite(r0) && l0 == r0,
                    "constant/near-identical samples trigger 0/0 singularity or stereo mismatch");
        }
    }

    const auto sequence = [rate](AnalogPreamp& preamp) {
        Signal output; float left,right;
        for (int i=0;i<4096;++i) {
            const float drive = i < 1024 ? .1f : i < 2048 ? .1f+.9f*(i-1024)/1024 : i < 3072 ? 1.f : 0.f;
            preamp.Process(.1f*std::sin(2*pi*373*i/rate),0,drive,0,left,right);
            require(std::isfinite(left) && right == 0, "automation produced invalid audio or crosstalk");
            output.push_back(left);
        }
        return output;
    };
    p.Reset(); const auto first=sequence(p); p.Reset(); require(sequence(p)==first,"Reset is not repeatable");
    AnalogPreamp fresh; fresh.SetSampleRate(rate); fresh.Reset();
    require(sequence(fresh)==first,"Reset does not reproduce a fresh processor");
    p.SetSampleRate(rate==48000 ? 96000 : 48000); p.Reset(); sequence(p);
    p.SetSampleRate(rate); p.Reset(); require(sequence(p)==first,"rate/reset retained stale preamp state");

    // Constant 2-sample delay across Drive (bypass and active paths both align at n=2).
    for (float drive : {0.f,.1f,1.f}) {
        p.Reset(); float l0=0,l1=0,l2=0,right=0;
        p.Process(.01f,0,drive,0,l0,right);
        p.Process(0.f,0,drive,0,l1,right);
        p.Process(0.f,0,drive,0,l2,right);
        if (drive <= .1f) {
            require(l0==0.f && l1==0.f && l2>0.f && right==0.f,
                    "Clean Drive does not keep constant 2-sample alignment");
        } else {
            require(l2>l1 && l2>0.f && right==0.f,
                    "Active Drive failed 2-sample center alignment");
        }
    }
    // C1 regression: FlushTiny() every 16 frames on an active Drive=0.5 sine must be bit-equal
    // to an identical run without FlushTiny().
    {
        AnalogPreamp cleanRun, flushedRun;
        cleanRun.SetSampleRate(rate); cleanRun.Reset();
        flushedRun.SetSampleRate(rate); flushedRun.Reset();
        for (int i = 0; i < 4096; ++i) {
            const float inL = 0.25f * std::sin(2.0 * pi * 1000.0 * i / rate);
            const float inR = 0.15f * std::cos(2.0 * pi * 733.0 * i / rate);
            float cl = 0.f, cr = 0.f, fl = 0.f, fr = 0.f;
            cleanRun.Process(inL, inR, 0.5f, 0.1f, cl, cr);
            flushedRun.Process(inL, inR, 0.5f, 0.1f, fl, fr);
            if ((i + 1) % 16 == 0) flushedRun.FlushTiny();
            require(cl == fl && cr == fr, "FlushTiny() corrupted active Drive=0.5 signal");
        }
    }
    // M2 regression: Drive=0.16 (50% onset wet blend) must have no fs/4 comb notch
    // and keep flat small-signal treble.
    {
        const int lowBin = static_cast<int>(std::round(1000.0 * nfft / rate));
        const int combBin = nfft / 4; // fs/4: where unaligned clean+PolyADAA had a -21 dB notch
        const int highBin = static_cast<int>(std::round(std::min(20000.0, 0.42 * rate) * nfft / rate));
        const auto lowSig = tone(rate, lowBin, 0.01f, 0.16f);
        const auto combSig = tone(rate, combBin, 0.01f, 0.16f);
        const auto highSig = tone(rate, highBin, 0.01f, 0.16f);
        const double lowMag = std::sqrt(binPower(lowSig, lowBin));
        const double combMag = std::sqrt(binPower(combSig, combBin));
        const double highMag = std::sqrt(binPower(highSig, highBin));
        const double combDevDb = db(combMag / lowMag);
        const double highDevDb = db(highMag / lowMag);
        std::cout << "COMB_CHECK rate=" << rate << " drive=0.16 fs/4_db=" << combDevDb
                  << " top_db=" << highDevDb << '\n';
        require(std::abs(combDevDb) < 0.6, "Drive=0.16 exhibits fs/4 comb notch");
        require(highDevDb > -1.0 && highDevDb < 0.6, "Drive=0.16 loses small-signal treble");
    }
    // At a constant input, a gradual knob sweep cannot hide a waveform edge.
    p.Reset(); float prior=0,unused; double largestStep=0;
    for (int i=0;i<4000;++i) {
        const float drive = i<1000 ? .1f : i<2000 ? .1f+.9f*(i-1000)/1000 : i<3000 ? 1.f-.9f*(i-2000)/1000 : .1f;
        float left; p.Process(.03f,0,drive,0,left,unused);
        if(i>1000)largestStep=std::max(largestStep,double(std::abs(left-prior)));
        prior=left;
    }
    require(largestStep<.001,"smooth automation produces a discontinuity at the clean/active boundary");
    for (int i=0;i<static_cast<int>(rate*8);++i) {
        p.Process(0,0,1,0,prior,unused);
        if(i%64==0)p.FlushTiny();
    }
    require(prior==0 && unused==0 && p.HasNoSubnormalState(),"Drive leaves DC, noise or subnormal state after silence");
    std::cout << "STATE rate=" << rate << " largest_smooth_control_step=" << largestStep << '\n';
}
} // namespace

int main() {
    std::cout << std::setprecision(10);
    transfer();
    for (double rate : {44100.,48000.,96000.}) { spectra(rate); stateAndAutomation(rate); }
    std::cout << "DriveBehaviorTest PASSED checks=" << checks << '\n';
}
