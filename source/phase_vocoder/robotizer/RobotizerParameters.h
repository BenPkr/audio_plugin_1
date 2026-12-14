#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace RobotizerParameterIDs
{
    inline constexpr const char* robotFrequency = "robotFreq";
    inline constexpr const char* midiTracking = "midiTrack";
    inline constexpr const char* windowSize = "windowSize";
    inline constexpr const char* mix = "mix";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createRobotizerParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { RobotizerParameterIDs::robotFrequency, 1 }, "Robot Frequency",
        juce::NormalisableRange<float> (40.0f, 880.0f, 0.1f, 0.5f), 110.0f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { RobotizerParameterIDs::midiTracking, 1 }, "MIDI Tracking", false));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { RobotizerParameterIDs::windowSize, 1 }, "Window Size",
        juce::StringArray { "256", "512", "1024" }, 1));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { RobotizerParameterIDs::mix, 1 }, "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    return layout;
}
