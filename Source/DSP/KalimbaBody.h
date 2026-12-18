#pragma once

#include "DspMath.h"
#include "ProtocodusDSP/Filters/OnePole.h"
#include <algorithm>
#include <array>

namespace maremba {

// Spring-steel tine geometry: 4.5 x 1.1 mm section, free length about 61 mm at
// C4 falling to 27 mm at E6 on 17-key sets. Only the mass and bending
// stiffness enter the model: the pitch comes from the note.
struct TineGeometry {
    double lengthM;
    double massPerLength;     // kg/m
    double bendingStiffness;  // EI, N m^2
};

constexpr double kTineReferenceFrequency = 261.625565;
constexpr double kTineReferenceLength = 0.061;
constexpr double kTineLengthExponent = 0.55;
constexpr double kTineMaximumLength = 0.14;

// Below this pitch the geometric model has reached its longest tine. Register
// compensation derived from that geometry must stop extrapolating with it.
inline double MinimumTineGeometryFrequency() {
    return kTineReferenceFrequency
         * Pow(kTineReferenceLength / kTineMaximumLength, 1.0 / kTineLengthExponent);
}

inline TineGeometry GetTineGeometry(double fundamentalHz) {
    const double f = Clamp(fundamentalHz, 20.0, 20000.0);
    const double length = Clamp(kTineReferenceLength * Pow(kTineReferenceFrequency / f,
                                kTineLengthExponent), 0.015, kTineMaximumLength);
    constexpr double width = 0.0045, thickness = 0.0011;
    return {length, 7850.0 * width * thickness, 200.0e9 * width * thickness * thickness * thickness / 12.0};
}

// Where each tine sits on the bridge, -1 (player's left) .. +1 (right): the
// 17-key C layout D6 B5 G5 E5 C5 A4 F4 D4 C4 E4 G4 B4 D5 F5 A5 C6 E6 (the
// sympathetic halo's layout). A note between tines sits where the nearest
// tine in pitch does.
inline double KalimbaTineSide(int noteNumber) {
    static constexpr int kNotes[17] = {86, 83, 79, 76, 72, 69, 65, 62, 60, 64, 67, 71, 74, 77, 81, 84, 88};
    int best = 8, distance = 1000;
    for (int i = 0; i < 17; ++i) {
        const int d = Abs(kNotes[i] - noteNumber);
        if (d < distance) { distance = d; best = i; }
    }
    return (best - 8) / 8.0;
}

// The box: a Helmholtz air mode through the sound holes and the top/back plate
// modes the bridge drives. A 17-key box (~0.8 L) sits near 400 Hz, a little
// below the smaller Hugh Tracey boxes' 440-520 Hz (Holdaway). Voiced Q/levels.
struct KalimbaBodyMode {
    double hz, q, gain;
};
static constexpr int kKalimbaBodyModes = 4;
static constexpr KalimbaBodyMode kKalimbaBody[kKalimbaBodyModes] = {
    {400.0, 8.0, 1.10},     // air through the holes
    {640.0, 12.0, 0.45},    // top plate (1,1)
    {1120.0, 14.0, 0.30},   // top/back plate
    {1900.0, 16.0, 0.22},   // higher plate mode
};

// Declared virtual soundboard for the bonded PVDF pickup, not a measurement
// of a named instrument. The modal masses come from a uniform supported wood
// panel. Equivalent stiffnesses M*(omega_d^2+gamma^2) retain the voiced modes;
// no claim that isotropic plate theory predicts their frequencies is made.
struct KalimbaPlatePickup {
    static constexpr double kLength = .21, kWidth = .15, kThickness = .005, kDensity = 600.;
    static constexpr double kPatchLength = .0252, kPatchWidth = .024;
    // The sensor sits at the board's centre along its length (1.6.14). At
    // x = .38 every one of the three plate modes reached it with the same
    // sign of projection x strain, so the 640 and 1120 Hz modes cancelled
    // between them: a -18 dB antiresonance at G5-G#5 (MIDI 78-80) that every
    // tine there played through. At the centre mode 2's curvature is zero
    // and modes 1 and 3 arrive with opposite signs, so the transfer has no
    // zero between 400 Hz and 2 kHz; it falls smoothly above mode 1. A
    // centred contact pickup is the common placement, and this is still a
    // declared board, not a measured instrument.
    static constexpr double kPatchX = .50, kPatchY = .36;
    static constexpr double kBridgeX = .30, kBridgeY = .5;
    static constexpr double ModalMass() { return kDensity * kLength * kWidth * kThickness / 4.; }
    static double ForceProjection(int mode) {
        return Sin(mode * kPiD * kBridgeX) * Sin(kPiD * kBridgeY);
    }
    static double StrainPerMetre(int mode) {
        const double hx = mode * kPiD * kPatchLength / (2 * kLength);
        const double hy = kPiD * kPatchWidth / (2 * kWidth);
        const double phi = Sin(mode * kPiD * kPatchX) * Sin(kPiD * kPatchY)
                         * (Sin(hx) / hx) * (Sin(hy) / hy);
        // Longitudinal strain -h/2*d2(phi)/dx2 averaged over the electrode.
        // Transverse/shear piezo response is outside this reference model.
        const double km = mode * kPiD / kLength;
        return .5 * kThickness * (km * km) * phi;
    }
};

// A hand cupped over the front sound hole (the mod wheel). The box's air
// flows through a 3 cm front hole (two thirds of its conductance) and small
// back holes (a third; a 0.8 L box: 299 Hz front hole alone, 366 Hz with two
// 10 mm back holes). A palm (radius four times the hole's) at height h adds
// end correction b dE with E_d = 0.61 (r/b)^0.18 (b/h)^0.39, blending its
// empirical onset from 0.61 to 0.65 (Benade & Murday 1967), and closer still the radial flow
// through the gap, (b^2 / 2h) ln(r/b). The wheel lowers the palm from 40 mm
// to 1 mm on a log scale: about -40 cents at 20 mm, -230 at 5 mm and more
// than -600 as it closes. The covered hole radiates less (its flow and its
// shielded opening) and the box loses less through it.
struct HoleCover {
    double frequency, radiation, loss;   // factors on the air mode's Hz, gain and 1/Q
};

inline HoleCover KalimbaHoleCover(double cover) {
    constexpr double kHoleRadius = 0.015, kBoard = 0.005, kPalmRatio = 4.0, kFrontShare = 2.0 / 3.0;
    const double c = Clamp(cover, 0.0, 1.0);
    if (c <= 0.0) return {1.0, 1.0, 1.0};
    const double height = 0.040 * Pow(0.001 / 0.040, c);
    const double open = kBoard + 2.0 * 0.61 * kHoleRadius;
    const double ed = 0.61 * Pow(kPalmRatio, 0.18) * Pow(kHoleRadius / height, 0.39);
    // Smooth the numerical transition of this empirical approximation. Its
    // old hard switch at .65 introduced a finite pitch/radiation jump during
    // a continuous palm movement. Keep both outside regions unchanged and
    // meet their slopes; this blend is not a new measured hand correction.
    const double onset = Clamp((ed - 0.61) / (0.65 - 0.61), 0.0, 1.0);
    const double blend = onset * onset * (3.0 - 2.0 * onset);
    double added = Max(ed - 0.61, 0.0) * kHoleRadius * blend;
    const double gap = kHoleRadius * kHoleRadius / (2.0 * height) * Log(kPalmRatio);
    added = Max(added, gap * Clamp((0.005 - height) / 0.004, 0.0, 1.0));
    const double front = open / (open + added);            // front hole's conductance re open
    const double total = kFrontShare * front + (1.0 - kFrontShare);
    return {FastSqrt(total), kFrontShare * front * front + (1.0 - kFrontShare), 0.4 + 0.6 * total};
}

// Relative bridge loss of a tine mode near the body's resonances: a note on
// a box resonance is the loudest and dies sooner (Holdaway). Averages ~1. The
// air mode may be retuned (cents) and its coupling to the board scaled.
inline double KalimbaBodyLoading(double hz, double airCents = 0.0, double airCoupling = 1.0) {
    double sum = 0.0;
    for (int k = 0; k < kKalimbaBodyModes; ++k) {
        const auto& mode = kKalimbaBody[k];
        const double modeHz = k == 0 ? mode.hz * Exp2(airCents / 1200.0) : mode.hz;
        const double detune = hz / modeHz - modeHz / hz;
        sum += (k == 0 ? airCoupling : 1.0) * mode.gain / (1.0 + mode.q * mode.q * detune * detune);
    }
    return 0.8 + 0.8 * sum;
}

// What the sounding tines push into the box in one sample: the summed bridge
// forces (N), and the same sum with each tine weighted by its own strike's air
// coupling (the air mode's drive), by its Bloom (the resonances' weight
// against the board), by both, and by where it sits across the bridge
// (KalimbaTineSide). The engine supplies absolute coupling and Bloom weights
// so velocity can raise either control from a zero base setting.
struct KalimbaBoxDrive {
    double board = 0.0, air = 0.0, bloom = 0.0, bloomAir = 0.0, side = 0.0;
    void Add(double force, double airWeight, double bloomWeight, double tineSide) {
        board += force;
        air += force * airWeight;
        bloom += force * bloomWeight;
        bloomAir += force * airWeight * bloomWeight;
        side += force * tineSide;
    }
};

// One shared body for every sounding tine, driven by the summed bridge
// reaction (N). The board radiates the force broadly above its first modes
// (mass-like), less below them (stiffness-like); the air and plate modes add
// resonant peaks on top (their weight is the Body control). The holes
// radiate the air the board pushes through them, opposite to the board's own
// push, as in a bass-reflex box: below the Helmholtz resonance they take a
// little from the board's sound (1-2 dB), at it they dominate (+5.5 dB at
// 400 Hz with Body at 0.5), above it they add to the board. Cupping the front hole (mod wheel,
// KalimbaHoleCover) lowers the air resonance and its radiation: notes near the
// open resonance drop, notes near the lowered one rise - level and timbre, not pitch. The air mode's
// tuning and its coupling to the board follow the resonator Tune and
// Coupling controls.
class KalimbaBody {
public:
    void Configure(double sampleRate) {
        mRate = sampleRate > 8000.0 ? sampleRate : 44100.0;
        for (auto& dc : mDc) dc.Set(mRate, 18.0);
        mDirectAlpha = Exp(-kTwoPiD * 260.0 / mRate);
        mAppliedCover = -1.0;
        SetCover(mCover);
        for (int i = 0; i < 3; ++i) mPhysicalPlate[i].Configure(mRate, i + 1);
    }

