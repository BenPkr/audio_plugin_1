#include "PitchShifterEditor.h"

PitchShifterAudioProcessorEditor::PitchShifterAudioProcessorEditor (
    PitchShifterAudioProcessor& processorToEdit)
    : PhaseVocoderEditorBase (processorToEdit, "Pitch Shifter",
        { PitchShifterParameterIDs::semitones, PitchShifterParameterIDs::cents,
          PitchShifterParameterIDs::phaseLock, PitchShifterParameterIDs::windowSize,
          PitchShifterParameterIDs::mix })
{
}
