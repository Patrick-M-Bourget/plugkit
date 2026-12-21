#pragma once

#include "LoudnessPanel.h"
#include "MeterLabel.h"
#include "staple/Tokens.h"

namespace plugkit::ui::limiterMeters
{
constexpr int gap = 8, width = 34, inputWidth = 20;
constexpr int rowHeight = 34, rowGap = 10;

// The input has no numeric readout. Keep it narrow and give the display any
// space released when the loudness panel closes.
inline void full (juce::Rectangle<int> area, juce::Component& display,
                  juce::Component& input, MeterLabel& inLabel, juce::Component& reduction, MeterLabel& grLabel,
                  juce::Component& output, MeterLabel& outLabel, juce::Component& loudness)
{
    constexpr int margin = staple::tokens::layout::gap;
    area.removeFromBottom (margin);
    inLabel.place (input, area.removeFromLeft (inputWidth));
    area.removeFromLeft (margin);
    if (loudness.isVisible())
    {
        loudness.setBounds (area.removeFromRight (LoudnessPanel::standingWidth));
        area.removeFromRight (gap);
    }
    outLabel.place (output, area.removeFromRight (width));
    area.removeFromRight (gap);
    grLabel.place (reduction, area.removeFromRight (width));
    area.removeFromRight (margin);
    display.setBounds (area);
}

inline void compact (juce::Rectangle<int> area, juce::Component& scale, int scaleWidth,
                     juce::Component& output, juce::Component& reduction, juce::Component& loudness)
{
    area.removeFromTop (rowGap);
    auto meters = area.removeFromTop (std::max (2 * rowHeight + rowGap, LoudnessPanel::lyingHeight))
                      .reduced (staple::tokens::layout::gap, 0);
    scale.setBounds (meters.removeFromLeft (std::max (92, scaleWidth)).removeFromTop (staple::tokens::footer::itemHeight));
    meters.removeFromLeft (rowGap * 2);
    loudness.setBounds (meters);
    output.setBounds (meters.removeFromTop (rowHeight));
    meters.removeFromTop (rowGap);
    reduction.setBounds (meters.removeFromTop (rowHeight));
}
} // namespace plugkit::ui::limiterMeters