    void Reset() {
        for (auto& mode : mModes) mode.y1 = mode.y2 = mode.z1 = mode.z2 = 0.0;
        for (auto& dc : mDc) dc.Reset();
        mDirect = mSideDirect = 0.0;
        for (auto& mode : mPhysicalPlate) mode.Reset();
    }

    // Clear only the velocity-weighted resonance when its output headroom
    // closes. The fixed board/air response keeps ringing without a cut.
    void ResetBloom() {
        for (auto& mode : mModes) mode.z1 = mode.z2 = 0.0;
        mDc[2].Reset();
        mDc[3].Reset();
    }

    // Air mode tuning (cents) and coupling to the board (1 = as built).
    void SetAir(double cents, double coupling) {
        cents = Clamp(cents, -100.0, 100.0);
        coupling = Clamp(coupling, 0.0, 2.0);
        if (cents == mAirCents && coupling == mAirCoupling) return;
        mAirCents = cents;
        mAirCoupling = coupling;
        mAppliedCover = -1.0;
        SetCover(mCover);
    }

    // 0 = holes open, 1 = covered. Coefficients re-express ringing states.
    void SetCover(double cover) {
        mCover = Clamp(cover, 0.0, 1.0);
        if (FastAbs(mCover - mAppliedCover) < 1.0e-4) return;
        mAppliedCover = mCover;
        for (int k = 0; k < kKalimbaBodyModes; ++k) {
            const auto& spec = kKalimbaBody[k];
            double hz = spec.hz, q = spec.q, gain = spec.gain;
            if (k == 0) {
                const HoleCover hand = KalimbaHoleCover(mCover);
                hz *= Exp2(mAirCents / 1200.0) * hand.frequency;
                gain *= mAirCoupling * hand.radiation;
                q /= hand.loss;
            }
            auto& mode = mModes[k];
            const double w = kTwoPiD * Min(hz, 0.45 * mRate) / mRate;
            const double r = Exp(-kPiD * hz / (q * mRate));
            protocodus::dsp::modal::RetuneDirectResonatorState(mode.y1, mode.y2, mode.r, mode.w, r, w);
            protocodus::dsp::modal::RetuneDirectResonatorState(mode.z1, mode.z2, mode.r, mode.w, r, w);
            mode.r = r;
            mode.w = w;
            mode.c = 2.0 * r * Cos(w);
            mode.s = r * r;
            // Unity centre gain at every rate, times the mode's level.
            mode.b = gain * ResonatorDenominatorAt(r, w);
        }
    }

