// New in plugkit: see LoudnessMeter.h.

#include "LoudnessMeter.h"

#include "Accessibility.h"
#include "ValueText.h"
#include "staple/Fonts.h"
#include "staple/Painting.h"
#include "staple/Tokens.h"

#include <algorithm>
#include <cmath>

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

// Two readings draw the same when every value shown or listed rounds to the same tenth.
bool sameTenth (double a, double b)
{
    if (! std::isfinite (a) || ! std::isfinite (b))
        return juce::exactlyEqual (a, b);
    return std::lround (a * 10.0) == std::lround (b * 10.0);
}

bool drawsSame (const loudness::Reading& a, const loudness::Reading& b)
{
    return sameTenth (a.momentary, b.momentary) && sameTenth (a.shortTerm, b.shortTerm) && sameTenth (a.integrated, b.integrated)
           && sameTenth (a.range, b.range) && sameTenth (a.truePeak, b.truePeak);
}
} // namespace

LoudnessMeter::LoudnessMeter (LoudnessSource& s) : EditorTick::Client (static_cast<juce::Component&> (*this)), source (s)
{
    setName ("Loudness Meter");
    setTitle ("Loudness Meter");
    setTooltip (describe (shown));
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
}

LoudnessMeter::~LoudnessMeter() = default;

double LoudnessMeter::position (double lufs)
{
    if (! std::isfinite (lufs))
        return 0.0;
    return std::clamp ((lufs - bottomLufs) / (topLufs - bottomLufs), 0.0, 1.0);
}

juce::String LoudnessMeter::numberText (double lufs)
{
    if (! std::isfinite (lufs))
        return juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) + "inf";
    return valueText::signedDb (lufs, { .decimals = 1, .unit = false, .plus = false });
}

juce::String LoudnessMeter::describe (const loudness::Reading& r)
{
    const double peakDb = r.truePeak > 0.0 ? 20.0 * std::log10 (r.truePeak) : loudness::silence;
    return "Momentary " + valueText::lufs (r.momentary) + ", Short-term " + valueText::lufs (r.shortTerm) + ", Integrated "
           + valueText::lufs (r.integrated) + ", Range " + valueText::lu (r.range) + ", True Peak "
           + (std::isfinite (peakDb) ? valueText::signedDb (peakDb) : numberText (peakDb) + " dB") + ". Click to restart.";
}

void LoudnessMeter::tick (double)
{
    const auto reading = source.readLoudness();
    const double newTarget = source.loudnessTargetLufs();
    moving = ! drawsSame (reading, shown) || ! juce::exactlyEqual (newTarget, target);
    if (! moving)
        return;
    shown = reading;
    target = newTarget;
    setTooltip (describe (shown));
    repaint();
}

juce::Rectangle<float> LoudnessMeter::barArea() const
{
    auto area = getLocalBounds().toFloat();
    area.removeFromTop (static_cast<float> (numberHeight) + 2.0f);
    const float width = std::min (area.getWidth(), 10.0f);
    return area.withSizeKeepingCentre (width, area.getHeight());
}

void LoudnessMeter::paint (juce::Graphics& g)
{
    const auto bar = barArea();
    const auto heightAt = [&bar] (double lufs) { return bar.getHeight() * static_cast<float> (position (lufs)); };

    // The rail every meter's bar runs in, Short-term rising from its bottom in the meters' gradient, and Momentary as a
    // lighter line where it stands above Short-term.
    g.setColour (colour::meterTrack);
    g.fillRoundedRectangle (bar, size::r1 / 2.0f);
    if (const float h = heightAt (shown.shortTerm); h > 0.0f)
    {
        // Fixed to the scale, as the Output Meter's is: meter2 from −18 LUFS, meter3 from −9, meterClip only at the top.
        g.setGradientFill (staple::meterGradient (bar.getBottom(), bar.getY(), position (-18.0), position (-9.0)));
        g.fillRect (bar.withTop (bar.getBottom() - h));
    }
    if (const float h = heightAt (shown.momentary); h > 0.0f)
    {
        g.setColour (colour::text2);
        g.fillRect (bar.getX(), std::floor (bar.getBottom() - h), bar.getWidth(), 1.0f);
    }
    // The Target, a tick across the rail a little wider than it.
    if (std::isfinite (target))
    {
        // On a whole pixel, so a 1 px line stays sharp.
        const float y = std::floor (bar.getBottom() - heightAt (target));
        g.setColour (colour::text1);
        g.fillRect (bar.getX() - 2.0f, y, bar.getWidth() + 4.0f, 1.0f);
    }
    // Short-term's number above the bar.
    g.setFont (staple::font (size::fs1));
    g.setColour (colour::text2);
    g.drawText (numberText (shown.shortTerm),
                getLocalBounds().removeFromTop (numberHeight),
                juce::Justification::centred,
                false);
}

void LoudnessMeter::restart()
{
    source.restartLoudness();
    wake();
}

void LoudnessMeter::mouseDown (const juce::MouseEvent&) { restart(); }

bool LoudnessMeter::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress::spaceKey && key != juce::KeyPress::returnKey)
        return false;
    restart();
    return true;
}

std::unique_ptr<juce::AccessibilityHandler> LoudnessMeter::createAccessibilityHandler()
{
    return accessibility::handler (*this, juce::AccessibilityRole::button, [this] { return describe (shown); }, [this] { restart(); });
}

} // namespace plugkit::ui
