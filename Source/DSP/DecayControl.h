#pragma once

#include "DspMath.h"

namespace maremba {

// Equal knob travel produces a proportional change in ring time, with the
// natural instrument exactly halfway. The engine retains physical .1..8 units.
inline float DecayFromControl(float position) {
    position = FastIsFinite(position) ? Clamp(position, 0.0f, 1.0f) : 0.5f;
    return static_cast<float>(Pow(position <= 0.5f ? 10.0 : 8.0, 2.0 * position - 1.0));
}

inline float DecayToControl(float multiplier) {
    multiplier = FastIsFinite(multiplier) ? Clamp(multiplier, 0.1f, 8.0f) : 1.0f;
    return static_cast<float>(0.5 + 0.5 * Log(static_cast<double>(multiplier))
                                      / Log(multiplier <= 1.0f ? 10.0 : 8.0));
}

} // namespace maremba
