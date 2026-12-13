#pragma once

#include "PhaseVocoderProcessorBase.h"

#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_extra/juce_gui_extra.h>

class PhaseVocoderEditorBase : public juce::AudioProcessorEditor,
                               private juce::Timer,
                               private juce::FileDragAndDropTarget
{
public:
    PhaseVocoderEditorBase (PhaseVocoderProcessorBase& processorToEdit,
                            const juce::String& title,
                            std::vector<juce::String> parameterIDs,
                            std::function<void (const juce::File&)> fileDrop = {});

    void paint (juce::Graphics& graphics) override;
    void resized() override;

private:
    struct Control
    {
        juce::Label label;
        juce::Slider slider;
        juce::ComboBox comboBox;
        juce::ToggleButton toggle;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachment;
        enum class Type { slider, combo, toggle } type = Type::slider;
    };

    void timerCallback() override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    PhaseVocoderProcessorBase& audioProcessor;
    pv::gui::SpectralPlotComponent spectrumPlot;
    std::vector<std::unique_ptr<Control>> controls;
    std::function<void (const juce::File&)> fileDropHandler;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhaseVocoderEditorBase)
};
