#pragma once

#include "ConvolutionParameters.h"
#include <convolution_reverb.h>
#include <juce_audio_processors/juce_audio_processors.h>

class ConvolutionAudioProcessor final : public juce::AudioProcessor
{
public:
    ConvolutionAudioProcessor();
    ~ConvolutionAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;
    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;
    void getStateInformation (juce::MemoryBlock& destination) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    float getIrPreviewSample (size_t index) const noexcept;
    size_t getIrPreviewLength() const noexcept;

    juce::AudioProcessorValueTreeState apvts;

private:
    conv_reverb::ConvolutionReverb reverb;
    std::atomic<float>* roomPresetParam { nullptr };
    std::atomic<float>* predelayParam { nullptr };
    std::atomic<float>* irLengthParam { nullptr };
    std::atomic<float>* reverseParam { nullptr };
    std::atomic<float>* dampingParam { nullptr };
    std::atomic<float>* dryWetParam { nullptr };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConvolutionAudioProcessor)
};
