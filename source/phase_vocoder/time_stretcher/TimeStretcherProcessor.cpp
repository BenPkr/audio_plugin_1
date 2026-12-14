#include "TimeStretcherProcessor.h"

#include "TimeStretcherEditor.h"

#include <algorithm>

TimeStretcherAudioProcessor::TimeStretcherAudioProcessor()
    : PhaseVocoderProcessorBase (
          BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true),
          "TimeStretcherState",
          createTimeStretcherParameterLayout(),
          "Phase Vocoder Time Stretcher")
{
}

void TimeStretcherAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (sampleRate, samplesPerBlock);
    stopAudition();
}

void TimeStretcherAudioProcessor::releaseResources()
{
    stopAudition();
}

bool TimeStretcherAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    return input == layouts.getMainOutputChannelSet()
        && (input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo());
}

void TimeStretcherAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    if (! auditioning.load (std::memory_order_acquire))
        return;

    activeAudioReaders.fetch_add (1, std::memory_order_seq_cst);
    struct AudioReaderGuard
    {
        std::atomic<int>& readers;
        ~AudioReaderGuard()
        {
            readers.fetch_sub (1, std::memory_order_seq_cst);
        }
    } readerGuard { activeAudioReaders };

    const auto* asset = auditionAsset.load (std::memory_order_seq_cst);
    if (asset == nullptr || asset->samples.getNumSamples() <= 0
        || asset->sampleRate <= 0.0 || getSampleRate() <= 0.0)
    {
        auditioning.store (false, std::memory_order_release);
        return;
    }

    const auto generation = playbackGeneration.load (std::memory_order_acquire);
    auto position = generation == lastPlaybackGeneration
                  ? playbackPosition.load (std::memory_order_relaxed)
                  : 0.0;
    lastPlaybackGeneration = generation;
    const auto step = asset->sampleRate / getSampleRate();
    buffer.clear();

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        if (position >= asset->samples.getNumSamples())
        {
            auditioning.store (false, std::memory_order_release);
            break;
        }

        const auto first = static_cast<int> (position);
        const auto second = std::min (first + 1, asset->samples.getNumSamples() - 1);
        const auto fraction = static_cast<float> (position - first);
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            const auto sourceChannel = std::min (
                channel, asset->samples.getNumChannels() - 1);
            const auto value =
                asset->samples.getSample (sourceChannel, first) * (1.0f - fraction)
                + asset->samples.getSample (sourceChannel, second) * fraction;
            buffer.setSample (channel, sample, value);
        }
        position += step;
    }

    playbackPosition.store (position, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* TimeStretcherAudioProcessor::createEditor()
{
    return new TimeStretcherAudioProcessorEditor (*this);
}

void TimeStretcherAudioProcessor::setAuditionAsset (
    std::shared_ptr<const TimeStretcherAudioAsset> asset)
{
    const auto* nextAsset = asset.get();
    if (asset != nullptr)
    {
        if (retainedAssets.empty() || retainedAssets.back().get() != asset.get())
            retainedAssets.push_back (asset);
    }
    auditionAsset.store (nextAsset, std::memory_order_seq_cst);
    stopAudition();

    if (activeAudioReaders.load (std::memory_order_seq_cst) == 0)
        retainedAssets.erase (
            std::remove_if (retainedAssets.begin(), retainedAssets.end(),
                            [nextAsset] (const auto& retained)
                            {
                                return retained.get() != nextAsset;
                            }),
            retainedAssets.end());
}

void TimeStretcherAudioProcessor::startAudition() noexcept
{
    playbackPosition.store (0.0, std::memory_order_relaxed);
    playbackGeneration.fetch_add (1, std::memory_order_release);
    auditioning.store (true, std::memory_order_release);
}

void TimeStretcherAudioProcessor::stopAudition() noexcept
{
    auditioning.store (false, std::memory_order_release);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TimeStretcherAudioProcessor();
}
