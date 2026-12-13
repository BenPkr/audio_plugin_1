#include "WhisperizerProcessor.h"

#include "WhisperizerEditor.h"

#include <algorithm>

WhisperizerAudioProcessor::WhisperizerAudioProcessor()
    : PhaseVocoderProcessorBase (
          BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true),
          "WhisperizerState", createWhisperizerParameterLayout(), "Whisperizer")
{
}

WhisperizerAudioProcessor::~WhisperizerAudioProcessor() = default;

void WhisperizerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (samplesPerBlock);
    constexpr std::array<int, 4> sizes { 64, 128, 256, 512 };
    for (std::size_t index = 0; index < engines.size(); ++index)
    {
        engines[index] = std::make_unique<pv::dsp::Whisperizer>();
        engines[index]->prepare (sizes[index], sizes[index] / 4, sampleRate,
                                 getTotalNumOutputChannels(),
                                 0x6d2b79f5u + static_cast<std::uint32_t> (index));
        attachSpectrumFeed (*engines[index]);
    }
    prepareMixBuffers (512, getTotalNumOutputChannels());
    activeEngine = -1;
}

void WhisperizerAudioProcessor::releaseResources()
{
    for (auto& engine : engines)
        if (engine != nullptr)
            engine->reset();
    resetMixBuffers();
    activeEngine = -1;
}

bool WhisperizerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    return input == layouts.getMainOutputChannelSet()
        && (input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo());
}

void WhisperizerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                               juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;
    const auto selected = std::clamp (static_cast<int> (std::lround (
                                         getParameterValue (WhisperizerParameterIDs::windowSize))),
                                     0, static_cast<int> (engines.size()) - 1);
    auto& engine = *engines[static_cast<std::size_t> (selected)];
    if (selected != activeEngine)
    {
        engine.reset();
        resetMixBuffers();
        activeEngine = selected;
    }

    const auto selectedMode = std::clamp (static_cast<int> (std::lround (
                                              getParameterValue (WhisperizerParameterIDs::mode))), 0, 2);
    engine.setMode (static_cast<pv::dsp::Whisperizer::Mode> (selectedMode));
    engine.setBreathiness (getParameterValue (WhisperizerParameterIDs::breathiness));
    engine.setHighPassFrequency (getParameterValue (WhisperizerParameterIDs::highPassHz));
    const auto wetMix = getParameterValue (WhisperizerParameterIDs::mix) * 0.01f;
    for (int channel = 0; channel < getTotalNumOutputChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto input = samples[sample];
            const auto wet = engine.processSample (input, channel);
            samples[sample] = processMixedSample (input, wet, wetMix, channel,
                                                    engine.getFFTSize());
        }
    }
}

juce::AudioProcessorEditor* WhisperizerAudioProcessor::createEditor()
{
    return new WhisperizerAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WhisperizerAudioProcessor();
}
