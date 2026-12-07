#pragma once

#include "DspMath.h"
#include "CaptureGeometry.h"
#include "CloseHrtf.h"
#include "ProtocodusDSP/Math/Simd.h"
#include "ProtocodusDSP/Spectral/Fft.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace maremba {

// Two receiver-specific acoustic pressure inputs per source. Modal surface
// projection is upstream; the synthesized head/ear filters (CloseHrtf.h, a
// rigid sphere solved at each source's range), range gain and common
// propagation are applied once here.
//
// Uniform partitioned convolution sums source spectra before inverse FFTs in
// staggered groups. Its processing delay is deducted from the propagation line:
// it is not another hidden device latency. All storage is reserved by Allocate.
//
// Lanes selects the four-float kernels of ProtocodusDSP/Math/Simd.h for the butterflies, the
// fractional delays and the spectrum sums; without it the same loops run one
// float at a time, which is the reference Maremba.SimdKernel compares with.
template<bool Lanes>
class CloseCaptureKernel {
public:
    static constexpr double kReferenceDistance = 0.6;
    static constexpr double kMaximumFlightSeconds = 0.01;
    static constexpr int kMaximumBlock = 256;
    static constexpr int kMaximumFft = 2 * kMaximumBlock;
    static constexpr int kMaximumGroups = kMaximumBlock / 32;

    void Allocate(double maxHostRate, int maxSources = 520) {
        mMaximumRate = Max(8000.0, maxHostRate);
        mMaximumSources = Max(1, maxSources);
        mFlightLimit = static_cast<int>(Ceil(kMaximumFlightSeconds * mMaximumRate)) + 16;
        // One extra block of line keeps a whole partition's input readable
        // when RenderPartition runs the fractional delays for it at once.
        mDelayCapacity = mFlightLimit + kMaximumBlock;
        mKernelCapacity = static_cast<int>(Ceil((kCloseHrtfTaps + 16.0) * mMaximumRate
                                                / kCloseHrtfReferenceRate)) + 32;
        // Partitions have twice as many FFT bins as time samples; permit the
        // final partial block, including the tiny-block low-rate fallback.
        mSpectrumCapacity = 2 * (mKernelCapacity + kMaximumBlock);
        mSources.resize(static_cast<std::size_t>(mMaximumSources));
        mActiveSources.resize(static_cast<std::size_t>(mMaximumSources));
        mFlight.assign(static_cast<std::size_t>(mMaximumSources) * 2 * mDelayCapacity, 0.0f);
        mHistory.assign(static_cast<std::size_t>(mMaximumSources) * 2 * 2 * mSpectrumCapacity, 0.0f);
        mFilters.assign(static_cast<std::size_t>(kCloseHrtfProfileCount) * 2 * 2 * mSpectrumCapacity, 0.0f);
        mKernelScratch.resize(static_cast<std::size_t>(mKernelCapacity));
        mRate = 0.0;
        Reset();
    }

    // No allocation. The engine calls this at setup/native rate changes;
    // oversampling changes do not change the Close convolution's native rate.
    void SetSampleRate(double hostRate) {
        if (mSources.empty()) return;
        if (!FastIsFinite(hostRate)) return;
        const double rate = Clamp(hostRate, 8000.0, mMaximumRate);
        if (rate == mRate) return;
        mRate = rate;

        const double ratio = rate / kCloseHrtfReferenceRate;
        mResampleCutoff = Min(1.0, ratio);
        mResampleSupport = 8.0 / mResampleCutoff;
        mResampleDelayFrames = mResampleSupport * ratio;
        // Consume only latency already required by the nearest physical ear
        // arrival. This raises FFT efficiency at high rates without moving
        // the acoustic impulse later, or assuming extra host/device latency.
        double minimumFlight = kMaximumFlightSeconds;
        for (int id = 0; id < kCaptureSourceCount; ++id) {
            const double flight = CaptureDistance(CaptureSourcePosition(id), CloseHeadCentre())
                                / kCaptureSpeedOfSound;
            const double itd = kCloseHrtfProfiles[kCloseHrtfSourceProfile[id]].residualItdSeconds;
            minimumFlight = Min(minimumFlight, flight - 0.5*FastAbs(itd));
        }
        const double available = minimumFlight*rate - mResampleDelayFrames - 3.0;
        mBlockSize = 1;
        while (mBlockSize < kMaximumBlock && 2*mBlockSize <= available) mBlockSize *= 2;
        mFftSize = 2*mBlockSize;
        // A power of two, as the block is: a source's group is id & (count-1),
        // with no division per source and frame.
        mGroupCount = Max(1, mBlockSize/32);
        mKernelLength = static_cast<int>(Ceil((kCloseHrtfTaps - 1.0
                            + 2.0 * mResampleSupport) * ratio)) + 1;
        mPartitions = (mKernelLength + mBlockSize - 1) / mBlockSize;
        BuildFilters();
        for (auto& source : mSources) if (source.configured) source.configured = ConfigureFlight(source);
        Reset();
    }

