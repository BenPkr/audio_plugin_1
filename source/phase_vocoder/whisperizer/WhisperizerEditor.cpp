#include "WhisperizerEditor.h"

WhisperizerAudioProcessorEditor::WhisperizerAudioProcessorEditor (
    WhisperizerAudioProcessor& processorToEdit)
    : PhaseVocoderEditorBase (processorToEdit, "Whisperizer",
        { WhisperizerParameterIDs::windowSize, WhisperizerParameterIDs::mode,
          WhisperizerParameterIDs::breathiness, WhisperizerParameterIDs::highPassHz,
          WhisperizerParameterIDs::mix })
{
}