    // Returns radiated pressure (close mic); far receives more of the air
    // mode. The air and plate modes are weighted against the board by
    // `fixedResonance` plus `bloomResonance` (the Body knob's share), which
    // applies to each tine's drive in proportion to its own Bloom: the modes
    // run twice, on the plain and on the Bloom-weighted drive (states y and z).
    // `plate` reads local bending under a bonded contact pickup, including
    // the air pushing on the plate. Its spatial weights differ from radiation.
    // `side` retains the older two-microphone diagnostic readout. Production
    // stereo comes from the recording scene: emitted[0] is the board's centre
    // source and emitted[1] the hole source, with their own receiver geometry.
    // tensileStrain is the physical board sensor output, independently of all
    // acoustic weighting above.
    void Process(const KalimbaBoxDrive& drive, double fixedResonance, double bloomResonance,
                 double& close, double& far, double& plate, double& side, double* emitted = nullptr,
                 double* tensileStrain = nullptr) {
        // One board sensor sees the summed bridge force. Preserve static
        // deflection here: the charge amplifier itself rejects DC. Bloom is
        // an acoustic mix, not another physical board/sensor excitation.
        double physicalStrain = 0;
        for (auto& mode : mPhysicalPlate) physicalStrain += mode.Process(drive.board);
        if (tensileStrain) *tensileStrain = physicalStrain;
        // The thumb's static hold is not sound: remove it.
        const double hp = mDc[0].Process(drive.board);
        const double hpAir = mDc[1].Process(drive.air);
        const double hpBloom = mDc[2].Process(drive.bloom);
        const double hpBloomAir = mDc[3].Process(drive.bloomAir);
        const double hpSide = mDc[4].Process(drive.side);
        mSideDirect = mDirectAlpha * mSideDirect + (1.0 - mDirectAlpha) * hpSide;
        side = kSideSpread * (hpSide - mSideDirect);
        double airSum = 0.0, plateSum = 0.0, bloomAirSum = 0.0, bloomPlateSum = 0.0;
        double pickupStrain = 0.0;
        // Voiced rectangular-plate proxy (not the piezo, which reads
        // mPhysicalPlate): 21x15 cm, point at (0.38,0.36)
        // with a 0.12x0.16 fractional footprint. Area-averaged curvature of
        // sin(m*pi*x)sin(pi*y), m=1,2,3, normalized to the first plate mode.
        // The third mode bends oppositely at this patch. These are assumptions
        // for the sensor location, not measurements of a particular kalimba.
        constexpr double pickupWeight[kKalimbaBodyModes] = {0.35, 1.0, 1.4561893016911285, -1.6162245928134837};
        for (int k = 0; k < kKalimbaBodyModes; ++k) {
            auto& mode = mModes[k];
            const double y = mode.c * mode.y1 - mode.s * mode.y2 + mode.b * (k == 0 ? hpAir : hp);
            mode.y2 = mode.y1;
            mode.y1 = y;
            const double z = mode.c * mode.z1 - mode.s * mode.z2 + mode.b * (k == 0 ? hpBloomAir : hpBloom);
            mode.z2 = mode.z1;
            mode.z1 = z;
            (k == 0 ? airSum : plateSum) += y;
            pickupStrain += pickupWeight[k] * y;
            (k == 0 ? bloomAirSum : bloomPlateSum) += z;
        }
        // The board itself: stiffness-controlled below ~260 Hz, broad above.
        mDirect = mDirectAlpha * mDirect + (1.0 - mDirectAlpha) * hp;
        const double board = hp - mDirect;
        close = board + fixedResonance * (plateSum - kHoleClose * airSum)
                      + bloomResonance * (bloomPlateSum - kHoleClose * bloomAirSum);
        far = 0.8 * board + fixedResonance * (0.7 * plateSum - kHoleFar * airSum)
                          + bloomResonance * (0.7 * bloomPlateSum - kHoleFar * bloomAirSum);
        plate = pickupStrain;
        if (emitted) {
            // Separate physical emitters for the scene's shared receiver
            // geometry. The negative sign is the hole's radiation relative
            // to the board, not an arbitrary stereo widening operation.
            emitted[0] = board + fixedResonance * plateSum + bloomResonance * bloomPlateSum;
            emitted[1] = -(fixedResonance * airSum + bloomResonance * bloomAirSum);
        }
    }

