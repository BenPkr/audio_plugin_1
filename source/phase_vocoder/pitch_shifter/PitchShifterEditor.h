#pragma once

#include "../PhaseVocoderEditorBase.h"
#include "PitchShifterProcessor.h"

class PitchShifterAudioProcessorEditor final : public PhaseVocoderEditorBase
{
public:
    explicit PitchShifterAudioProcessorEditor (PitchShifterAudioProcessor& processorToEdit);
};
