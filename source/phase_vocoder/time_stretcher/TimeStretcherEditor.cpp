#include "TimeStretcherEditor.h"

#include "TimeStretcherParameters.h"
#include "modules/phase_vocoder_core/phase_vocoder_core.h"

#include <algorithm>
#include <cmath>
#include <limits>

class TimeStretcherAudioProcessorEditor::RenderJob final : public juce::ThreadPoolJob
{
public:
    RenderJob (TimeStretcherAudioProcessorEditor& ownerToNotify,
               std::shared_ptr<TimeStretcherAudioAsset> sourceToRender,
               double ratio,
               bool peakLock,
               bool preserveDuration,
               int fftSize)
        : ThreadPoolJob ("Offline phase-vocoder render"),
          owner (&ownerToNotify),
          source (std::move (sourceToRender)),
          stretchRatio (ratio),
          peakLocked (peakLock),
          keepDuration (preserveDuration),
          windowSize (fftSize)
    {
    }

private:
    JobStatus runJob() override
    {
        auto result = std::make_shared<TimeStretcherAudioAsset>();
        result->sampleRate = source->sampleRate;
        juce::String error;
        const auto succeeded = keepDuration
            ? pv::dsp::OfflineTimeStretcher::processKeepingInputLength (
                  source->samples, stretchRatio, peakLocked, windowSize,
                  result->samples, error)
            : pv::dsp::OfflineTimeStretcher::process (
                  source->samples, stretchRatio, peakLocked, windowSize,
                  result->samples, error);
        if (! succeeded)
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

    juce::Component::SafePointer<TimeStretcherAudioProcessorEditor> owner;
    std::shared_ptr<TimeStretcherAudioAsset> source;
    double stretchRatio;
    bool peakLocked;
    bool keepDuration;
    int windowSize;
};

TimeStretcherAudioProcessorEditor::TimeStretcherAudioProcessorEditor (
    TimeStretcherAudioProcessor& processorToEdit)
    : AudioProcessorEditor (&processorToEdit),
      audioProcessor (processorToEdit)
{
    formatManager.registerBasicFormats();
    addAndMakeVisible (loadButton);
    addAndMakeVisible (renderButton);
    addAndMakeVisible (exportButton);
    addAndMakeVisible (playButton);
    addAndMakeVisible (ratioLabel);
    addAndMakeVisible (ratioSlider);
    addAndMakeVisible (phaseLockLabel);
    addAndMakeVisible (phaseLockBox);
    addAndMakeVisible (keepDurationButton);
    addAndMakeVisible (windowSizeLabel);
    addAndMakeVisible (windowSizeBox);
    addAndMakeVisible (durationLabel);
    addAndMakeVisible (statusLabel);

    ratioLabel.setText ("Stretch ratio", juce::dontSendNotification);
    ratioSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    ratioSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 20);
    ratioSlider.setTextValueSuffix ("x");
    phaseLockLabel.setText ("Phase lock", juce::dontSendNotification);
    phaseLockBox.addItem ("Off", 1);
    phaseLockBox.addItem ("Peak-Locked", 2);
    windowSizeLabel.setText ("Window size", juce::dontSendNotification);
    windowSizeBox.addItem ("2048", 1);
    windowSizeBox.addItem ("4096", 2);
    windowSizeBox.addItem ("8192", 3);
    durationLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setText ("Load or drop a WAV file to begin.", juce::dontSendNotification);

