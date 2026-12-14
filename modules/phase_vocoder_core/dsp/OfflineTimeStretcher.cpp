#include "OfflineTimeStretcher.h"

#include "PeakPhaseLocker.h"
#include "PhaseVocoderMath.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <new>
#include <vector>

namespace pv::dsp
{

int OfflineTimeStretcher::getSynthesisHop (int fftSize) noexcept
{
    return fftSize > 0 ? fftSize / 8 : 0;
}

int OfflineTimeStretcher::getAnalysisHop (double stretchRatio, int fftSize) noexcept
{
    const auto synthesisHop = getSynthesisHop (fftSize);
    if (synthesisHop <= 0 || ! std::isfinite (stretchRatio)
        || stretchRatio < minimumRatio || stretchRatio > maximumRatio)
        return 0;

    return std::max (1, static_cast<int> (std::round (synthesisHop / stretchRatio)));
}

double OfflineTimeStretcher::getEffectiveRatio (double stretchRatio, int fftSize) noexcept
{
    const auto analysisHop = getAnalysisHop (stretchRatio, fftSize);
    const auto synthesisHop = getSynthesisHop (fftSize);
    return analysisHop > 0 ? static_cast<double> (synthesisHop) / analysisHop : 0.0;
}

bool OfflineTimeStretcher::process (const juce::AudioBuffer<float>& input,
                                   double stretchRatio,
                                   bool peakLocked,
                                   int fftSize,
                                   juce::AudioBuffer<float>& output,
                                   juce::String& errorMessage)
{
    errorMessage.clear();

    if (input.getNumChannels() <= 0 || input.getNumSamples() <= 0)
    {
        errorMessage = "Input audio must have at least one channel and one sample.";
        return false;
    }

    if (! std::isfinite (stretchRatio)
        || stretchRatio < minimumRatio || stretchRatio > maximumRatio)
    {
        errorMessage = "Stretch ratio must be between 0.25x and 8x.";
        return false;
    }

    if (fftSize != 2048 && fftSize != 4096 && fftSize != 8192)
    {
        errorMessage = "FFT size must be 2048, 4096, or 8192.";
        return false;
    }

    const auto analysisHop = getAnalysisHop (stretchRatio, fftSize);
    const auto synthesisHop = getSynthesisHop (fftSize);
    const auto effectiveRatio = static_cast<double> (synthesisHop) / analysisHop;
    const auto inputLength = input.getNumSamples();
    const auto paddingLength = static_cast<std::int64_t> (fftSize) * 2;
    const auto paddedInputLength = static_cast<std::int64_t> (inputLength) + paddingLength;
    const auto outputLengthDouble = std::ceil (inputLength * effectiveRatio);
    const auto paddedOutputLengthDouble =
        std::ceil (static_cast<double> (paddedInputLength) * effectiveRatio) + fftSize;
    const auto startOffsetDouble = std::round (fftSize * effectiveRatio);

    if (! std::isfinite (outputLengthDouble)
        || ! std::isfinite (paddedOutputLengthDouble)
        || outputLengthDouble < 1.0
        || paddedOutputLengthDouble > std::numeric_limits<int>::max()
        || startOffsetDouble + outputLengthDouble > paddedOutputLengthDouble)
    {
        errorMessage = "The requested render is too large to fit in memory.";
        return false;
    }

    const auto outputLength = static_cast<int> (outputLengthDouble);
    const auto paddedOutputLength = static_cast<int> (paddedOutputLengthDouble);
    const auto startOffset = static_cast<int> (startOffsetDouble);

    try
    {
        juce::dsp::FFT fft (static_cast<int> (std::log2 (fftSize)));
        const auto analysisWindow = makePeriodicHannWindow (fftSize);
        const auto synthesisWindow = makePeriodicHannWindow (fftSize);
        const auto olaGain = calculateOlaGain (analysisWindow.data(),
                                               synthesisWindow.data(),
                                               fftSize,
                                               static_cast<float> (synthesisHop));

        juce::AudioBuffer<float> paddedOutput (input.getNumChannels(), paddedOutputLength);
        paddedOutput.clear();
        juce::AudioBuffer<float> renderedOutput (input.getNumChannels(), outputLength);
        std::vector<std::complex<float>> frame (static_cast<std::size_t> (fftSize));
        std::vector<std::complex<float>> spectrum (static_cast<std::size_t> (fftSize));
        const auto positiveBinCount = static_cast<std::size_t> (fftSize / 2 + 1);
        std::vector<float> previousInputPhases (positiveBinCount);
        std::vector<float> previousOutputPhases (positiveBinCount);
        PeakPhaseLocker phaseLocker;

        if (peakLocked)
            phaseLocker.prepare (fftSize);

        for (int channel = 0; channel < input.getNumChannels(); ++channel)
        {
            std::fill (previousInputPhases.begin(), previousInputPhases.end(), 0.0f);
            std::fill (previousOutputPhases.begin(), previousOutputPhases.end(), 0.0f);
            if (peakLocked)
                phaseLocker.reset();

            const auto* inputSamples = input.getReadPointer (channel);
            auto* outputSamples = paddedOutput.getWritePointer (channel);
            auto hasPreviousFrame = false;

            for (std::int64_t pin = 0; pin + fftSize <= paddedInputLength; pin += analysisHop)
            {
                for (int sample = 0; sample < fftSize; ++sample)
                {
                    const auto sourceIndex = pin + sample - fftSize;
                    const auto sourceSample = sourceIndex >= 0 && sourceIndex < inputLength
                                            ? inputSamples[static_cast<int> (sourceIndex)]
                                            : 0.0f;
                    frame[static_cast<std::size_t> (sample)] =
                        { sourceSample * analysisWindow[static_cast<std::size_t> (sample)], 0.0f };
                }

                fftshift (frame.data(), fftSize);
                fft.perform (frame.data(), spectrum.data(), false);

                if (peakLocked)
                {
                    phaseLocker.process (spectrum.data(), fftSize,
                                         static_cast<float> (analysisHop),
                                         static_cast<float> (effectiveRatio));
                }
                else
                {
                    const auto halfSize = fftSize / 2;
                    for (int bin = 0; bin <= halfSize; ++bin)
                    {
                        const auto index = static_cast<std::size_t> (bin);
                        const auto magnitude = std::abs (spectrum[index]);
                        const auto phase = std::arg (spectrum[index]);
                        const auto expectedAdvance = juce::MathConstants<float>::twoPi
                                                   * static_cast<float> (bin * analysisHop)
                                                   / static_cast<float> (fftSize);
                        const auto phaseAdvance = expectedAdvance
                                                + princarg (phase - previousInputPhases[index]
                                                            - expectedAdvance);
                        const auto outputPhase = hasPreviousFrame
                                               ? princarg (previousOutputPhases[index]
                                                           + static_cast<float> (effectiveRatio)
                                                               * phaseAdvance)
                                               : phase;

                        previousInputPhases[index] = phase;
                        previousOutputPhases[index] = outputPhase;
                        spectrum[index] = std::polar (magnitude, outputPhase);
                    }

                    spectrum[0] = { spectrum[0].real(), 0.0f };
                    spectrum[static_cast<std::size_t> (halfSize)] =
                        { spectrum[static_cast<std::size_t> (halfSize)].real(), 0.0f };
                    for (int bin = 1; bin < halfSize; ++bin)
                        spectrum[static_cast<std::size_t> (fftSize - bin)] =
                            std::conj (spectrum[static_cast<std::size_t> (bin)]);
                    hasPreviousFrame = true;
                }

                fft.perform (spectrum.data(), frame.data(), true);
                fftshift (frame.data(), fftSize);
                const auto pout = (pin / analysisHop) * synthesisHop;
                for (int sample = 0; sample < fftSize; ++sample)
                {
                    const auto outputIndex = pout + sample;
                    if (outputIndex < paddedOutputLength)
                        outputSamples[static_cast<int> (outputIndex)] +=
                            frame[static_cast<std::size_t> (sample)].real()
                            * synthesisWindow[static_cast<std::size_t> (sample)] * olaGain;
                }
            }
        }

        for (int channel = 0; channel < input.getNumChannels(); ++channel)
            renderedOutput.copyFrom (channel, 0, paddedOutput, channel,
                                     startOffset, outputLength);

        output = std::move (renderedOutput);
        return true;
    }
    catch (const std::bad_alloc&)
    {
        errorMessage = "Not enough memory to render the selected audio.";
        return false;
    }
}

bool OfflineTimeStretcher::processKeepingInputLength (
    const juce::AudioBuffer<float>& input,
    double stretchRatio,
    bool peakLocked,
    int fftSize,
    juce::AudioBuffer<float>& output,
    juce::String& errorMessage)
{
    juce::AudioBuffer<float> stretched;
    if (! process (input, stretchRatio, peakLocked, fftSize, stretched, errorMessage))
        return false;

    try
    {
        juce::AudioBuffer<float> fixedLength (input.getNumChannels(), input.getNumSamples());
        fixedLength.clear();
        const auto copiedSamples = std::min (input.getNumSamples(), stretched.getNumSamples());
        for (int channel = 0; channel < input.getNumChannels(); ++channel)
            fixedLength.copyFrom (channel, 0, stretched, channel, 0, copiedSamples);
        output = std::move (fixedLength);
        return true;
    }
    catch (const std::bad_alloc&)
    {
        errorMessage = "Not enough memory to resize the rendered audio.";
        return false;
    }
}

} // namespace pv::dsp
