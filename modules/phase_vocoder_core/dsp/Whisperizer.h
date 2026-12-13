#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

#include "RealtimeSTFT.h"

namespace pv::dsp
{

class Whisperizer final : public RealtimeSTFT
{
public:
    enum class Mode
    {
        phaseRandomize,
        magnitudeNoise,
        hybrid
    };

    void prepare (int fftSize, int hopSize, double sampleRate, int numChannels,
                  std::uint32_t randomSeed = 0x6d2b79f5u);

    void setMode (Mode mode) noexcept;
    void setBreathiness (float percent) noexcept;
    void setHighPassFrequency (float frequencyHz) noexcept;

protected:
    void processBins (std::complex<float>* bins, int fftSize, int channel) noexcept override;

private:
    static std::uint32_t nextRandom (std::uint32_t& state) noexcept;
    static float randomUnit (std::uint32_t& state) noexcept;

    int fftSize_ = 0;
    float sampleRate_ = 0.0f;
    std::atomic<int> mode_ { static_cast<int> (Mode::phaseRandomize) };
    std::atomic<float> breathiness_ { 1.0f };
    std::atomic<float> highPassFrequency_ { 120.0f };
    std::vector<std::uint32_t> randomStates_;
};

} // namespace pv::dsp
