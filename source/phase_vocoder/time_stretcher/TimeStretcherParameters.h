#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace TimeStretcherParameterIDs
{
    inline constexpr const char* stretchRatio = "stretchRatio";
    inline constexpr const char* phaseLock = "phaseLock";
    inline constexpr const char* windowSize = "windowSize";
    inline constexpr const char* keepDuration = "keepDuration";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout
createTimeStretcherParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { TimeStretcherParameterIDs::stretchRatio, 1 },
        "Stretch Ratio",
        juce::NormalisableRange<float> (0.25f, 8.0f, 0.01f, 0.5f),
        1.0f,
        juce::AudioParameterFloatAttributes().withLabel ("x")));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { TimeStretcherParameterIDs::phaseLock, 1 },
        "Phase Lock",
        juce::StringArray { "Off", "Peak-Locked" },
        1));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { TimeStretcherParameterIDs::windowSize, 1 },
        "Window Size",
        juce::StringArray { "2048", "4096", "8192" },
        1));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { TimeStretcherParameterIDs::keepDuration, 1 },
        "Keep Input Duration",
        true));
    return layout;
}
