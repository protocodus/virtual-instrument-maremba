#pragma once

#include "ProtocodusDSP/Filters/OnePole.h"
#include "ProtocodusDSP/Math/Builtins.h"
#include "ProtocodusDSP/Modal/ModalBank.h"

namespace maremba {

// Every per-sample constant in the engine was voiced at 44.1 kHz with 2x
// oversampling. Rate-dependent coefficients are derived from that reference so
// the factory patches keep their sound at 44.1k/2x and stay the same at every
// other host rate and oversampling factor.
constexpr double kReferenceRate = 88200.0;

constexpr double kPiD = protocodus::dsp::math::kPi;
constexpr double kTwoPiD = protocodus::dsp::math::kTwoPi;

// std::abs, std::isfinite and std::sqrt compile to one instruction natively,
// but Reason's toolchain builds with -fno-builtin, where they are calls into
// its library (std::sqrt a software routine): in every flush guard, validity
// check and energy bound that runs per sample. ProtocodusDSP::math::Abs,
// IsFinite and Sqrt use the __builtin_ forms so they stay single instructions
// there, with the same IEEE values. Use these in whatever runs per sample, per
// block or per control tick.
inline float FastAbs(float x) noexcept { return protocodus::dsp::math::Abs(x); }
inline double FastAbs(double x) noexcept { return protocodus::dsp::math::Abs(x); }
inline bool FastIsFinite(float x) noexcept { return protocodus::dsp::math::IsFinite(x); }
inline bool FastIsFinite(double x) noexcept { return protocodus::dsp::math::IsFinite(x); }
inline float FastSqrt(float x) noexcept { return protocodus::dsp::math::Sqrt(x); }
inline double FastSqrt(double x) noexcept { return protocodus::dsp::math::Sqrt(x); }

// Per-sample decay multiplier (y *= pole) voiced at the reference rate,
// converted to fs with the same time constant.
inline double PoleAtRate(double poleAtRef, double fs) noexcept {
    return protocodus::dsp::filters::PoleAtRate(poleAtRef, fs, kReferenceRate);
}

// One-pole smoother coefficient (y += alpha * (x - y)) voiced at the reference
// rate, converted to fs with the same time constant.
inline double SmootherAtRate(double alphaAtRef, double fs) noexcept {
    return protocodus::dsp::filters::SmootherAtRate(alphaAtRef, fs, kReferenceRate);
}

// Magnitude of the two-pole denominator 1 - 2r cos(w) z^-1 + r^2 z^-2 at z = e^jw.
// A resonator y = c*y1 - s*y2 + b*x has gain b / ResonatorDenominatorAt(r, w) at
// its centre frequency, so scaling b by this value makes that gain independent
// of the sample rate.
inline double ResonatorDenominatorAt(double r, double w) noexcept {
    return protocodus::dsp::modal::ResonatorDenominatorAt(r, w);
}

// Input gain b for a two-pole resonator at (r, w) that reproduces the centre
// gain that b = bAtRef had at the reference rate (same frequency and Q).
inline double RateInvariantResonatorGain(double bAtRef, double rRef, double wRef, double r, double w) noexcept {
    return protocodus::dsp::modal::RateInvariantResonatorGain(bAtRef, rRef, wRef, r, w);
}

} // namespace maremba
