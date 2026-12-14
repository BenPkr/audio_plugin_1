#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace WhisperizerParameterIDs
{
    inline constexpr const char* windowSize = "windowSize";
    inline constexpr const char* mode = "mode";
    inline constexpr const char* breathiness = "breathiness";
    inline constexpr const char* highPassHz = "highPassHz";
    inline constexpr const char* mix = "mix";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createWhisperizerParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { WhisperizerParameterIDs::windowSize, 1 }, "Window Size",
        juce::StringArray { "64", "128", "256", "512" }, 1));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { WhisperizerParameterIDs::mode, 1 }, "Mode",
        juce::StringArray { "Phase Randomize", "Magnitude Noise", "Hybrid" }, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { WhisperizerParameterIDs::breathiness, 1 }, "Breathiness",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { WhisperizerParameterIDs::highPassHz, 1 }, "High-Pass",
        juce::NormalisableRange<float> (20.0f, 1000.0f, 1.0f, 0.4f), 120.0f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { WhisperizerParameterIDs::mix, 1 }, "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    return layout;
}
