// The normalized Buzz property retains its storage and automation contract,
// while all voice-entry paths use 70% of the former physical response.
#include "MarembaEngine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <iostream>

namespace maremba {
struct MarembaVoiceTestAccess {
    static double Fundamental(const MarembaVoice& voice) { return voice.mF0; }
    static const protocodus::dsp::filters::Biquad& BuzzFilter(const MarembaVoice& voice, int index) {
        return voice.mBuzzFilter[index];
    }
    static bool Mapping(const MarembaVoice& voice, float knob) {
        const double physical = static_cast<double>(0.7f * knob);
        if (voice.mModel == EMarimbaModel::KalimbaArtisan) {
            // Compare the actual configured buzzer's audio/impact response
            // with the physical kernel at the specified reduced looseness.
            // Reset only the copied probe, leaving the ringing voice intact.
            BuzzerRattle actual = voice.mBuzzer;
            actual.Reset();
            BuzzerRattle reference;
            const double hz = 440.0 * std::exp2((voice.mNoteNumber - 69) / 12.0);
            reference.Configure(voice.mSampleRate, std::sqrt(hz / 261.625565));
            reference.SetLooseness(physical);
            double energy = 0;
            // Preserve the original 96 kHz probe's physical frequencies and
            // 42.67 ms duration at every internal rate. A fixed phase step per
            // sample lowers the physical drive frequency at 1x and can leave
            // low Buzz asleep.
            const int frames = static_cast<int>(std::ceil(4096. * voice.mSampleRate / 96000.));
            for (int i = 0; i < frames; ++i) {
                // The buzzers lift only when the board swings hard (a firm
                // treble nail or pick pluck), so the probe board swings that hard.
                const double time = i * 96000. / voice.mSampleRate;
                const double board = 3. * std::sin(.3 * time) + 1. * std::sin(.037 * time);
                double actualImpact = 0, referenceImpact = 0;
                const double sound = actual.Process(board, 1, actualImpact);
                const double expected = reference.Process(board, 1, referenceImpact);
                if (sound != expected || actualImpact != referenceImpact) return false;
                energy += sound * sound;
            }
            return !voice.mHasMirliton && (knob == 0 ? energy == 0 : energy > 0);
        }
        // Pin the physical amount every entry path hands the membranes: the
        // voice derives each mirliton's gaps (the snap threshold), drive and
        // radiation from this one stored value in SetBuzz.
        if (voice.mBuzzAmount != static_cast<float>(physical)) return false;
        if (voice.mHasMirliton != (physical > .001 && voice.mNumMembranes > 0)) return false;
        for (int i = 0; i < voice.mNumMembranes; ++i)
            if ((voice.mMembraneDrive[i] > 0) != (physical > 0)) return false;
        return true;
    }
};

struct MarembaEngineTestAccess {
    static int Factor(const MarembaEngine& engine) { return engine.mActiveFactor; }
    static bool Mapping(const MarembaEngine& engine, float knob) {
        int live = 0;
        for (const auto& voice : engine.mVoices) {
            if (!voice.IsLive()) continue;
            ++live;
            if (!MarembaVoiceTestAccess::Mapping(voice, knob)) return false;
        }
        return live > 0 && engine.GetParameters().buzzAmount == knob;
    }
};
} // namespace maremba

