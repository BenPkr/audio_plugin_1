#pragma once

#include "../PhaseVocoderEditorBase.h"
#include "TimeStretcherProcessor.h"

class TimeStretcherAudioProcessorEditor final : public PhaseVocoderEditorBase
{
public:
    explicit TimeStretcherAudioProcessorEditor (TimeStretcherAudioProcessor& processorToEdit);
};
