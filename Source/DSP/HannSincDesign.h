#pragma once

#include "DspMath.h"

namespace maremba {

inline double Sinc(double x) noexcept {
    return FastAbs(x) < 1.0e-12 ? 1.0 : Sin(kPiD * x) / (kPiD * x);
}

// Designs a normalized Hann-windowed sinc fractional-delay FIR kernel for a
// delay in samples, returning the integer delay and writing TapCount taps
// centred at TapCount / 2 - 1.
template <int TapCount>
inline int DesignHannSincTaps(double delaySamples, float* taps) noexcept {
    static_assert(TapCount >= 2 && (TapCount % 2) == 0, "Hann-sinc kernel requires an even tap count");
    constexpr double centre = static_cast<double>(TapCount / 2 - 1);
    constexpr double halfWidth = static_cast<double>(TapCount) * 0.5;
    const int integerDelay = static_cast<int>(Floor(delaySamples));
    const double fraction = delaySamples - integerDelay;
    double sum = 0.0;
    for (int tap = 0; tap < TapCount; ++tap) {
        const double delta = tap - centre - fraction;
        const double window = 0.5 + 0.5 * Cos(kPiD * delta / halfWidth);
        taps[tap] = static_cast<float>(Sinc(delta) * window);
        sum += taps[tap];
    }
    for (int tap = 0; tap < TapCount; ++tap)
        taps[tap] = static_cast<float>(taps[tap] / sum);
    return integerDelay;
}

} // namespace maremba