    // Scene setup, before rendering (or followed by Reset): moving an active
    // receiver is not supported by this fixed-scene renderer.
    bool AddSource(int id, CapturePoint position, int profileIndex) {
        if (id < 0 || id >= mMaximumSources || mRate <= 0.0 || profileIndex < 0
            || profileIndex >= kCloseHrtfProfileCount || !FastIsFinite(position.x)
            || !FastIsFinite(position.y) || !FastIsFinite(position.z)) return false;
        auto& source = mSources[static_cast<std::size_t>(id)];
        source.position = position;
        source.profile = profileIndex;
        source.configured = ConfigureFlight(source);
        ClearSource(id);
        return source.configured;
    }

    // A silent source's line, history and partition blocks are never read,
    // and Process clears them (ClearSource) before the source sounds again.
    // Reset therefore only retires every source: sweeping all 515 sources'
    // buffers (megabytes) took longer than a whole Reason batch each time the
    // instrument fell idle.
    void Reset() {
        for (auto& source : mSources) {
            source.remaining = 0;
            source.active = false;
        }
        mOutput = {};
        mActiveCount = 0;
        mFlightPosition = 0;
        mHistoryPosition.fill(0);
        for (int group = 0; group < mGroupCount; ++group)
            mBlockPosition[group] = group*mBlockSize/mGroupCount;
    }

    // Each input index has a persistent source identity, even while its signal
    // is zero. Tails continue when count shrinks or a source is currently mute.
    // Optional sorted IDs identify all possibly nonzero input slots. This only
    // narrows discovery; every already-active propagation/convolution tail is
    // still processed. Omitting them preserves the dense public-input path.
    void Process(const float* leftInputs, const float* rightInputs, int count,
                 float& left, float& right, const int* sourceIds = nullptr, int sourceCount = 0) {
        left = right = 0.0f;
        if (mRate <= 0.0 || mSources.empty()) return;
        count = Clamp(count, 0, mMaximumSources);
        for (int group = 0; group < mGroupCount; ++group) {
            left += mOutput[group][0][static_cast<std::size_t>(mBlockPosition[group])];
            right += mOutput[group][1][static_cast<std::size_t>(mBlockPosition[group])];
        }
        // Inputs are contiguous, but each source owns a large FFT history.
        // Avoid touching every dormant history/metadata page at every frame.
        const int candidates = sourceIds ? Clamp(sourceCount, 0, count) : count;
        for (int candidate = 0; candidate < candidates; ++candidate) {
            const int id = sourceIds ? sourceIds[candidate] : candidate;
            if (id < 0 || id >= count) continue;
            const float rawL = leftInputs ? leftInputs[id] : 0.0f;
            const float rawR = rightInputs ? rightInputs[id] : 0.0f;
            if (rawL == 0.0f && rawR == 0.0f) continue;
            auto& source = mSources[static_cast<std::size_t>(id)];
            if (!source.configured) continue;
            if (!FastIsFinite(rawL) || !FastIsFinite(rawR)) {
                Reset(); left = right = 0.0f; return;
            }
            if (Flush(rawL) == 0.0f && Flush(rawR) == 0.0f) continue;
            if (source.remaining == 0) ClearSource(id);
            if (!source.active) {
                source.active = true;
                mActiveSources[static_cast<std::size_t>(mActiveCount++)] = id;
            }
            source.remaining = source.tailFrames;
        }
        int nextCount = 0;
        for (int active = 0; active < mActiveCount; ++active) {
            const int id = mActiveSources[static_cast<std::size_t>(active)];
            auto& source = mSources[static_cast<std::size_t>(id)];
            if (!source.configured || source.remaining == 0) { source.active = false; continue; }
            const int position = mBlockPosition[id & (mGroupCount-1)];
            // The fractional delay into `current` runs once per partition,
            // in RenderPartition, the only reader of `current`.
            Flight(id, 0)[mFlightPosition] = Flush(id < count && leftInputs ? leftInputs[id] : 0.0f);
            Flight(id, 1)[mFlightPosition] = Flush(id < count && rightInputs ? rightInputs[id] : 0.0f);
            // Keep a completed last block in the convolution until its next
            // boundary. Every source then has entirely zero overlap/history.
            if (source.remaining > 1 || position == mBlockSize - 1) --source.remaining;
            if (source.remaining != 0) mActiveSources[static_cast<std::size_t>(nextCount++)] = id;
            else source.active = false;
        }
        mActiveCount = nextCount;
        if (++mFlightPosition == mDelayCapacity) mFlightPosition = 0;
        for (int group = 0; group < mGroupCount; ++group) if (++mBlockPosition[group] == mBlockSize) {
            RenderPartition(group);
            mBlockPosition[group] = 0;
            if (++mHistoryPosition[group] == mPartitions) mHistoryPosition[group] = 0;
        }
    }

