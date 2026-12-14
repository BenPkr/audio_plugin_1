#include "phase_vocoder_core/phase_vocoder_core.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>

namespace
{

constexpr double sampleRate = 44100.0;
constexpr int inputSamples = 44100;

bool require (bool condition, const char* message)
{
    if (! condition)
        std::cerr << message << '\n';
    return condition;
}

double measureFrequency (const juce::AudioBuffer<float>& audio,
                         int channel,
                         double beginSeconds,
                         double endSeconds)
{
    const auto* samples = audio.getReadPointer (channel);
    const auto begin = static_cast<int> (beginSeconds * sampleRate);
    const auto end = std::min (audio.getNumSamples(),
                               static_cast<int> (endSeconds * sampleRate));
    auto crossings = 0;

    for (auto sample = begin + 1; sample < end; ++sample)
    {
        if (samples[sample - 1] <= 0.0f && samples[sample] > 0.0f)
            ++crossings;
    }

    return crossings / (endSeconds - beginSeconds);
}

double rms (const juce::AudioBuffer<float>& audio, int channel, int begin, int end)
{
    const auto* samples = audio.getReadPointer (channel);
    double sum = 0.0;
    for (auto sample = begin; sample < end; ++sample)
        sum += static_cast<double> (samples[sample]) * samples[sample];
    return std::sqrt (sum / (end - begin));
}

bool writeWav (const juce::File& file,
               const juce::AudioBuffer<float>& audio,
               double sampleRateToUse,
               int bitsPerSample)
{
    auto fileStream = file.createOutputStream();
    if (fileStream == nullptr)
        return false;
    if (! fileStream->setPosition (0) || fileStream->truncate().failed())
        return false;
    std::unique_ptr<juce::OutputStream> stream (std::move (fileStream));

    juce::WavAudioFormat format;
    const auto options = juce::AudioFormatWriterOptions()
                             .withSampleRate (sampleRateToUse)
                             .withNumChannels (audio.getNumChannels())
                             .withBitsPerSample (bitsPerSample)
                             .withSampleFormat (
                                 bitsPerSample == 32
                                     ? juce::AudioFormatWriterOptions::SampleFormat::floatingPoint
                                     : juce::AudioFormatWriterOptions::SampleFormat::integral);
    auto writer = format.createWriterFor (stream, options);
    return writer != nullptr
        && writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
}

bool readWav (const juce::File& file,
              juce::AudioBuffer<float>& audio,
              double& sampleRateToUse,
              int& bitsPerSample,
              bool& usesFloatingPointData)
{
    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();
    auto reader = std::unique_ptr<juce::AudioFormatReader> (formatManager.createReaderFor (file));
    if (reader == nullptr || reader->numChannels == 0
        || reader->numChannels > static_cast<unsigned int> (std::numeric_limits<int>::max())
        || reader->lengthInSamples <= 0
        || reader->lengthInSamples > std::numeric_limits<int>::max())
        return false;

    audio.setSize (static_cast<int> (reader->numChannels),
                   static_cast<int> (reader->lengthInSamples));
    if (! reader->read (audio.getArrayOfWritePointers(), audio.getNumChannels(),
                        0, audio.getNumSamples()))
        return false;

    sampleRateToUse = reader->sampleRate;
    bitsPerSample = static_cast<int> (reader->bitsPerSample);
    usesFloatingPointData = reader->usesFloatingPointData;
    return true;
}

} // namespace

