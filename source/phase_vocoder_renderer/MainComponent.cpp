#include "MainComponent.h"

#include "phase_vocoder_core/phase_vocoder_core.h"

#include <algorithm>
#include <cmath>
#include <limits>

class MainComponent::RenderJob final : public juce::ThreadPoolJob
{
public:
    RenderJob (MainComponent& ownerToNotify,
               std::shared_ptr<AudioAsset> sourceToRender,
               double ratio,
               bool usePeakLock,
               int fftSizeToUse)
        : ThreadPoolJob ("Offline phase-vocoder render"),
          owner (&ownerToNotify),
          source (std::move (sourceToRender)),
          stretchRatio (ratio),
          peakLocked (usePeakLock),
          fftSize (fftSizeToUse)
    {
    }

private:
    JobStatus runJob() override
    {
        auto result = std::make_shared<AudioAsset>();
        result->sampleRate = source->sampleRate;
        juce::String error;
        if (! pv::dsp::OfflineTimeStretcher::process (
                source->samples, stretchRatio, peakLocked, fftSize, result->samples, error))
            result.reset();

        juce::MessageManager::callAsync (
            [safeOwner = owner,
             resultForCallback = std::move (result),
             errorForCallback = std::move (error)]() mutable
            {
                if (safeOwner != nullptr)
                    safeOwner->renderFinished (std::move (resultForCallback),
                                               std::move (errorForCallback));
            });
        return jobHasFinished;
    }

    juce::Component::SafePointer<MainComponent> owner;
    std::shared_ptr<AudioAsset> source;
    double stretchRatio;
    bool peakLocked;
    int fftSize;
};

MainComponent::MainComponent()
{
    formatManager.registerBasicFormats();
    setAudioChannels (0, 2);

    addAndMakeVisible (loadButton);
    addAndMakeVisible (renderButton);
    addAndMakeVisible (exportButton);
    addAndMakeVisible (playButton);
    addAndMakeVisible (ratioLabel);
    addAndMakeVisible (ratioSlider);
    addAndMakeVisible (phaseLockButton);
    addAndMakeVisible (windowSizeLabel);
    addAndMakeVisible (windowSizeBox);
    addAndMakeVisible (durationLabel);
    addAndMakeVisible (statusLabel);

    ratioLabel.setText ("Stretch ratio", juce::dontSendNotification);
    ratioSlider.setRange (pv::dsp::OfflineTimeStretcher::minimumRatio,
                          pv::dsp::OfflineTimeStretcher::maximumRatio, 0.01);
    ratioSlider.setSkewFactor (0.5);
    ratioSlider.setValue (1.0);
    ratioSlider.setTextValueSuffix ("x");
    ratioSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 70, 24);
    phaseLockButton.setToggleState (true, juce::dontSendNotification);
    windowSizeLabel.setText ("Window size", juce::dontSendNotification);
    windowSizeBox.addItem ("2048", 2048);
    windowSizeBox.addItem ("4096", 4096);
    windowSizeBox.addItem ("8192", 8192);
    windowSizeBox.setSelectedId (pv::dsp::OfflineTimeStretcher::defaultFFTSize);
    durationLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setText ("Load or drop a WAV file to begin.", juce::dontSendNotification);
    exportButton.setEnabled (false);
    renderButton.setEnabled (false);

    loadButton.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Load a WAV file",
            juce::File::getSpecialLocation (juce::File::userHomeDirectory),
            "*.wav");
        const juce::Component::SafePointer<MainComponent> safeThis (this);
        fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                      | juce::FileBrowserComponent::canSelectFiles,
                                  [safeThis] (const juce::FileChooser& chooser)
                                  {
                                      if (safeThis != nullptr && chooser.getResult().existsAsFile())
                                          safeThis->loadFile (chooser.getResult());
                                  });
    };
    renderButton.onClick = [this] { render(); };
    exportButton.onClick = [this] { exportRenderedFile(); };
    playButton.onClick = [this]
    {
        if (isPlaying.load (std::memory_order_relaxed))
        {
            isPlaying.store (false, std::memory_order_release);
            playButton.setButtonText ("Play");
        }
        else if (previewAsset.load (std::memory_order_acquire) != nullptr)
        {
            playbackPosition.store (0.0, std::memory_order_relaxed);
            playbackGeneration.fetch_add (1, std::memory_order_release);
            isPlaying.store (true, std::memory_order_release);
            playButton.setButtonText ("Stop");
        }
    };
    ratioSlider.onValueChange = [this]
    {
        renderedAsset.reset();
        exportButton.setEnabled (false);
        if (sourceAsset != nullptr)
            setPreviewAsset (sourceAsset.get());
        updateDurationLabel();
        repaint();
    };
    phaseLockButton.onClick = [this]
    {
        renderedAsset.reset();
        exportButton.setEnabled (false);
        if (sourceAsset != nullptr)
            setPreviewAsset (sourceAsset.get());
        updateDurationLabel();
        repaint();
    };
    windowSizeBox.onChange = [this]
    {
        renderedAsset.reset();
        exportButton.setEnabled (false);
        if (sourceAsset != nullptr)
            setPreviewAsset (sourceAsset.get());
        updateDurationLabel();
        repaint();
    };

    startTimerHz (30);
}

