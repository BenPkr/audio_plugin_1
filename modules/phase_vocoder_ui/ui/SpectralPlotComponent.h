#pragma once

#include "SpectralFifo.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace pv::gui
{

class SpectralPlotComponent final : public juce::Component
{
public:
    explicit SpectralPlotComponent (SpectralFifo& source, int maximumBins);

    void poll() noexcept;
    void paint (juce::Graphics& graphics) override;

private:
    SpectralFifo& fifo;
    std::vector<float> primary;
    std::vector<float> secondary;
    int binCount = 0;
    bool hasSecondary = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectralPlotComponent)
};

} // namespace pv::gui
