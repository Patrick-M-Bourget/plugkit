// New in plugkit: see PeakMeter.h.

#include "plugkit/ui/GlobalBypassFade.h"
#include "PeakMeter.h"

#include "Accessibility.h"
#include "ValueText.h"
#include "staple/Fonts.h"
#include "staple/Help.h"
#include "staple/Tokens.h"

#include <algorithm>
#include <cmath>

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

constexpr float corner = 1.0f;
} // namespace

PeakMeter::PeakMeter (std::vector<std::unique_ptr<LevelReading>> r, const juce::String& name, Config config)
    : EditorTick::Client (static_cast<juce::Component&> (*this)), readings (std::move (r)), settings (std::move (config))
{
    const auto count = settings.peakDb ? static_cast<std::size_t> (settings.barNames.size()) : readings.size();
    jassert (count > 0);
    readsTruePeak = settings.truePeak && settings.truePeak();
    jassert (settings.highDb > settings.lowDb || settings.kind == Kind::reduction);
    held = rest();
    shown.assign (count, rest());
    ticks.assign (count, rest());
    tickHeldFor.assign (count, 0.0);
    setName (name);
    setTitle (name);
    setTooltip (name + ". Click to reset its peak.");
    staple::setHelp (*this, reduction() ? "Click or press Space to reset maximum reduction." : "Click or press Space to reset the peak.");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setHasFocusOutline (true);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
}

PeakMeter::~PeakMeter() = default;

juce::Colour PeakMeter::ceilingColour (double heldDb, double ceilingDb)
{
    if (heldDb <= ceilingDb + 0.05)
        return colour::meter1;
    return heldDb > 0.0 ? colour::meterClip : colour::text1;
}

double PeakMeter::position (double db) const
{
    if (! std::isfinite (db))
        return reduction() && db > 0.0 ? 1.0 : 0.0;
    if (reduction())
        return std::clamp (db / std::abs (settings.lowDb), 0.0, 1.0);
    return std::clamp ((db - settings.lowDb) / (settings.highDb - settings.lowDb), 0.0, 1.0);
}

juce::String PeakMeter::numberText() const
{
    if (! reduction() && held <= rest())
        return meterNumberText (-std::numeric_limits<double>::infinity());
    return meterNumberText (held);
}

juce::String PeakMeter::unit() const { return reduction() ? "dB" : readsTruePeak ? "dBTP" : "dBFS"; }

void PeakMeter::reset()
{
    ++*resetSerial;
    clearHold();
    wake();
    repaint();
}

void PeakMeter::clearHold()
{
    lastReset = *resetSerial;
    held = rest();
    std::fill (ticks.begin(), ticks.end(), rest());
    std::fill (tickHeldFor.begin(), tickHeldFor.end(), 0.0);
    std::fill (shown.begin(), shown.end(), rest());
    moving = true;
}

void PeakMeter::setMono (bool mono)
{
    if (monoInput == mono || shown.size() != 2) return;
    monoInput = mono;
    clearHold();
    repaint();
}

void PeakMeter::tick (double seconds)
{
    const bool tp = settings.truePeak && settings.truePeak();
    bool changed = tp != readsTruePeak || lastReset != *resetSerial;
    if (changed) clearHold();
    readsTruePeak = tp;
    // History readers latch the loudest frame until consumed. Keep the
    // inactive lane drained so its old peak cannot return on stereo recall.
    if (monoInput && ! settings.peakDb) readings[1]->next (seconds);
    for (size_t i = 0; i < static_cast<size_t> (bars()); ++i)
    {
        const double peak = settings.peakDb ? settings.peakDb (static_cast<int> (i)) : readings[i]->next (seconds);
        const double raw = std::max ({ rest(), peak, shown[i] - LevelBallistics::fallDbPerSecond * seconds });
        const auto activity = GlobalBypassFade::signalActivity (*this);
        const double level = activity >= 1 ? raw : rest() + activity * (std::max (rest(), raw) - rest());
        if (activity < 1)
        {
            if (i == 0) held = rest();
            ticks[i] = level;
        }
        if (std::abs (level - shown[i]) > 0.01 && (position (level) > 0.0 || position (shown[i]) > 0.0))
            changed = true;
        shown[i] = level;
        // The tick holds the highest peak a second, then falls as the bar does, never below it.
        if (level >= ticks[i])
        {
            changed |= level > ticks[i];
            ticks[i] = level;
            tickHeldFor[i] = 0.0;
        }
        else if ((tickHeldFor[i] += seconds) > holdSeconds)
        {
            changed |= position (ticks[i]) > 0.0;
            ticks[i] = std::max (level, ticks[i] - LevelBallistics::fallDbPerSecond * seconds);
        }
        if (activity >= 1 && peak > held)
        {
            held = peak;
            changed = true;
        }
    }
    moving = changed;
    if (changed)
        repaint();
}

juce::Rectangle<float> PeakMeter::numberArea() const
{
    if (! settings.showsNumber)
        return {};
    auto area = getLocalBounds().toFloat();
    if (lying())
        return area.removeFromRight (settings.showUnit ? 76.0f : lyingNumberWidth).withTrimmedTop (settings.scaleStepDb > 0.0 ? scaleHeight : 0.0f);
    return area.removeFromTop (static_cast<float> (meterNumberHeight));
}

