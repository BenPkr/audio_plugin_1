#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace pv::dsp
{

class OfflineTimeStretcher
{
public:
    static constexpr double minimumRatio = 0.25;
    static constexpr double maximumRatio = 8.0;
    static constexpr int defaultFFTSize = 4096;

    static bool process (const juce::AudioBuffer<float>& input,
                        double stretchRatio,
                        bool peakLocked,
                        int fftSize,
                        juce::AudioBuffer<float>& output,
                        juce::String& errorMessage);
    static bool processKeepingInputLength (const juce::AudioBuffer<float>& input,
                                           double stretchRatio,
                                           bool peakLocked,
                                           int fftSize,
                                           juce::AudioBuffer<float>& output,
                                           juce::String& errorMessage);

    static int getSynthesisHop (int fftSize) noexcept;
    static int getAnalysisHop (double stretchRatio, int fftSize) noexcept;
    static double getEffectiveRatio (double stretchRatio, int fftSize) noexcept;
};

} // namespace pv::dsp
