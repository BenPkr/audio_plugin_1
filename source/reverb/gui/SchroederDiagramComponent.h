#pragma once

#include "../SchroederProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

class SchroederDiagramComponent final : public juce::Component,
                                        private juce::Timer
{
public:
    explicit SchroederDiagramComponent (SchroederAudioProcessor& processor);

    void paint (juce::Graphics& graphics) override;
    void resized() override;

private:
    struct DiagramLayout
    {
        juce::Rectangle<int> combStage;
        juce::Rectangle<int> allpassStage;
        juce::Rectangle<int> mixStage;
    };

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    DiagramLayout getDiagramLayout() const;
    void configureSlider (juce::Slider& slider,
                          juce::Label& label,
                          const juce::String& labelText,
                          const juce::String& suffix);
    void timerCallback() override;

    SchroederAudioProcessor& audioProcessor;

    juce::ComboBox combPresetBox;
    juce::Label combPresetLabel;
    juce::Slider combScaleSlider;
    juce::Label combScaleLabel;
    juce::Slider combDecaySlider;
    juce::Label combDecayLabel;

    juce::ComboBox allpassPresetBox;
    juce::Label allpassPresetLabel;
    juce::Slider allpassScaleSlider;
    juce::Label allpassScaleLabel;
    juce::Slider allpassGainSlider;
    juce::Label allpassGainLabel;

    juce::Slider dryWetSlider;
    juce::Label dryWetLabel;

    std::unique_ptr<ComboBoxAttachment> combPresetAttachment;
    std::unique_ptr<SliderAttachment> combScaleAttachment;
    std::unique_ptr<SliderAttachment> combDecayAttachment;
    std::unique_ptr<ComboBoxAttachment> allpassPresetAttachment;
    std::unique_ptr<SliderAttachment> allpassScaleAttachment;
    std::unique_ptr<SliderAttachment> allpassGainAttachment;
    std::unique_ptr<SliderAttachment> dryWetAttachment;
    int displayedAllpassPreset { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SchroederDiagramComponent)
};
