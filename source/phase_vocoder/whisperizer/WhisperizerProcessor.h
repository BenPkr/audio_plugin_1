#pragma once

#include "../PhaseVocoderProcessorBase.h"
#include "WhisperizerParameters.h"

#include <array>
#include <memory>

class WhisperizerAudioProcessor final : public PhaseVocoderProcessorBase
{
public:
    WhisperizerAudioProcessor();
    ~WhisperizerAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;
    juce::AudioProcessorEditor* createEditor() override;

private:
    std::array<std::unique_ptr<pv::dsp::Whisperizer>, 4> engines;
    int activeEngine = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WhisperizerAudioProcessor)
};