MainComponent::~MainComponent()
{
    renderThread.removeAllJobs (true, 10000);
    shutdownAudio();
}

void MainComponent::prepareToPlay (int expectedSamplesPerBlock, double sampleRate)
{
    juce::ignoreUnused (expectedSamplesPerBlock);
    deviceSampleRate = sampleRate;
}

void MainComponent::getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill)
{
    bufferToFill.clearActiveBufferRegion();
    const auto* asset = previewAsset.load (std::memory_order_acquire);
    if (asset == nullptr || ! isPlaying.load (std::memory_order_acquire)
        || asset->samples.getNumSamples() <= 0 || deviceSampleRate <= 0.0)
        return;

    const auto generation = playbackGeneration.load (std::memory_order_acquire);
    auto position = generation == lastPlaybackGeneration
                  ? playbackPosition.load (std::memory_order_relaxed)
                  : 0.0;
    lastPlaybackGeneration = generation;
    const auto step = asset->sampleRate / deviceSampleRate;

    for (int sample = 0; sample < bufferToFill.numSamples; ++sample)
    {
        if (position >= asset->samples.getNumSamples())
        {
            isPlaying.store (false, std::memory_order_release);
            break;
        }

        const auto first = static_cast<int> (position);
        const auto second = std::min (first + 1, asset->samples.getNumSamples() - 1);
        const auto fraction = static_cast<float> (position - first);
        for (int channel = 0; channel < bufferToFill.buffer->getNumChannels(); ++channel)
        {
            const auto sourceChannel = std::min (channel, asset->samples.getNumChannels() - 1);
            const auto value = asset->samples.getSample (sourceChannel, first) * (1.0f - fraction)
                             + asset->samples.getSample (sourceChannel, second) * fraction;
            bufferToFill.buffer->addSample (channel, bufferToFill.startSample + sample, value);
        }
        position += step;
    }

    playbackPosition.store (position, std::memory_order_relaxed);
}

void MainComponent::releaseResources()
{
}

void MainComponent::timerCallback()
{
    if (! isPlaying.load (std::memory_order_acquire))
        playButton.setButtonText ("Play");
    repaint();
}

bool MainComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    return std::any_of (files.begin(), files.end(),
                        [] (const auto& file) { return isWavFile (juce::File (file)); });
}

void MainComponent::filesDropped (const juce::StringArray& files, int x, int y)
{
    juce::ignoreUnused (x, y);
    for (const auto& path : files)
    {
        const juce::File file (path);
        if (isWavFile (file))
        {
            loadFile (file);
            return;
        }
    }
}

void MainComponent::paint (juce::Graphics& graphics)
{
    graphics.fillAll (juce::Colour (0xff20242b));
    graphics.setColour (juce::Colour (0xffe6e9ef));
    graphics.setFont (15.0f);
    graphics.drawText ("Original", originalWaveBounds.getX(), originalWaveBounds.getY() - 24,
                       originalWaveBounds.getWidth(), 20, juce::Justification::left);
    graphics.drawText ("Stretched", renderedWaveBounds.getX(), renderedWaveBounds.getY() - 24,
                       renderedWaveBounds.getWidth(), 20, juce::Justification::left);

    const auto drawWaveform = [&graphics] (const AudioAsset* asset,
                                           juce::Rectangle<int> bounds,
                                           juce::Colour colour)
    {
        graphics.setColour (juce::Colour (0xff303641));
        graphics.fillRoundedRectangle (bounds.toFloat(), 6.0f);
        graphics.setColour (juce::Colour (0xff505864));
        graphics.drawHorizontalLine (bounds.getCentreY(), static_cast<float> (bounds.getX()),
                                     static_cast<float> (bounds.getRight()));
        if (asset == nullptr || asset->samples.getNumSamples() == 0)
            return;

        graphics.setColour (colour);
        const auto* samples = asset->samples.getReadPointer (0);
        const auto count = asset->samples.getNumSamples();
        const auto centreY = static_cast<float> (bounds.getCentreY());
        const auto amplitude = static_cast<float> (bounds.getHeight()) * 0.42f;

        for (int pixel = 0; pixel < bounds.getWidth(); ++pixel)
        {
            const auto first = static_cast<int> (static_cast<std::int64_t> (pixel) * count
                                                 / bounds.getWidth());
            const auto last = std::max (first + 1,
                                        static_cast<int> (static_cast<std::int64_t> (pixel + 1)
                                                          * count / bounds.getWidth()));
            auto minimum = 0.0f;
            auto maximum = 0.0f;
            for (auto sample = first; sample < std::min (last, count); ++sample)
            {
                minimum = std::min (minimum, samples[sample]);
                maximum = std::max (maximum, samples[sample]);
            }
            const auto x = static_cast<float> (bounds.getX() + pixel);
            graphics.drawVerticalLine (static_cast<int> (x),
                                       centreY - maximum * amplitude,
                                       centreY - minimum * amplitude);
        }
    };

    drawWaveform (sourceAsset.get(), originalWaveBounds, juce::Colour (0xff63b3ed));
    drawWaveform (renderedAsset.get(), renderedWaveBounds, juce::Colour (0xff68d391));

    const auto* preview = previewAsset.load (std::memory_order_acquire);
    if (preview != nullptr && preview->samples.getNumSamples() > 0)
    {
        const auto fraction = juce::jlimit (
            0.0, 1.0, playbackPosition.load (std::memory_order_relaxed)
                         / preview->samples.getNumSamples());
        const auto x = renderedWaveBounds.getX()
                     + static_cast<int> (fraction * renderedWaveBounds.getWidth());
        graphics.setColour (juce::Colour (0xffffd166));
        graphics.drawVerticalLine (x, static_cast<float> (renderedWaveBounds.getY()),
                                   static_cast<float> (renderedWaveBounds.getBottom()));
    }
}

