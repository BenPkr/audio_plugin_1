#pragma once

#include <atomic>
#include <complex>

namespace pv::dsp
{

class SpectralMutator
{
public:
    enum class MagnitudeMode
    {
        morph,
        multiply,
        add,
        sidechainGate
    };

    enum class PhaseMode
    {
        morph,
        mainOnly,
        sidechainOnly,
        doubleHop
    };

    void prepare (int fftSize) noexcept;

    void setMagnitudeMode (MagnitudeMode mode) noexcept;
    void setMagnitudeMorph (float amount) noexcept;
    void setPhaseMode (PhaseMode mode) noexcept;
    void setPhaseMorph (float amount) noexcept;
    void setMaskThresholdDb (float decibels) noexcept;

    void processBins (std::complex<float>* mainBins,
                      const std::complex<float>* sidechainBins,
                      int fftSize) const noexcept;

private:
    int fftSize_ = 0;
    std::atomic<int> magnitudeMode_ { static_cast<int> (MagnitudeMode::morph) };
    std::atomic<float> magnitudeMorph_ { 0.5f };
    std::atomic<int> phaseMode_ { static_cast<int> (PhaseMode::morph) };
    std::atomic<float> phaseMorph_ { 0.5f };
    std::atomic<float> maskThresholdDb_ { -30.0f };
};

} // namespace pv::dsp
