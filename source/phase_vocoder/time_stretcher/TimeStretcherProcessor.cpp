#include "TimeStretcherProcessor.h"

#include "TimeStretcherEditor.h"

#include <algorithm>
#include <cmath>
#include <memory>

class TimeStretcherAudioProcessor::StreamingEngine final : public pv::dsp::RealtimeSTFT
{
public:
    void prepare (int fftSize, int channels)
    {
        const auto hop = fftSize / 8;
        RealtimeSTFT::prepare (fftSize, hop, channels);
        stretcher.prepare (fftSize, hop, channels);
        synthesisHop = hop;
    }

    void setStretchRatio (float ratio) noexcept
    {
        stretcher.setStretchRatio (ratio);
        setAnalysisHop (static_cast<float> (synthesisHop) / stretcher.getStretchRatio());
    }

    void setPeakLocked (bool enabled) noexcept
    {
        stretcher.setPeakLocked (enabled);
    }

protected:
    void processBins (std::complex<float>* bins, int fftSize, int channel) noexcept override
    {
        stretcher.processSpectrum (bins, fftSize, channel);
    }

private:
    pv::dsp::TimeStretcher stretcher;
    int synthesisHop = 0;
};

TimeStretcherAudioProcessor::TimeStretcherAudioProcessor()
    : PhaseVocoderProcessorBase (
          BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true),
          "TimeStretcherState", createTimeStretcherParameterLayout(), "Time Stretcher")
{
    formatManager.registerBasicFormats();
}

TimeStretcherAudioProcessor::~TimeStretcherAudioProcessor() = default;

void TimeStretcherAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (samplesPerBlock);
    currentSampleRate = sampleRate;
    engine = std::make_unique<StreamingEngine>();
    engine->prepare (4096, getTotalNumOutputChannels());
    attachSpectrumFeed (*engine);
    prepareMixBuffers (4096, getTotalNumOutputChannels());

    captureCapacity = std::max (4096, static_cast<int> (std::ceil (sampleRate * 30.0)));
    captureBuffer.setSize (getTotalNumOutputChannels(), captureCapacity, false, true, true);
    captureBuffer.clear();
    captureWritePosition = 0;
    capturedSamples = 0;
    captureReadPosition = 0.0;
    fileReadPosition = 0.0;
    activeFile = nullptr;
    previousScrubPosition = -1.0f;
    wasFrozen = false;
}

void TimeStretcherAudioProcessor::releaseResources()
{
    if (engine != nullptr)
        engine->reset();
    captureBuffer.clear();
    captureWritePosition = 0;
    capturedSamples = 0;
    resetMixBuffers();
}

bool TimeStretcherAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    return input == layouts.getMainOutputChannelSet()
        && (input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo());
}

void TimeStretcherAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                 juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;
    if (engine == nullptr || captureCapacity <= 0)
        return;

    const auto* file = currentFile.load (std::memory_order_acquire);
    if (file != activeFile)
    {
        activeFile = file;
        fileReadPosition = 0.0;
    }

    const auto isFrozen = getParameterValue (TimeStretcherParameterIDs::freeze) >= 0.5f;
    const auto scrub = getParameterValue (TimeStretcherParameterIDs::scrubPosition) * 0.01f;
    if (isFrozen && (! wasFrozen || std::abs (scrub - previousScrubPosition) > 1.0e-4f))
        captureReadPosition = scrub * static_cast<double> (std::max (1, capturedSamples));
    wasFrozen = isFrozen;
    previousScrubPosition = scrub;

    engine->setStretchRatio (getParameterValue (TimeStretcherParameterIDs::stretchRatio));
    engine->setPeakLocked (getParameterValue (TimeStretcherParameterIDs::phaseLock) >= 0.5f);
    const auto shouldCapture = getParameterValue (TimeStretcherParameterIDs::capture) >= 0.5f;
    auto audio = getBusBuffer (buffer, true, 0);
    auto output = getBusBuffer (buffer, false, 0);
    const auto channels = std::min (audio.getNumChannels(), output.getNumChannels());

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        if (shouldCapture)
        {
            for (int channel = 0; channel < channels; ++channel)
                captureBuffer.setSample (channel, captureWritePosition,
                                         audio.getSample (channel, sample));
            captureWritePosition = (captureWritePosition + 1) % captureCapacity;
            capturedSamples = std::min (capturedSamples + 1, captureCapacity);
        }

        for (int channel = 0; channel < channels; ++channel)
        {
            const auto liveInput = audio.getSample (channel, sample);
            auto source = liveInput;

            if (file != nullptr && file->samples.getNumSamples() > 0)
            {
                const auto length = file->samples.getNumSamples();
                const auto first = static_cast<int> (fileReadPosition) % length;
                const auto second = (first + 1) % length;
                const auto fraction = static_cast<float> (fileReadPosition - std::floor (fileReadPosition));
                const auto sourceChannel = std::min (channel, file->samples.getNumChannels() - 1);
                source = file->samples.getSample (sourceChannel, first) * (1.0f - fraction)
                       + file->samples.getSample (sourceChannel, second) * fraction;
            }
            else if (isFrozen && capturedSamples > 0)
            {
                const auto oldest = (captureWritePosition + captureCapacity - capturedSamples)
                                  % captureCapacity;
                const auto firstOffset = static_cast<int> (captureReadPosition) % capturedSamples;
                const auto secondOffset = (firstOffset + 1) % capturedSamples;
                const auto first = (oldest + firstOffset) % captureCapacity;
                const auto second = (oldest + secondOffset) % captureCapacity;
                const auto fraction = static_cast<float> (captureReadPosition - std::floor (captureReadPosition));
                source = captureBuffer.getSample (channel, first) * (1.0f - fraction)
                       + captureBuffer.getSample (channel, second) * fraction;
            }

            output.setSample (channel, sample, engine->processSample (source, channel));
        }

        if (file != nullptr && file->samples.getNumSamples() > 0)
        {
            const auto length = file->samples.getNumSamples();
            fileReadPosition += file->sampleRate / currentSampleRate;
            while (fileReadPosition >= length)
                fileReadPosition -= length;
        }
        else if (isFrozen && capturedSamples > 0)
        {
            captureReadPosition += 1.0;
            if (captureReadPosition >= capturedSamples)
                captureReadPosition -= capturedSamples;
        }
    }
}

bool TimeStretcherAudioProcessor::loadAudioFile (const juce::File& file,
                                                  juce::String& errorMessage)
{
    auto reader = std::unique_ptr<juce::AudioFormatReader> (formatManager.createReaderFor (file));
    if (reader == nullptr)
    {
        errorMessage = "The selected file is not a readable WAV, AIFF, or supported audio file.";
        return false;
    }

    const auto maximumLength = static_cast<juce::int64> (reader->sampleRate * 30.0);
    const auto length = static_cast<int> (std::min (reader->lengthInSamples, maximumLength));
    if (length <= 0 || reader->numChannels == 0)
    {
        errorMessage = "The selected audio file contains no samples.";
        return false;
    }

    auto loaded = std::make_unique<LoadedAudio>();
    const auto channels = static_cast<int> (std::min (reader->numChannels, 2u));
    loaded->samples.setSize (channels, length);
    loaded->sampleRate = reader->sampleRate;
    if (! reader->read (loaded->samples.getArrayOfWritePointers(), channels, 0, length))
    {
        errorMessage = "The audio file could not be decoded.";
        return false;
    }

    auto* loadedPointer = loaded.get();
    loadedAudio.push_back (std::move (loaded));
    currentFile.store (loadedPointer, std::memory_order_release);
    errorMessage.clear();
    return true;
}

juce::AudioProcessorEditor* TimeStretcherAudioProcessor::createEditor()
{
    return new TimeStretcherAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TimeStretcherAudioProcessor();
}
