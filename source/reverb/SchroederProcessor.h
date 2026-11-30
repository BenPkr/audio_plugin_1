#pragma once

#include "ReverbParameters.h"
#include <schroeder_reverb.h>
#include <juce_audio_processors/juce_audio_processors.h>

class SchroederAudioProcessor final : public juce::AudioProcessor
{
public:
    SchroederAudioProcessor();
    ~SchroederAudioProcessor() override = default;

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

    juce::AudioProcessorValueTreeState apvts;

private:
    schroeder::SchroederReverb reverb;
    std::atomic<float>* combPresetParam { nullptr };
    std::atomic<float>* combScaleParam { nullptr };
    std::atomic<float>* combDecayParam { nullptr };
    std::atomic<float>* allpassPresetParam { nullptr };
    std::atomic<float>* allpassScaleParam { nullptr };
    std::atomic<float>* allpassGainParam { nullptr };
    std::atomic<float>* dryWetParam { nullptr };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SchroederAudioProcessor)
};
