#pragma once

#include "SchroederProcessor.h"
#include "gui/SchroederDiagramComponent.h"
#include <juce_gui_basics/juce_gui_basics.h>

class SchroederAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit SchroederAudioProcessorEditor (SchroederAudioProcessor& processor);

    void resized() override;

private:
    SchroederDiagramComponent diagram;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SchroederAudioProcessorEditor)
};