    auto& state = audioProcessor.apvts;
    ratioAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            state, TimeStretcherParameterIDs::stretchRatio, ratioSlider);
    phaseLockAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            state, TimeStretcherParameterIDs::phaseLock, phaseLockBox);
    keepDurationAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            state, TimeStretcherParameterIDs::keepDuration, keepDurationButton);
    windowSizeAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            state, TimeStretcherParameterIDs::windowSize, windowSizeBox);

    exportButton.setEnabled (false);
    renderButton.setEnabled (false);
    playButton.setEnabled (false);
    loadButton.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Load a WAV file",
            juce::File::getSpecialLocation (juce::File::userHomeDirectory),
            "*.wav");
        const juce::Component::SafePointer<TimeStretcherAudioProcessorEditor> safeThis (this);
        fileChooser->launchAsync (
            juce::FileBrowserComponent::openMode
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
        if (audioProcessor.isAuditioning())
        {
            audioProcessor.stopAudition();
            playButton.setButtonText ("Play / Audition");
        }
        else if (renderedAsset != nullptr)
        {
            audioProcessor.startAudition();
            playButton.setButtonText ("Stop");
        }
    };
    ratioSlider.onValueChange = [this] { invalidateRender(); };
    phaseLockBox.onChange = [this] { invalidateRender(); };
    keepDurationButton.onClick = [this] { invalidateRender(); };
    windowSizeBox.onChange = [this] { invalidateRender(); };

    setSize (900, 600);
    startTimerHz (30);
}

TimeStretcherAudioProcessorEditor::~TimeStretcherAudioProcessorEditor()
{
    audioProcessor.stopAudition();
    renderThread.removeAllJobs (true, 10000);
}

void TimeStretcherAudioProcessorEditor::timerCallback()
{
    if (! audioProcessor.isAuditioning())
        playButton.setButtonText ("Play / Audition");
    repaint();
}

bool TimeStretcherAudioProcessorEditor::isInterestedInFileDrag (
    const juce::StringArray& files)
{
    return std::any_of (files.begin(), files.end(),
                        [] (const auto& file) { return isWavFile (juce::File (file)); });
}

void TimeStretcherAudioProcessorEditor::filesDropped (const juce::StringArray& files,
                                                       int x,
                                                       int y)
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

void TimeStretcherAudioProcessorEditor::paint (juce::Graphics& graphics)
{
    graphics.fillAll (juce::Colour (0xff20242b));
    graphics.setColour (juce::Colour (0xffe6e9ef));
    graphics.setFont (15.0f);
    graphics.drawText ("Original", originalWaveBounds.getX(), originalWaveBounds.getY() - 24,
                       originalWaveBounds.getWidth(), 20, juce::Justification::left);
    graphics.drawText ("Rendered", renderedWaveBounds.getX(), renderedWaveBounds.getY() - 24,
                       renderedWaveBounds.getWidth(), 20, juce::Justification::left);

    const auto drawWaveform = [&graphics] (const TimeStretcherAudioAsset* asset,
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

        const auto* samples = asset->samples.getReadPointer (0);
        const auto count = asset->samples.getNumSamples();
        const auto centreY = static_cast<float> (bounds.getCentreY());
        const auto amplitude = static_cast<float> (bounds.getHeight()) * 0.42f;
        graphics.setColour (colour);

        for (int pixel = 0; pixel < bounds.getWidth(); ++pixel)
        {
            const auto first = static_cast<int> (static_cast<std::int64_t> (pixel) * count
                                                 / bounds.getWidth());
            const auto last = std::max (
                first + 1,
                static_cast<int> (static_cast<std::int64_t> (pixel + 1) * count
                                  / bounds.getWidth()));
            auto minimum = 0.0f;
            auto maximum = 0.0f;
            for (auto sample = first; sample < std::min (last, count); ++sample)
            {
                minimum = std::min (minimum, samples[sample]);
                maximum = std::max (maximum, samples[sample]);
            }
            graphics.drawVerticalLine (
                bounds.getX() + pixel,
                centreY - maximum * amplitude,
                centreY - minimum * amplitude);
        }
    };

    drawWaveform (sourceAsset.get(), originalWaveBounds, juce::Colour (0xff63b3ed));
    drawWaveform (renderedAsset.get(), renderedWaveBounds, juce::Colour (0xff68d391));
}

void TimeStretcherAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18);
    auto top = area.removeFromTop (38);
    loadButton.setBounds (top.removeFromLeft (120));
    top.removeFromLeft (8);
    renderButton.setBounds (top.removeFromLeft (90));
    top.removeFromLeft (8);
    exportButton.setBounds (top.removeFromLeft (140));
    top.removeFromLeft (8);
    playButton.setBounds (top.removeFromLeft (125));
    durationLabel.setBounds (top.reduced (8, 0));

    auto bottom = area.removeFromBottom (115);
    ratioLabel.setBounds (bottom.removeFromLeft (110).removeFromTop (24));
    ratioSlider.setBounds (bottom.removeFromLeft (135));
    bottom.removeFromLeft (12);
    phaseLockLabel.setBounds (bottom.removeFromLeft (78).withHeight (24));
    phaseLockBox.setBounds (bottom.removeFromLeft (115).withHeight (30));
    bottom.removeFromLeft (8);
    keepDurationButton.setBounds (bottom.removeFromLeft (180).withHeight (32));
    windowSizeLabel.setBounds (bottom.removeFromLeft (90).withHeight (32));
    windowSizeBox.setBounds (bottom.removeFromLeft (100).withHeight (32));

    statusLabel.setBounds (area.removeFromBottom (24));
    area.removeFromBottom (10);
    originalWaveBounds = area.removeFromTop (area.getHeight() / 2 - 12);
    area.removeFromTop (36);
    renderedWaveBounds = area;
}

void TimeStretcherAudioProcessorEditor::loadFile (const juce::File& file)
{
    if (isRendering)
        return;
    if (! isWavFile (file))
    {
        statusLabel.setText ("Please choose a WAV file.", juce::dontSendNotification);
        return;
    }

    auto reader = std::unique_ptr<juce::AudioFormatReader> (
        formatManager.createReaderFor (file));
    if (reader == nullptr || ! std::isfinite (reader->sampleRate) || reader->sampleRate <= 0.0
        || reader->lengthInSamples <= 0
        || reader->lengthInSamples > std::numeric_limits<int>::max()
        || reader->numChannels == 0 || reader->numChannels > 2)
    {
        statusLabel.setText ("The WAV must be readable mono or stereo audio.",
                             juce::dontSendNotification);
        return;
    }

    auto asset = std::make_shared<TimeStretcherAudioAsset>();
    asset->sampleRate = reader->sampleRate;
    asset->samples.setSize (static_cast<int> (reader->numChannels),
                            static_cast<int> (reader->lengthInSamples));
    if (! reader->read (asset->samples.getArrayOfWritePointers(),
                        asset->samples.getNumChannels(), 0, asset->samples.getNumSamples()))
    {
        statusLabel.setText ("The WAV file could not be decoded.", juce::dontSendNotification);
        return;
    }

    audioProcessor.stopAudition();
    audioProcessor.setAuditionAsset (nullptr);
    sourceAsset = std::move (asset);
    renderedAsset.reset();
    renderButton.setEnabled (true);
    exportButton.setEnabled (false);
    playButton.setEnabled (false);
    statusLabel.setText ("Loaded " + file.getFileName(), juce::dontSendNotification);
    updateDurationLabel();
    repaint();
}

void TimeStretcherAudioProcessorEditor::render()
{
    if (sourceAsset == nullptr || isRendering)
        return;

    const auto ratio = audioProcessor.getParameterValue (TimeStretcherParameterIDs::stretchRatio);
    const auto peakLock =
        audioProcessor.getParameterValue (TimeStretcherParameterIDs::phaseLock) >= 0.5f;
    const auto preserveDuration =
        audioProcessor.getParameterValue (TimeStretcherParameterIDs::keepDuration) >= 0.5f;
    constexpr int fftSizes[] { 2048, 4096, 8192 };
    const auto windowChoice = juce::jlimit (
        0, 2, static_cast<int> (std::lround (
                 audioProcessor.getParameterValue (TimeStretcherParameterIDs::windowSize))));

    isRendering = true;
    loadButton.setEnabled (false);
    renderButton.setEnabled (false);
    exportButton.setEnabled (false);
    playButton.setEnabled (false);
    ratioSlider.setEnabled (false);
    phaseLockBox.setEnabled (false);
    keepDurationButton.setEnabled (false);
    windowSizeBox.setEnabled (false);
    statusLabel.setText ("Rendering offline...", juce::dontSendNotification);
    renderThread.addJob (
        new RenderJob (*this, sourceAsset, ratio, peakLock, preserveDuration,
                       fftSizes[windowChoice]),
        true);
}

