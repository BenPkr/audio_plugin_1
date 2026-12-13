#include "SpectralDenoiserEditor.h"

SpectralDenoiserAudioProcessorEditor::SpectralDenoiserAudioProcessorEditor (
    SpectralDenoiserAudioProcessor& processorToEdit)
    : PhaseVocoderEditorBase (processorToEdit, "Spectral Denoiser",
        { SpectralDenoiserParameterIDs::threshold, SpectralDenoiserParameterIDs::reduction,
          SpectralDenoiserParameterIDs::curveType, SpectralDenoiserParameterIDs::learnNoise,
          SpectralDenoiserParameterIDs::windowSize })
{
}
