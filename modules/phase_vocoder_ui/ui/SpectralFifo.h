#pragma once

#include <algorithm>
#include <complex>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

namespace pv::gui
{

class SpectralFifo
{
public:
    SpectralFifo (int maximumBins, int frameCapacity = 8)
        : fifo (std::max (2, frameCapacity)),
          frames (static_cast<std::size_t> (std::max (2, frameCapacity)))
    {
        const auto capacity = static_cast<std::size_t> (std::max (0, maximumBins));
        for (auto& frame : frames)
        {
            frame.primary.resize (capacity);
            frame.secondary.resize (capacity);
        }
    }

    bool push (const std::complex<float>* primary,
               const std::complex<float>* secondary,
               int binCount) noexcept
    {
        if (primary == nullptr || binCount <= 0 || frames.empty())
            return false;

        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        fifo.prepareToWrite (1, start1, size1, start2, size2);
        if (size1 + size2 == 0)
            return false;

        const auto slot = static_cast<std::size_t> (size1 > 0 ? start1 : start2);
        auto& frame = frames[slot];
        const auto count = std::min (binCount, static_cast<int> (frame.primary.size()));
        for (int bin = 0; bin < count; ++bin)
        {
            frame.primary[static_cast<std::size_t> (bin)] = std::abs (primary[bin]);
            frame.secondary[static_cast<std::size_t> (bin)] =
                secondary != nullptr ? std::abs (secondary[bin]) : 0.0f;
        }
        frame.binCount = count;
        frame.hasSecondary = secondary != nullptr;
        fifo.finishedWrite (1);
        return true;
    }

    bool pop (float* primary,
              float* secondary,
              int destinationCapacity,
              int& binCount,
              bool& hasSecondary) noexcept
    {
        binCount = 0;
        hasSecondary = false;
        if (primary == nullptr || destinationCapacity <= 0)
            return false;

        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        fifo.prepareToRead (1, start1, size1, start2, size2);
        if (size1 + size2 == 0)
            return false;

        const auto slot = static_cast<std::size_t> (size1 > 0 ? start1 : start2);
        const auto& frame = frames[slot];
        binCount = std::min (destinationCapacity, frame.binCount);
        std::copy_n (frame.primary.data(), binCount, primary);
        hasSecondary = secondary != nullptr && frame.hasSecondary;
        if (hasSecondary)
            std::copy_n (frame.secondary.data(), binCount, secondary);
        fifo.finishedRead (1);
        return true;
    }

private:
    struct Frame
    {
        std::vector<float> primary;
        std::vector<float> secondary;
        int binCount = 0;
        bool hasSecondary = false;
    };

    juce::AbstractFifo fifo;
    std::vector<Frame> frames;
};

} // namespace pv::gui
