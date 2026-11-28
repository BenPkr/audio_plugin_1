#pragma once

#include "../MoorerProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>

class MoorerDiagramComponent final : public juce::Component,
                                     private juce::Timer
{
public:
    explicit MoorerDiagramComponent (MoorerAudioProcessor& processor);

    void paint (juce::Graphics& graphics) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void configureSlider (size_t index, const juce::String& label, const juce::String& suffix);
    void timerCallback() override;
    juce::Rectangle<int> earlyPanelBounds() const;
    juce::Rectangle<int> latePanelBounds() const;
    juce::Rectangle<int> mixerPanelBounds() const;
    void drawArrow (juce::Graphics& graphics, juce::Point<float> start,
                    juce::Point<float> end) const;

    MoorerAudioProcessor& audioProcessor;

    juce::ComboBox earlyPresetBox;
    juce::Label earlyPresetLabel;
    juce::ComboBox combPresetBox;
    juce::Label combPresetLabel;
    std::array<juce::Slider, 8> sliders;
    std::array<juce::Label, 8> sliderLabels;
    std::array<std::unique_ptr<SliderAttachment>, 8> sliderAttachments;
    std::unique_ptr<ComboBoxAttachment> earlyPresetAttachment;
    std::unique_ptr<ComboBoxAttachment> combPresetAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MoorerDiagramComponent)
};
