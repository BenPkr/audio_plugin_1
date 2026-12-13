#pragma once

#include "../PhaseVocoderEditorBase.h"
#include "WhisperizerProcessor.h"

class WhisperizerAudioProcessorEditor final : public PhaseVocoderEditorBase
{
public:
    explicit WhisperizerAudioProcessorEditor (WhisperizerAudioProcessor& processorToEdit);
};
