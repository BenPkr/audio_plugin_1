#include "TimeStretcher.h"

#include "PhaseVocoderMath.h"

#include <algorithm>
#include <cmath>

namespace pv::dsp
{

void TimeStretcher::prepare (int fftSize, int synthesisHop, int numChannels)
{
    fftSize_ = isPowerOfTwo (fftSize) && fftSize >= 8 ? fftSize : 0;
    synthesisHop_ = synthesisHop > 0 ? synthesisHop : 0;
    numChannels_ = fftSize_ > 0 && synthesisHop_ > 0 && numChannels > 0 ? numChannels : 0;
    previousInputPhases_.clear();
    previousOutputPhases_.clear();
    phaseLockers_.clear();
    hasPreviousFrame_.clear();

    if (numChannels_ == 0)
    {
        BufferedSTFT::prepare (0, 0.0f, 0, 0);
        return;
    }

    BufferedSTFT::prepare (fftSize_, static_cast<float> (synthesisHop_), synthesisHop_, numChannels_);
    if (! isPrepared())
    {
        fftSize_ = 0;
        numChannels_ = 0;
        synthesisHop_ = 0;
        return;
    }

    const auto positiveBinCount = static_cast<std::size_t> (fftSize_ / 2 + 1);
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

    stretchRatio_.store (1.0f, std::memory_order_relaxed);
    peakLocked_.store (true, std::memory_order_relaxed);
    BufferedSTFT::setAnalysisHopSize (static_cast<float> (synthesisHop_));
}

void TimeStretcher::reset() noexcept
{
    for (auto& phases : previousInputPhases_)
        std::fill (phases.begin(), phases.end(), 0.0f);

    for (auto& phases : previousOutputPhases_)
        std::fill (phases.begin(), phases.end(), 0.0f);

    std::fill (hasPreviousFrame_.begin(), hasPreviousFrame_.end(), 0);
    for (auto& locker : phaseLockers_)
        locker.reset();
}

void TimeStretcher::setStretchRatio (float ratio) noexcept
{
    if (! std::isfinite (ratio))
        return;

    ratio = std::clamp (ratio, 0.25f, 8.0f);
    stretchRatio_.store (ratio, std::memory_order_relaxed);

    if (synthesisHop_ > 0)
        BufferedSTFT::setAnalysisHopSize (static_cast<float> (synthesisHop_) / ratio);
}

float TimeStretcher::getStretchRatio() const noexcept
{
    return stretchRatio_.load (std::memory_order_relaxed);
}

void TimeStretcher::setPeakLocked (bool enabled) noexcept
{
    peakLocked_.store (enabled, std::memory_order_relaxed);
}

void TimeStretcher::processBins (std::complex<float>* bins, int fftSize, int channel) noexcept
{
    if (bins == nullptr || fftSize != fftSize_ || channel < 0 || channel >= numChannels_)
        return;

    const auto analysisHop = getAnalysisHopSize();
    const auto stretchRatio = stretchRatio_.load (std::memory_order_relaxed);
    const auto halfSize = fftSize_ / 2;

    if (peakLocked_.load (std::memory_order_relaxed))
    {
        phaseLockers_[static_cast<std::size_t> (channel)].process (bins, fftSize_,
                                                                   analysisHop, stretchRatio);
        hasPreviousFrame_[static_cast<std::size_t> (channel)] = 0;
        return;
    }

    const auto twoPi = juce::MathConstants<float>::twoPi;
    auto& previousInput = previousInputPhases_[static_cast<std::size_t> (channel)];
    auto& previousOutput = previousOutputPhases_[static_cast<std::size_t> (channel)];
    const auto hasPrevious = hasPreviousFrame_[static_cast<std::size_t> (channel)] != 0;

    for (int bin = 0; bin <= halfSize; ++bin)
    {
        const auto index = static_cast<std::size_t> (bin);
        const auto magnitude = std::abs (bins[bin]);
        const auto phase = std::arg (bins[bin]);
        const auto expectedAdvance = twoPi * static_cast<float> (bin) * analysisHop
                                   / static_cast<float> (fftSize_);
        const auto phaseAdvance = expectedAdvance
                                + princarg (phase - previousInput[index] - expectedAdvance);
        const auto outputPhase = hasPrevious
                               ? princarg (previousOutput[index] + stretchRatio * phaseAdvance)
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

} // namespace pv::dsp
