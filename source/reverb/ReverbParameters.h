#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace SchroederParameterIDs
{
    inline constexpr const char* combPreset = "combPreset";
    inline constexpr const char* combScale = "combScale";
    inline constexpr const char* combDecay = "combDecay";
    inline constexpr const char* allpassPreset = "allpassPreset";
    inline constexpr const char* allpassScale = "allpassScale";
    inline constexpr const char* allpassGain = "allpassGain";
    inline constexpr const char* dryWet = "dryWet";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createSchroederParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { SchroederParameterIDs::combPreset, 1 }, "Comb Delays",
        juce::StringArray { "Classic Schroeder (30-45 ms)", "Tight Room (15-25 ms)",
                            "Large Hall (45-65 ms)" }, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { SchroederParameterIDs::combScale, 1 }, "Comb Size",
        juce::NormalisableRange<float> (0.5f, 1.5f, 0.01f), 1.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { SchroederParameterIDs::combDecay, 1 }, "Comb Feedback",
        juce::NormalisableRange<float> (0.2f, 5.0f, 0.01f, 0.5f), 1.5f,
        juce::AudioParameterFloatAttributes().withLabel ("s")));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { SchroederParameterIDs::allpassPreset, 1 }, "Allpass Delays",
        juce::StringArray { "Schroeder Geometric (100/3^i ms)",
                            "Classic Prime Pair (2-Stage)",
                            "Dense Diffusion (4-Stage)" }, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { SchroederParameterIDs::allpassScale, 1 }, "Allpass Size",
        juce::NormalisableRange<float> (0.5f, 1.5f, 0.01f), 1.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { SchroederParameterIDs::allpassGain, 1 }, "Allpass Diffusion",
        juce::NormalisableRange<float> (0.0f, 0.85f, 0.01f), 0.7f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { SchroederParameterIDs::dryWet, 1 }, "Dry / Wet Mix",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.35f));

    return layout;
}
