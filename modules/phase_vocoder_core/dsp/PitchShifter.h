#pragma once

#include <atomic>
#include <complex>
#include <cstdint>
#include <vector>

#include "PeakPhaseLocker.h"

namespace pv::dsp
{

class PitchShifter
{
public:
    void prepare (int fftSize, int analysisHop, int numChannels);
    void reset() noexcept;

    void setPitchRatio (float ratio) noexcept;
    void setPitchShift (float semitones, float cents) noexcept;
    float getPitchRatio() const noexcept;
    void setPeakLocked (bool enabled) noexcept;

    int getFFTSize() const noexcept { return fftSize_; }
    int getRequiredGrainLength() const noexcept;

    void processBins (std::complex<float>* bins, int fftSize, int channel) noexcept;
    bool resampleGrain (const float* input, float* output, int outputCapacity,
                        int& outputLength) const noexcept;

private:
    int fftSize_ = 0;
    int analysisHop_ = 0;
    int numChannels_ = 0;
    std::atomic<float> pitchRatio_ { 1.0f };
    std::atomic<bool> peakLocked_ { true };
    float currentFrameRatio_ = 1.0f;
    std::vector<float> analysisWindow_;
    std::vector<std::vector<float>> previousInputPhases_;
    std::vector<std::vector<float>> previousOutputPhases_;
    std::vector<PeakPhaseLocker> phaseLockers_;
    std::vector<std::uint8_t> hasPreviousFrame_;
    bool hasCurrentFrameRatio_ = false;
};

} // namespace pv::dsp
