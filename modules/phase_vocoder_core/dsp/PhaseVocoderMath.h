#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

#include <juce_dsp/juce_dsp.h>

namespace pv::dsp
{

inline bool isPowerOfTwo (int value) noexcept
{
    return value > 0 && (value & (value - 1)) == 0;
}

inline float princarg (float phase) noexcept
{
    constexpr auto twoPi = juce::MathConstants<float>::twoPi;
    constexpr auto pi = juce::MathConstants<float>::pi;

    if (! std::isfinite (phase))
        return 0.0f;

    phase = std::fmod (phase, twoPi);

    if (phase <= -pi)
        phase += twoPi;
    else if (phase > pi)
        phase -= twoPi;

    return phase;
}

template <typename Sample>
inline void fftshift (Sample* samples, int size) noexcept
{
    if (samples == nullptr || size <= 0 || (size & 1) != 0)
        return;

    const auto halfSize = size / 2;

    for (int i = 0; i < halfSize; ++i)
        std::swap (samples[i], samples[i + halfSize]);
}

inline void makePeriodicHannWindow (float* window, int size) noexcept
{
    if (window == nullptr || size <= 0)
        return;

    const auto scale = juce::MathConstants<float>::twoPi / static_cast<float> (size);

    for (int i = 0; i < size; ++i)
        window[i] = 0.5f * (1.0f - std::cos (scale * static_cast<float> (i)));
}

inline std::vector<float> makePeriodicHannWindow (int size)
{
    std::vector<float> window (static_cast<std::size_t> (std::max (0, size)));
    makePeriodicHannWindow (window.data(), size);
    return window;
}

inline float calculateOlaGain (const float* analysisWindow,
                               const float* synthesisWindow,
                               int fftSize,
                               float synthesisHop) noexcept
{
    if (analysisWindow == nullptr || synthesisWindow == nullptr
        || fftSize <= 0 || ! std::isfinite (synthesisHop) || synthesisHop <= 0.0f)
        return 0.0f;

    double windowProductSum = 0.0;

    for (int i = 0; i < fftSize; ++i)
        windowProductSum += static_cast<double> (analysisWindow[i]) * synthesisWindow[i];

    if (! std::isfinite (windowProductSum) || windowProductSum <= 0.0)
        return 0.0f;

    return static_cast<float> (static_cast<double> (synthesisHop) / windowProductSum);
}

} // namespace pv::dsp