void MainComponent::resized()
{
    auto area = getLocalBounds().reduced (18);
    auto top = area.removeFromTop (38);
    loadButton.setBounds (top.removeFromLeft (120));
    top.removeFromLeft (8);
    renderButton.setBounds (top.removeFromLeft (90));
    top.removeFromLeft (8);
    exportButton.setBounds (top.removeFromLeft (140));
    top.removeFromLeft (8);
    playButton.setBounds (top.removeFromLeft (80));
    durationLabel.setBounds (top.reduced (8, 0));

    auto bottom = area.removeFromBottom (98);
    ratioLabel.setBounds (bottom.removeFromLeft (110).removeFromTop (26));
    ratioSlider.setBounds (bottom.removeFromLeft (250).withHeight (42));
    bottom.removeFromLeft (20);
    phaseLockButton.setBounds (bottom.removeFromLeft (170).withHeight (32));
    windowSizeLabel.setBounds (bottom.removeFromLeft (90).withHeight (32));
    windowSizeBox.setBounds (bottom.removeFromLeft (100).withHeight (32));

    statusLabel.setBounds (area.removeFromBottom (25));
    area.removeFromBottom (10);
    originalWaveBounds = area.removeFromTop (area.getHeight() / 2 - 12);
    area.removeFromTop (36);
    renderedWaveBounds = area;
}

void MainComponent::loadFile (const juce::File& file)
{
    if (isRendering)
        return;

    if (! isWavFile (file))
    {
        statusLabel.setText ("Please choose a WAV file.", juce::dontSendNotification);
        return;
    }

    auto reader = std::unique_ptr<juce::AudioFormatReader> (formatManager.createReaderFor (file));
    if (reader == nullptr || ! std::isfinite (reader->sampleRate) || reader->sampleRate <= 0.0
        || reader->lengthInSamples <= 0
        || reader->lengthInSamples > std::numeric_limits<int>::max()
        || reader->numChannels == 0
        || reader->numChannels > static_cast<unsigned int> (std::numeric_limits<int>::max()))
    {
        statusLabel.setText ("The WAV file could not be read or is too large.",
                             juce::dontSendNotification);
        return;
    }

    auto asset = std::make_shared<AudioAsset>();
    asset->sampleRate = reader->sampleRate;
    asset->samples.setSize (static_cast<int> (reader->numChannels),
                            static_cast<int> (reader->lengthInSamples));
    if (! reader->read (asset->samples.getArrayOfWritePointers(),
                        asset->samples.getNumChannels(), 0, asset->samples.getNumSamples()))
    {
        statusLabel.setText ("The WAV file could not be decoded.", juce::dontSendNotification);
        return;
    }

    isPlaying.store (false, std::memory_order_release);
    audioAssets.push_back (asset);
    sourceAsset = std::move (asset);
    renderedAsset.reset();
    setPreviewAsset (sourceAsset.get());
    renderButton.setEnabled (true);
    exportButton.setEnabled (false);
    playButton.setButtonText ("Play");
    statusLabel.setText ("Loaded " + file.getFileName(), juce::dontSendNotification);
    updateDurationLabel();
    repaint();
}