    // Persistent writes are flushed at 1e-30, well before float subnormals.
    // There are no recursive microphone states to sweep at control rate.
    void FlushTiny() {}
    bool HasNoSubnormalState() const {
        const auto okay = [](float value) { return FastIsFinite(value) && !IsSubnormal(value); };
        for (float value : mFlight) if (!okay(value)) return false;
        for (float value : mHistory) if (!okay(value)) return false;
        for (const auto& source : mSources)
            for (int channel = 0; channel < 2; ++channel)
                for (int i = 0; i < kMaximumBlock; ++i)
                    if (!okay(source.previous[channel][i]) || !okay(source.current[channel][i])) return false;
        for (const auto& group : mOutput) for (const auto& channel : group) for (float value : channel) if (!okay(value)) return false;
        return true;
    }
    int PartitionFrames() const { return mBlockSize; }
    int KernelFrames() const { return mKernelLength; }
    bool HasTail() const {
        for (const auto& source : mSources) if (source.remaining != 0) return true;
        for (const auto& group : mOutput) for (const auto& channel : group) for (float value : channel) if (value != 0.0f) return true;
        return false;
    }

private:
    struct Source {
        CapturePoint position{};
        int profile = 0;
        bool configured = false, active = false;
        int remaining = 0, tailFrames = 0;
        int integerDelay[2]{};
        float fractional[2][8]{};
        float rangeGain = 1.0f;
        std::array<std::array<float, kMaximumBlock>, 2> previous{}, current{};
    };

    static float Flush(float value) { return FastAbs(value) < 1e-30f ? 0.0f : value; }
    static double Sinc(double x) { return FastAbs(x) < 1e-12 ? 1.0 : Sin(kPiD*x)/(kPiD*x); }

