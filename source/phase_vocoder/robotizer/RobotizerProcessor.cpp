#include "RobotizerProcessor.h"

#include "RobotizerEditor.h"

#include <algorithm>

RobotizerAudioProcessor::RobotizerAudioProcessor()
    : PhaseVocoderProcessorBase (
          BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true),
          "RobotizerState", createRobotizerParameterLayout(), "Robotizer")
{
}

RobotizerAudioProcessor::~RobotizerAudioProcessor() = default;

void RobotizerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (samplesPerBlock);
    constexpr std::array<int, 3> sizes { 256, 512, 1024 };
    for (std::size_t index = 0; index < engines.size(); ++index)
    {
        engines[index] = std::make_unique<pv::dsp::Robotizer>();
        engines[index]->prepare (sizes[index], sampleRate, getTotalNumOutputChannels());
        attachSpectrumFeed (*engines[index]);
    }
    prepareMixBuffers (1024, getTotalNumOutputChannels());
    activeEngine = -1;
}

void RobotizerAudioProcessor::releaseResources()
{
    for (auto& engine : engines)
        if (engine != nullptr)
            engine->reset();
    resetMixBuffers();
    activeEngine = -1;
}

bool RobotizerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    return input == layouts.getMainOutputChannelSet()
        && (input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo());
}

void RobotizerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                             juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const auto selected = std::clamp (static_cast<int> (std::lround (
                                         getParameterValue (RobotizerParameterIDs::windowSize))),
                                     0, static_cast<int> (engines.size()) - 1);
    auto& engine = *engines[static_cast<std::size_t> (selected)];
    if (selected != activeEngine)
    {
        engine.reset();
        resetMixBuffers();
        activeEngine = selected;
    }

    engine.setRobotFrequency (getParameterValue (RobotizerParameterIDs::robotFrequency));
    engine.setMidiTracking (getParameterValue (RobotizerParameterIDs::midiTracking) >= 0.5f);
    for (const auto metadata : midiMessages)
    {
        const auto message = metadata.getMessage();
        if (message.isNoteOn())
            engine.setMidiNote (message.getNoteNumber(), true);
        else if (message.isNoteOff())
            engine.setMidiNote (message.getNoteNumber(), false);
    }

    const auto wetMix = getParameterValue (RobotizerParameterIDs::mix) * 0.01f;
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
    midiMessages.clear();
}

juce::AudioProcessorEditor* RobotizerAudioProcessor::createEditor()
{
    return new RobotizerAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RobotizerAudioProcessor();
}
