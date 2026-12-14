#pragma once

#include "../PhaseVocoderProcessorBase.h"
#include "SpectralDenoiserParameters.h"

#include <array>
#include <memory>

class SpectralDenoiserAudioProcessor final : public PhaseVocoderProcessorBase
{
public:
    SpectralDenoiserAudioProcessor();
    ~SpectralDenoiserAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;
    juce::AudioProcessorEditor* createEditor() override;

private:
    std::array<std::unique_ptr<pv::dsp::SpectralDenoiser>, 2> engines;
    int activeEngine = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectralDenoiserAudioProcessor)
};
