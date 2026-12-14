#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace PitchShifterParameterIDs
{
    inline constexpr const char* semitones = "semitones";
    inline constexpr const char* cents = "cents";
    inline constexpr const char* phaseLock = "phaseLock";
    inline constexpr const char* windowSize = "windowSize";
    inline constexpr const char* mix = "mix";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createPitchShifterParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { PitchShifterParameterIDs::semitones, 1 }, "Semitones",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("st")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { PitchShifterParameterIDs::cents, 1 }, "Cents",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ct")));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { PitchShifterParameterIDs::phaseLock, 1 }, "Phase Lock",
        juce::StringArray { "Off", "Peak-Locked" }, 1));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { PitchShifterParameterIDs::windowSize, 1 }, "Window Size",
        juce::StringArray { "1024", "2048", "4096" }, 1));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { PitchShifterParameterIDs::mix, 1 }, "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    return layout;
}
