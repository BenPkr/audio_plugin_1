#include "PhaseVocoderProcessorBase.h"

#include <algorithm>

PhaseVocoderProcessorBase::PhaseVocoderProcessorBase (
    BusesProperties buses,
    const juce::String& stateType,
    APVTS::ParameterLayout layout,
    const juce::String& name)
    : AudioProcessor (std::move (buses)),
      apvts (*this, nullptr, stateType, std::move (layout)),
      displayName (name)
{
}

void PhaseVocoderProcessorBase::prepareMixBuffers (int latencySamples, int numChannels)
{
    mixLatency = std::max (0, latencySamples);
    mixBufferSize = static_cast<std::size_t> (mixLatency + 1);
    const auto channelCount = static_cast<std::size_t> (std::max (0, numChannels));
    dryDelay.assign (channelCount, std::vector<float> (mixBufferSize, 0.0f));
    wetDelay.assign (channelCount, std::vector<float> (mixBufferSize, 0.0f));
    writePositions.assign (channelCount, 0);
    setLatencySamples (mixLatency);
}

void PhaseVocoderProcessorBase::resetMixBuffers() noexcept
{
    for (auto& channel : dryDelay)
        std::fill (channel.begin(), channel.end(), 0.0f);
    for (auto& channel : wetDelay)
        std::fill (channel.begin(), channel.end(), 0.0f);
    std::fill (writePositions.begin(), writePositions.end(), 0);
}

float PhaseVocoderProcessorBase::processMixedSample (float input,
                                                      float wet,
                                                      float mix,
                                                      int channel,
                                                      int wetLatencySamples) noexcept
{
    if (channel < 0 || static_cast<std::size_t> (channel) >= dryDelay.size())
        return wet;

    const auto index = static_cast<std::size_t> (channel);
    auto& position = writePositions[index];
    auto& dry = dryDelay[index];
    auto& wetBuffer = wetDelay[index];
    const auto delayedDry = dry[position];
    dry[position] = input;

    const auto extraWetDelay = std::clamp (mixLatency - wetLatencySamples, 0, mixLatency);
    wetBuffer[position] = wet;
    const auto wetRead = (position + mixBufferSize - static_cast<std::size_t> (extraWetDelay))
                       % mixBufferSize;
    const auto delayedWet = wetBuffer[wetRead];
    position = (position + 1) % mixBufferSize;

    const auto wetAmount = std::clamp (mix, 0.0f, 1.0f);
    return delayedDry * (1.0f - wetAmount) + delayedWet * wetAmount;
}

float PhaseVocoderProcessorBase::getParameterValue (const char* parameterID) const noexcept
{
    const auto* value = apvts.getRawParameterValue (parameterID);
    return value != nullptr ? value->load (std::memory_order_relaxed) : 0.0f;
}

void PhaseVocoderProcessorBase::attachSpectrumFeed (pv::dsp::RealtimeSTFT& engine) noexcept
{
    engine.setSpectrumCallback (&spectrumFifo, forwardSpectrum);
}

void PhaseVocoderProcessorBase::forwardSpectrum (void* context,
                                                  const std::complex<float>* input,
                                                  const std::complex<float>* output,
                                                  int fftSize,
                                                  int channel) noexcept
{
    if (channel == 0 && context != nullptr && input != nullptr && output != nullptr)
        static_cast<pv::gui::SpectralFifo*> (context)->push (input, output, fftSize / 2 + 1);
}

void PhaseVocoderProcessorBase::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String PhaseVocoderProcessorBase::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return {};
}

void PhaseVocoderProcessorBase::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

void PhaseVocoderProcessorBase::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destination);
}

void PhaseVocoderProcessorBase::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}
