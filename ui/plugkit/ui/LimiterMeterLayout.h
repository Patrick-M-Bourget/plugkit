#pragma once

#include "LimiterDisplay.h"
#include "LimiterStrip.h"
#include "MeterLabel.h"
#include "PeakMeter.h"
#include "staple/Tokens.h"

namespace plugkit::ui::limiterMeters
{
constexpr int gap = 8, width = 60, inputWidth = 54, grWidth = 56;

inline PeakMeter::Config inputConfig()
{
    PeakMeter::Config config;
    config.lowDb = -48.0;
    config.highDb = 12.0;
    config.showsNumber = true;
    config.showUnit = true;
    config.barNames = { "Left", "Right" };
    return config;
}

inline PeakMeter::Config outputConfig (PeakMeter::Orientation orientation, std::function<double()> readCeiling,
                                        std::function<double (int)> peakDb = {}, std::function<bool()> truePeak = {})
{
    auto config = inputConfig();
    config.orientation = orientation;
    config.highDb = 0.0;
    config.scaleStepDb = 6.0;
    config.peakDb = std::move (peakDb);
    config.truePeak = std::move (truePeak);
    if (orientation == PeakMeter::Orientation::lying)
    {
        config.rowLabel = "OUT";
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
    config.lowDb = orientation == PeakMeter::Orientation::lying ? -32.0 : -12.0;
    config.showUnit = true;
    if (orientation == PeakMeter::Orientation::lying) config.rowLabel = "GR";
    if (orientation == PeakMeter::Orientation::standing)
    {
        config.barThickness = 10.0f;
        config.scaleStepDb = 3.0;
        config.numberColour = [] (double peak) { return peak > 12.0 ? staple::tokens::colour::dynRange : staple::tokens::colour::text1; };
    }
    return config;
}

// Keep the driven input and output readouts aligned with the GR rail.
inline void layout (bool compact, juce::Rectangle<int> area, LimiterStrip& strip, LimiterDisplay& display,
                  juce::Component& input, MeterLabel& inLabel, juce::Component& reduction, MeterLabel& grLabel,
                  PeakMeter& output, MeterLabel& outLabel)
{
    constexpr int margin = staple::tokens::layout::gap;
    strip.setCompact (compact);
    if (! compact) strip.setBounds (area.removeFromBottom (strip.idealHeight()));
    area.removeFromBottom (margin);
    inLabel.place (input, area.removeFromLeft (inputWidth));
    if (compact)
    {
        // The wheel owns a narrow column next to the driven signal. Use the same
        // display and meters in both layouts, including their holds and zoom.
        strip.setBounds (area.removeFromLeft (200));
    }
    else
        area.removeFromLeft (margin);
    auto rails = area.removeFromRight (grWidth + gap + width);
    const auto readout = rails.removeFromBottom (static_cast<int> (CeilingLine::pillHeight));
    rails.removeFromBottom (4);
    outLabel.place (output, rails.removeFromRight (width));
    outLabel.setBounds (outLabel.getBounds().withTrimmedLeft (22));
    grLabel.place (reduction, rails.removeFromLeft (grWidth));
    grLabel.setBounds (grLabel.getBounds().withTrimmedLeft (22));
    area.removeFromRight (margin);
    display.setBounds (area);

    // One slider spans the graph and the OUT rail. Only the line, marker
    // and value accept gestures. The meter still owns its held-peak reset.
    auto& ceiling = display.ceilingLine();
    if (auto* parent = display.getParentComponent())
    {
        if (ceiling.getParentComponent() != parent) parent->addAndMakeVisible (ceiling);
        ceiling.setExplicitFocusOrder (output.getExplicitFocusOrder() + 1);
        ceiling.placeOnMeter (output, area.withTrimmedTop (display.views().getY()), readout);
    }
}

} // namespace plugkit::ui::limiterMeters
