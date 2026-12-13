#pragma once

#include "../PhaseVocoderProcessorBase.h"
#include "TimeStretcherParameters.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <memory>
#include <vector>

class TimeStretcherAudioProcessor final : public PhaseVocoderProcessorBase
{
public:
    TimeStretcherAudioProcessor();
    ~TimeStretcherAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;
    juce::AudioProcessorEditor* createEditor() override;

    bool loadAudioFile (const juce::File& file, juce::String& errorMessage);

private:
    class StreamingEngine;
    struct LoadedAudio
    {
        juce::AudioBuffer<float> samples;
        double sampleRate = 44100.0;
    };

    std::unique_ptr<StreamingEngine> engine;
    juce::AudioFormatManager formatManager;
    std::vector<std::unique_ptr<LoadedAudio>> loadedAudio;
    std::atomic<const LoadedAudio*> currentFile { nullptr };

    juce::AudioBuffer<float> captureBuffer;
    int captureCapacity = 0;
    int captureWritePosition = 0;
    int capturedSamples = 0;
    double captureReadPosition = 0.0;
    double fileReadPosition = 0.0;
    const LoadedAudio* activeFile = nullptr;
    float previousScrubPosition = -1.0f;
    bool wasFrozen = false;
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimeStretcherAudioProcessor)
};