    void FlushTiny() {
        for (auto& mode : mPhysicalPlate) mode.FlushTiny();
        for (auto& mode : mModes) {
            if (FastAbs(mode.y1) + FastAbs(mode.y2) < 1.0e-15) mode.y1 = mode.y2 = 0.0;
            if (FastAbs(mode.z1) + FastAbs(mode.z2) < 1.0e-15) mode.z1 = mode.z2 = 0.0;
        }
        for (auto& dc : mDc)
            if (FastAbs(dc.x1) + FastAbs(dc.y1) < 1.0e-15) dc.Reset();
        if (FastAbs(mDirect) < 1.0e-15) mDirect = 0.0;
        if (FastAbs(mSideDirect) < 1.0e-15) mSideDirect = 0.0;
    }

    bool HasNoSubnormalState() const {
        for (const auto& mode : mModes)
            if (IsSubnormal(mode.y1) || IsSubnormal(mode.y2) || IsSubnormal(mode.z1) || IsSubnormal(mode.z2)) return false;
        for (const auto& dc : mDc)
            if (IsSubnormal(dc.x1) || IsSubnormal(dc.y1)) return false;
        for (const auto& mode : mPhysicalPlate)
            if (IsSubnormal(mode.position) || IsSubnormal(mode.velocity)) return false;
        return !IsSubnormal(mDirect) && !IsSubnormal(mSideDirect);
    }

