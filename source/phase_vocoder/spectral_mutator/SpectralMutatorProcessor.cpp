#include "SpectralMutatorProcessor.h"

#include "SpectralMutatorEditor.h"

#include <algorithm>

class SpectralMutatorAudioProcessor::SidechainEngine final : public pv::dsp::RealtimeSTFT
{
public:
    void prepare (int fftSize, int channels)
    {
        RealtimeSTFT::prepare (fftSize, fftSize / 4, channels);
        spectra.assign (static_cast<std::size_t> (channels),
                        std::vector<std::complex<float>> (static_cast<std::size_t> (fftSize)));
    }

    const std::complex<float>* getSpectrum (int channel) const noexcept
    {
        if (channel < 0 || static_cast<std::size_t> (channel) >= spectra.size())
            return nullptr;
        return spectra[static_cast<std::size_t> (channel)].data();
    }

protected:
    void processBins (std::complex<float>* bins, int fftSize, int channel) noexcept override
    {
        if (bins != nullptr && channel >= 0 && static_cast<std::size_t> (channel) < spectra.size())
            std::copy_n (bins, fftSize, spectra[static_cast<std::size_t> (channel)].data());
    }

private:
    std::vector<std::vector<std::complex<float>>> spectra;
};

class SpectralMutatorAudioProcessor::MainEngine final : public pv::dsp::RealtimeSTFT
{
public:
    void prepare (int fftSize, int channels, SidechainEngine& sidechain,
                  pv::gui::SpectralFifo& fifo)
    {
        RealtimeSTFT::prepare (fftSize, fftSize / 4, channels);
        mutator.prepare (fftSize);
        sidechainSource = &sidechain;
        spectrumFifo = &fifo;
        originalBins.resize (static_cast<std::size_t> (fftSize));
    }

    pv::dsp::SpectralMutator mutator;

protected:
    void processBins (std::complex<float>* bins, int fftSize, int channel) noexcept override
    {
        if (bins == nullptr || sidechainSource == nullptr)
            return;

        std::copy_n (bins, fftSize, originalBins.data());
        const auto* sidechainBins = sidechainSource->getSpectrum (channel);
        mutator.processBins (bins, sidechainBins, fftSize);
        if (channel == 0 && spectrumFifo != nullptr)
            spectrumFifo->push (originalBins.data(), sidechainBins, fftSize / 2 + 1);
    }

private:
    SidechainEngine* sidechainSource = nullptr;
    pv::gui::SpectralFifo* spectrumFifo = nullptr;
    std::vector<std::complex<float>> originalBins;
};

SpectralMutatorAudioProcessor::SpectralMutatorAudioProcessor()
    : PhaseVocoderProcessorBase (
          BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                           .withInput ("Sidechain", juce::AudioChannelSet::stereo(), true)
                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true),
          "SpectralMutatorState", createSpectralMutatorParameterLayout(), "Spectral Mutator")
{
}

SpectralMutatorAudioProcessor::~SpectralMutatorAudioProcessor() = default;

void SpectralMutatorAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (sampleRate, samplesPerBlock);
    sidechainEngine = std::make_unique<SidechainEngine>();
    mainEngine = std::make_unique<MainEngine>();
    sidechainEngine->prepare (2048, getTotalNumOutputChannels());
    mainEngine->prepare (2048, getTotalNumOutputChannels(), *sidechainEngine, spectrumFifo);
    prepareMixBuffers (2048, getTotalNumOutputChannels());
}

void SpectralMutatorAudioProcessor::releaseResources()
{
    if (sidechainEngine != nullptr)
        sidechainEngine->reset();
    if (mainEngine != nullptr)
        mainEngine->reset();
    resetMixBuffers();
}

bool SpectralMutatorAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto main = layouts.getMainInputChannelSet();
    const auto sidechain = layouts.getChannelSet (true, 1);
    const auto validSidechain = sidechain.isDisabled()
                             || sidechain == juce::AudioChannelSet::mono()
                             || sidechain == juce::AudioChannelSet::stereo();
    return main == layouts.getMainOutputChannelSet() && validSidechain
        && (main == juce::AudioChannelSet::mono() || main == juce::AudioChannelSet::stereo());
}

void SpectralMutatorAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                   juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;
    auto mainInput = getBusBuffer (buffer, true, 0);
    auto mainOutput = getBusBuffer (buffer, false, 0);
    auto sidechain = getBusBuffer (buffer, true, 1);

    mainEngine->mutator.setMagnitudeMode (static_cast<pv::dsp::SpectralMutator::MagnitudeMode> (
        std::clamp (static_cast<int> (std::lround (
                        getParameterValue (SpectralMutatorParameterIDs::magnitudeMode))), 0, 3)));
    mainEngine->mutator.setMagnitudeMorph (
        getParameterValue (SpectralMutatorParameterIDs::magnitudeMorph));
    mainEngine->mutator.setPhaseMode (static_cast<pv::dsp::SpectralMutator::PhaseMode> (
        std::clamp (static_cast<int> (std::lround (
                        getParameterValue (SpectralMutatorParameterIDs::phaseMode))), 0, 3)));
    mainEngine->mutator.setPhaseMorph (
        getParameterValue (SpectralMutatorParameterIDs::phaseMorph));
    mainEngine->mutator.setMaskThresholdDb (
        getParameterValue (SpectralMutatorParameterIDs::maskThreshold));

    const auto wetMix = getParameterValue (SpectralMutatorParameterIDs::mix) * 0.01f;
    const auto channels = std::min (mainInput.getNumChannels(), mainOutput.getNumChannels());
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        for (int channel = 0; channel < channels; ++channel)
        {
            const auto sidechainChannel = sidechain.getNumChannels() == 1
                                        ? 0
                                        : std::min (channel, sidechain.getNumChannels() - 1);
            const auto sidechainSample = sidechain.getNumChannels() > 0
                                       ? sidechain.getSample (sidechainChannel, sample)
                                       : 0.0f;
            sidechainEngine->processSample (sidechainSample, channel);

            const auto input = mainInput.getSample (channel, sample);
            const auto wet = mainEngine->processSample (input, channel);
            mainOutput.setSample (channel, sample,
                processMixedSample (input, wet, wetMix, channel, mainEngine->getFFTSize()));
        }
    }
}

juce::AudioProcessorEditor* SpectralMutatorAudioProcessor::createEditor()
{
    return new SpectralMutatorAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SpectralMutatorAudioProcessor();
}
