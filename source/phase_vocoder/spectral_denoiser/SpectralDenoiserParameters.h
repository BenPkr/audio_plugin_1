#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace SpectralDenoiserParameterIDs
{
    inline constexpr const char* threshold = "threshold";
    inline constexpr const char* reduction = "reduction";
    inline constexpr const char* curveType = "curveType";
    inline constexpr const char* learnNoise = "learnNoise";
    inline constexpr const char* windowSize = "windowSize";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createSpectralDenoiserParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { SpectralDenoiserParameterIDs::threshold, 1 }, "Threshold",
        juce::NormalisableRange<float> (-90.0f, 0.0f, 0.1f), -45.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { SpectralDenoiserParameterIDs::reduction, 1 }, "Reduction",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { SpectralDenoiserParameterIDs::curveType, 1 }, "Curve",
        juce::StringArray { "Smooth Knee", "Hard Floor" }, 0));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { SpectralDenoiserParameterIDs::learnNoise, 1 }, "Learn Noise", false));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { SpectralDenoiserParameterIDs::windowSize, 1 }, "Window Size",
        juce::StringArray { "2048", "4096" }, 0));
    return layout;
}
