#include "ConvolutionProcessor.h"
#include "ConvolutionEditor.h"

ConvolutionAudioProcessor::ConvolutionAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ConvolutionParameters", createConvolutionParameterLayout())
{
    roomPresetParam = apvts.getRawParameterValue (ConvolutionParameterIDs::roomPreset);
    predelayParam = apvts.getRawParameterValue (ConvolutionParameterIDs::predelayMs);
    irLengthParam = apvts.getRawParameterValue (ConvolutionParameterIDs::irLength);
    reverseParam = apvts.getRawParameterValue (ConvolutionParameterIDs::reverseIR);
    dampingParam = apvts.getRawParameterValue (ConvolutionParameterIDs::dampingFreq);
    dryWetParam = apvts.getRawParameterValue (ConvolutionParameterIDs::dryWet);
}

void ConvolutionAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    reverb.prepare (sampleRate, samplesPerBlock, getTotalNumOutputChannels(),
                    static_cast<int> (roomPresetParam->load()),
                    irLengthParam->load(), reverseParam->load() >= 0.5f);
    setLatencySamples (reverb.getLatencySamples());
}

void ConvolutionAudioProcessor::releaseResources()
{
    reverb.reset();
}

bool ConvolutionAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    return input == output && (input == juce::AudioChannelSet::mono()
                            || input == juce::AudioChannelSet::stereo());
}

void ConvolutionAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;
    reverb.processBlock (buffer,
                         static_cast<int> (roomPresetParam->load()),
                         predelayParam->load(),
                         irLengthParam->load(),
                         reverseParam->load() >= 0.5f,
                         dampingParam->load(),
                         dryWetParam->load());
}

juce::AudioProcessorEditor* ConvolutionAudioProcessor::createEditor()
{
    return new ConvolutionAudioProcessorEditor (*this);
}

bool ConvolutionAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String ConvolutionAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool ConvolutionAudioProcessor::acceptsMidi() const
{
    return false;
}

bool ConvolutionAudioProcessor::producesMidi() const
{
    return false;
}

bool ConvolutionAudioProcessor::isMidiEffect() const
{
    return false;
}

double ConvolutionAudioProcessor::getTailLengthSeconds() const
{
    return 4.2 + 0.15;
}

int ConvolutionAudioProcessor::getNumPrograms()
{
    return 1;
}

int ConvolutionAudioProcessor::getCurrentProgram()
{
    return 0;
}

void ConvolutionAudioProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String ConvolutionAudioProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return {};
}

void ConvolutionAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

void ConvolutionAudioProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destination);
}

void ConvolutionAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

float ConvolutionAudioProcessor::getIrPreviewSample (size_t index) const noexcept
{
    return reverb.getPreviewSample (index);
}

size_t ConvolutionAudioProcessor::getIrPreviewLength() const noexcept
{
    return reverb.getPreviewLength();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ConvolutionAudioProcessor();
}
