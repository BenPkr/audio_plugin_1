#include "MoorerProcessor.h"
#include "MoorerEditor.h"

MoorerAudioProcessor::MoorerAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MoorerParameters", createMoorerParameterLayout())
{
    earlyPresetParam = apvts.getRawParameterValue (MoorerParameterIDs::earlyPreset);
    earlyScaleParam = apvts.getRawParameterValue (MoorerParameterIDs::earlyScale);
    combPresetParam = apvts.getRawParameterValue (MoorerParameterIDs::combPreset);
    combScaleParam = apvts.getRawParameterValue (MoorerParameterIDs::combScale);
    combDecayParam = apvts.getRawParameterValue (MoorerParameterIDs::combDecay);
    dampingFreqParam = apvts.getRawParameterValue (MoorerParameterIDs::dampingFreq);
    allpassGainParam = apvts.getRawParameterValue (MoorerParameterIDs::allpassGain);
    dryLevelParam = apvts.getRawParameterValue (MoorerParameterIDs::dryLevel);
    earlyLevelParam = apvts.getRawParameterValue (MoorerParameterIDs::earlyLevel);
    lateLevelParam = apvts.getRawParameterValue (MoorerParameterIDs::lateLevel);
}

void MoorerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (samplesPerBlock);
    reverb.prepare (sampleRate, getTotalNumOutputChannels());
}

void MoorerAudioProcessor::releaseResources()
{
    reverb.reset();
}

bool MoorerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    return input == output && (input == juce::AudioChannelSet::mono()
                            || input == juce::AudioChannelSet::stereo());
}

void MoorerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                         juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;
    reverb.processBlock (buffer,
                         static_cast<int> (earlyPresetParam->load()),
                         earlyScaleParam->load(),
                         static_cast<int> (combPresetParam->load()),
                         combScaleParam->load(),
                         combDecayParam->load(),
                         dampingFreqParam->load(),
                         allpassGainParam->load(),
                         dryLevelParam->load(),
                         earlyLevelParam->load(),
                         lateLevelParam->load());
}

juce::AudioProcessorEditor* MoorerAudioProcessor::createEditor()
{
    return new MoorerAudioProcessorEditor (*this);
}

bool MoorerAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String MoorerAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool MoorerAudioProcessor::acceptsMidi() const
{
    return false;
}

bool MoorerAudioProcessor::producesMidi() const
{
    return false;
}

bool MoorerAudioProcessor::isMidiEffect() const
{
    return false;
}

double MoorerAudioProcessor::getTailLengthSeconds() const
{
    return combDecayParam != nullptr ? combDecayParam->load() : 1.8;
}

int MoorerAudioProcessor::getNumPrograms()
{
    return 1;
}

int MoorerAudioProcessor::getCurrentProgram()
{
    return 0;
}

void MoorerAudioProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String MoorerAudioProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return {};
}

void MoorerAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

void MoorerAudioProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destination);
}

void MoorerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MoorerAudioProcessor();
}
