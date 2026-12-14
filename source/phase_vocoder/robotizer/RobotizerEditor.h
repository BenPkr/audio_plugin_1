#pragma once

#include "../PhaseVocoderEditorBase.h"
#include "RobotizerProcessor.h"

class RobotizerAudioProcessorEditor final : public PhaseVocoderEditorBase
{
public:
    explicit RobotizerAudioProcessorEditor (RobotizerAudioProcessor& processorToEdit);
};
