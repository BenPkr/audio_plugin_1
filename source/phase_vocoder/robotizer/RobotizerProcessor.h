#pragma once

#include "../PhaseVocoderProcessorBase.h"
#include "RobotizerParameters.h"

#include <array>
#include <memory>

class RobotizerAudioProcessor final : public PhaseVocoderProcessorBase
{
public:
    RobotizerAudioProcessor();
    ~RobotizerAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return true; }

private:
    std::array<std::unique_ptr<pv::dsp::Robotizer>, 3> engines;
    int activeEngine = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RobotizerAudioProcessor)
};
