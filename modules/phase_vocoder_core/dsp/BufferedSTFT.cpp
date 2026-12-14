#include "BufferedSTFT.h"

#include "PhaseVocoderMath.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace pv::dsp
{

void BufferedSTFT::prepare (int fftSize, float analysisHop, int synthesisHop, int numChannels)
{
    fft_.reset();
    analysisWindow_.clear();
    synthesisWindow_.clear();
    frame_.clear();
    bins_.clear();
    fftSize_ = 0;
    synthesisHop_ = 0;
    numChannels_ = 0;
    olaGain_ = 0.0f;

    if (fftSize < 2 || ! isPowerOfTwo (fftSize) || ! std::isfinite (analysisHop)
        || analysisHop < 1.0f || synthesisHop <= 0 || numChannels <= 0)
        return;

    int fftOrder = 0;

    for (auto size = fftSize; size > 1; size >>= 1)
        ++fftOrder;

    fft_ = std::make_unique<juce::dsp::FFT> (fftOrder);
    fftSize_ = fftSize;
    synthesisHop_ = synthesisHop;
    numChannels_ = numChannels;
    analysisHop_.store (analysisHop, std::memory_order_relaxed);

    analysisWindow_.resize (static_cast<std::size_t> (fftSize_));
    synthesisWindow_.resize (static_cast<std::size_t> (fftSize_));
    frame_.resize (static_cast<std::size_t> (fftSize_));
    bins_.resize (static_cast<std::size_t> (fftSize_));
    makePeriodicHannWindow (analysisWindow_.data(), fftSize_);
    makePeriodicHannWindow (synthesisWindow_.data(), fftSize_);
    olaGain_ = calculateOlaGain (analysisWindow_.data(), synthesisWindow_.data(),
                                 fftSize_, static_cast<float> (synthesisHop_));
}

void BufferedSTFT::setAnalysisHopSize (float analysisHop) noexcept
{
    if (std::isfinite (analysisHop) && analysisHop >= 1.0f)
        analysisHop_.store (analysisHop, std::memory_order_relaxed);
}

void BufferedSTFT::setSynthesisHopSize (int synthesisHop) noexcept
{
    if (synthesisHop <= 0 || fftSize_ <= 0)
        return;

    synthesisHop_ = synthesisHop;
    olaGain_ = calculateOlaGain (analysisWindow_.data(), synthesisWindow_.data(),
                                 fftSize_, static_cast<float> (synthesisHop_));
}

int BufferedSTFT::getRequiredOutputSamples (int inputSamples) const noexcept
{
    return calculateRequiredOutputSamples (inputSamples,
                                           analysisHop_.load (std::memory_order_relaxed));
}

int BufferedSTFT::calculateRequiredOutputSamples (int inputSamples, float analysisHop) const noexcept
{
    if (! isPrepared() || inputSamples < 0 || ! std::isfinite (analysisHop) || analysisHop < 1.0f)
        return -1;

    if (inputSamples == 0)
        return 0;

    const auto frameCount = std::ceil (static_cast<double> (inputSamples) / analysisHop);
    const auto requiredSamples = (frameCount - 1.0) * synthesisHop_ + fftSize_;

    if (! std::isfinite (requiredSamples)
        || requiredSamples > static_cast<double> (std::numeric_limits<int>::max()))
        return -1;

    return static_cast<int> (requiredSamples);
}

bool BufferedSTFT::processBuffer (const juce::AudioBuffer<float>& input,
                                  juce::AudioBuffer<float>& output) noexcept
{
    const auto analysisHop = analysisHop_.load (std::memory_order_relaxed);
    const auto requiredOutputSamples = calculateRequiredOutputSamples (input.getNumSamples(), analysisHop);

    if (! isPrepared() || &input == &output
        || input.getNumChannels() > numChannels_
        || output.getNumChannels() < input.getNumChannels()
        || requiredOutputSamples < 0
        || output.getNumSamples() < requiredOutputSamples)
        return false;

    output.clear();

    const auto analysisHopInSamples = static_cast<double> (analysisHop);

    for (int channel = 0; channel < input.getNumChannels(); ++channel)
    {
        const auto* inputSamples = input.getReadPointer (channel);
        auto* outputSamples = output.getWritePointer (channel);
        double analysisPosition = 0.0;
        std::uint64_t frameIndex = 0;

        while (analysisPosition < input.getNumSamples())
        {
            for (int sample = 0; sample < fftSize_; ++sample)
            {
                const auto sourcePosition = analysisPosition + sample;
                const auto sourceIndexPosition = std::floor (sourcePosition);
                const auto fraction = static_cast<float> (sourcePosition - sourceIndexPosition);
                auto firstSample = 0.0f;
                auto secondSample = 0.0f;

                if (sourceIndexPosition < input.getNumSamples())
                {
                    const auto sourceIndex = static_cast<int> (sourceIndexPosition);
                    firstSample = inputSamples[sourceIndex];
                    if (sourceIndex + 1 < input.getNumSamples())
                        secondSample = inputSamples[sourceIndex + 1];
                }

                const auto interpolated = firstSample + fraction * (secondSample - firstSample);

                frame_[static_cast<std::size_t> (sample)] =
                    { interpolated * analysisWindow_[static_cast<std::size_t> (sample)], 0.0f };
            }

            fftshift (frame_.data(), fftSize_);
            fft_->perform (frame_.data(), bins_.data(), false);
            processBins (bins_.data(), fftSize_, channel);
            fft_->perform (bins_.data(), frame_.data(), true);
            fftshift (frame_.data(), fftSize_);

            const auto outputStart = frameIndex * static_cast<std::uint64_t> (synthesisHop_);

            for (int sample = 0; sample < fftSize_; ++sample)
            {
                const auto outputIndex = outputStart + static_cast<std::uint64_t> (sample);
                if (outputIndex < static_cast<std::uint64_t> (output.getNumSamples()))
                    outputSamples[static_cast<std::size_t> (outputIndex)] +=
                        frame_[static_cast<std::size_t> (sample)].real()
                        * synthesisWindow_[static_cast<std::size_t> (sample)] * olaGain_;
            }

            analysisPosition += analysisHopInSamples;
            ++frameIndex;
        }
    }

    return true;
}

void BufferedSTFT::processBins (std::complex<float>*, int, int) noexcept
{
}

} // namespace pv::dsp