int main()
{
    juce::AudioBuffer<float> input (2, inputSamples);
    for (int sample = 0; sample < inputSamples; ++sample)
    {
        const auto time = static_cast<double> (sample) / sampleRate;
        input.setSample (0, sample,
                         static_cast<float> (0.5 * std::sin (juce::MathConstants<double>::twoPi
                                                              * 440.0 * time)));
        input.setSample (1, sample,
                         static_cast<float> (0.5 * std::sin (juce::MathConstants<double>::twoPi
                                                              * 660.0 * time)));
    }

    const auto testId = juce::Uuid().toString();
    const auto tempDirectory = juce::File::getSpecialLocation (juce::File::tempDirectory);
    const auto inputFile = tempDirectory.getChildFile ("phase-vocoder-in-" + testId + ".wav");
    const auto outputFile = tempDirectory.getChildFile ("phase-vocoder-out-" + testId + ".wav");
    struct TemporaryWavCleanup
    {
        juce::File input;
        juce::File output;
        ~TemporaryWavCleanup()
        {
            input.deleteFile();
            output.deleteFile();
        }
    } cleanup { inputFile, outputFile };

    if (! require (writeWav (inputFile, input, sampleRate, 32),
                   "Could not write the test input WAV."))
        return 1;

    juce::AudioBuffer<float> loadedInput;
    double loadedSampleRate = 0.0;
    int inputBitsPerSample = 0;
    bool inputIsFloat32 = false;
    if (! require (readWav (inputFile, loadedInput, loadedSampleRate,
                           inputBitsPerSample, inputIsFloat32),
                   "Could not read the test input WAV.")
        || ! require (loadedInput.getNumChannels() == 2
                          && loadedInput.getNumSamples() == inputSamples
                          && std::abs (loadedSampleRate - sampleRate) < 0.1
                          && inputBitsPerSample == 32
                          && inputIsFloat32,
                      "Loading the input WAV changed its format."))
        return 1;

    juce::String errorMessage;
    juce::AudioBuffer<float> doubled;
    if (! pv::dsp::OfflineTimeStretcher::process (
            loadedInput, 2.0, true, 4096, doubled, errorMessage))
    {
        std::cerr << errorMessage << '\n';
        return 1;
    }

    if (! require (doubled.getNumSamples() == inputSamples * 2,
                   "2x rendering did not double the sample count.")
        || ! require (doubled.getNumChannels() == 2,
                      "Rendering changed the number of channels."))
        return 1;

    const auto leftFrequency = measureFrequency (doubled, 0, 0.25, 1.75);
    const auto rightFrequency = measureFrequency (doubled, 1, 0.25, 1.75);
    if (! require (std::abs (leftFrequency - 440.0) < 3.0
                       && std::abs (rightFrequency - 660.0) < 3.0,
                   "The stretched stereo tones did not preserve their pitches."))
        return 1;

    const auto inputRms = rms (loadedInput, 0, 5000, inputSamples - 5000);
    const auto outputRms = rms (doubled, 0, 10000, doubled.getNumSamples() - 10000);
    const auto levelDifferenceDb = 20.0 * std::log10 (outputRms / inputRms);
    if (! require (std::abs (levelDifferenceDb) < 0.1,
                   "The stretched signal did not preserve its RMS level."))
    {
        std::cerr << "RMS difference: " << levelDifferenceDb << " dB\n";
        return 1;
    }

    juce::AudioBuffer<float> halved;
    if (! pv::dsp::OfflineTimeStretcher::process (
            loadedInput, 0.5, false, 4096, halved, errorMessage))
    {
        std::cerr << errorMessage << '\n';
        return 1;
    }

    if (! require (halved.getNumSamples() == inputSamples / 2,
                   "0.5x rendering did not halve the sample count."))
        return 1;

    juce::AudioBuffer<float> fixedLength;
    if (! pv::dsp::OfflineTimeStretcher::processKeepingInputLength (
            loadedInput, 0.5, false, 4096, fixedLength, errorMessage))
    {
        std::cerr << errorMessage << '\n';
        return 1;
    }

    auto zeroPaddedTail = true;
    for (int channel = 0; channel < fixedLength.getNumChannels(); ++channel)
        for (int sample = halved.getNumSamples(); sample < fixedLength.getNumSamples(); ++sample)
            zeroPaddedTail = zeroPaddedTail && fixedLength.getSample (channel, sample) == 0.0f;

    if (! require (fixedLength.getNumSamples() == inputSamples,
                   "Fixed-length compression changed the sample count.")
        || ! require (std::abs (fixedLength.getSample (0, halved.getNumSamples() - 1)
                                - halved.getSample (0, halved.getNumSamples() - 1))
                          < 1.0e-7f,
                      "Fixed-length compression changed the rendered audio.")
        || ! require (zeroPaddedTail,
                      "Fixed-length compression did not zero-pad the output tail."))
        return 1;

    if (! pv::dsp::OfflineTimeStretcher::processKeepingInputLength (
            loadedInput, 2.0, true, 4096, fixedLength, errorMessage))
    {
        std::cerr << errorMessage << '\n';
        return 1;
    }
    if (! require (fixedLength.getNumSamples() == inputSamples
                       && std::abs (fixedLength.getSample (0, inputSamples - 1)
                                    - doubled.getSample (0, inputSamples - 1)) < 1.0e-7f,
                   "Fixed-length stretching did not trim to the original duration."))
        return 1;

    juce::AudioBuffer<float> rejected;
    if (! require (! pv::dsp::OfflineTimeStretcher::process (
                       loadedInput, 9.0, true, 4096, rejected, errorMessage),
                   "An out-of-range ratio was accepted.")
        || ! require (! errorMessage.isEmpty(),
                      "An invalid render did not report an error."))
        return 1;

    if (! require (pv::dsp::OfflineTimeStretcher::getAnalysisHop (2.0, 4096) == 256
                       && pv::dsp::OfflineTimeStretcher::getEffectiveRatio (2.0, 4096) == 2.0,
                   "The analysis hop or effective ratio is incorrect."))
        return 1;

    constexpr double requestedRatio = 1.3;
    constexpr int nonDefaultFftSize = 2048;
    const auto effectiveRatio =
        pv::dsp::OfflineTimeStretcher::getEffectiveRatio (requestedRatio, nonDefaultFftSize);
    const auto expectedSamples = static_cast<int> (std::ceil (inputSamples * effectiveRatio));
    juce::AudioBuffer<float> roundedHop;
    if (! pv::dsp::OfflineTimeStretcher::process (
            loadedInput, requestedRatio, false, nonDefaultFftSize, roundedHop, errorMessage))
    {
        std::cerr << errorMessage << '\n';
        return 1;
    }

    if (! require (roundedHop.getNumSamples() == expectedSamples,
                   "The output length did not use the rounded-hop effective ratio.")
        || ! require (! pv::dsp::OfflineTimeStretcher::process (
                          loadedInput, 1.0, true, 1024, rejected, errorMessage),
                      "An unsupported FFT size was accepted."))
        return 1;

    juce::MemoryBlock existingData (1024 * 1024, 0x5a);
    if (! require (outputFile.replaceWithData (existingData.getData(), existingData.getSize()),
                   "Could not create the pre-existing WAV to overwrite.")
        || ! require (writeWav (outputFile, doubled, loadedSampleRate, 24),
                   "Could not export the stretched WAV."))
        return 1;

    juce::AudioBuffer<float> exported;
    double exportedSampleRate = 0.0;
    int exportBitsPerSample = 0;
    bool exportUsesFloatingPoint = true;
    if (! require (readWav (outputFile, exported, exportedSampleRate,
                           exportBitsPerSample, exportUsesFloatingPoint),
                   "Could not reopen the exported WAV.")
        || ! require (exported.getNumSamples() == inputSamples * 2
                          && exported.getNumChannels() == 2
                          && std::abs (exportedSampleRate - sampleRate) < 0.1
                          && exportBitsPerSample == 24
                          && ! exportUsesFloatingPoint
                          && outputFile.getSize()
                                 == 104 + static_cast<juce::int64> (exported.getNumSamples())
                                            * exported.getNumChannels() * 3,
                      "Exporting the stretched WAV changed its duration or format."))
        return 1;

    std::cout << "WAV I/O, offline duration, pitch, RMS, and validation checks passed.\n";
    return 0;
}
