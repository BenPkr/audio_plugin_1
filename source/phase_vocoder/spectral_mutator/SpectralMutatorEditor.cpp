#include "SpectralMutatorEditor.h"

SpectralMutatorAudioProcessorEditor::SpectralMutatorAudioProcessorEditor (
    SpectralMutatorAudioProcessor& processorToEdit)
    : PhaseVocoderEditorBase (processorToEdit, "Spectral Mutator",
        { SpectralMutatorParameterIDs::magnitudeMode, SpectralMutatorParameterIDs::magnitudeMorph,
          SpectralMutatorParameterIDs::phaseMode, SpectralMutatorParameterIDs::phaseMorph,
          SpectralMutatorParameterIDs::maskThreshold, SpectralMutatorParameterIDs::mix })
{
}