juce::Rectangle<float> PeakMeter::scaleArea() const
{
    if (settings.scaleStepDb <= 0.0)
        return {};
    auto area = getLocalBounds().toFloat();
    if (lying())
    {
        if (settings.showsNumber)
            area.removeFromRight (numberArea().getWidth() + 4.0f);
        if (settings.rowLabel.isNotEmpty()) area.removeFromLeft (36.0f);
        return area.removeFromTop (scaleHeight);
    }
    if (settings.showsNumber)
        area.removeFromTop (static_cast<float> (meterNumberHeight + meterNumberGap + (settings.showUnit ? meterNumberHeight : 0)));
    return area.removeFromLeft (scaleWidth);
}

juce::Rectangle<float> PeakMeter::barsArea() const
{
    auto area = getLocalBounds().toFloat();
    const float across = static_cast<float> (bars()) * settings.barThickness + static_cast<float> (bars() - 1) * settings.barGap;
    if (lying())
    {
        if (settings.showsNumber)
            area.removeFromRight (numberArea().getWidth() + 4.0f);
        if (settings.rowLabel.isNotEmpty()) area.removeFromLeft (36.0f);
        if (settings.scaleStepDb > 0.0)
            area.removeFromTop (scaleHeight + 2.0f);
        return area.withHeight (std::min (area.getHeight(), across));
    }
    if (settings.showsNumber)
        area.removeFromTop (static_cast<float> (meterNumberHeight + meterNumberGap + (settings.showUnit ? meterNumberHeight : 0)));
    if (settings.scaleStepDb > 0.0)
        area.removeFromLeft (scaleWidth);
    const float width = std::min (area.getWidth(), across);
    return area.withSizeKeepingCentre (width, area.getHeight()).withX (std::floor (area.getCentreX() - width / 2.0f));
}

juce::Rectangle<float> PeakMeter::barArea (int bar) const
{
    const auto area = barsArea();
    const float offset = static_cast<float> (bar) * (settings.barThickness + settings.barGap);
    if (lying())
        return { area.getX(), area.getY() + offset, area.getWidth(), settings.barThickness };
    return { area.getX() + offset, area.getY(), settings.barThickness, area.getHeight() };
}

