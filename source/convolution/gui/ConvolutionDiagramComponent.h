#pragma once

#include "../ConvolutionProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>

class ConvolutionDiagramComponent final : public juce::Component,
                                          private juce::Timer
{
public:
    explicit ConvolutionDiagramComponent (ConvolutionAudioProcessor& processor);

    void paint (juce::Graphics& graphics) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void configureSlider (size_t index, const juce::String& name, const juce::String& suffix);
    void drawArrow (juce::Graphics& graphics, juce::Point<float> start,
                    juce::Point<float> end) const;
    void timerCallback() override;

    ConvolutionAudioProcessor& audioProcessor;
    juce::ComboBox roomPresetBox;
    juce::TextButton reverseButton { "Reverse" };
    std::array<juce::Slider, 4> sliders;
    std::array<juce::Label, 4> labels;
    std::unique_ptr<ComboBoxAttachment> roomPresetAttachment;
    std::unique_ptr<ButtonAttachment> reverseAttachment;
    std::array<std::unique_ptr<SliderAttachment>, 4> sliderAttachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConvolutionDiagramComponent)
};
