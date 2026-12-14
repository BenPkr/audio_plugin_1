#include "SpectralPlotComponent.h"

#include <algorithm>
#include <cmath>

namespace pv::gui
{

SpectralPlotComponent::SpectralPlotComponent (SpectralFifo& source, int maximumBins)
    : fifo (source),
      primary (static_cast<std::size_t> (std::max (0, maximumBins))),
      secondary (static_cast<std::size_t> (std::max (0, maximumBins)))
{
}

void SpectralPlotComponent::poll() noexcept
{
    auto updated = false;
    int nextCount = 0;
    bool nextHasSecondary = false;
    while (fifo.pop (primary.data(), secondary.data(), static_cast<int> (primary.size()),
                     nextCount, nextHasSecondary))
    {
        binCount = nextCount;
        hasSecondary = nextHasSecondary;
        updated = true;
    }

    if (updated)
        repaint();
}

void SpectralPlotComponent::paint (juce::Graphics& graphics)
{
    auto bounds = getLocalBounds().toFloat();
    graphics.fillAll (juce::Colour (0xff171a20));
    graphics.setColour (juce::Colour (0xff424a55));
    for (int row = 1; row < 4; ++row)
        graphics.drawHorizontalLine (juce::roundToInt (bounds.getY() + bounds.getHeight()
                                     * static_cast<float> (row) / 4.0f),
                                     bounds.getX(), bounds.getRight());

    if (binCount < 2)
        return;

    const auto primaryMaximum = *std::max_element (primary.begin(), primary.begin() + binCount);
    auto maximum = std::max (primaryMaximum, 1.0e-9f);
    if (hasSecondary)
        maximum = std::max (maximum, *std::max_element (secondary.begin(), secondary.begin() + binCount));
    const auto plot = bounds.reduced (8.0f);

    const auto drawTrace = [&] (const std::vector<float>& spectrum, juce::Colour colour)
    {
        juce::Path path;
        for (int bin = 0; bin < binCount; ++bin)
        {
            const auto x = plot.getX() + plot.getWidth() * static_cast<float> (bin)
                         / static_cast<float> (binCount - 1);
            const auto normalized = std::log1p (9.0f * spectrum[static_cast<std::size_t> (bin)] / maximum)
                                  / std::log (10.0f);
            const auto y = plot.getBottom() - normalized * plot.getHeight();
            if (bin == 0)
                path.startNewSubPath (x, y);
            else
                path.lineTo (x, y);
        }
        graphics.setColour (colour);
        graphics.strokePath (path, juce::PathStrokeType (1.5f));
    };

    if (hasSecondary)
        drawTrace (secondary, juce::Colour (0xff9299a5));
    drawTrace (primary, juce::Colour (0xff43d9c2));

    graphics.setColour (juce::Colour (0xffaeb7c2));
    graphics.setFont (juce::FontOptions (10.0f));
    graphics.drawText ("0", getLocalBounds().removeFromBottom (16).removeFromLeft (30),
                       juce::Justification::centredLeft);
    graphics.drawText ("Nyquist", getLocalBounds().removeFromBottom (16).removeFromRight (50),
                       juce::Justification::centredRight);
}

} // namespace pv::gui
