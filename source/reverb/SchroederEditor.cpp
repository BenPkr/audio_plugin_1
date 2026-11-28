#include "SchroederEditor.h"

SchroederAudioProcessorEditor::SchroederAudioProcessorEditor (
    SchroederAudioProcessor& processorToEdit)
    : AudioProcessorEditor (&processorToEdit),
      diagram (processorToEdit)
{
    addAndMakeVisible (diagram);
    setResizable (true, true);
    setResizeLimits (860, 440, 1500, 900);
    setSize (1040, 600);
}

void SchroederAudioProcessorEditor::resized()
{
    diagram.setBounds (getLocalBounds());
}
