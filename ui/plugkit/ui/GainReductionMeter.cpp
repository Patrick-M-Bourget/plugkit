// New in plugkit, lifted from comp1's plugin/GainReductionMeter.cpp (comp1 at 754016a): see GainReductionMeter.h.

#include "plugkit/ui/GlobalBypassFade.h"
#include "GainReductionMeter.h"

#include "Accessibility.h"
#include "MeterNumber.h"
#include "staple/Fonts.h"
#include "staple/Tokens.h"

#include <algorithm>
#include <cmath>

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;
} // namespace

GainReductionMeter::GainReductionMeter (std::unique_ptr<LevelReading> r, const juce::String& name, double scaleDb)
    : EditorTick::Client (static_cast<juce::Component&> (*this)), reading (std::move (r)), scale (scaleDb), labelStep (labelStepFor (scaleDb))
{
    jassert (reading != nullptr);
    jassert (scaleDb > 0.0);
    setName (name);
    setTitle (name);
    setTooltip (name);
    setWantsKeyboardFocus (false);
    setInterceptsMouseClicks (false, false);
}

double GainReductionMeter::position (double db) const { return std::clamp (db / scale, 0.0, 1.0); }

double GainReductionMeter::labelStepFor (double scaleDb)
{
    constexpr int maxSteps = 5;
    for (const double step : { 1.0, 2.0, 3.0, 6.0, 12.0, 18.0, 24.0 })
        if (scaleDb <= step * maxSteps)
            return step;
    return 30.0 * std::ceil (scaleDb / (30.0 * maxSteps));
}

void GainReductionMeter::tick (double seconds)
{
    const double level = reading->next (seconds) * GlobalBypassFade::signalActivity (*this);
    if (juce::exactlyEqual (level, shown))
        return;
    // Repainted only where the bar was or is now.
    const auto area = barArea();
    const float was = area.getY() + area.getHeight() * static_cast<float> (position (shown));
    shown = level;
    const float now = area.getY() + area.getHeight() * static_cast<float> (position (shown));
    if (! juce::exactlyEqual (was, now))
        repaint (area.withY (area.getY() - 1.0f).withBottom (std::max (was, now) + 1.0f).getSmallestIntegerContainer());
}

void GainReductionMeter::showNumberAbove (bool shownAbove)
{
    if (numberAbove == shownAbove)
        return;
    numberAbove = shownAbove;
    repaint();
}

juce::String GainReductionMeter::numberText() const { return meterNumberText (shown); }

juce::Rectangle<float> GainReductionMeter::barArea() const
{
    auto area = getLocalBounds().toFloat();
    if (numberAbove)
    {
        area.removeFromTop (static_cast<float> (meterNumberHeight + meterNumberGap));
        return area.withSizeKeepingCentre (std::min (area.getWidth(), numberBarWidth), area.getHeight());
    }
    area.removeFromTop (static_cast<float> (labelHeight) / 2.0f);
    area.removeFromBottom (static_cast<float> (labelHeight) / 2.0f);
    return area.removeFromRight (area.getWidth() / 2.0f).reduced (static_cast<float> (barInset) / 2.0f, 0.0f);
}

void GainReductionMeter::paint (juce::Graphics& g)
{
    const auto bar = barArea();
    // The rail, in the design system's meter track, which every meter's bar runs in, then the bar hanging from its top.
    g.setColour (colour::meterTrack);
    g.fillRoundedRectangle (bar, size::r1 / 2.0f);
    if (shown > 0.0)
    {
        const auto filled = bar.withHeight (bar.getHeight() * static_cast<float> (position (shown)));
        g.setGradientFill (juce::ColourGradient::vertical (colour::dynRange, bar.getY(), colour::dynRangeInner, bar.getBottom()));
        g.fillRect (filled);
    }
    if (numberAbove)
    {
        paintMeterNumber (g, getLocalBounds().removeFromTop (meterNumberHeight), numberText());
        return;
    }
    // The scale, every labelStepDb(), to the bar's left; a step that doesn't land on scaleDb() leaves its end bare.
    g.setFont (staple::font (size::fs1));
    g.setColour (colour::text3);
    const auto labels = getLocalBounds().toFloat().withRight (bar.getX() - 2.0f);
    for (int k = 0; static_cast<double> (k) * labelStep <= scale + 1.0e-9; ++k)
    {
        const double db = static_cast<double> (k) * labelStep;
        const float y = bar.getY() + bar.getHeight() * static_cast<float> (position (db));
        g.drawText (juce::String (juce::roundToInt (db)),
                    labels.withY (y - static_cast<float> (labelHeight) / 2.0f).withHeight (static_cast<float> (labelHeight)),
                    juce::Justification::centredRight,
                    false);
    }
}

std::unique_ptr<juce::AccessibilityHandler> GainReductionMeter::createAccessibilityHandler()
{
    return accessibility::handler (*this, juce::AccessibilityRole::progressBar, [this] { return juce::String (shown, 1) + " dB"; });
}

} // namespace plugkit::ui