    bool ConfigureFlight(Source& source) {
        const double distance = CaptureDistance(source.position, CloseHeadCentre());
        const double itd = kCloseHrtfProfiles[source.profile].residualItdSeconds;
        const double flight = distance / kCaptureSpeedOfSound;
        if (!(flight > 0.0 && flight < kMaximumFlightSeconds)) return false;
        double maxDelay = 0.0;
        for (int channel = 0; channel < 2; ++channel) {
            // The minimum-phase kernels already carry their own phase/ILD.
            // This is only the *residual* interaural delay.
            const double delay = (flight + (channel ? 0.5 : -0.5) * itd) * mRate
                               - mBlockSize - mResampleDelayFrames;
            if (!(delay >= 3.0 && delay < mFlightLimit - 5.0)) return false;
            const int integer = static_cast<int>(Floor(delay));
            const double fraction = delay - integer;
            source.integerDelay[channel] = integer;
            double sum = 0.0;
            for (int tap = 0; tap < 8; ++tap) {
                const double delta = tap - 3.0 - fraction;
                const double window = 0.5 + 0.5 * Cos(kPiD * delta / 4.0);
                source.fractional[channel][tap] = static_cast<float>(Sinc(delta) * window);
                sum += source.fractional[channel][tap];
            }
            for (float& coefficient : source.fractional[channel]) coefficient = static_cast<float>(coefficient / sum);
            maxDelay = Max(maxDelay, delay);
        }
        source.rangeGain = static_cast<float>(kReferenceDistance / distance);
        source.tailFrames = static_cast<int>(Ceil(maxDelay)) + 8 + mKernelLength + 3*mBlockSize;
        return true;
    }

    void ClearSource(int id) {
        auto& source = mSources[static_cast<std::size_t>(id)];
        source.remaining = 0;
        source.current = {}; source.previous = {};
        for (int channel = 0; channel < 2; ++channel) {
            std::fill(Flight(id, channel), Flight(id, channel) + mDelayCapacity, 0.0f);
            std::fill(History(id, channel), History(id, channel) + 2*mSpectrumCapacity, 0.0f);
        }
    }

    float* Flight(int source, int channel) {
        return mFlight.data() + (static_cast<std::size_t>(source)*2 + channel)*mDelayCapacity;
    }
    // One ear's spectra, a partition after another: each partition is
    // mFftSize real parts followed by mFftSize imaginary parts (bins
    // 0..mFftSize/2 are used), so the spectrum sums read whole lanes.
    float* History(int source, int channel) {
        return mHistory.data() + (static_cast<std::size_t>(source)*2 + channel)*2*mSpectrumCapacity;
    }
    const float* Filter(int profile, int channel) const {
        return mFilters.data() + (static_cast<std::size_t>(profile)*2 + channel)*2*mSpectrumCapacity;
    }

    struct SplitBlock { std::array<float, kMaximumFft> re, im; };

    void ForwardReal(const float* time, float* re, float* im) const noexcept {
        switch (mFftSize) {
            case 2:
                re[0] = time[0] + time[1];
                im[0] = 0.0f;
                re[1] = time[0] - time[1];
                im[1] = 0.0f;
                break;
            case 4: {
                const float a = time[0] + time[2], b = time[0] - time[2];
                const float c = time[1] + time[3], d = time[1] - time[3];
                re[0] = a + c; im[0] = 0.0f;
                re[1] = b;     im[1] = -d;
                re[2] = a - c; im[2] = 0.0f;
                break;
            }
            case 8: {
                std::array<float, 8> bufRe{}, bufIm{};
                std::copy_n(time, 8, bufRe.data());
                mFft8.Forward(bufRe.data(), bufIm.data());
                std::copy_n(bufRe.data(), 5, re);
                std::copy_n(bufIm.data(), 5, im);
                break;
            }
            case 16:  mFft16.Forward(time, re, im); break;
            case 32:  mFft32.Forward(time, re, im); break;
            case 64:  mFft64.Forward(time, re, im); break;
            case 128: mFft128.Forward(time, re, im); break;
            case 256: mFft256.Forward(time, re, im); break;
            case 512: mFft512.Forward(time, re, im); break;
        }
    }

