#include "Whisperizer.h"

#include <algorithm>
#include <cmath>

namespace pv::dsp
{

void Whisperizer::prepare (int fftSize, int hopSize, double sampleRate, int numChannels,
                           std::uint32_t randomSeed)
{
    fftSize_ = fftSize;
    sampleRate_ = std::isfinite (sampleRate) && sampleRate > 0.0
                ? static_cast<float> (sampleRate)
                : 0.0f;
    randomStates_.clear();

    RealtimeSTFT::prepare (fftSize, hopSize, numChannels);

    if (! isPrepared() || ! std::isfinite (sampleRate_) || sampleRate_ <= 0.0f)
    {
        RealtimeSTFT::prepare (0, 0, 0);
        return;
    }

    randomStates_.resize (static_cast<std::size_t> (numChannels));

    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto state = randomSeed ^ (0x9e3779b9u * static_cast<std::uint32_t> (channel + 1));
        randomStates_[static_cast<std::size_t> (channel)] = state != 0 ? state : 1u;
    }
}

void Whisperizer::setMode (Mode mode) noexcept
{
    mode_.store (static_cast<int> (mode), std::memory_order_relaxed);
}

void Whisperizer::setBreathiness (float percent) noexcept
{
    if (std::isfinite (percent))
        breathiness_.store (std::clamp (percent, 0.0f, 100.0f) * 0.01f,
                            std::memory_order_relaxed);
}

void Whisperizer::setHighPassFrequency (float frequencyHz) noexcept
{
    if (std::isfinite (frequencyHz))
        highPassFrequency_.store (std::clamp (frequencyHz, 20.0f, 1000.0f),
                                  std::memory_order_relaxed);
}

std::uint32_t Whisperizer::nextRandom (std::uint32_t& state) noexcept
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

float Whisperizer::randomUnit (std::uint32_t& state) noexcept
{
    return static_cast<float> (nextRandom (state) >> 8) * (1.0f / 16777216.0f);
}

void Whisperizer::processBins (std::complex<float>* bins, int fftSize, int channel) noexcept
{
    if (bins == nullptr || fftSize != fftSize_ || channel < 0
        || channel >= static_cast<int> (randomStates_.size()))
        return;

    const auto mode = static_cast<Mode> (mode_.load (std::memory_order_relaxed));
    const auto breathiness = breathiness_.load (std::memory_order_relaxed);
    const auto highPass = highPassFrequency_.load (std::memory_order_relaxed);
    auto& randomState = randomStates_[static_cast<std::size_t> (channel)];
    const auto halfSize = fftSize_ / 2;
    const auto twoPi = juce::MathConstants<float>::twoPi;

    for (int bin = 0; bin <= halfSize; ++bin)
    {
        const auto frequency = static_cast<float> (bin) * sampleRate_ / static_cast<float> (fftSize_);

        if (frequency < highPass)
        {
            bins[bin] = {};
            continue;
        }

        const auto magnitude = std::abs (bins[bin]);
        const auto originalPhase = std::arg (bins[bin]);
        auto outputMagnitude = magnitude;
        auto outputPhase = originalPhase;

        if (mode == Mode::phaseRandomize || mode == Mode::hybrid)
        {
            const auto randomPhase = randomUnit (randomState) * twoPi;
            outputPhase = originalPhase
                        + breathiness * princarg (randomPhase - originalPhase);
        }

        if (mode == Mode::magnitudeNoise || mode == Mode::hybrid)
            outputMagnitude *= 0.5f + randomUnit (randomState);

        bins[bin] = std::polar (outputMagnitude, outputPhase);
    }

    bins[0] = { bins[0].real(), 0.0f };
    bins[halfSize] = { bins[halfSize].real(), 0.0f };

    for (int bin = 1; bin < halfSize; ++bin)
        bins[fftSize_ - bin] = std::conj (bins[bin]);
}

} // namespace pv::dsp
