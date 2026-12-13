#pragma once

#include <atomic>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "modules/phase_vocoder_core/phase_vocoder_core.h"
#include "modules/phase_vocoder_ui/phase_vocoder_ui.h"

class PhaseVocoderProcessorBase : public juce::AudioProcessor
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    PhaseVocoderProcessorBase (BusesProperties buses,
                               const juce::String& stateType,
                               APVTS::ParameterLayout layout,
                               const juce::String& displayName);

    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;
    const juce::String getName() const override { return displayName; }
    void getStateInformation (juce::MemoryBlock& destination) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    float processMixedSample (float input, float wet, float mix, int channel,
                              int wetLatencySamples) noexcept;
    float getParameterValue (const char* parameterID) const noexcept;
    void prepareMixBuffers (int latencySamples, int numChannels);
    void resetMixBuffers() noexcept;
    void attachSpectrumFeed (pv::dsp::RealtimeSTFT& engine) noexcept;

    APVTS apvts;
    pv::gui::SpectralFifo spectrumFifo { 4097, 16 };

private:
    static void forwardSpectrum (void* context,
                                 const std::complex<float>* input,
                                 const std::complex<float>* output,
                                 int fftSize,
                                 int channel) noexcept;

    juce::String displayName;
    int mixLatency = 0;
    std::size_t mixBufferSize = 1;
    std::vector<std::vector<float>> dryDelay;
    std::vector<std::vector<float>> wetDelay;
    std::vector<std::size_t> writePositions;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhaseVocoderProcessorBase)
};