    double Energy() const {
        double e = mDirect * mDirect + mSideDirect * mSideDirect;
        for (const auto& dc : mDc) e += dc.y1 * dc.y1;
        for (const auto& mode : mModes)
            e += mode.y1 * mode.y1 + mode.y2 * mode.y2 + mode.z1 * mode.z1 + mode.z2 * mode.z2;
        // Squared equivalent force matches the nominal-force scale of the
        // acoustic states, so physical board tails survive source silence.
        for (const auto& mode : mPhysicalPlate) e += mode.ForceEnergy();
        return e;
    }

private:
    struct PhysicalPlateMode {
        double position = 0, velocity = 0;
        double e00 = 0, e01 = 0, e10 = 0, e11 = 0, b0 = 0, b1 = 0;
        double strainGain = 0, stiffness = 0, massOmega = 0;
        void Configure(double rate, int index) {
            const auto& spec = kKalimbaBody[index];
            const double omega = kTwoPiD * spec.hz, gamma = omega / (2 * spec.q);
            const double omega2 = omega * omega + gamma * gamma;
            double c = 1.0, s = 0.0;
            SinCos(omega / rate, s, c);
            const double r = Exp(-gamma / rate);
            const double mass = KalimbaPlatePickup::ModalMass();
            const double projection = KalimbaPlatePickup::ForceProjection(index);
            e00 = r * (c + gamma * s / omega); e01 = r * s / omega;
            e10 = -r * omega2 * s / omega; e11 = r * (c - gamma * s / omega);
            // Exact held-force transition for M*q''+2M*gamma*q'+K*q=phi*F.
            stiffness = mass * omega2;
            massOmega = mass * Sqrt(omega2);
            b0 = projection * (1 - e00) / stiffness;
            b1 = projection * r * s / (mass * omega);
            strainGain = KalimbaPlatePickup::StrainPerMetre(index);
        }
        double Process(double force) {
            const double q = e00 * position + e01 * velocity + b0 * force;
            velocity = e10 * position + e11 * velocity + b1 * force;
            position = q;
            return q * strainGain;
        }
        void Reset() { position = velocity = 0; }
        double ForceEnergy() const {
            return position * position * stiffness * stiffness + velocity * velocity * massOmega * massOmega;
        }
        void FlushTiny() { if (ForceEnergy() < 1.e-30) Reset(); }
    };
    std::array<PhysicalPlateMode, 3> mPhysicalPlate{};
    // Hole radiation per unit air-mode response: at the resonance the holes
    // radiate a little more than the board (voiced), more toward the far mic.
    static constexpr double kHoleClose = 1.0, kHoleFar = 1.36;
    struct Mode { double y1 = 0.0, y2 = 0.0, z1 = 0.0, z2 = 0.0, c = 0.0, s = 0.0, b = 0.0, r = 0.0, w = 0.0; };
    std::array<Mode, kKalimbaBodyModes> mModes{};
    // Legacy diagnostic pair (20 cm apart, 15 cm over the board). Production
    // uses the recording scene's centre-board and hole source geometry.
    static constexpr double kSideSpread = 0.18;
    std::array<protocodus::dsp::filters::DcBlocker, 5> mDc{};   // board, air, bloom, bloom-air and side drives
    double mSideDirect = 0.0;
    double mRate = 44100.0;
    double mCover = 0.0, mAppliedCover = -1.0;
    double mAirCents = 0.0, mAirCoupling = 1.0;
    double mDirectAlpha = 0.9, mDirect = 0.0;
};

} // namespace maremba
