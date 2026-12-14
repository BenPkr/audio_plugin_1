#pragma once

#include "../PhaseVocoderProcessorBase.h"
#include "TimeStretcherParameters.h"

#include <atomic>
#include <memory>
#include <vector>

struct TimeStretcherAudioAsset
{
    juce::AudioBuffer<float> samples;
    double sampleRate = 0.0;
};

class TimeStretcherAudioProcessor final : public PhaseVocoderProcessorBase
{
public:
    TimeStretcherAudioProcessor();
    ~TimeStretcherAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer,
                       juce::MidiBuffer& midiMessages) override;
    juce::AudioProcessorEditor* createEditor() override;

    void setAuditionAsset (std::shared_ptr<const TimeStretcherAudioAsset> asset);
    void startAudition() noexcept;
    void stopAudition() noexcept;
    bool isAuditioning() const noexcept
    {
        return auditioning.load (std::memory_order_acquire);
    }

private:
    std::vector<std::shared_ptr<const TimeStretcherAudioAsset>> retainedAssets;
    std::atomic<const TimeStretcherAudioAsset*> auditionAsset { nullptr };
    std::atomic<int> activeAudioReaders { 0 };
    std::atomic<bool> auditioning { false };
    std::atomic<double> playbackPosition { 0.0 };
    std::atomic<unsigned int> playbackGeneration { 0 };
    unsigned int lastPlaybackGeneration = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimeStretcherAudioProcessor)
};