void TimeStretcherAudioProcessorEditor::renderFinished (
    std::shared_ptr<TimeStretcherAudioAsset> result,
    juce::String error)
{
    isRendering = false;
    loadButton.setEnabled (true);
    renderButton.setEnabled (sourceAsset != nullptr);
    ratioSlider.setEnabled (true);
    phaseLockBox.setEnabled (true);
    keepDurationButton.setEnabled (true);
    windowSizeBox.setEnabled (true);
    if (result == nullptr)
    {
        statusLabel.setText (error.isEmpty() ? "Rendering failed." : error,
                             juce::dontSendNotification);
        return;
    }

    renderedAsset = std::move (result);
    audioProcessor.setAuditionAsset (renderedAsset);
    exportButton.setEnabled (true);
    playButton.setEnabled (true);
    statusLabel.setText ("Render complete.", juce::dontSendNotification);
    updateDurationLabel();
    repaint();
}

void TimeStretcherAudioProcessorEditor::exportRenderedFile()
{
    if (renderedAsset == nullptr)
        return;

    fileChooser = std::make_unique<juce::FileChooser> (
        "Export stretched WAV",
        juce::File::getSpecialLocation (juce::File::userHomeDirectory)
            .getChildFile ("stretched.wav"),
        "*.wav");
    const juce::Component::SafePointer<TimeStretcherAudioProcessorEditor> safeThis (this);
    fileChooser->launchAsync (
        juce::FileBrowserComponent::saveMode
            | juce::FileBrowserComponent::canSelectFiles
            | juce::FileBrowserComponent::warnAboutOverwriting,
        [safeThis] (const juce::FileChooser& chooser)
        {
            if (safeThis != nullptr && chooser.getResult() != juce::File())
                safeThis->writeRenderedWav (chooser.getResult());
        });
}

void TimeStretcherAudioProcessorEditor::writeRenderedWav (const juce::File& file)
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
    writer.reset();
    statusLabel.setText ("Exported " + destination.getFileName(), juce::dontSendNotification);
}

void TimeStretcherAudioProcessorEditor::invalidateRender()
{
    if (renderedAsset == nullptr)
        return;
    audioProcessor.stopAudition();
    audioProcessor.setAuditionAsset (nullptr);
    renderedAsset.reset();
    exportButton.setEnabled (false);
    playButton.setEnabled (false);
    if (sourceAsset != nullptr)
        statusLabel.setText ("Settings changed. Render again to update the output.",
                             juce::dontSendNotification);
    updateDurationLabel();
    repaint();
}

void TimeStretcherAudioProcessorEditor::updateDurationLabel()
{
    if (sourceAsset == nullptr)
    {
        durationLabel.setText ("", juce::dontSendNotification);
        return;
    }

    const auto inputDuration =
        sourceAsset->samples.getNumSamples() / sourceAsset->sampleRate;
    constexpr int fftSizes[] { 2048, 4096, 8192 };
    const auto windowChoice = juce::jlimit (
        0, 2, static_cast<int> (std::lround (
                 audioProcessor.getParameterValue (TimeStretcherParameterIDs::windowSize))));
    const auto outputDuration = renderedAsset != nullptr
        ? renderedAsset->samples.getNumSamples() / renderedAsset->sampleRate
        : inputDuration * pv::dsp::OfflineTimeStretcher::getEffectiveRatio (
              audioProcessor.getParameterValue (TimeStretcherParameterIDs::stretchRatio),
              fftSizes[windowChoice]);
    const auto shownDuration =
        audioProcessor.getParameterValue (TimeStretcherParameterIDs::keepDuration) >= 0.5f
            ? inputDuration
            : outputDuration;
    durationLabel.setText (juce::String (inputDuration, 2) + "s  →  "
                               + juce::String (shownDuration, 2) + "s",
                           juce::dontSendNotification);
}

bool TimeStretcherAudioProcessorEditor::isWavFile (const juce::File& file)
{
    return file.getFileExtension().equalsIgnoreCase (".wav");
}
