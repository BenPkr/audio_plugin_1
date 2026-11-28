#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace MoorerParameterIDs
{
    inline constexpr const char* earlyPreset = "earlyPreset";
    inline constexpr const char* earlyScale = "earlyScale";
    inline constexpr const char* combPreset = "combPreset";
    inline constexpr const char* combScale = "combScale";
    inline constexpr const char* combDecay = "combDecay";
    inline constexpr const char* dampingFreq = "dampingFreq";
    inline constexpr const char* allpassGain = "allpassGain";
    inline constexpr const char* dryLevel = "dryLevel";
    inline constexpr const char* earlyLevel = "earlyLevel";
    inline constexpr const char* lateLevel = "lateLevel";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createMoorerParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { MoorerParameterIDs::earlyPreset, 1 }, "Early Taps",
        juce::StringArray { "Concert Hall (Moorer 1979)", "Medium Chamber",
                            "Small Studio Room" }, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { MoorerParameterIDs::earlyScale, 1 }, "Early Size",
        juce::NormalisableRange<float> (0.5f, 1.5f, 0.01f), 1.0f));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { MoorerParameterIDs::combPreset, 1 }, "Comb Delays",
        juce::StringArray { "Moorer Classic (50-78 ms)", "Tight Ensemble (30-48 ms)",
                            "Cathedral Span (65-95 ms)" }, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { MoorerParameterIDs::combScale, 1 }, "Comb Size",
        juce::NormalisableRange<float> (0.5f, 1.5f, 0.01f), 1.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { MoorerParameterIDs::combDecay, 1 }, "Decay (T60)",
        juce::NormalisableRange<float> (0.2f, 6.0f, 0.01f, 0.5f), 1.8f,
        juce::AudioParameterFloatAttributes().withLabel ("s")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { MoorerParameterIDs::dampingFreq, 1 }, "Room Damping",
        juce::NormalisableRange<float> (1000.0f, 16000.0f, 1.0f, 0.4f), 5500.0f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { MoorerParameterIDs::allpassGain, 1 }, "Diffusion",
        juce::NormalisableRange<float> (0.0f, 0.85f, 0.01f), 0.7f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { MoorerParameterIDs::dryLevel, 1 }, "Dry",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.8f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { MoorerParameterIDs::earlyLevel, 1 }, "Early",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.45f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { MoorerParameterIDs::lateLevel, 1 }, "Late",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.4f));

    return layout;
}
