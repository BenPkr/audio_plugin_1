#include "RobotizerEditor.h"

RobotizerAudioProcessorEditor::RobotizerAudioProcessorEditor (
    RobotizerAudioProcessor& processorToEdit)
    : PhaseVocoderEditorBase (processorToEdit, "Robotizer",
        { RobotizerParameterIDs::robotFrequency, RobotizerParameterIDs::midiTracking,
          RobotizerParameterIDs::windowSize, RobotizerParameterIDs::mix })
{
}
