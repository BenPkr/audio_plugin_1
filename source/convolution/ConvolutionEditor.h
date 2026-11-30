#pragma once

#include "ConvolutionProcessor.h"
#include "gui/ConvolutionDiagramComponent.h"
#include <juce_gui_basics/juce_gui_basics.h>

class ConvolutionAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit ConvolutionAudioProcessorEditor (ConvolutionAudioProcessor& processor);

    void resized() override;

private:
    ConvolutionDiagramComponent diagram;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConvolutionAudioProcessorEditor)
};
