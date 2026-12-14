#include "PeakPhaseLocker.h"

#include "PhaseVocoderMath.h"

#include <algorithm>
#include <cmath>

namespace pv::dsp
{

void PeakPhaseLocker::prepare (int fftSize)
{
    fftSize_ = isPowerOfTwo (fftSize) ? fftSize : 0;
    const auto positiveBinCount = static_cast<std::size_t> (fftSize_ > 0 ? fftSize_ / 2 + 1 : 0);
    const auto peakCapacity = positiveBinCount;

    previousPeaks_.clear();
    currentPeaks_.clear();
    previousPeaks_.reserve (peakCapacity);
    currentPeaks_.reserve (peakCapacity);
    magnitudes_.assign (positiveBinCount, 0.0f);
    inputPhases_.assign (positiveBinCount, 0.0f);
    previousInputPhases_.assign (positiveBinCount, 0.0f);
    previousOutputPhases_.assign (positiveBinCount, 0.0f);
    peakRotations_.assign (positiveBinCount, 0.0f);
    hasPreviousFrame_ = false;
}

void PeakPhaseLocker::reset() noexcept
{
    previousPeaks_.clear();
    currentPeaks_.clear();
    std::fill (previousInputPhases_.begin(), previousInputPhases_.end(), 0.0f);
    std::fill (previousOutputPhases_.begin(), previousOutputPhases_.end(), 0.0f);
    hasPreviousFrame_ = false;
}

void PeakPhaseLocker::process (std::complex<float>* bins,
                               int fftSize,
                               float analysisHop,
                               float scaleRatio) noexcept
{
    if (bins == nullptr || fftSize != fftSize_ || fftSize_ < 8
        || ! std::isfinite (analysisHop) || analysisHop <= 0.0f)
        return;

    if (! std::isfinite (scaleRatio))
        scaleRatio = 1.0f;

    const auto halfSize = fftSize_ / 2;

    for (int bin = 0; bin <= halfSize; ++bin)
    {
        const auto index = static_cast<std::size_t> (bin);
        magnitudes_[index] = std::abs (bins[bin]);
        inputPhases_[index] = std::arg (bins[bin]);
    }

    currentPeaks_.clear();

    for (int bin = 2; bin <= halfSize - 2; ++bin)
    {
        const auto magnitude = magnitudes_[static_cast<std::size_t> (bin)];

        if (magnitude > magnitudes_[static_cast<std::size_t> (bin - 1)]
            && magnitude > magnitudes_[static_cast<std::size_t> (bin - 2)]
            && magnitude > magnitudes_[static_cast<std::size_t> (bin + 1)]
            && magnitude > magnitudes_[static_cast<std::size_t> (bin + 2)])
            currentPeaks_.push_back (bin);
    }

    std::fill (peakRotations_.begin(), peakRotations_.end(), 0.0f);

    if (hasPreviousFrame_ && ! previousPeaks_.empty())
    {
        const auto twoPi = juce::MathConstants<float>::twoPi;

        for (std::size_t peakIndex = 0; peakIndex < currentPeaks_.size(); ++peakIndex)
        {
            const auto peak = currentPeaks_[peakIndex];
            const auto upper = std::lower_bound (previousPeaks_.begin(), previousPeaks_.end(), peak);
            auto matchedPeak = upper == previousPeaks_.end() ? previousPeaks_.back() : *upper;

            if (upper != previousPeaks_.begin() && upper != previousPeaks_.end())
            {
                const auto lower = *(upper - 1);
                if (peak - lower <= matchedPeak - peak)
                    matchedPeak = lower;
            }

            const auto averagePeak = 0.5f * static_cast<float> (matchedPeak + peak);
            const auto expectedAdvance = twoPi * static_cast<float> (analysisHop)
                                      * averagePeak / static_cast<float> (fftSize_);
            const auto measuredAdvance = expectedAdvance
                                       + princarg (inputPhases_[static_cast<std::size_t> (peak)]
                                                   - previousInputPhases_[static_cast<std::size_t> (matchedPeak)]
                                                   - expectedAdvance);
            const auto targetPhase = princarg (previousOutputPhases_[static_cast<std::size_t> (matchedPeak)]
                                               + scaleRatio * measuredAdvance);
            peakRotations_[static_cast<std::size_t> (peak)] =
                princarg (targetPhase - inputPhases_[static_cast<std::size_t> (peak)]);
        }

        for (std::size_t peakIndex = 0; peakIndex < currentPeaks_.size(); ++peakIndex)
        {
            const auto peak = currentPeaks_[peakIndex];
            const auto firstBin = peakIndex == 0
                                ? 0
                                : (currentPeaks_[peakIndex - 1] + peak) / 2 + 1;
            const auto lastBin = peakIndex + 1 == currentPeaks_.size()
                               ? halfSize
                               : (peak + currentPeaks_[peakIndex + 1]) / 2;
            const auto rotation = peakRotations_[static_cast<std::size_t> (peak)];

            for (int bin = firstBin; bin <= lastBin; ++bin)
            {
                const auto magnitude = magnitudes_[static_cast<std::size_t> (bin)];
                const auto phase = princarg (inputPhases_[static_cast<std::size_t> (bin)] + rotation);
                bins[bin] = std::polar (magnitude, phase);
            }
        }
    }

    for (int bin = 0; bin <= halfSize; ++bin)
        previousInputPhases_[static_cast<std::size_t> (bin)] = inputPhases_[static_cast<std::size_t> (bin)];

    for (int bin = 0; bin <= halfSize; ++bin)
        previousOutputPhases_[static_cast<std::size_t> (bin)] = std::arg (bins[bin]);

    bins[0] = { bins[0].real(), 0.0f };
    bins[halfSize] = { bins[halfSize].real(), 0.0f };

    for (int bin = 1; bin < halfSize; ++bin)
        bins[fftSize_ - bin] = std::conj (bins[bin]);

    previousPeaks_.swap (currentPeaks_);
    currentPeaks_.clear();
    hasPreviousFrame_ = true;
}

} // namespace pv::dsp