    void InverseReal(const float* re, const float* im, float* time) const noexcept {
        std::array<float, kMaximumBlock> workRe{}, workIm{};
        switch (mFftSize) {
            case 2:
                time[0] = 0.5f * (re[0] + re[1]);
                time[1] = 0.5f * (re[0] - re[1]);
                break;
            case 4: {
                const float a = re[0] + re[2], b = re[0] - re[2];
                const float c = 2.0f * re[1], d = -2.0f * im[1];
                time[0] = 0.25f * (a + c);
                time[1] = 0.25f * (b + d);
                time[2] = 0.25f * (a - c);
                time[3] = 0.25f * (b - d);
                break;
            }
            case 8: {
                std::array<float, 8> bufRe{}, bufIm{};
                for (int i = 0; i < 8; ++i) {
                    const int src = i <= 4 ? i : 8 - i;
                    bufRe[static_cast<std::size_t>(i)] = re[src];
                    bufIm[static_cast<std::size_t>(i)] = i > 4 ? -im[src] : im[src];
                }
                mFft8.Inverse(bufRe.data(), bufIm.data());
                std::copy_n(bufRe.data(), 8, time);
                break;
            }
            case 16:  mFft16.Inverse(re, im, time, workRe.data(), workIm.data()); break;
            case 32:  mFft32.Inverse(re, im, time, workRe.data(), workIm.data()); break;
            case 64:  mFft64.Inverse(re, im, time, workRe.data(), workIm.data()); break;
            case 128: mFft128.Inverse(re, im, time, workRe.data(), workIm.data()); break;
            case 256: mFft256.Inverse(re, im, time, workRe.data(), workIm.data()); break;
            case 512: mFft512.Inverse(re, im, time, workRe.data(), workIm.data()); break;
        }
    }

    void BuildFilters() {
        std::fill(mFilters.begin(), mFilters.end(), 0.0f);
        const double ratio = mRate / kCloseHrtfReferenceRate;
        for (int profile = 0; profile < kCloseHrtfProfileCount; ++profile) for (int channel = 0; channel < 2; ++channel) {
            const auto& original = kCloseHrtfProfiles[profile].impulse[channel];
            for (int sample = 0; sample < mKernelLength; ++sample) {
                const double t = sample/ratio - mResampleSupport;
                const int first = Max(0, static_cast<int>(Ceil(t-mResampleSupport)));
                const int last = Min(kCloseHrtfTaps-1, static_cast<int>(Floor(t+mResampleSupport)));
                double value = 0.0;
                for (int n = first; n <= last; ++n) {
                    const double delta = t-n;
                    value += original[n] * mResampleCutoff * Sinc(delta*mResampleCutoff)
                           * Sinc(delta/mResampleSupport);
                }
                mKernelScratch[static_cast<std::size_t>(sample)] = Flush(static_cast<float>(value/ratio));
            }
            float* filter = mFilters.data() + (static_cast<std::size_t>(profile)*2 + channel)*2*mSpectrumCapacity;
            for (int part = 0; part < mPartitions; ++part) {
                std::array<float, kMaximumFft> block{};
                for (int i = 0; i < mBlockSize; ++i) {
                    const int sample = part*mBlockSize+i;
                    if (sample < mKernelLength) block[static_cast<std::size_t>(i)] = mKernelScratch[static_cast<std::size_t>(sample)];
                }
                ForwardReal(block.data(), filter + part*2*mFftSize, filter + part*2*mFftSize + mFftSize);
            }
        }
    }

    // The block just completed through each ear's 8-tap fractional delay.
    // Every output sums its taps from 0.0f in tap order, exactly as one
    // frame at a time would; across frames the sums are independent and
    // vectorize. A source is cleared, line included, when it activates, so
    // frames before its activation read zeros and give +0, as they did.
    void DelayBlock(int id, Source& source) {
        for (int channel = 0; channel < 2; ++channel) {
            const float* line = Flight(id, channel);
            const float* fractional = source.fractional[channel];
            // Frame i of the block was written at mFlightPosition-mBlockSize+i.
            int start = mFlightPosition - mBlockSize - source.integerDelay[channel] + 3;
            if (start < 0) start += mDelayCapacity;
            std::array<float, kMaximumBlock> value;
            std::fill_n(value.data(), mBlockSize, 0.0f);
#if defined(PROTOCODUSDSP_VECTOR_LANES)
            using dsp_math::Float4;
            Float4 taps[8];
            if constexpr (Lanes) for (int tap = 0; tap < 8; ++tap) taps[tap] = Float4::Splat(fractional[tap]);
#endif
            for (int i = 0; i < mBlockSize;) {
                int at = start + i;
                if (at >= mDelayCapacity) at -= mDelayCapacity;
                if (at >= 7) {
                    // A run of frames whose eight taps all lie before the wrap.
                    const int end = i + Min(mBlockSize - i, mDelayCapacity - at);
                    const float* x = line + (at - i);
#if defined(PROTOCODUSDSP_VECTOR_LANES)
                    if constexpr (Lanes) for (; i + 4 <= end; i += 4) {
                        Float4 sum = Float4::Load(value.data() + i);
                        for (int tap = 0; tap < 8; ++tap) sum = dsp_math::MulAdd(sum, Float4::Load(x + i - tap), taps[tap]);
                        sum.Store(value.data() + i);
                    }
#endif
                    for (int tap = 0; tap < 8; ++tap)
                        for (int k = i; k < end; ++k) value[static_cast<std::size_t>(k)] += x[k - tap] * fractional[tap];
                    i = end;
                } else {
                    float& sum = value[static_cast<std::size_t>(i++)];
                    for (int tap = 0; tap < 8; ++tap) {
                        sum += line[at] * fractional[tap];
                        if (--at < 0) at = mDelayCapacity - 1;
                    }
                }
            }
            int i = 0;
#if defined(PROTOCODUSDSP_VECTOR_LANES)
            if constexpr (Lanes) for (; i + 4 <= mBlockSize; i += 4)
                dsp_math::FlushTiny(Float4::Load(value.data()+i), 1e-30f).Store(source.current[channel].data()+i);
#endif
            for (; i < mBlockSize; ++i)
                source.current[channel][static_cast<std::size_t>(i)] = Flush(value[static_cast<std::size_t>(i)]);
        }
    }

