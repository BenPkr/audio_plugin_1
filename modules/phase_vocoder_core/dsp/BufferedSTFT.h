#pragma once

#include <atomic>
#include <complex>
#include <memory>
#include <vector>

#include <juce_dsp/juce_dsp.h>

namespace pv::dsp
{

class BufferedSTFT
{
public:
    virtual ~BufferedSTFT() = default;

    void prepare (int fftSize, float analysisHop, int synthesisHop, int numChannels);
    void setAnalysisHopSize (float analysisHop) noexcept;
    void setSynthesisHopSize (int synthesisHop) noexcept;

    int getFFTSize() const noexcept { return fftSize_; }
    float getAnalysisHopSize() const noexcept { return analysisHop_.load (std::memory_order_relaxed); }
    int getSynthesisHopSize() const noexcept { return synthesisHop_; }
    int getRequiredOutputSamples (int inputSamples) const noexcept;
    bool isPrepared() const noexcept { return fft_ != nullptr && numChannels_ > 0; }

    bool processBuffer (const juce::AudioBuffer<float>& input,
                        juce::AudioBuffer<float>& output) noexcept;

protected:
    virtual void processBins (std::complex<float>* bins, int fftSize, int channel) noexcept;

private:
    int calculateRequiredOutputSamples (int inputSamples, float analysisHop) const noexcept;

    int fftSize_ = 0;
    int synthesisHop_ = 0;
    int numChannels_ = 0;
    std::atomic<float> analysisHop_ { 0.0f };
    std::unique_ptr<juce::dsp::FFT> fft_;
    std::vector<float> analysisWindow_;
    std::vector<float> synthesisWindow_;
    std::vector<std::complex<float>> frame_;
    std::vector<std::complex<float>> bins_;
    float olaGain_ = 0.0f;
};

} // namespace pv::dsp
