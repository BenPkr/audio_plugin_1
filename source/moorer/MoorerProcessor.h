#pragma once

#include "MoorerParameters.h"
#include <moorer_reverb.h>
#include <juce_audio_processors/juce_audio_processors.h>

class MoorerAudioProcessor final : public juce::AudioProcessor
{
public:
    MoorerAudioProcessor();
    ~MoorerAudioProcessor() override = default;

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
    moorer::MoorerReverb reverb;
    std::atomic<float>* earlyPresetParam { nullptr };
    std::atomic<float>* earlyScaleParam { nullptr };
    std::atomic<float>* combPresetParam { nullptr };
    std::atomic<float>* combScaleParam { nullptr };
    std::atomic<float>* combDecayParam { nullptr };
    std::atomic<float>* dampingFreqParam { nullptr };
    std::atomic<float>* allpassGainParam { nullptr };
    std::atomic<float>* dryLevelParam { nullptr };
    std::atomic<float>* earlyLevelParam { nullptr };
    std::atomic<float>* lateLevelParam { nullptr };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MoorerAudioProcessor)
};
