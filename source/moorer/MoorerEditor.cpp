#include "MoorerEditor.h"

MoorerAudioProcessorEditor::MoorerAudioProcessorEditor (MoorerAudioProcessor& processorToEdit)
    : AudioProcessorEditor (&processorToEdit),
      diagram (processorToEdit)
{
    addAndMakeVisible (diagram);
    setResizable (true, true);
    setResizeLimits (920, 480, 1600, 1000);
    setSize (1120, 620);
}

void MoorerAudioProcessorEditor::resized()
{
    diagram.setBounds (getLocalBounds());
}
