#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace SpectralMutatorParameterIDs
{
    inline constexpr const char* magnitudeMode = "magMode";
    inline constexpr const char* magnitudeMorph = "magMorph";
    inline constexpr const char* phaseMode = "phaseMode";
    inline constexpr const char* phaseMorph = "phaseMorph";
    inline constexpr const char* maskThreshold = "maskThresh";
    inline constexpr const char* mix = "mix";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createSpectralMutatorParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { SpectralMutatorParameterIDs::magnitudeMode, 1 }, "Magnitude Mode",
        juce::StringArray { "Morph", "Multiply (AND)", "Add (OR)", "Mask (SC Gate)" }, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { SpectralMutatorParameterIDs::magnitudeMorph, 1 }, "Magnitude Morph",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { SpectralMutatorParameterIDs::phaseMode, 1 }, "Phase Mode",
        juce::StringArray { "Morph", "Main Only", "Sidechain Only", "Double-Hop" }, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { SpectralMutatorParameterIDs::phaseMorph, 1 }, "Phase Morph",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { SpectralMutatorParameterIDs::maskThreshold, 1 }, "Mask Threshold",
        juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -30.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { SpectralMutatorParameterIDs::mix, 1 }, "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    return layout;
}
