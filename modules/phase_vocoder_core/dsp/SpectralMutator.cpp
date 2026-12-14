#include "SpectralMutator.h"

#include "PhaseVocoderMath.h"

#include <algorithm>
#include <cmath>

namespace pv::dsp
{

void SpectralMutator::prepare (int fftSize) noexcept
{
    fftSize_ = isPowerOfTwo (fftSize) && fftSize >= 2 ? fftSize : 0;
}

void SpectralMutator::setMagnitudeMode (MagnitudeMode mode) noexcept
{
    magnitudeMode_.store (static_cast<int> (mode), std::memory_order_relaxed);
}

void SpectralMutator::setMagnitudeMorph (float amount) noexcept
{
    if (std::isfinite (amount))
        magnitudeMorph_.store (std::clamp (amount, 0.0f, 100.0f) * 0.01f,
                               std::memory_order_relaxed);
}

void SpectralMutator::setPhaseMode (PhaseMode mode) noexcept
{
    phaseMode_.store (static_cast<int> (mode), std::memory_order_relaxed);
}

void SpectralMutator::setPhaseMorph (float amount) noexcept
{
    if (std::isfinite (amount))
        phaseMorph_.store (std::clamp (amount, 0.0f, 100.0f) * 0.01f,
                           std::memory_order_relaxed);
}

void SpectralMutator::setMaskThresholdDb (float decibels) noexcept
{
    if (std::isfinite (decibels))
        maskThresholdDb_.store (std::clamp (decibels, -60.0f, 0.0f), std::memory_order_relaxed);
}

void SpectralMutator::processBins (std::complex<float>* mainBins,
                                  const std::complex<float>* sidechainBins,
                                  int fftSize) const noexcept
{
    if (mainBins == nullptr || fftSize != fftSize_)
        return;

    const auto halfSize = fftSize_ / 2;
    const auto magnitudeMode = static_cast<MagnitudeMode> (
        magnitudeMode_.load (std::memory_order_relaxed));
    const auto phaseMode = static_cast<PhaseMode> (
        phaseMode_.load (std::memory_order_relaxed));
    const auto magnitudeMorph = magnitudeMorph_.load (std::memory_order_relaxed);
    const auto phaseMorph = phaseMorph_.load (std::memory_order_relaxed);
    const auto maskThreshold = std::pow (10.0f,
                                         maskThresholdDb_.load (std::memory_order_relaxed) / 20.0f);
    const auto spectrumScale = static_cast<float> (halfSize);

    for (int bin = 0; bin <= halfSize; ++bin)
    {
        const auto mainMagnitude = std::abs (mainBins[bin]);
        const auto sidechainMagnitude = sidechainBins != nullptr
                                      ? std::abs (sidechainBins[bin])
                                      : 0.0f;
        const auto mainPhase = std::arg (mainBins[bin]);
        const auto sidechainPhase = sidechainBins != nullptr
                                  ? std::arg (sidechainBins[bin])
                                  : 0.0f;
        float outputMagnitude = mainMagnitude;
        float outputPhase = mainPhase;

        switch (magnitudeMode)
        {
            case MagnitudeMode::morph:
                outputMagnitude = (1.0f - magnitudeMorph) * mainMagnitude
                                + magnitudeMorph * sidechainMagnitude;
                break;
            case MagnitudeMode::multiply:
                outputMagnitude = mainMagnitude * sidechainMagnitude / spectrumScale;
                break;
            case MagnitudeMode::add:
                outputMagnitude = mainMagnitude + sidechainMagnitude;
                break;
            case MagnitudeMode::sidechainGate:
                outputMagnitude = sidechainMagnitude / spectrumScale > maskThreshold
                                ? mainMagnitude
                                : 0.0f;
                break;
        }

        switch (phaseMode)
        {
            case PhaseMode::morph:
                outputPhase = mainPhase + phaseMorph * princarg (sidechainPhase - mainPhase);
                break;
            case PhaseMode::mainOnly:
                outputPhase = mainPhase;
                break;
            case PhaseMode::sidechainOnly:
                outputPhase = sidechainPhase;
                break;
            case PhaseMode::doubleHop:
                outputPhase = princarg (2.0f * mainPhase);
                break;
        }

        mainBins[bin] = std::polar (outputMagnitude, outputPhase);
    }

    mainBins[0] = { mainBins[0].real(), 0.0f };
    mainBins[halfSize] = { mainBins[halfSize].real(), 0.0f };

    for (int bin = 1; bin < halfSize; ++bin)
        mainBins[fftSize_ - bin] = std::conj (mainBins[bin]);
}

} // namespace pv::dsp
