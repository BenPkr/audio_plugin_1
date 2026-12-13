#pragma once

#include "../PhaseVocoderEditorBase.h"
#include "SpectralMutatorProcessor.h"

class SpectralMutatorAudioProcessorEditor final : public PhaseVocoderEditorBase
{
public:
    explicit SpectralMutatorAudioProcessorEditor (SpectralMutatorAudioProcessor& processorToEdit);
};
