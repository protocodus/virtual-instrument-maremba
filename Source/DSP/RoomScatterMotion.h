#pragma once

#include "ProtocodusDSP/Reverbs/Room.h"
#include <array>
#include <cstdint>

namespace maremba {

// Slowly changing, lossless scattering for a twelve-line late FDN, delegating
// to ProtocodusDSP::reverbs::CayleyScatter<6, float>.
class RoomScatterMotion {
    using Shared = protocodus::dsp::reverbs::CayleyScatter<6, float>;

public:
    static constexpr int kPairs = 6;
    static constexpr double kMinimumSeconds = 2.5;
    static constexpr double kMaximumSeconds = 6.5;
    static constexpr float kMaximumHalfAngle = 0.015f;
    static constexpr double kMaximumAngleRadians = 0.030;
    static constexpr double kMaximumAngularSpeed = 0.036;
    static constexpr std::array<std::array<int, 2>, kPairs> kIndices{{
        {{0, 3}}, {{1, 6}}, {{2, 9}}, {{4, 7}}, {{5, 10}}, {{8, 11}}
    }};
    using Rotation = Shared::Rotation;
    using Coefficients = Shared::Coefficients;

    RoomScatterMotion() { Configure(48000.0, 0); }

    void Configure(double sampleRate, std::uint32_t seed) {
        mScatter.Configure(sampleRate, seed, kMaximumHalfAngle, kMinimumSeconds, kMaximumSeconds);
    }

    void Reset() { mScatter.Reset(); }

    void Process(float* twelveValues) {
        Apply(twelveValues, Next());
    }

    Coefficients Next() { return mScatter.Next(); }

    static void Apply(float* twelveValues, const Coefficients& coefficients) {
        Shared::Apply(twelveValues, kIndices, coefficients);
    }

    void Advance() { mScatter.Advance(); }

private:
    Shared mScatter{};
};

} // namespace maremba
