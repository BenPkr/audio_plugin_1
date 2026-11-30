#include "ConvolutionEditor.h"

ConvolutionAudioProcessorEditor::ConvolutionAudioProcessorEditor (
    ConvolutionAudioProcessor& processorToEdit)
    : AudioProcessorEditor (&processorToEdit),
      diagram (processorToEdit)
{
    addAndMakeVisible (diagram);
    setResizable (true, true);
    setResizeLimits (820, 420, 1600, 1000);
    setSize (960, 500);
}

void ConvolutionAudioProcessorEditor::resized()
{
    diagram.setBounds (getLocalBounds());
}
