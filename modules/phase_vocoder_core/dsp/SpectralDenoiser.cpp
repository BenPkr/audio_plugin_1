#include "SpectralDenoiser.h"

#include "PhaseVocoderMath.h"

#include <algorithm>
#include <cmath>

namespace pv::dsp
{

void SpectralDenoiser::prepare (int fftSize, int hopSize, int numChannels)
{
    fftSize_ = fftSize;
    numChannels_ = numChannels;
    noiseProfiles_.clear();
    RealtimeSTFT::prepare (fftSize, hopSize, numChannels);

    if (! isPrepared())
    {
        fftSize_ = 0;
        numChannels_ = 0;
        return;
    }

    const auto positiveBinCount = static_cast<std::size_t> (fftSize_ / 2 + 1);
    noiseProfiles_.resize (static_cast<std::size_t> (numChannels_));

    for (auto& profile : noiseProfiles_)
        profile.assign (positiveBinCount, 1.0f);
}

void SpectralDenoiser::reset() noexcept
{
    RealtimeSTFT::reset();

    for (auto& profile : noiseProfiles_)
        std::fill (profile.begin(), profile.end(), 1.0f);
}

void SpectralDenoiser::setThresholdDb (float decibels) noexcept
{
    if (std::isfinite (decibels))
        thresholdDb_.store (std::clamp (decibels, -90.0f, 0.0f), std::memory_order_relaxed);
}

void SpectralDenoiser::setReduction (float amount) noexcept
{
    if (std::isfinite (amount))
        reduction_.store (std::clamp (amount, 0.0f, 100.0f) * 0.01f,
                          std::memory_order_relaxed);
}

void SpectralDenoiser::setCurveType (CurveType type) noexcept
{
    curveType_.store (static_cast<int> (type), std::memory_order_relaxed);
}

void SpectralDenoiser::setLearnNoise (bool enabled) noexcept
{
    learnNoise_.store (enabled, std::memory_order_relaxed);
}

bool SpectralDenoiser::copyNoiseProfile (int channel, float* destination, int capacity) const noexcept
{
    if (destination == nullptr || channel < 0 || channel >= numChannels_)
        return false;

    const auto& profile = noiseProfiles_[static_cast<std::size_t> (channel)];
    if (capacity < static_cast<int> (profile.size()))
        return false;

    std::copy (profile.begin(), profile.end(), destination);
    return true;
}

void SpectralDenoiser::processBins (std::complex<float>* bins, int fftSize, int channel) noexcept
{
    if (bins == nullptr || fftSize != fftSize_ || channel < 0 || channel >= numChannels_)
        return;

    const auto halfSize = fftSize_ / 2;
    const auto binCount = halfSize + 1;
    const auto normalization = 2.0f / static_cast<float> (fftSize_);
    const auto epsilon = 1.0e-12f;
    auto& profile = noiseProfiles_[static_cast<std::size_t> (channel)];
    float meanMagnitude = 0.0f;

    for (int bin = 0; bin <= halfSize; ++bin)
        meanMagnitude += std::abs (bins[bin]) * normalization;

    meanMagnitude /= static_cast<float> (binCount);

    const auto learning = learnNoise_.load (std::memory_order_relaxed);
    const auto threshold = std::pow (10.0f,
                                     thresholdDb_.load (std::memory_order_relaxed) / 20.0f);
    const auto reduction = reduction_.load (std::memory_order_relaxed);
    const auto curve = static_cast<CurveType> (curveType_.load (std::memory_order_relaxed));

    for (int bin = 0; bin <= halfSize; ++bin)
    {
        const auto index = static_cast<std::size_t> (bin);
        const auto normalizedMagnitude = std::abs (bins[bin]) * normalization;

        if (learning)
        {
            const auto normalizedNoise = meanMagnitude > epsilon
                                       ? normalizedMagnitude / meanMagnitude
                                       : 1.0f;
            profile[index] += 0.01f * (std::clamp (normalizedNoise, 0.0f, 100.0f) - profile[index]);
        }

        const auto binThreshold = threshold * profile[index];
        const auto gain = curve == CurveType::hardFloor
                        ? normalizedMagnitude / std::max (normalizedMagnitude, binThreshold + epsilon)
                        : normalizedMagnitude / (normalizedMagnitude + binThreshold + epsilon);
        const auto blendedGain = 1.0f - reduction + reduction * gain;
        bins[bin] *= blendedGain;
    }

    bins[0] = { bins[0].real(), 0.0f };
    bins[halfSize] = { bins[halfSize].real(), 0.0f };

    for (int bin = 1; bin < halfSize; ++bin)
        bins[fftSize_ - bin] = std::conj (bins[bin]);
}

} // namespace pv::dsp
