#pragma once

#include "ProtocodusDSP/Reverbs/Room.h"
#include <array>
#include <cstdint>

namespace maremba {

// Slowly changing, lossless scattering for a twelve-line late FDN. This is
// subtle statistical room motion, not changing propagation paths or Doppler.
// Each disjoint pair joins different three-line groups in FeedbackNetwork.
// Apply BEFORE injecting the current input into that network: its output
// subtraction relies on the existing, fixed injection vector.
class RoomScatterMotion {
public:
    static constexpr int kPairs = 6;
    static constexpr double kMinimumSeconds = 2.5;
    static constexpr double kMaximumSeconds = 6.5;
    static constexpr float kMaximumHalfAngle = .015f;
    // Actual maximum angle is 2*atan(.015), slightly below this bound.
    static constexpr double kMaximumAngleRadians = .030;
    // Cubic interpolation has maximum slope 1.5. Even opposite endpoints
    // cannot rotate faster than 2 * 1.5 * .030 / 2.5 radians per second.
    static constexpr double kMaximumAngularSpeed = .036;
    static constexpr std::array<std::array<int, 2>, kPairs> kIndices{{
        {{0, 3}}, {{1, 6}}, {{2, 9}}, {{4, 7}}, {{5, 10}}, {{8, 11}}
    }};
    using Scatter = protocodus::dsp::reverbs::CayleyScatter<kPairs, float>;
    using Rotation = Scatter::Rotation;
    using Coefficients = Scatter::Coefficients;

    RoomScatterMotion() { Configure(48000.0, 0); }

    // Configuration/reset are deterministic and allocation-free. Seconds,
    // not callbacks or oversampling factors, determine the motion rate.
    void Configure(double sampleRate, std::uint32_t seed) {
        mScatter.Configure(sampleRate, seed, kMaximumHalfAngle, kMinimumSeconds, kMaximumSeconds);
    }

    void Reset() { mScatter.Reset(); }

    // No signal-dependent RNG or state advancement. Zero input stays exactly
    // zero while the same motion continues. The first call after Reset is the
    // identity. Call once per FDN sample, including quiet samples.
    void Process(float* twelveValues) {
        Apply(twelveValues, Next());
    }

    // Two spatial modes of the same room use the same walk. Compute its six
    // rotations once; applying them to independent feedback vectors preserves
    // the exact scalar operation order and each mode's independent audio.
    Coefficients Next() { return mScatter.Next(); }

    static void Apply(float* twelveValues, const Coefficients& coefficients) {
        Scatter::Apply(twelveValues, kIndices, coefficients);
    }

    // A mode that consumes shared coefficients still advances its own clock,
    // so resetting or using the network independently retains its semantics.
    void Advance() { mScatter.Advance(); }

private:
    Scatter mScatter;
};

} // namespace maremba
