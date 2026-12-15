#pragma once
#include "DspMath.h"
#include "ProtocodusDSP/Reverbs/EarlyReflectionScatter.h"
#include <array>
#include <cstddef>

namespace maremba {
// Object/geometry scattering, independently implemented from the
// allpass-cascade principle in Ewert et al. (2023), section3:
// https://arxiv.org/pdf/2306.16696 . No source code from the paper is used.
// A fixed causal allpass cascade spreads each image-source arrival without
// changing that path's long-term magnitude or total impulse energy. This is
// not a frequency-dependent rough-surface scattering/decomposition model.
class EarlyReflectionScatter {
public:
    static constexpr int kStages=protocodus::dsp::reverbs::EarlyReflectionScatter::kStages;
    size_t Layout(double meanDelaySeconds,double maximumRate){
        mImpl.PrepareForBudget(maximumRate,meanDelaySeconds,kGain,1.0);
        return mImpl.TotalSamples();
    }
    void Configure(double meanDelaySeconds,double rate){
        mImpl.Configure(rate,meanDelaySeconds,kGain);
    }
    void Reset(float* memory){mImpl.Clear(memory);}
    float Process(float x,float* memory){return mImpl.Process(x,memory);}
    int MeanGroupDelaySamples()const{return static_cast<int>(mImpl.MeanGroupDelaySamples());}
    static std::array<double,kStages> Delays(double budget){
        return protocodus::dsp::reverbs::EarlyReflectionScatter::Delays(budget);
    }
private:
    static constexpr std::array<float,kStages> kGain{.7071067811865475f,.7071067811865475f,.5f,.3535533905932738f};
    protocodus::dsp::reverbs::EarlyReflectionScatter mImpl;
};
}
