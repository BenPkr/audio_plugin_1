#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace TimeStretcherParameterIDs
{
    inline constexpr const char* stretchRatio = "stretchRatio";
    inline constexpr const char* freeze = "freeze";
    inline constexpr const char* scrubPosition = "scrubPos";
    inline constexpr const char* phaseLock = "phaseLock";
    inline constexpr const char* capture = "capture";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createTimeStretcherParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { TimeStretcherParameterIDs::stretchRatio, 1 }, "Stretch Ratio",
        juce::NormalisableRange<float> (0.25f, 8.0f, 0.01f, 0.5f), 1.0f,
        juce::AudioParameterFloatAttributes().withLabel ("x")));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { TimeStretcherParameterIDs::freeze, 1 }, "Freeze", false));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { TimeStretcherParameterIDs::scrubPosition, 1 }, "Scrub Position",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { TimeStretcherParameterIDs::phaseLock, 1 }, "Phase Lock",
        juce::StringArray { "Off", "Peak-Locked" }, 1));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { TimeStretcherParameterIDs::capture, 1 }, "Capture", false));
    return layout;
}
