#pragma once

#include <atomic>
#include <vector>

#include "RealtimeSTFT.h"

namespace pv::dsp
{

class SpectralDenoiser final : public RealtimeSTFT
{
public:
    enum class CurveType
    {
        smoothKnee,
        hardFloor
    };

    void prepare (int fftSize, int hopSize, int numChannels);
    void reset() noexcept;

    void setThresholdDb (float decibels) noexcept;
    void setReduction (float amount) noexcept;
    void setCurveType (CurveType type) noexcept;
    void setLearnNoise (bool enabled) noexcept;
    // Copy on the processing thread before forwarding a snapshot to the UI.
    bool copyNoiseProfile (int channel, float* destination, int capacity) const noexcept;

protected:
    void processBins (std::complex<float>* bins, int fftSize, int channel) noexcept override;

private:
    int fftSize_ = 0;
    int numChannels_ = 0;
    std::atomic<float> thresholdDb_ { -45.0f };
    std::atomic<float> reduction_ { 1.0f };
    std::atomic<int> curveType_ { static_cast<int> (CurveType::smoothKnee) };
    std::atomic<bool> learnNoise_ { false };
    std::vector<std::vector<float>> noiseProfiles_;
};

} // namespace pv::dsp
