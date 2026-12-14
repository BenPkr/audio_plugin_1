#include "PitchShifter.h"

#include "PhaseVocoderMath.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace pv::dsp
{

void PitchShifter::prepare (int fftSize, int analysisHop, int numChannels)
{
    fftSize_ = isPowerOfTwo (fftSize) && fftSize >= 8 ? fftSize : 0;
    analysisHop_ = analysisHop > 0 ? analysisHop : 0;
    numChannels_ = fftSize_ > 0 && analysisHop_ > 0 && numChannels > 0 ? numChannels : 0;
    analysisWindow_.clear();
    previousInputPhases_.clear();
    previousOutputPhases_.clear();
    phaseLockers_.clear();
    hasPreviousFrame_.clear();
    hasCurrentFrameRatio_ = false;

    if (numChannels_ == 0)
        return;

    const auto positiveBinCount = static_cast<std::size_t> (fftSize_ / 2 + 1);
    analysisWindow_.resize (static_cast<std::size_t> (fftSize_));
    makePeriodicHannWindow (analysisWindow_.data(), fftSize_);
    previousInputPhases_.resize (static_cast<std::size_t> (numChannels_));
    previousOutputPhases_.resize (static_cast<std::size_t> (numChannels_));
    phaseLockers_.resize (static_cast<std::size_t> (numChannels_));
    hasPreviousFrame_.assign (static_cast<std::size_t> (numChannels_), 0);

    for (int channel = 0; channel < numChannels_; ++channel)
    {
        previousInputPhases_[static_cast<std::size_t> (channel)].assign (positiveBinCount, 0.0f);
        previousOutputPhases_[static_cast<std::size_t> (channel)].assign (positiveBinCount, 0.0f);
        phaseLockers_[static_cast<std::size_t> (channel)].prepare (fftSize_);
    }

    currentFrameRatio_ = pitchRatio_.load (std::memory_order_relaxed);
}

void PitchShifter::reset() noexcept
{
    for (auto& phases : previousInputPhases_)
        std::fill (phases.begin(), phases.end(), 0.0f);

    for (auto& phases : previousOutputPhases_)
        std::fill (phases.begin(), phases.end(), 0.0f);

    std::fill (hasPreviousFrame_.begin(), hasPreviousFrame_.end(), 0);
    for (auto& locker : phaseLockers_)
        locker.reset();
    hasCurrentFrameRatio_ = false;
}

void PitchShifter::setPitchRatio (float ratio) noexcept
{
    if (std::isfinite (ratio) && ratio > 0.0f)
        pitchRatio_.store (std::clamp (ratio, 0.0625f, 16.0f), std::memory_order_relaxed);
}

void PitchShifter::setPitchShift (float semitones, float cents) noexcept
{
    if (std::isfinite (semitones) && std::isfinite (cents))
        setPitchRatio (std::exp2 ((semitones + cents / 100.0f) / 12.0f));
}

float PitchShifter::getPitchRatio() const noexcept
{
    return pitchRatio_.load (std::memory_order_relaxed);
}

void PitchShifter::setPeakLocked (bool enabled) noexcept
{
    peakLocked_.store (enabled, std::memory_order_relaxed);
}

int PitchShifter::getRequiredGrainLength() const noexcept
{
    if (fftSize_ <= 0)
        return 0;

    const auto ratio = pitchRatio_.load (std::memory_order_relaxed);
    return static_cast<int> (std::floor (static_cast<float> (fftSize_) / ratio));
}

void PitchShifter::processBins (std::complex<float>* bins, int fftSize, int channel) noexcept
{
    if (bins == nullptr || fftSize != fftSize_ || channel < 0 || channel >= numChannels_)
        return;

    const auto ratio = pitchRatio_.load (std::memory_order_relaxed);
    currentFrameRatio_ = ratio;
    hasCurrentFrameRatio_ = true;

    if (peakLocked_.load (std::memory_order_relaxed))
    {
        phaseLockers_[static_cast<std::size_t> (channel)].process (
            bins, fftSize_, static_cast<float> (analysisHop_), ratio);
        hasPreviousFrame_[static_cast<std::size_t> (channel)] = 0;
        return;
    }

    const auto halfSize = fftSize_ / 2;
    const auto twoPi = juce::MathConstants<float>::twoPi;
    auto& previousInput = previousInputPhases_[static_cast<std::size_t> (channel)];
    auto& previousOutput = previousOutputPhases_[static_cast<std::size_t> (channel)];
    const auto hasPrevious = hasPreviousFrame_[static_cast<std::size_t> (channel)] != 0;

    for (int bin = 0; bin <= halfSize; ++bin)
    {
        const auto index = static_cast<std::size_t> (bin);
        const auto magnitude = std::abs (bins[bin]);
        const auto phase = std::arg (bins[bin]);
        const auto expectedAdvance = twoPi * static_cast<float> (bin)
                                   * static_cast<float> (analysisHop_)
                                   / static_cast<float> (fftSize_);
        const auto phaseAdvance = expectedAdvance
                                + princarg (phase - previousInput[index] - expectedAdvance);
        const auto outputPhase = hasPrevious
                               ? princarg (previousOutput[index] + ratio * phaseAdvance)
                               : phase;

        previousInput[index] = phase;
        previousOutput[index] = outputPhase;
        bins[bin] = std::polar (magnitude, outputPhase);
    }

    hasPreviousFrame_[static_cast<std::size_t> (channel)] = 1;
    bins[0] = { bins[0].real(), 0.0f };
    bins[halfSize] = { bins[halfSize].real(), 0.0f };

    for (int bin = 1; bin < halfSize; ++bin)
        bins[fftSize_ - bin] = std::conj (bins[bin]);
}

bool PitchShifter::resampleGrain (const float* input, float* output, int outputCapacity,
                                  int& outputLength) const noexcept
{
    outputLength = 0;

    if (input == nullptr || output == nullptr || fftSize_ <= 0 || analysisHop_ <= 0)
        return false;

    const auto ratio = hasCurrentFrameRatio_ ? currentFrameRatio_
                                             : pitchRatio_.load (std::memory_order_relaxed);
    const auto grainLength = static_cast<int> (std::floor (static_cast<float> (fftSize_) / ratio));

    if (grainLength < 2 || grainLength > outputCapacity)
        return false;

    const auto twoPi = juce::MathConstants<float>::twoPi;
    double windowProductSum = 0.0;

    for (int sample = 0; sample < grainLength; ++sample)
    {
        const auto sourcePosition = static_cast<float> (sample) * static_cast<float> (fftSize_)
                                  / static_cast<float> (grainLength);
        const auto sourceIndex = static_cast<int> (std::floor (sourcePosition));
        const auto fraction = sourcePosition - static_cast<float> (sourceIndex);
        const auto nextIndex = (sourceIndex + 1) % fftSize_;
        const auto analysisWindow =
            analysisWindow_[static_cast<std::size_t> (sourceIndex)] * (1.0f - fraction)
            + analysisWindow_[static_cast<std::size_t> (nextIndex)] * fraction;
        const auto synthesisWindow = 0.5f * (1.0f - std::cos (
            twoPi * static_cast<float> (sample) / static_cast<float> (grainLength)));
        windowProductSum += static_cast<double> (analysisWindow) * synthesisWindow;
    }

    if (! std::isfinite (windowProductSum) || windowProductSum <= 0.0)
        return false;

    const auto olaGain = static_cast<float> (analysisHop_ / windowProductSum);

    for (int sample = 0; sample < grainLength; ++sample)
    {
        const auto sourcePosition = static_cast<float> (sample) * static_cast<float> (fftSize_)
                                  / static_cast<float> (grainLength);
        const auto sourceIndex = static_cast<int> (std::floor (sourcePosition));
        const auto fraction = sourcePosition - static_cast<float> (sourceIndex);
        const auto nextIndex = (sourceIndex + 1) % fftSize_;
        const auto resampled = input[sourceIndex] * (1.0f - fraction) + input[nextIndex] * fraction;
        const auto synthesisWindow = 0.5f * (1.0f - std::cos (
            twoPi * static_cast<float> (sample) / static_cast<float> (grainLength)));
        output[sample] = resampled * synthesisWindow * olaGain;
    }

    outputLength = grainLength;
    return true;
}

} // namespace pv::dsp
