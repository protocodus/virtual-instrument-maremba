#pragma once

#include "DspMath.h"
#include "ProtocodusDSP/Dynamics/AnalogLimiter.h"

namespace maremba {

// Dual-capacitor stereo-linked rectifier limiter delegating to
// ProtocodusDSP::dynamics::AnalogLimiter, defaulting to Maremba's 88.2 kHz
// reference rate.
class AnalogLimiter : public protocodus::dsp::dynamics::AnalogLimiter {
public:
    AnalogLimiter() noexcept : protocodus::dsp::dynamics::AnalogLimiter(kReferenceRate) {}
};

} // namespace maremba
