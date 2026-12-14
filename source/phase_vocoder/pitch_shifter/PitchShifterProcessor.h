#pragma once

#include "../PhaseVocoderProcessorBase.h"
#include "PitchShifterParameters.h"

#include <array>
#include <memory>

class PitchShifterAudioProcessor final : public PhaseVocoderProcessorBase
{
public:
    PitchShifterAudioProcessor();
    ~PitchShifterAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;
    juce::AudioProcessorEditor* createEditor() override;

private:
    class Engine;
    std::array<std::unique_ptr<Engine>, 3> engines;
    int activeEngine = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchShifterAudioProcessor)
};
