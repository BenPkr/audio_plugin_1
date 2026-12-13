#include "RealtimeSTFT.h"

#include "PhaseVocoderMath.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace pv::dsp
{

void RealtimeSTFT::prepare (int fftSize, int hopSize, int numChannels)
{
    prepare (fftSize, static_cast<float> (hopSize), numChannels);
}

void RealtimeSTFT::prepare (int fftSize, float hopSize, int numChannels)
{
    fft_.reset();
    channels_.clear();
    analysisWindow_.clear();
    synthesisWindow_.clear();
    fftSize_ = 0;
    synthesisHop_ = 0;
    numChannels_ = 0;
    olaGain_ = 0.0f;

    if (fftSize < 2 || ! isPowerOfTwo (fftSize) || ! std::isfinite (hopSize)
        || hopSize < 1.0f || numChannels <= 0)
        return;

    int fftOrder = 0;

    for (auto size = fftSize; size > 1; size >>= 1)
        ++fftOrder;

    fft_ = std::make_unique<juce::dsp::FFT> (fftOrder);
    fftSize_ = fftSize;
    synthesisHop_ = hopSize;
    numChannels_ = numChannels;
    analysisHop_.store (hopSize, std::memory_order_relaxed);

    analysisWindow_.resize (static_cast<std::size_t> (fftSize_));
    synthesisWindow_.resize (static_cast<std::size_t> (fftSize_));
    makePeriodicHannWindow (analysisWindow_.data(), fftSize_);
    makePeriodicHannWindow (synthesisWindow_.data(), fftSize_);
    olaGain_ = calculateOlaGain (analysisWindow_.data(), synthesisWindow_.data(),
                                 fftSize_, synthesisHop_);

    channels_.reserve (static_cast<std::size_t> (numChannels_));

    for (int channel = 0; channel < numChannels_; ++channel)
    {
        auto state = std::make_unique<ChannelState>();
        state->inputHistory.setCapacity (static_cast<std::size_t> (fftSize_));
        const auto outputCapacity = std::max (fftSize_, getMaximumOutputFrameSize (fftSize_));
        state->outputDelay.setCapacity (static_cast<std::size_t> (outputCapacity + 2));
        state->frame.resize (static_cast<std::size_t> (fftSize_));
        state->bins.resize (static_cast<std::size_t> (fftSize_));
        state->inputBins.resize (static_cast<std::size_t> (fftSize_));
        state->timeSamples.resize (static_cast<std::size_t> (fftSize_));
        state->outputGrain.resize (static_cast<std::size_t> (outputCapacity));
        state->nextAnalysisPosition = static_cast<double> (hopSize) - 1.0;
        channels_.push_back (std::move (state));
    }
}

void RealtimeSTFT::reset() noexcept
{
    for (auto& state : channels_)
    {
        state->inputHistory.clear();
        state->outputDelay.clear();
        std::fill (state->frame.begin(), state->frame.end(), std::complex<float> {});
        std::fill (state->bins.begin(), state->bins.end(), std::complex<float> {});
        state->inputWritePosition = 0;
        state->samplePosition = 0;
        state->nextAnalysisPosition = static_cast<double> (analysisHop_.load (std::memory_order_relaxed)) - 1.0;
        state->nextSynthesisPosition = 0;
        state->hasSynthesisPosition = false;
    }
}

void RealtimeSTFT::processBlock (juce::AudioBuffer<float>& buffer) noexcept
{
    const auto channelsToProcess = std::min (buffer.getNumChannels(), numChannels_);

    for (int channel = 0; channel < channelsToProcess; ++channel)
    {
        auto* samples = buffer.getWritePointer (channel);

        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            samples[sample] = processSample (samples[sample], channel);
    }
}

float RealtimeSTFT::processSample (float input, int channel) noexcept
{
    if (channel < 0 || channel >= numChannels_ || fft_ == nullptr)
        return input;

    auto& state = *channels_[static_cast<std::size_t> (channel)];
    state.inputHistory.writeAt (state.inputWritePosition, input);
    state.inputWritePosition = (state.inputWritePosition + 1) % static_cast<std::size_t> (fftSize_);

    const auto output = state.outputDelay.readAt (static_cast<std::size_t> (state.samplePosition));
    state.outputDelay.clearAt (static_cast<std::size_t> (state.samplePosition));

    if (static_cast<double> (state.samplePosition) >= state.nextAnalysisPosition)
    {
        processFrame (state, channel);
        state.nextAnalysisPosition += static_cast<double> (analysisHop_.load (std::memory_order_relaxed));
    }

    ++state.samplePosition;
    return output;
}

void RealtimeSTFT::processFrame (ChannelState& state, int channel) noexcept
{
    auto readPosition = state.inputWritePosition;

    for (int sample = 0; sample < fftSize_; ++sample)
    {
        const auto input = state.inputHistory.readAt (readPosition);
        const auto window = analysisWindow_[static_cast<std::size_t> (sample)];
        state.frame[static_cast<std::size_t> (sample)] = { input * window, 0.0f };
        readPosition = (readPosition + 1) % static_cast<std::size_t> (fftSize_);
    }

    fftshift (state.frame.data(), fftSize_);
    fft_->perform (state.frame.data(), state.bins.data(), false);
    std::copy (state.bins.begin(), state.bins.end(), state.inputBins.begin());
    processBins (state.bins.data(), fftSize_, channel);
    if (spectrumCallback_ != nullptr)
        spectrumCallback_ (spectrumCallbackContext_, state.inputBins.data(),
                           state.bins.data(), fftSize_, channel);
    fft_->perform (state.bins.data(), state.frame.data(), true);
    fftshift (state.frame.data(), fftSize_);

    for (int sample = 0; sample < fftSize_; ++sample)
        state.timeSamples[static_cast<std::size_t> (sample)] =
            state.frame[static_cast<std::size_t> (sample)].real();

    auto grainLength = processTimeDomainFrame (state.timeSamples.data(), state.outputGrain.data(),
                                               static_cast<int> (state.outputGrain.size()), channel);
    const auto customGrain = grainLength > 0
                          && grainLength <= static_cast<int> (state.outputGrain.size());
    if (! customGrain)
        grainLength = fftSize_;

    const auto frameStart = state.samplePosition + 1;
    const auto outputStart = state.hasSynthesisPosition ? state.nextSynthesisPosition
                                                       : static_cast<double> (frameStart);

    for (int sample = 0; sample < grainLength; ++sample)
    {
        const auto value = customGrain
                         ? state.outputGrain[static_cast<std::size_t> (sample)]
                         : state.timeSamples[static_cast<std::size_t> (sample)]
                           * synthesisWindow_[static_cast<std::size_t> (sample)] * olaGain_;
        const auto outputPosition = outputStart + sample;
        const auto integerPosition = static_cast<std::uint64_t> (std::floor (outputPosition));
        const auto fraction = static_cast<float> (outputPosition - static_cast<double> (integerPosition));
        state.outputDelay.addAt (static_cast<std::size_t> (integerPosition), value * (1.0f - fraction));

        if (fraction > 0.0f)
            state.outputDelay.addAt (static_cast<std::size_t> (integerPosition + 1), value * fraction);
    }

    state.nextSynthesisPosition = outputStart + synthesisHop_;
    state.hasSynthesisPosition = true;
}

void RealtimeSTFT::setAnalysisHop (float analysisHop) noexcept
{
    if (std::isfinite (analysisHop) && analysisHop >= 1.0f)
        analysisHop_.store (analysisHop, std::memory_order_relaxed);
}

void RealtimeSTFT::setSynthesisHopSize (float hopSize) noexcept
{
    if (! std::isfinite (hopSize) || hopSize <= 0.0f || fftSize_ <= 0)
        return;

    synthesisHop_ = hopSize;
    olaGain_ = calculateOlaGain (analysisWindow_.data(), synthesisWindow_.data(),
                                 fftSize_, synthesisHop_);
}

void RealtimeSTFT::setSpectrumCallback (void* context, SpectrumCallback callback) noexcept
{
    spectrumCallbackContext_ = context;
    spectrumCallback_ = callback;
}

void RealtimeSTFT::processBins (std::complex<float>*, int, int) noexcept
{
}

int RealtimeSTFT::getMaximumOutputFrameSize (int fftSize) const noexcept
{
    return fftSize;
}

int RealtimeSTFT::processTimeDomainFrame (const float*, float*, int, int) noexcept
{
    return 0;
}

} // namespace pv::dsp
