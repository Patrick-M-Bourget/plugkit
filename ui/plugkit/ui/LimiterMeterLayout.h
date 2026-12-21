#pragma once

#include "LoudnessPanel.h"
#include "MeterLabel.h"
#include "PeakMeter.h"
#include "staple/Tokens.h"

namespace plugkit::ui::limiterMeters
{
constexpr int gap = 8, width = 34, inputWidth = 20;
constexpr int rowHeight = 34, rowGap = 10;

inline PeakMeter::Config inputConfig()
{
    PeakMeter::Config config;
    config.lowDb = -48.0;
    config.highDb = 0.0;
    config.showsNumber = false;
    config.barNames = { "Left", "Right" };
    return config;
}

inline PeakMeter::Config outputConfig (PeakMeter::Orientation orientation, std::function<double()> readCeiling)
{
    auto config = inputConfig();
    config.orientation = orientation;
    config.showsNumber = true;
    if (orientation == PeakMeter::Orientation::lying)
    {
        config.lowDb = -32.0;
        config.scaleStepDb = 4.0;
    }
    config.numberColour = [ceiling = std::move (readCeiling)] (double peak) {
        return PeakMeter::ceilingColour (peak, ceiling());
    };
    return config;
}

inline PeakMeter::Config reductionConfig (PeakMeter::Orientation orientation)
{
    PeakMeter::Config config;
    config.orientation = orientation;
    config.kind = PeakMeter::Kind::reduction;
    config.lowDb = orientation == PeakMeter::Orientation::lying ? -32.0 : -24.0;
    if (orientation == PeakMeter::Orientation::standing) config.barThickness = 10.0f;
    return config;
}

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
