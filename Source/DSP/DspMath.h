#pragma once

#include "ProtocodusDSP/Filters/OnePole.h"
#include "ProtocodusDSP/Math/Builtins.h"
#include "ProtocodusDSP/Math/FastMath.h"
#include "ProtocodusDSP/Modal/ModalBank.h"

namespace maremba {

namespace dsp_math = protocodus::dsp::math;

using dsp_math::Abs;
inline int Abs(int x) noexcept { return x < 0 ? -x : x; }
using dsp_math::Atan;
using dsp_math::Atan2;
using dsp_math::Ceil;
using dsp_math::Clamp;
using dsp_math::Copysign;
using dsp_math::Cos;
using dsp_math::Exp;
using dsp_math::Exp2;
using dsp_math::Floor;
using dsp_math::IsSubnormal;
using dsp_math::Log;
using dsp_math::Log10;
using dsp_math::Log2;
using dsp_math::Lround;
using dsp_math::Max;
using dsp_math::Min;
using dsp_math::Pow;
using dsp_math::Round;
using dsp_math::Sin;
using dsp_math::SinCos;
using dsp_math::Sqrt;
using dsp_math::Tan;
using dsp_math::Tanh;
using dsp_math::Trunc;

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

using protocodus::dsp::math::MulAdd;
using protocodus::dsp::math::MulSub;
inline float MulAdd(float addend, float a, float b) noexcept { return addend + a * b; }
inline float MulSub(float minuend, float a, float b) noexcept { return minuend - a * b; }
inline double MulAdd(double addend, double a, double b) noexcept { return addend + a * b; }
inline double MulSub(double minuend, double a, double b) noexcept { return minuend - a * b; }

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