    static void ScaleFlush(float* out, const float* in, float factor, int count) {
        int i = 0;
#if defined(PROTOCODUSDSP_VECTOR_LANES)
        if constexpr (Lanes) {
            using dsp_math::Float4;
            const Float4 lanes = Float4::Splat(factor);
            for (; i + 4 <= count; i += 4) {
                const Float4 value = Float4::Load(in+i);
                dsp_math::FlushTiny(value*lanes, 1e-30f).Store(out+i);
            }
        }
#endif
        for (; i < count; ++i) out[i] = Flush(in[i]*factor);
    }

    static void FlushBlock(float* out, const float* in, int count) {
        int i = 0;
#if defined(PROTOCODUSDSP_VECTOR_LANES)
        if constexpr (Lanes) {
            using dsp_math::Float4;
            for (; i + 4 <= count; i += 4)
                dsp_math::FlushTiny(Float4::Load(in+i), 1e-30f).Store(out+i);
        }
#endif
        for (; i < count; ++i) out[i] = Flush(in[i]);
    }

    // sum += x*h for `count` bins on split lanes: each bin receives exactly
    // the complex product and += of the interleaved form.
    static void AccumulateSpectrum(float* sumRe, float* sumIm, const float* xRe, const float* xIm,
                                   const float* hRe, const float* hIm, int count) {
        int i = 0;
#if defined(PROTOCODUSDSP_VECTOR_LANES)
        if constexpr (Lanes) {
            using dsp_math::Float4;
            for (; i + 4 <= count; i += 4) {
                const Float4 xr = Float4::Load(xRe+i), xi = Float4::Load(xIm+i);
                const Float4 hr = Float4::Load(hRe+i), hi = Float4::Load(hIm+i);
                (Float4::Load(sumRe+i) + dsp_math::MulAdd(-(xi * hi), xr, hr)).Store(sumRe+i);
                (Float4::Load(sumIm+i) + dsp_math::MulAdd(xi * hr, xr, hi)).Store(sumIm+i);
            }
        }
#endif
        for (; i < count; ++i) {
            sumRe[i] += xRe[i]*hRe[i]-xIm[i]*hIm[i];
            sumIm[i] += xRe[i]*hIm[i]+xIm[i]*hRe[i];
        }
    }

