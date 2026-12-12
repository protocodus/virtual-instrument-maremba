#pragma once

#include "ProtocodusDSP/Oversampling/PolyphaseHalfband.h"

namespace maremba {

// The shared 5 + 4 section float stage keeps the image of 20 kHz about
// 115 dB down at 44.1 kHz. Flush the filter history at control rate.
// Keep stage 0 at the source rate across quality changes.
using HalfbandDecimator2x = protocodus::dsp::oversampling::Hiir19Decimator2x;

// Mono decimator for 1x, 2x, 4x, and 8x (same half-band cascade as
// the stereo main-bus decimator, so direct outs match it in response and phase)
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

// Stereo decimator for 1x, 2x, 4x, and 8x oversampling
class StereoOversampler {
public:
    void Reset() {
        mLeft.Reset();
        mRight.Reset();
    }

    void FlushTiny() {
        mLeft.FlushTiny();
        mRight.FlushTiny();
    }

    bool HasNoSubnormalState() const {
        return mLeft.HasNoSubnormalState() && mRight.HasNoSubnormalState();
    }

    inline void DownsampleFrame(const float* inBufL, const float* inBufR, int factor, float& outL, float& outR) {
        outL = mLeft.DownsampleFrame(inBufL, factor);
        outR = mRight.DownsampleFrame(inBufR, factor);
    }

private:
    MonoOversampler mLeft, mRight;
};

} // namespace maremba
