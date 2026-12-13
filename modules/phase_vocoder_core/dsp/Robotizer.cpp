#include "Robotizer.h"

#include <algorithm>
#include <cmath>

namespace pv::dsp
{

void Robotizer::prepare (int fftSize, double sampleRate, int numChannels)
{
    fftSize_ = fftSize;
    sampleRate_ = std::isfinite (sampleRate) && sampleRate > 0.0
                ? static_cast<float> (sampleRate)
                : 0.0f;
    currentHop_ = 0.0f;
    magnitudeEnvelopes_.clear();
    hasMagnitudeEnvelope_.clear();

    if (fftSize_ < 2 || ! std::isfinite (sampleRate_) || sampleRate_ <= 0.0f || numChannels <= 0)
    {
        RealtimeSTFT::prepare (0, 0, 0);
        return;
    }

    const auto initialHop = getAnalysisHopForFrequency (getTargetFrequency());
    RealtimeSTFT::prepare (fftSize_, initialHop, numChannels);

    if (! isPrepared())
        return;

    currentHop_ = initialHop;
    setAnalysisHop (initialHop);
    setSynthesisHopSize (initialHop);
    magnitudeEnvelopes_.resize (static_cast<std::size_t> (numChannels));
    hasMagnitudeEnvelope_.assign (static_cast<std::size_t> (numChannels), 0);

    for (auto& envelope : magnitudeEnvelopes_)
        envelope.assign (static_cast<std::size_t> (fftSize_ / 2 + 1), 0.0f);
}

void Robotizer::reset() noexcept
{
    RealtimeSTFT::reset();
    std::fill (hasMagnitudeEnvelope_.begin(), hasMagnitudeEnvelope_.end(), 0);

    for (auto& envelope : magnitudeEnvelopes_)
        std::fill (envelope.begin(), envelope.end(), 0.0f);
}

void Robotizer::setRobotFrequency (float frequencyHz) noexcept
{
    if (std::isfinite (frequencyHz))
        robotFrequency_.store (std::clamp (frequencyHz, 40.0f, 880.0f), std::memory_order_relaxed);
}

void Robotizer::setMidiTracking (bool enabled) noexcept
{
    midiTracking_.store (enabled, std::memory_order_relaxed);
}

void Robotizer::setMidiNote (int noteNumber, bool held) noexcept
{
    midiNoteNumber_.store (std::clamp (noteNumber, 0, 127), std::memory_order_relaxed);
    midiNoteHeld_.store (held, std::memory_order_relaxed);
}

float Robotizer::getTargetFrequency() const noexcept
{
    if (midiTracking_.load (std::memory_order_relaxed)
        && midiNoteHeld_.load (std::memory_order_relaxed))
    {
        const auto note = midiNoteNumber_.load (std::memory_order_relaxed);
        return 440.0f * std::exp2 ((static_cast<float> (note) - 69.0f) / 12.0f);
    }

    return robotFrequency_.load (std::memory_order_relaxed);
}

float Robotizer::getAnalysisHopForFrequency (float frequencyHz) const noexcept
{
    if (sampleRate_ <= 0.0f || fftSize_ <= 0 || ! std::isfinite (frequencyHz) || frequencyHz <= 0.0f)
        return 0.0f;

    const auto minimumHop = std::min (16.0f, static_cast<float> (fftSize_));
    return std::clamp (sampleRate_ / frequencyHz, minimumHop, static_cast<float> (fftSize_));
}

void Robotizer::processBins (std::complex<float>* bins, int fftSize, int channel) noexcept
{
    if (bins == nullptr || fftSize != fftSize_ || ! isPrepared()
        || channel < 0 || channel >= static_cast<int> (magnitudeEnvelopes_.size()))
        return;

    const auto hop = getAnalysisHopForFrequency (getTargetFrequency());

    if (std::abs (hop - currentHop_) > 1.0e-4f)
    {
        currentHop_ = hop;
        setAnalysisHop (hop);
        setSynthesisHopSize (hop);
    }

    auto& envelope = magnitudeEnvelopes_[static_cast<std::size_t> (channel)];
    auto& hasEnvelope = hasMagnitudeEnvelope_[static_cast<std::size_t> (channel)];
    const auto halfSize = fftSize_ / 2;

    for (int bin = 0; bin <= halfSize; ++bin)
    {
        const auto magnitude = std::abs (bins[bin]);
        auto& smoothedMagnitude = envelope[static_cast<std::size_t> (bin)];
        smoothedMagnitude = hasEnvelope != 0
                          ? smoothedMagnitude + 0.1f * (magnitude - smoothedMagnitude)
                          : magnitude;
        bins[bin] = { smoothedMagnitude, 0.0f };
    }

    const auto fundamentalBin = std::clamp (
        static_cast<int> (std::lround (static_cast<float> (fftSize_) / currentHop_)),
        1, halfSize);
    auto& fundamentalMagnitude = envelope[static_cast<std::size_t> (fundamentalBin)];
    auto strongestMagnitude = 0.0f;
    for (int bin = 0; bin <= halfSize; ++bin)
        if (bin != fundamentalBin)
            strongestMagnitude = std::max (strongestMagnitude, envelope[static_cast<std::size_t> (bin)]);

    fundamentalMagnitude = std::max (fundamentalMagnitude, 2.0f * strongestMagnitude);
    bins[fundamentalBin] = { fundamentalMagnitude, 0.0f };

    hasEnvelope = 1;
    for (int bin = 1; bin < halfSize; ++bin)
        bins[fftSize_ - bin] = bins[bin];
}

} // namespace pv::dsp