    // Independent groups start their partitions at different native frames.
    // Their outputs are summed in time; each still has exactly one block of
    // algorithmic delay. This prevents every source FFT landing in a single
    // host callback at high rates, where a 256-frame block spans 4 callbacks.
    void RenderPartition(int group) {
        if (mActiveCount == 0) {
            for (auto& channel : mOutput[group]) std::fill_n(channel.data(), mBlockSize, 0.0f);
            return;
        }
        // The spectra sum on split lanes; each bin receives exactly the
        // complex product and += of the interleaved form, in the same order.
        std::array<SplitBlock, 2> sum;
        for (auto& channel : sum) {
            std::fill_n(channel.re.data(), mFftSize/2+1, 0.0f);
            std::fill_n(channel.im.data(), mFftSize/2+1, 0.0f);
        }
        for (int active = 0; active < mActiveCount; ++active) {
            const int id = mActiveSources[static_cast<std::size_t>(active)];
            if ((id & (mGroupCount-1)) != group) continue;
            auto& source = mSources[static_cast<std::size_t>(id)];
            if (!source.configured || source.remaining == 0) continue;
            DelayBlock(id, source);
            for (int channel = 0; channel < 2; ++channel) {
                std::array<float, kMaximumFft> time;
                std::copy_n(source.previous[channel].data(), mBlockSize, time.data());
                std::copy_n(source.current[channel].data(), mBlockSize, time.data() + mBlockSize);
                std::copy_n(source.current[channel].data(), mBlockSize, source.previous[channel].data());
                SplitBlock block;
                ForwardReal(time.data(), block.re.data(), block.im.data());
                const int bins = mFftSize/2+1;
                float* history = History(id, channel);
                float* newest = history+mHistoryPosition[group]*2*mFftSize;
                ScaleFlush(newest, block.re.data(), source.rangeGain, bins);
                ScaleFlush(newest+mFftSize, block.im.data(), source.rangeGain, bins);
                const float* filter = Filter(source.profile, channel);
                float* sumRe = sum[static_cast<std::size_t>(channel)].re.data();
                float* sumIm = sum[static_cast<std::size_t>(channel)].im.data();
                int previous = mHistoryPosition[group];
                for (int part = 0; part < mPartitions; ++part) {
                    const float* h = filter+part*2*mFftSize;
                    const float* x = history+previous*2*mFftSize;
                    AccumulateSpectrum(sumRe, sumIm, x, x+mFftSize, h, h+mFftSize, bins);
                    if (--previous < 0) previous = mPartitions-1;
                }
            }
        }
        for (int channel = 0; channel < 2; ++channel) {
            const SplitBlock& spectrum = sum[static_cast<std::size_t>(channel)];
            std::array<float, kMaximumFft> time{};
            InverseReal(spectrum.re.data(), spectrum.im.data(), time.data());
            FlushBlock(mOutput[group][channel].data(), time.data()+mBlockSize, mBlockSize);
        }
    }

    double mMaximumRate = 0.0, mRate = 0.0;
    double mResampleCutoff = 1.0, mResampleSupport = 8.0, mResampleDelayFrames = 8.0;
    int mMaximumSources = 0, mFlightLimit = 0, mDelayCapacity = 0, mKernelCapacity = 0, mSpectrumCapacity = 0;
    int mBlockSize = 32, mFftSize = 64, mKernelLength = 0, mPartitions = 0;
    int mFlightPosition = 0, mGroupCount = 1;
    std::array<int, kMaximumGroups> mBlockPosition{}, mHistoryPosition{};
    int mActiveCount = 0;
    std::vector<Source> mSources;
    std::vector<int> mActiveSources;
    std::vector<float> mFlight, mKernelScratch, mHistory, mFilters;
    protocodus::dsp::spectral::ComplexFft<float, 8> mFft8{};
    protocodus::dsp::spectral::RealFft<float, 16> mFft16{};
    protocodus::dsp::spectral::RealFft<float, 32> mFft32{};
    protocodus::dsp::spectral::RealFft<float, 64> mFft64{};
    protocodus::dsp::spectral::RealFft<float, 128> mFft128{};
    protocodus::dsp::spectral::RealFft<float, 256> mFft256{};
    protocodus::dsp::spectral::RealFft<float, 512> mFft512{};
    std::array<std::array<std::array<float, kMaximumBlock>, 2>, kMaximumGroups> mOutput{};
};

#if defined(PROTOCODUSDSP_VECTOR_LANES)
using CloseCapture = CloseCaptureKernel<true>;
#else
using CloseCapture = CloseCaptureKernel<false>;
#endif

} // namespace maremba
