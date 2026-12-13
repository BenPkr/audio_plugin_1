#pragma once

#include <complex>
#include <vector>

namespace pv::dsp
{

class PeakPhaseLocker
{
public:
    void prepare (int fftSize);
    void reset() noexcept;

    void process (std::complex<float>* bins,
                  int fftSize,
                  float analysisHop,
                  float scaleRatio) noexcept;

private:
    int fftSize_ = 0;
    bool hasPreviousFrame_ = false;
    std::vector<int> previousPeaks_;
    std::vector<int> currentPeaks_;
    std::vector<float> magnitudes_;
    std::vector<float> inputPhases_;
    std::vector<float> previousInputPhases_;
    std::vector<float> previousOutputPhases_;
    std::vector<float> peakRotations_;
};

} // namespace pv::dsp