void MainComponent::render()
{
    if (sourceAsset == nullptr || isRendering)
        return;

    isRendering = true;
    loadButton.setEnabled (false);
    renderButton.setEnabled (false);
    ratioSlider.setEnabled (false);
    phaseLockButton.setEnabled (false);
    windowSizeBox.setEnabled (false);
    renderThread.addJob (
        new RenderJob (*this, sourceAsset, ratioSlider.getValue(),
                       phaseLockButton.getToggleState(),
                       windowSizeBox.getSelectedId()),
        true);
    statusLabel.setText ("Rendering offline...", juce::dontSendNotification);
}

void MainComponent::renderFinished (std::shared_ptr<AudioAsset> result, juce::String error)
{
    isRendering = false;
    loadButton.setEnabled (true);
    renderButton.setEnabled (sourceAsset != nullptr);
    ratioSlider.setEnabled (true);
    phaseLockButton.setEnabled (true);
    windowSizeBox.setEnabled (true);
    if (result == nullptr)
    {
        statusLabel.setText (error.isEmpty() ? "Rendering failed." : error,
                             juce::dontSendNotification);
        return;
    }

    audioAssets.push_back (result);
    renderedAsset = std::move (result);
    setPreviewAsset (renderedAsset.get());
    exportButton.setEnabled (true);
    statusLabel.setText ("Render complete.", juce::dontSendNotification);
    updateDurationLabel();
    repaint();
}

void MainComponent::exportRenderedFile()
{
    if (renderedAsset == nullptr)
        return;

    fileChooser = std::make_unique<juce::FileChooser> (
        "Export stretched WAV",
        juce::File::getSpecialLocation (juce::File::userHomeDirectory)
            .getChildFile ("stretched.wav"),
        "*.wav");
    const juce::Component::SafePointer<MainComponent> safeThis (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                  | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safeThis] (const juce::FileChooser& chooser)
                              {
                                  if (safeThis != nullptr && chooser.getResult() != juce::File())
                                      safeThis->writeRenderedWav (chooser.getResult());
                              });
}

void MainComponent::writeRenderedWav (const juce::File& file)
{
    auto destination = file;
    if (destination.getFileExtension().isEmpty())
        destination = destination.withFileExtension (".wav");

    auto fileStream = destination.createOutputStream();
    if (fileStream == nullptr)
    {
        statusLabel.setText ("Could not create the output file.", juce::dontSendNotification);
        return;
    }
    if (! fileStream->setPosition (0) || fileStream->truncate().failed())
    {
        statusLabel.setText ("Could not replace the output file.", juce::dontSendNotification);
        return;
    }
    std::unique_ptr<juce::OutputStream> stream (std::move (fileStream));

    juce::WavAudioFormat wavFormat;
    const auto writerOptions = juce::AudioFormatWriterOptions()
                                   .withSampleRate (renderedAsset->sampleRate)
                                   .withNumChannels (renderedAsset->samples.getNumChannels())
                                   .withBitsPerSample (24)
                                   .withSampleFormat (
                                       juce::AudioFormatWriterOptions::SampleFormat::integral);
    auto writer = wavFormat.createWriterFor (stream, writerOptions);
    if (writer == nullptr)
    {
        statusLabel.setText ("Could not create a WAV writer.", juce::dontSendNotification);
        return;
    }

    if (! writer->writeFromAudioSampleBuffer (renderedAsset->samples, 0,
                                              renderedAsset->samples.getNumSamples()))
    {
        statusLabel.setText ("Could not write the WAV file.", juce::dontSendNotification);
        return;
    }
    statusLabel.setText ("Exported " + destination.getFileName(), juce::dontSendNotification);
}

void MainComponent::updateDurationLabel()
{
    if (sourceAsset == nullptr)
    {
        durationLabel.setText ("", juce::dontSendNotification);
        return;
    }

    const auto originalDuration = sourceAsset->samples.getNumSamples() / sourceAsset->sampleRate;
    const auto renderedDuration = renderedAsset != nullptr
                                ? renderedAsset->samples.getNumSamples() / renderedAsset->sampleRate
                                : originalDuration
                                    * pv::dsp::OfflineTimeStretcher::getEffectiveRatio (
                                        ratioSlider.getValue(), windowSizeBox.getSelectedId());
    durationLabel.setText (juce::String (originalDuration, 2) + "s  \u2192  "
                               + juce::String (renderedDuration, 2) + "s",
                           juce::dontSendNotification);
}

void MainComponent::setPreviewAsset (const AudioAsset* asset)
{
    previewAsset.store (asset, std::memory_order_release);
    playbackPosition.store (0.0, std::memory_order_relaxed);
    playbackGeneration.fetch_add (1, std::memory_order_release);
    repaint();
}

bool MainComponent::isWavFile (const juce::File& file)
{
    return file.getFileExtension().equalsIgnoreCase (".wav");
}