int VerifyBuzzFilters() {
    int failures = 0;
    // static: MSVC (C3493) will not let a lambda read a non-static constexpr local it does not capture.
    static constexpr double kTwoPi = 6.28318530717958647692;
    const auto biquadMag = [](const protocodus::dsp::filters::Biquad& b, double hz, double fs) {
        const double w = kTwoPi * hz / fs;
        const std::complex<double> zInv = std::exp(std::complex<double>(0.0, -w));
        const std::complex<double> zInv2 = zInv * zInv;
        const std::complex<double> num = b.b0 + b.b1 * zInv + b.b2 * zInv2;
        const std::complex<double> den = 1.0 + b.a1 * zInv + b.a2 * zInv2;
        return std::abs(num / den);
    };
    for (double rate : {44100., 48000., 88200., 96000., 192000.}) {
        for (int model : {0, 1, 2}) {
            for (int note : {36, 48, 60, 72, 84, 96}) {
                maremba::MarembaVoice voice;
                maremba::FastPRNG random(123);
                voice.Trigger(note, 0.8f, maremba::EMarimbaModel(model), 0.5f, 0.5f, 0.0f, 0.5f,
                              1.0f, 0.5f, 0.0f, 0.0f, rate, random, 0.0f, 0.0f, 1, 0.0f);
                const double f0 = maremba::MarembaVoiceTestAccess::Fundamental(voice);
                const double notchHz = std::min(f0, 0.2 * rate);
                const auto& notch = maremba::MarembaVoiceTestAccess::BuzzFilter(voice, 2);
                const double notchMag = biquadMag(notch, notchHz, rate);
                const double notchDb = 20.0 * std::log10(std::max(notchMag, 1.0e-15));
                if (!std::isfinite(notchDb) || notchDb >= -60.0) {
                    ++failures;
                    std::cerr << "FAIL buzz notch magnitude rate=" << rate << " model=" << model
                              << " note=" << note << " notchHz=" << notchHz << " db=" << notchDb << '\n';
                }
                const double geomCenterMag = biquadMag(notch, std::sqrt(8.0 / 9.0) * notchHz, rate);
                const double geomCenterDb = 20.0 * std::log10(std::max(geomCenterMag, 1.0e-15));
                if (!std::isfinite(geomCenterDb) || geomCenterDb <= -18.0 || notchDb >= geomCenterDb - 40.0) {
                    ++failures;
                    std::cerr << "FAIL buzz notch shifted to geometric center rate=" << rate
                              << " notchDb=" << notchDb << " geomDb=" << geomCenterDb << '\n';
                }
                const double dcMag = biquadMag(notch, 0.0, rate);
                const double nyqMag = biquadMag(notch, 0.5 * rate, rate);
                if (std::abs(dcMag - 1.0) > 1.0e-8 || std::abs(nyqMag - 1.0) > 1.0e-8) {
                    ++failures;
                    std::cerr << "FAIL buzz notch passband rate=" << rate << " dc=" << dcMag
                              << " nyq=" << nyqMag << '\n';
                }
                const double corner = std::min(std::max(1.5 * f0, 350.0), 0.2 * rate);
                const double hpMag = biquadMag(maremba::MarembaVoiceTestAccess::BuzzFilter(voice, 0), corner, rate)
                                   * biquadMag(maremba::MarembaVoiceTestAccess::BuzzFilter(voice, 1), corner, rate);
                const double hpDb = 20.0 * std::log10(std::max(hpMag, 1.0e-15));
                if (!std::isfinite(hpDb) || std::abs(hpDb + 3.0102999566) > 0.05) {
                    ++failures;
                    std::cerr << "FAIL buzz hpf corner rate=" << rate << " corner=" << corner
                              << " db=" << hpDb << '\n';
                }
            }
        }
    }
    return failures;
}

int main() {
    int failures = VerifyBuzzFilters();
    const auto check = [&](bool ok, const char* message, int model) {
        if (!ok) { ++failures; std::cerr << "FAIL model=" << model << ' ' << message << '\n'; }
    };
    for (double rate : {44100., 48000., 96000.}) for (int quality : {0, 3})
        for (int model = 0; model < 4; ++model) {
            maremba::MarembaEngine engine(rate);
            maremba::EngineParameters p;
            p.oversampling = quality;
            p.model = model;
            p.detune = p.strikeJitter = p.artifacts = 0;
            p.buzzAmount = .25f;
            engine.SetParameters(p);
            check(maremba::MarembaEngineTestAccess::Factor(engine) == (quality == 0 ? 2 : 1),
                  "configured quality factor", model);
            engine.NoteOn(60, 1);
            check(maremba::MarembaEngineTestAccess::Mapping(engine, p.buzzAmount), "initial mapping", model);
            for (float knob : {.1f, .5f, 1.f, 0.f}) {
                std::array<float, 64> left{}, right{};
                // A live note must survive the test, and its changing physical
                // state must remain finite while Buzz is raised and removed.
                for (int batch = 0; batch < 20; ++batch) {
                    engine.RenderBatch(left.data(), right.data(), nullptr, nullptr, nullptr, nullptr, nullptr, 64);
                    for (int i = 0; i < 64; ++i)
                        check(std::isfinite(left[i]) && std::isfinite(right[i]), "non-finite audio", model);
                }
                p.buzzAmount = knob;
                engine.SetParameters(p);
                check(maremba::MarembaEngineTestAccess::Mapping(engine, knob), "live mapping", model);
                engine.NoteOn(60, .9f);
                check(maremba::MarembaEngineTestAccess::Mapping(engine, knob), "restrike mapping", model);
                engine.NoteOn(72, 1);
                check(maremba::MarembaEngineTestAccess::Mapping(engine, knob), "new polyphonic note mapping", model);
            }
        }
    std::cout << "BuzzRangeTest " << (failures ? "FAILED" : "PASSED")
              << " tested_quality_ids=0,3 failures=" << failures << '\n';
    return failures ? 1 : 0;
}
