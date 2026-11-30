#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace ConvolutionParameterIDs
{
    inline constexpr const char* roomPreset = "roomPreset";
    inline constexpr const char* predelayMs = "predelayMs";
    inline constexpr const char* irLength = "irLength";
    inline constexpr const char* reverseIR = "reverseIR";
    inline constexpr const char* dampingFreq = "dampingFreq";
    inline constexpr const char* dryWet = "dryWet";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createConvolutionParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { ConvolutionParameterIDs::roomPreset, 1 }, "Room IR",
        juce::StringArray { "Tight Vocal Booth (0.35 s)", "Wood Scoring Stage (1.10 s)",
                            "Symphony Concert Hall (2.10 s)", "Stone Cathedral (4.20 s)" }, 2));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ConvolutionParameterIDs::predelayMs, 1 }, "Predelay",
        juce::NormalisableRange<float> (0.0f, 150.0f, 0.1f), 15.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ConvolutionParameterIDs::irLength, 1 }, "IR Length",
        juce::NormalisableRange<float> (0.1f, 1.0f, 0.01f), 1.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ConvolutionParameterIDs::reverseIR, 1 }, "Reverse IR", false));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ConvolutionParameterIDs::dampingFreq, 1 }, "High Cut",
        juce::NormalisableRange<float> (1500.0f, 20000.0f, 1.0f, 0.4f), 14000.0f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ConvolutionParameterIDs::dryWet, 1 }, "Dry / Wet Mix",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.35f));

    return layout;
}
