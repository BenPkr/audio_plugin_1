#pragma once

#include "TimeStretcherProcessor.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>

class TimeStretcherAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                                private juce::Timer,
                                                private juce::FileDragAndDropTarget
{
public:
    explicit TimeStretcherAudioProcessorEditor (TimeStretcherAudioProcessor& processorToEdit);
    ~TimeStretcherAudioProcessorEditor() override;

    void paint (juce::Graphics& graphics) override;
    void resized() override;

private:
    class RenderJob;

    void timerCallback() override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void loadFile (const juce::File& file);
    void render();
    void renderFinished (std::shared_ptr<TimeStretcherAudioAsset> result,
                         juce::String error);
    void exportRenderedFile();
    void writeRenderedWav (const juce::File& destination);
    void invalidateRender();
    void updateDurationLabel();
    static bool isWavFile (const juce::File& file);

    TimeStretcherAudioProcessor& audioProcessor;
    juce::AudioFormatManager formatManager;
    juce::ThreadPool renderThread { 1 };
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::shared_ptr<TimeStretcherAudioAsset> sourceAsset;
    std::shared_ptr<TimeStretcherAudioAsset> renderedAsset;

    juce::TextButton loadButton { "Load WAV..." };
    juce::TextButton renderButton { "Render" };
    juce::TextButton exportButton { "Export WAV..." };
    juce::TextButton playButton { "Play / Audition" };
    juce::Slider ratioSlider;
    juce::ComboBox phaseLockBox;
    juce::ToggleButton keepDurationButton { "Keep input duration" };
    juce::ComboBox windowSizeBox;
    juce::Label ratioLabel;
    juce::Label phaseLockLabel;
    juce::Label windowSizeLabel;
    juce::Label durationLabel;
    juce::Label statusLabel;
    juce::Rectangle<int> originalWaveBounds;
    juce::Rectangle<int> renderedWaveBounds;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> ratioAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> phaseLockAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> keepDurationAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> windowSizeAttachment;
    bool isRendering = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimeStretcherAudioProcessorEditor)
};
