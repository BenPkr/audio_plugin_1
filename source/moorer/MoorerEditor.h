#pragma once

#include "MoorerProcessor.h"
#include "gui/MoorerDiagramComponent.h"
#include <juce_gui_basics/juce_gui_basics.h>

class MoorerAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit MoorerAudioProcessorEditor (MoorerAudioProcessor& processor);

    void resized() override;

private:
    MoorerDiagramComponent diagram;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MoorerAudioProcessorEditor)
};
