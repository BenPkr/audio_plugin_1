#include "SpectralDenoiserProcessor.h"

#include "SpectralDenoiserEditor.h"

#include <algorithm>

SpectralDenoiserAudioProcessor::SpectralDenoiserAudioProcessor()
    : PhaseVocoderProcessorBase (
          BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true),
          "SpectralDenoiserState", createSpectralDenoiserParameterLayout(), "Spectral Denoiser")
{
}

SpectralDenoiserAudioProcessor::~SpectralDenoiserAudioProcessor() = default;

void SpectralDenoiserAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (sampleRate, samplesPerBlock);
    constexpr std::array<int, 2> sizes { 2048, 4096 };
    for (std::size_t index = 0; index < engines.size(); ++index)
    {
        engines[index] = std::make_unique<pv::dsp::SpectralDenoiser>();
        engines[index]->prepare (sizes[index], sizes[index] / 4, getTotalNumOutputChannels());
        attachSpectrumFeed (*engines[index]);
    }
    prepareMixBuffers (4096, getTotalNumOutputChannels());
    activeEngine = -1;
}

void SpectralDenoiserAudioProcessor::releaseResources()
{
    for (auto& engine : engines)
        if (engine != nullptr)
            engine->reset();
    resetMixBuffers();
    activeEngine = -1;
}

bool SpectralDenoiserAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    return input == layouts.getMainOutputChannelSet()
        && (input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo());
}

void SpectralDenoiserAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                    juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;
    const auto selected = std::clamp (static_cast<int> (std::lround (
                                         getParameterValue (SpectralDenoiserParameterIDs::windowSize))),
                                     0, static_cast<int> (engines.size()) - 1);
    auto& engine = *engines[static_cast<std::size_t> (selected)];
    if (selected != activeEngine)
    {
        engine.reset();
        resetMixBuffers();
        activeEngine = selected;
    }

    engine.setThresholdDb (getParameterValue (SpectralDenoiserParameterIDs::threshold));
    engine.setReduction (getParameterValue (SpectralDenoiserParameterIDs::reduction));
    engine.setCurveType (getParameterValue (SpectralDenoiserParameterIDs::curveType) >= 0.5f
                           ? pv::dsp::SpectralDenoiser::CurveType::hardFloor
                           : pv::dsp::SpectralDenoiser::CurveType::smoothKnee);
    engine.setLearnNoise (getParameterValue (SpectralDenoiserParameterIDs::learnNoise) >= 0.5f);
    for (int channel = 0; channel < getTotalNumOutputChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto input = samples[sample];
            const auto wet = engine.processSample (input, channel);
            samples[sample] = processMixedSample (input, wet, 1.0f, channel,
                                                    engine.getFFTSize());
        }
    }
}

juce::AudioProcessorEditor* SpectralDenoiserAudioProcessor::createEditor()
{
    return new SpectralDenoiserAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SpectralDenoiserAudioProcessor();
}
