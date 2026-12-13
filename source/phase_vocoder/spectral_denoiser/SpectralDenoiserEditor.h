#pragma once

#include "../PhaseVocoderEditorBase.h"
#include "SpectralDenoiserProcessor.h"

class SpectralDenoiserAudioProcessorEditor final : public PhaseVocoderEditorBase
{
public:
    explicit SpectralDenoiserAudioProcessorEditor (SpectralDenoiserAudioProcessor& processorToEdit);
};
