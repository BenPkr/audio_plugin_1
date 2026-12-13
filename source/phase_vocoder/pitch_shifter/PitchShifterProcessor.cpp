#include "PitchShifterProcessor.h"

#include "PitchShifterEditor.h"

#include <algorithm>

class PitchShifterAudioProcessor::Engine final : public pv::dsp::RealtimeSTFT
{
public:
    void prepare (int fftSize, int channels)
    {
        const auto hop = fftSize / 8;
        RealtimeSTFT::prepare (fftSize, hop, channels);
        shifter.prepare (fftSize, hop, channels);
    }

    void processBins (std::complex<float>* bins, int fftSize, int channel) noexcept override
    {
        shifter.processBins (bins, fftSize, channel);
    }

    int getMaximumOutputFrameSize (int fftSize) const noexcept override
    {
        return fftSize * 4;
    }

    int processTimeDomainFrame (const float* input, float* output,
                                int outputCapacity, int channel) noexcept override
    {
        juce::ignoreUnused (channel);
        auto outputLength = 0;
        return shifter.resampleGrain (input, output, outputCapacity, outputLength)
             ? outputLength
             : 0;
    }

    pv::dsp::PitchShifter shifter;
};

PitchShifterAudioProcessor::PitchShifterAudioProcessor()
    : PhaseVocoderProcessorBase (
          BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true),
          "PitchShifterState", createPitchShifterParameterLayout(), "Pitch Shifter")
{
}

PitchShifterAudioProcessor::~PitchShifterAudioProcessor() = default;

void PitchShifterAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (sampleRate, samplesPerBlock);
    constexpr std::array<int, 3> sizes { 1024, 2048, 4096 };
    for (std::size_t index = 0; index < engines.size(); ++index)
    {
        engines[index] = std::make_unique<Engine>();
        engines[index]->prepare (sizes[index], getTotalNumOutputChannels());
        attachSpectrumFeed (*engines[index]);
    }
    prepareMixBuffers (4096, getTotalNumOutputChannels());
    activeEngine = -1;
}

void PitchShifterAudioProcessor::releaseResources()
{
    for (auto& engine : engines)
        if (engine != nullptr)
            engine->reset();
    resetMixBuffers();
    activeEngine = -1;
}

bool PitchShifterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    return input == layouts.getMainOutputChannelSet()
        && (input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo());
}

void PitchShifterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;
    const auto selected = std::clamp (static_cast<int> (std::lround (
                                         getParameterValue (PitchShifterParameterIDs::windowSize))),
                                     0, static_cast<int> (engines.size()) - 1);
    auto& engine = *engines[static_cast<std::size_t> (selected)];
    if (selected != activeEngine)
    {
        engine.reset();
        resetMixBuffers();
        activeEngine = selected;
    }

    engine.shifter.setPitchShift (getParameterValue (PitchShifterParameterIDs::semitones),
                                  getParameterValue (PitchShifterParameterIDs::cents));
    engine.shifter.setPeakLocked (getParameterValue (PitchShifterParameterIDs::phaseLock) >= 0.5f);
    const auto wetMix = getParameterValue (PitchShifterParameterIDs::mix) * 0.01f;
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

juce::AudioProcessorEditor* PitchShifterAudioProcessor::createEditor()
{
    return new PitchShifterAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PitchShifterAudioProcessor();
}
