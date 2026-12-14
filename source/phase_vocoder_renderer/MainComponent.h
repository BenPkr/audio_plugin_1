#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>
#include <memory>
#include <vector>

class MainComponent final : public juce::AudioAppComponent,
                            public juce::FileDragAndDropTarget,
                            private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void prepareToPlay (int expectedSamplesPerBlock, double sampleRate) override;
    void getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill) override;
    void releaseResources() override;
    void timerCallback() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    void paint (juce::Graphics& graphics) override;
    void resized() override;

private:
    struct AudioAsset
    {
        juce::AudioBuffer<float> samples;
        double sampleRate = 0.0;
    };

    class RenderJob;

    void loadFile (const juce::File& file);
    void render();
    void renderFinished (std::shared_ptr<AudioAsset> result, juce::String error);
    void exportRenderedFile();
    void writeRenderedWav (const juce::File& destination);
    void updateDurationLabel();
    void setPreviewAsset (const AudioAsset* asset);
    static bool isWavFile (const juce::File& file);

    juce::AudioFormatManager formatManager;
    juce::ThreadPool renderThread { 1 };
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::vector<std::shared_ptr<AudioAsset>> audioAssets;
    std::shared_ptr<AudioAsset> sourceAsset;
    std::shared_ptr<AudioAsset> renderedAsset;
    std::atomic<const AudioAsset*> previewAsset { nullptr };
    std::atomic<bool> isPlaying { false };
    std::atomic<double> playbackPosition { 0.0 };
    double deviceSampleRate = 44100.0;
    int lastPlaybackGeneration = 0;
    std::atomic<int> playbackGeneration { 0 };
    bool isRendering = false;

    juce::TextButton loadButton { "Load WAV..." };
    juce::TextButton renderButton { "Render" };
    juce::TextButton exportButton { "Export WAV..." };
    juce::TextButton playButton { "Play" };
    juce::Slider ratioSlider;
    juce::ToggleButton phaseLockButton { "Peak-locked phases" };
    juce::ComboBox windowSizeBox;
    juce::Label ratioLabel;
    juce::Label windowSizeLabel;
    juce::Label durationLabel;
    juce::Label statusLabel;
    juce::Rectangle<int> originalWaveBounds;
    juce::Rectangle<int> renderedWaveBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
