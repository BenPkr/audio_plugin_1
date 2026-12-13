#pragma once

#include <atomic>
#include <complex>
#include <cstdint>
#include <memory>
#include <vector>

#include <juce_dsp/juce_dsp.h>

#include "CircularAudioBuffer.h"

namespace pv::dsp
{

class RealtimeSTFT
{
public:
    using SpectrumCallback = void (*) (void*, const std::complex<float>*,
                                       const std::complex<float>*, int, int) noexcept;

    virtual ~RealtimeSTFT() = default;

    void prepare (int fftSize, int hopSize, int numChannels);
    void prepare (int fftSize, float hopSize, int numChannels);
    void reset() noexcept;
    void processBlock (juce::AudioBuffer<float>& buffer) noexcept;
    void setSynthesisHopSize (float hopSize) noexcept;
    void setSpectrumCallback (void* context, SpectrumCallback callback) noexcept;

    float processSample (float input, int channel) noexcept;

    int getFFTSize() const noexcept { return fftSize_; }
    float getHopSize() const noexcept { return synthesisHop_; }
    int getLatencySamples() const noexcept { return fftSize_; }
    bool isPrepared() const noexcept { return fft_ != nullptr && ! channels_.empty(); }

protected:
    void setAnalysisHop (float analysisHop) noexcept;

    virtual void processBins (std::complex<float>* bins, int fftSize, int channel) noexcept;
    virtual int getMaximumOutputFrameSize (int fftSize) const noexcept;
    virtual int processTimeDomainFrame (const float* input,
                                        float* output,
                                        int outputCapacity,
                                        int channel) noexcept;

private:
    struct ChannelState
    {
        CircularAudioBuffer inputHistory;
        CircularAudioBuffer outputDelay;
        std::vector<std::complex<float>> frame;
        std::vector<std::complex<float>> bins;
        std::vector<std::complex<float>> inputBins;
        std::vector<float> timeSamples;
        std::vector<float> outputGrain;
        std::size_t inputWritePosition = 0;
        std::uint64_t samplePosition = 0;
        double nextAnalysisPosition = 0.0;
        double nextSynthesisPosition = 0.0;
        bool hasSynthesisPosition = false;
    };

    void processFrame (ChannelState& state, int channel) noexcept;

    int fftSize_ = 0;
    float synthesisHop_ = 0.0f;
    int numChannels_ = 0;
    std::atomic<float> analysisHop_ { 0.0f };
    std::unique_ptr<juce::dsp::FFT> fft_;
    std::vector<float> analysisWindow_;
    std::vector<float> synthesisWindow_;
    float olaGain_ = 0.0f;
    std::vector<std::unique_ptr<ChannelState>> channels_;
    void* spectrumCallbackContext_ = nullptr;
    SpectrumCallback spectrumCallback_ = nullptr;
};

} // namespace pv::dsp
