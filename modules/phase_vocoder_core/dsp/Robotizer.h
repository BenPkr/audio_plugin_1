#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

#include "RealtimeSTFT.h"

namespace pv::dsp
{

class Robotizer final : public RealtimeSTFT
{
public:
    void prepare (int fftSize, double sampleRate, int numChannels);
    void reset() noexcept;

    void setRobotFrequency (float frequencyHz) noexcept;
    void setMidiTracking (bool enabled) noexcept;
    void setMidiNote (int noteNumber, bool held) noexcept;

    float getTargetFrequency() const noexcept;

protected:
    void processBins (std::complex<float>* bins, int fftSize, int channel) noexcept override;

private:
    float getAnalysisHopForFrequency (float frequencyHz) const noexcept;

    int fftSize_ = 0;
    float sampleRate_ = 0.0f;
    float currentHop_ = 0.0f;
    std::atomic<float> robotFrequency_ { 110.0f };
    std::atomic<bool> midiTracking_ { false };
    std::atomic<bool> midiNoteHeld_ { false };
    std::atomic<int> midiNoteNumber_ { 69 };
    std::vector<std::vector<float>> magnitudeEnvelopes_;
    std::vector<std::uint8_t> hasMagnitudeEnvelope_;
};

} // namespace pv::dsp
