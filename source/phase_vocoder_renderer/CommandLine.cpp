#include "phase_vocoder_core/phase_vocoder_core.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>
#include <iostream>
#include <limits>
#include <memory>

namespace
{

int fail (const juce::String& message)
{
    std::cerr << message << '\n';
    return 1;
}

} // namespace

int main (int argc, char* argv[])
{
    if (argc != 6)
        return fail ("Usage: PhaseVocoderWavStretcherCli input.wav output.wav ratio peak-lock fft-size");

    const juce::File inputFile (argv[1]);
    const juce::File outputFile (argv[2]);
    const auto ratio = juce::String (argv[3]).getDoubleValue();
    const juce::String peakLockArgument (argv[4]);
    const auto fftSize = juce::String (argv[5]).getIntValue();

    if (! inputFile.existsAsFile()
        || ! inputFile.getFileExtension().equalsIgnoreCase (".wav"))
        return fail ("Input must be an existing WAV file.");
    if (outputFile == inputFile
        || ! outputFile.getFileExtension().equalsIgnoreCase (".wav"))
        return fail ("Output must be a different WAV file.");
    if (! std::isfinite (ratio)
        || ratio < pv::dsp::OfflineTimeStretcher::minimumRatio
        || ratio > pv::dsp::OfflineTimeStretcher::maximumRatio)
        return fail ("Stretch ratio must be between 0.25 and 8.");
    if (peakLockArgument != "0" && peakLockArgument != "1")
        return fail ("Peak-lock argument must be 0 or 1.");
    if (fftSize != 2048 && fftSize != 4096 && fftSize != 8192)
        return fail ("FFT size must be 2048, 4096, or 8192.");

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();
    auto reader = std::unique_ptr<juce::AudioFormatReader> (
        formatManager.createReaderFor (inputFile));
    if (reader == nullptr || ! std::isfinite (reader->sampleRate)
        || reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0
        || reader->lengthInSamples > std::numeric_limits<int>::max()
        || reader->numChannels == 0
        || reader->numChannels > static_cast<unsigned int> (std::numeric_limits<int>::max()))
        return fail ("Could not read the input WAV or it is too large.");

    juce::AudioBuffer<float> input (static_cast<int> (reader->numChannels),
                                    static_cast<int> (reader->lengthInSamples));
    if (! reader->read (input.getArrayOfWritePointers(), input.getNumChannels(),
                        0, input.getNumSamples()))
        return fail ("Could not decode the input WAV.");

    juce::AudioBuffer<float> output;
    juce::String errorMessage;
    if (! pv::dsp::OfflineTimeStretcher::process (
            input, ratio, peakLockArgument == "1", fftSize, output, errorMessage))
        return fail (errorMessage);

    auto fileOutputStream = outputFile.createOutputStream();
    if (fileOutputStream == nullptr)
        return fail ("Could not create the output file.");
    if (! fileOutputStream->setPosition (0) || fileOutputStream->truncate().failed())
        return fail ("Could not replace the output file.");
    std::unique_ptr<juce::OutputStream> outputStream (std::move (fileOutputStream));

    juce::WavAudioFormat wavFormat;
    const auto writerOptions = juce::AudioFormatWriterOptions()
                                   .withSampleRate (reader->sampleRate)
                                   .withNumChannels (output.getNumChannels())
                                   .withBitsPerSample (24)
                                   .withSampleFormat (
                                       juce::AudioFormatWriterOptions::SampleFormat::integral);
    auto writer = wavFormat.createWriterFor (outputStream, writerOptions);
    if (writer == nullptr)
        return fail ("Could not create a WAV writer.");

    if (! writer->writeFromAudioSampleBuffer (output, 0, output.getNumSamples()))
        return fail ("Could not write the output WAV.");
    writer.reset();

    std::cout << "{\"samples\":" << output.getNumSamples()
              << ",\"sample_rate\":" << reader->sampleRate << "}\n";
    return 0;
}
