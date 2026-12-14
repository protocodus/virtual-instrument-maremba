#pragma once

#include "ProtocodusDSP/Filters/HannSincDesign.h"

namespace maremba {

inline double Sinc(double x) noexcept {
    return protocodus::dsp::filters::NormalizedSinc(x);
}

// Designs a normalized Hann-windowed sinc fractional-delay FIR kernel for a
// delay in samples, returning the integer delay and writing TapCount taps
// centred at TapCount / 2 - 1.
template <int TapCount>
inline int DesignHannSincTaps(double delaySamples, float* taps) noexcept {
    return protocodus::dsp::filters::DesignHannSincTaps<TapCount, float>(delaySamples, taps);
}

} // namespace maremba