void PeakMeter::paint (juce::Graphics& g)
{
    const auto area = barsArea();
    if (area.isEmpty())
        return;
    // Along the bars, where a level reaches: from the bottom up (the left along) for a level, from the top down (the right
    // back) for a reduction.
    const auto along = [this, &area] (double db) {
        const float p = static_cast<float> (position (db));
        if (lying())
            return reduction() ? area.getRight() - p * area.getWidth() : area.getX() + p * area.getWidth();
        return reduction() ? area.getY() + p * area.getHeight() : area.getBottom() - p * area.getHeight();
    };

    // The meters' gradient, fixed to the scale: meter2 from −16 dB, meter3 from −6, meterClip from 0.
    const auto stop = [this] (double db) { return std::clamp (position (db) / std::max (1.0e-6, position (0.0)), 0.0, 1.0); };
    juce::ColourGradient gradient = lying() ? juce::ColourGradient (colour::meter1, along (settings.lowDb), 0.0f, colour::meterClip, along (0.0), 0.0f, false)
                                            : juce::ColourGradient (colour::meter1, 0.0f, along (settings.lowDb), colour::meterClip, 0.0f, along (0.0), false);
    gradient.addColour (stop (-16.0), colour::meter2);
    gradient.addColour (stop (-6.0), colour::meter3);

    for (int b = 0; b < bars(); ++b)
    {
        const auto bar = barArea (b);
        g.setColour (colour::meterTrack);
        g.fillRoundedRectangle (bar, corner);
        const double level = shownDb (b);
        const float edge = along (level);
        juce::Rectangle<float> filled;
        if (lying())
            filled = reduction() ? bar.withLeft (edge) : bar.withRight (edge);
        else
            filled = reduction() ? bar.withBottom (edge) : bar.withTop (edge);
        if (position (level) > 0.0)
        {
            if (reduction())
                g.setGradientFill (lying() ? juce::ColourGradient (colour::dynRange, bar.getRight(), 0.0f, colour::dynRangeInner, bar.getX(), 0.0f, false)
                                           : juce::ColourGradient (colour::dynRange, 0.0f, bar.getY(), colour::dynRangeInner, 0.0f, bar.getBottom(), false));
            else
                g.setGradientFill (gradient);
            g.fillRect (filled);
        }
        // The held-peak tick, a pixel across the bar.
        if (position (tickDb (b)) > 0.0)
        {
            const float at = std::min (std::floor (along (tickDb (b))), (lying() ? bar.getRight() : bar.getBottom()) - 1.0f);
            g.setColour (colour::text1);
            g.fillRect (lying() ? juce::Rectangle<float> (at, bar.getY(), 1.0f, bar.getHeight()) : juce::Rectangle<float> (bar.getX(), at, bar.getWidth(), 1.0f));
        }
    }

    if (settings.scaleStepDb > 0.0)
    {
        const auto scale = scaleArea();
        g.setFont (staple::font (size::fs1));
        g.setColour (colour::text3);
        const double from = reduction() ? 0.0 : settings.lowDb, to = reduction() ? std::abs (settings.lowDb) : settings.highDb;
        const double offset = reduction() ? 0.0 : settings.labelOffsetDb;
        const auto drawLabel = [&] (double label) {
            const double db = label - offset;
            const float at = along (db);
            const auto text = label == std::floor (label) ? juce::String (juce::roundToInt (label)) : meterNumberText (label);
            if (lying())
                g.drawText (text, juce::Rectangle<float> (at - 16.0f, scale.getY(), 32.0f, scale.getHeight()).constrainedWithin (scale.withTrimmedRight (-8.0f)),
                            juce::Justification::centred, false);
            else
                g.drawText (text, juce::Rectangle<float> (scale.getX(), at - 6.0f, scale.getWidth() - 3.0f, 12.0f).constrainedWithin (scale), juce::Justification::centredRight, false);
        };
        for (double label = std::ceil ((from + offset) / settings.scaleStepDb) * settings.scaleStepDb; label - offset <= to + 1.0e-6;
             label += settings.scaleStepDb)
            drawLabel (label);
        // The first dB of limiting matters. Keep its label clear of the zero mark on shorter rails.
        if (reduction() && ! lying() && settings.scaleStepDb >= 2.0 && along (1.0) - along (0.0) >= 18.0f)
            drawLabel (1.0);
    }

    if (settings.showsNumber)
    {
        const auto box = numberArea().toNearestInt();
        if (lying())
        {
            g.setFont (staple::font (size::fs2, staple::Weight::semiBold));
            g.setColour (settings.numberColour != nullptr ? settings.numberColour (held) : (! reduction() && held > 0.0 ? colour::meterClip : colour::text1));
            const auto line = box.withHeight (16).withCentre ({ box.getCentreX(), juce::roundToInt (area.getCentreY()) });
            g.drawText (settings.showUnit ? numberText() + " " + unit() : numberText(), line, juce::Justification::centredRight, false);
            if (settings.rowLabel.isNotEmpty())
            {
                g.setFont (staple::capsLabelFont());
                g.setColour (colour::text3);
                g.drawText (settings.rowLabel, line.withX (0).withWidth (32).withSizeKeepingCentre (32, 16), juce::Justification::centredLeft, false);
            }
        }
        else
        {
            auto readout = box;
            if (settings.scaleStepDb > 0.0)
                readout = readout.withTrimmedLeft (juce::roundToInt (scaleWidth));
            const auto ink = settings.numberColour ? settings.numberColour (held) : colour::text2;
            paintMeterNumber (g, readout, numberText(), ink);
            if (settings.showUnit)
                paintMeterNumber (g, readout.translated (0, meterNumberHeight), unit(), colour::text3);
        }
    }
}

void PeakMeter::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu())
        reset();
}

bool PeakMeter::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress::spaceKey && key != juce::KeyPress::returnKey)
        return false;
    reset();
    return true;
}

juce::String PeakMeter::describe() const
{
    juce::StringArray parts;
    const auto spoken = [this] (double db) {
        if (reduction())
            return juce::String (std::max (0.0, db), 1) + " dB";
        return (db <= rest() ? juce::String ("-inf") : valueText::signedDb (db, { .unit = false })) + " " + unit();
    };
    for (int b = 0; b < bars(); ++b)
        parts.add ((! monoInput && b < settings.barNames.size() ? settings.barNames[b] + " " : juce::String()) + spoken (shownDb (b)));
    parts.add ("Peak " + spoken (held));
    return parts.joinIntoString (", ");
}

std::unique_ptr<juce::AccessibilityHandler> PeakMeter::createAccessibilityHandler()
{
    return accessibility::handler (*this, juce::AccessibilityRole::button, [this] { return describe(); }, [this] { reset(); });
}

std::vector<PeakMeter::Scale> PeakMeter::standardScales()
{
    return { { "-48 dB", -48.0, 0.0, 6.0 },
             { "-32 dB", -32.0, 0.0, 4.0 },
             { "-16 dB", -16.0, 0.0, 2.0 },
             { "K-14", -38.0, 0.0, 6.0, 14.0 },
             { "Loudness", -48.0, 0.0, 6.0, 0.0, true } };
}

juce::StringArray PeakMeter::scaleNames (const std::vector<Scale>& scales)
{
    juce::StringArray names;
    for (const auto& scale : scales)
        names.add (scale.name);
    return names;
}

void PeakMeter::setScale (const Scale& scale)
{
    if (reduction() || scale.highDb <= scale.lowDb)
        return;
    settings.lowDb = scale.lowDb;
    settings.highDb = scale.highDb;
    settings.scaleStepDb = scale.stepDb;
    settings.labelOffsetDb = scale.labelOffsetDb;
    repaint();
}

} // namespace plugkit::ui
