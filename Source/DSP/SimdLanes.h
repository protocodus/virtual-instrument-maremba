#pragma once

#include "ProtocodusDSP/Math/Simd.h"

// Two- and four-lane vectors for the per-frame loops that only an
// auto-vectorizing compiler ran wide. Reason's toolchain compiles Source/DSP
// without auto-vectorization, so there those loops ran one float at a time;
// ProtocodusDSP::math::Float4 and Double2 use packed structs aligned as their
// scalar lanes (safe under Clang 15 / 8-byte Rack heap) and lower to SSE2 and
// NEON.
//
// Every kernel written with them keeps the scalar code's operations, their
// order and their statement boundaries in each lane, and reorders nothing
// across lanes, so it is bit-identical to the scalar loop it replaces
// (Maremba.SimdKernel compares each with its reference). Other compilers
// take the scalar loops.
#if defined(PROTOCODUSDSP_VECTOR_LANES)
#define MAREMBA_SIMD 1
#else
#define MAREMBA_SIMD 0
#endif

namespace maremba {

using Float4 = protocodus::dsp::math::Float4;
using Double2 = protocodus::dsp::math::Double2;
using protocodus::dsp::math::MulAdd;
using protocodus::dsp::math::MulSub;

inline float MulAdd(float addend, float a, float b) noexcept { return addend + a * b; }
inline float MulSub(float minuend, float a, float b) noexcept { return minuend - a * b; }
inline double MulAdd(double addend, double a, double b) noexcept { return addend + a * b; }
inline double MulSub(double minuend, double a, double b) noexcept { return minuend - a * b; }

static_assert(alignof(Float4) <= 4 && alignof(Double2) <= 8,
              "SIMD lanes must not exceed scalar lane alignment");
static_assert(alignof(Float4) <= 8 && alignof(Double2) <= 8,
              "SIMD lanes must fit 8-byte Rack heap alignment");

inline Float4 LoadFloat4(const float* p) noexcept { return Float4::Load(p); }
inline void StoreFloat4(float* p, Float4 v) noexcept { v.Store(p); }
inline Float4 SplatFloat4(float x) noexcept { return Float4::Splat(x); }

// Lane-wise `std::abs(x) < limit ? 0.0f : x`, the engine's flush of a value
// on its way to a persistent state: a small lane becomes +0, a NaN lane stays.
inline Float4 FlushFloat4(Float4 x, float limit) noexcept {
#if defined(PROTOCODUSDSP_VECTOR_LANES)
    const Float4 zero = Float4::Splat(0.0f);
    return {protocodus::dsp::math::Abs(x).v < Float4::Splat(limit).v ? zero.v : x.v};
#else
    return Float4::Of(
        protocodus::dsp::math::Abs(x[0]) < limit ? 0.0f : x[0],
        protocodus::dsp::math::Abs(x[1]) < limit ? 0.0f : x[1],
        protocodus::dsp::math::Abs(x[2]) < limit ? 0.0f : x[2],
        protocodus::dsp::math::Abs(x[3]) < limit ? 0.0f : x[3]);
#endif
}

inline Double2 LoadDouble2(const double* p) noexcept { return Double2::Load(p); }
inline void StoreDouble2(double* p, Double2 v) noexcept { v.Store(p); }
inline Double2 SplatDouble2(double x) noexcept { return Double2::Splat(x); }

// The first (or last) two floats of each vector, a's then b's: a pair of
// floats moves as one double lane in register, without unaligned typedefs.
inline Float4 LowPairs(Float4 a, Float4 b) noexcept {
    return Float4::Of(a[0], a[1], b[0], b[1]);
}
inline Float4 HighPairs(Float4 a, Float4 b) noexcept {
    return Float4::Of(a[2], a[3], b[2], b[3]);
}

} // namespace maremba
