#include "SchroederProcessor.h"
#include "SchroederEditor.h"

SchroederAudioProcessor::SchroederAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SchroederParameters", createSchroederParameterLayout())
{
    combPresetParam = apvts.getRawParameterValue (SchroederParameterIDs::combPreset);
    combScaleParam = apvts.getRawParameterValue (SchroederParameterIDs::combScale);
    combDecayParam = apvts.getRawParameterValue (SchroederParameterIDs::combDecay);
    allpassPresetParam = apvts.getRawParameterValue (SchroederParameterIDs::allpassPreset);
    allpassScaleParam = apvts.getRawParameterValue (SchroederParameterIDs::allpassScale);
    allpassGainParam = apvts.getRawParameterValue (SchroederParameterIDs::allpassGain);
    dryWetParam = apvts.getRawParameterValue (SchroederParameterIDs::dryWet);
}

void SchroederAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    reverb.prepare (sampleRate, samplesPerBlock, getTotalNumOutputChannels());
}

void SchroederAudioProcessor::releaseResources()
{
    reverb.reset();
}

bool SchroederAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    return input == output && (input == juce::AudioChannelSet::mono()
                            || input == juce::AudioChannelSet::stereo());
}

void SchroederAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                            juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;
    reverb.processBlock (buffer,
                         static_cast<int> (combPresetParam->load()),
                         combScaleParam->load(),
                         combDecayParam->load(),
                         static_cast<int> (allpassPresetParam->load()),
                         allpassScaleParam->load(),
                         allpassGainParam->load(),
                         dryWetParam->load());
}

juce::AudioProcessorEditor* SchroederAudioProcessor::createEditor()
{
    return new SchroederAudioProcessorEditor (*this);
}

bool SchroederAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String SchroederAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool SchroederAudioProcessor::acceptsMidi() const
{
    return false;
}

bool SchroederAudioProcessor::producesMidi() const
{
    return false;
}

bool SchroederAudioProcessor::isMidiEffect() const
{
    return false;
}

double SchroederAudioProcessor::getTailLengthSeconds() const
{
    const auto* decay = apvts.getRawParameterValue (SchroederParameterIDs::combDecay);
    return decay != nullptr ? decay->load() : 1.5;
}

int SchroederAudioProcessor::getNumPrograms()
{
    return 1;
}

int SchroederAudioProcessor::getCurrentProgram()
{
    return 0;
}

void SchroederAudioProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String SchroederAudioProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return {};
}

void SchroederAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

void SchroederAudioProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destination);
}

void SchroederAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SchroederAudioProcessor();
}
