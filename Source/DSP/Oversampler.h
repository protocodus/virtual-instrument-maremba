#pragma once

#include "ProtocodusDSP/Oversampling/PolyphaseHalfband.h"

namespace maremba {

// The shared 5 + 4 section float stage keeps the image of 20 kHz about
// 115 dB down at 44.1 kHz. Flush the filter history at control rate.
// Keep stage 0 at the source rate across quality changes.
using HalfbandDecimator2x = protocodus::dsp::oversampling::Hiir19Decimator2x;

// Mono decimator for 1x, 2x, 4x, and 8x (same half-band cascade as
// the stereo main-bus decimator, so direct outs match it in response and phase).
// Kept in scalar float because CaptureScene, MainPickupAlignment, and
// MarembaEngine decimate independent mono streams.
class MonoOversampler {
public:
    void Reset() {
        for (int i = 0; i < 3; ++i) {
            mDec[i].Reset();
        }
    }

    void FlushTiny() {
        for (int i = 0; i < 3; ++i) {
            mDec[i].FlushTiny();
        }
    }

    bool HasNoSubnormalState() const {
        for (int i = 0; i < 3; ++i) {
            if (!mDec[i].HasNoSubnormalState()) return false;
        }
        return true;
    }

    inline float DownsampleFrame(const float* inBuf, int factor) {
        if (factor == 1) return DownsampleFrame<1>(inBuf);
        if (factor == 2) return DownsampleFrame<2>(inBuf);
        if (factor == 4) return DownsampleFrame<4>(inBuf);
        return DownsampleFrame<8>(inBuf);
    }

    // A scene has one common quality setting. Its source loop dispatches
    // once per frame, leaving this small, fixed cascade available to inline.
    template<int Factor>
    inline float DownsampleFrame(const float* inBuf) {
        static_assert(Factor == 1 || Factor == 2 || Factor == 4 || Factor == 8, "Unsupported oversampling factor");
        if constexpr (Factor == 1) {
            return inBuf[0];
        } else if constexpr (Factor == 2) {
            return mDec[0].Decimate(inBuf[0], inBuf[1]);
        } else if constexpr (Factor == 4) {
            float s0 = mDec[0].Decimate(inBuf[0], inBuf[1]);
            float s1 = mDec[0].Decimate(inBuf[2], inBuf[3]);
            return mDec[1].Decimate(s0, s1);
        } else { // 8x
            float s0 = mDec[0].Decimate(inBuf[0], inBuf[1]);
            float s1 = mDec[0].Decimate(inBuf[2], inBuf[3]);
            float s2 = mDec[0].Decimate(inBuf[4], inBuf[5]);
            float s3 = mDec[0].Decimate(inBuf[6], inBuf[7]);
            float mid0 = mDec[1].Decimate(s0, s1);
            float mid1 = mDec[1].Decimate(s2, s3);
            return mDec[2].Decimate(mid0, mid1);
        }
    }

private:
    HalfbandDecimator2x mDec[3];
};

// Stereo decimator for 1x, 2x, 4x, and 8x oversampling using Double2 SIMD lanes
// (Hiir19Halfband2x<Double2>: double-precision 5+4 allpass branches with
// per-step input sanitization and denormal flushing).
class StereoOversampler {
public:
    using Stage = protocodus::dsp::oversampling::Hiir19Halfband2x<protocodus::dsp::math::Double2>;
    static_assert(alignof(Stage) <= 8, "StereoOversampler stage must fit 8-byte Rack heap alignment");

    void Reset() {
        for (int i = 0; i < 3; ++i) {
            mDec[i].Reset();
        }
    }

    void FlushTiny() {
        for (int i = 0; i < 3; ++i) {
            mDec[i].FlushTiny();
        }
    }

    inline void DownsampleFrame(const float* inBufL, const float* inBufR, int factor, float& outL, float& outR) {
        if (factor == 1) { DownsampleFrame<1>(inBufL, inBufR, outL, outR); return; }
        if (factor == 2) { DownsampleFrame<2>(inBufL, inBufR, outL, outR); return; }
        if (factor == 4) { DownsampleFrame<4>(inBufL, inBufR, outL, outR); return; }
        DownsampleFrame<8>(inBufL, inBufR, outL, outR);
    }

    template<int Factor>
    inline void DownsampleFrame(const float* inBufL, const float* inBufR, float& outL, float& outR) {
        static_assert(Factor == 1 || Factor == 2 || Factor == 4 || Factor == 8, "Unsupported oversampling factor");
        using Double2 = protocodus::dsp::math::Double2;
        if constexpr (Factor == 1) {
            outL = inBufL[0];
            outR = inBufR[0];
        } else {
            Double2 out{};
            if constexpr (Factor == 2) {
                out = mDec[0].Decimate(Double2::Of(inBufL[0], inBufR[0]), Double2::Of(inBufL[1], inBufR[1]));
            } else if constexpr (Factor == 4) {
                const Double2 s0 = mDec[0].Decimate(Double2::Of(inBufL[0], inBufR[0]), Double2::Of(inBufL[1], inBufR[1]));
                const Double2 s1 = mDec[0].Decimate(Double2::Of(inBufL[2], inBufR[2]), Double2::Of(inBufL[3], inBufR[3]));
                out = mDec[1].Decimate(s0, s1);
            } else { // 8x
                const Double2 s0 = mDec[0].Decimate(Double2::Of(inBufL[0], inBufR[0]), Double2::Of(inBufL[1], inBufR[1]));
                const Double2 s1 = mDec[0].Decimate(Double2::Of(inBufL[2], inBufR[2]), Double2::Of(inBufL[3], inBufR[3]));
                const Double2 s2 = mDec[0].Decimate(Double2::Of(inBufL[4], inBufR[4]), Double2::Of(inBufL[5], inBufR[5]));
                const Double2 s3 = mDec[0].Decimate(Double2::Of(inBufL[6], inBufR[6]), Double2::Of(inBufL[7], inBufR[7]));
                const Double2 mid0 = mDec[1].Decimate(s0, s1);
                const Double2 mid1 = mDec[1].Decimate(s2, s3);
                out = mDec[2].Decimate(mid0, mid1);
            }
            outL = static_cast<float>(out[0]);
            outR = static_cast<float>(out[1]);
        }
    }

private:
    Stage mDec[3];
};

} // namespace maremba
