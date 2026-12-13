#pragma once

#include <atomic>
#include <complex>
#include <cstdint>
#include <vector>

#include "BufferedSTFT.h"
#include "PeakPhaseLocker.h"

namespace pv::dsp
{

class TimeStretcher final : public BufferedSTFT
{
public:
    void prepare (int fftSize, int synthesisHop, int numChannels);
    void reset() noexcept;

    void setStretchRatio (float ratio) noexcept;
    float getStretchRatio() const noexcept;
    void setPeakLocked (bool enabled) noexcept;
    void processSpectrum (std::complex<float>* bins, int fftSize, int channel) noexcept
    {
        processBins (bins, fftSize, channel);
    }

protected:
    void processBins (std::complex<float>* bins, int fftSize, int channel) noexcept override;

private:
    int fftSize_ = 0;
    int numChannels_ = 0;
    int synthesisHop_ = 0;
    std::atomic<float> stretchRatio_ { 1.0f };
    std::atomic<bool> peakLocked_ { true };
    std::vector<std::vector<float>> previousInputPhases_;
    std::vector<std::vector<float>> previousOutputPhases_;
    std::vector<PeakPhaseLocker> phaseLockers_;
    std::vector<std::uint8_t> hasPreviousFrame_;
};

} // namespace pv::dsp
