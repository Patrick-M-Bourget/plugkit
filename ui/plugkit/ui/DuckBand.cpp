// New in plugkit, lifted from delay1's plugin/Visualizer.cpp (delay1 at 81e7f1b): its Duck band.

#include "DuckBand.h"

#include "InputHistory.h"
#include "staple/Tokens.h"

#include <algorithm>
#include <cstddef>

namespace plugkit::ui
{

std::vector<double> DuckBand::amounts (std::span<const double> keyDb)
{
    const auto count = static_cast<int> (keyDb.size());
    std::vector<double> envelope (keyDb.size()), held (keyDb.size()), ramped (keyDb.size());
    InputHistory::envelope (keyDb, envelope);
    // Played within holdBins: held over the gaps between notes.
    for (int b = 0; b < count; ++b)
        for (int k = -holdBins; k <= holdBins; ++k)
            if (const int at = b + k; at >= 0 && at < count)
                held[static_cast<std::size_t> (b)] = std::max (held[static_cast<std::size_t> (b)], envelope[static_cast<std::size_t> (at)] > keyShare ? 1.0 : 0.0);
    // Averaged over rampBins either side: ramping in and out.
    for (int b = 0; b < count; ++b)
    {
        double sum = 0.0;
        int n = 0;
        for (int k = -rampBins; k <= rampBins; ++k)
            if (const int at = b + k; at >= 0 && at < count)
            {
                sum += held[static_cast<std::size_t> (at)];
                ++n;
            }
        ramped[static_cast<std::size_t> (b)] = sum / n;
    }
    return ramped;
}

void DuckBand::paint (juce::Graphics& g, juce::Rectangle<float> plot, std::span<const double> amounts, double duck)
{
    const auto count = static_cast<int> (amounts.size());
    if (duck <= 0.0 || count < 2)
        return;
    const float half = plot.getHeight() / 2.0f;
    const auto x = [&] (int b) { return plot.getX() + plot.getWidth() * static_cast<float> (b) / static_cast<float> (count - 1); };
    const auto depthAt = [&] (int b) { return static_cast<float> (2.0 + duck * 0.12 * half * amounts[static_cast<std::size_t> (b)]); };
    juce::Path top, bottom;
    top.startNewSubPath (plot.getX(), plot.getY());
    bottom.startNewSubPath (plot.getX(), plot.getBottom());
    for (int b = 0; b < count; ++b)
    {
        top.lineTo (x (b), plot.getY() + depthAt (b));
        bottom.lineTo (x (b), plot.getBottom() - depthAt (b));
    }
    top.lineTo (plot.getRight(), plot.getY());
    bottom.lineTo (plot.getRight(), plot.getBottom());
    top.closeSubPath();
    bottom.closeSubPath();
    const auto red = staple::tokens::colour::dynRange;
    for (auto* band : { &top, &bottom })
    {
        g.setColour (red.withAlpha (0.22f));
        g.fillPath (*band);
        g.setColour (red.withAlpha (0.75f));
        g.strokePath (*band, juce::PathStrokeType (1.2f));
    }
}

} // namespace plugkit::ui
