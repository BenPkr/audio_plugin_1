#pragma once

#include "../PhaseVocoderProcessorBase.h"
#include "SpectralMutatorParameters.h"

#include <memory>

class SpectralMutatorAudioProcessor final : public PhaseVocoderProcessorBase
{
public:
    SpectralMutatorAudioProcessor();
    ~SpectralMutatorAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;
    juce::AudioProcessorEditor* createEditor() override;

private:
    class SidechainEngine;
    class MainEngine;
    std::unique_ptr<SidechainEngine> sidechainEngine;
    std::unique_ptr<MainEngine> mainEngine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectralMutatorAudioProcessor)
};
