/*
    BEGIN_JUCE_MODULE_DECLARATION

     ID:               phase_vocoder_core
     vendor:           Parker Audio
     version:          1.0.0
     name:             Phase Vocoder Core
     description:      Real-time phase-vocoder DSP building blocks
     website:          https://github.com/BenPkr/audio_plugin_1
     license:          MIT
     minimumCppStandard: 17
     dependencies:     juce_dsp

    END_JUCE_MODULE_DECLARATION
*/

#pragma once

#include "dsp/BufferedSTFT.h"
#include "dsp/CircularAudioBuffer.h"
#include "dsp/OfflineTimeStretcher.h"
#include "dsp/PeakPhaseLocker.h"
#include "dsp/PhaseVocoderMath.h"
#include "dsp/PitchShifter.h"
#include "dsp/RealtimeSTFT.h"
#include "dsp/Robotizer.h"
#include "dsp/SpectralDenoiser.h"
#include "dsp/SpectralMutator.h"
#include "dsp/Whisperizer.h"
