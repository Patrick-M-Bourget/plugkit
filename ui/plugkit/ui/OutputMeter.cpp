// Copied from eq1's plugin/OutputMeter.cpp (eq1 at dbb1127), in namespace plugkit::ui, reading an OutputLevelSource
// where eq1's reads its PluginProcessor.

#include "plugkit/ui/GlobalBypassFade.h"
#include "OutputMeter.h"
#include "plugkit/Smoother.h"
#include "staple/Help.h"
#include "staple/LookAndFeel.h"

#include "Accessibility.h"
#include "MeterNumber.h"
#include "staple/Painting.h"
#include "staple/Tokens.h"

#include <algorithm>
#include <limits>

namespace plugkit::ui
{

void OutputMeterChannel::update (OutputLevel level, double seconds)
{
    peak = peakBallistics.update (level.peakDb, seconds);
    rms = level.rmsDb;
    if (peak >= held)
    {
        held = peak;
        heldFor = 0.0;
        return;
    }
    // Only the part of this frame past the hold falls.
    const double falling = std::min (seconds, heldFor + seconds - holdSeconds);
    heldFor += seconds;
    if (falling > 0.0)
        held = std::max (peak, held - LevelBallistics::fallDbPerSecond * falling);
}

namespace
{
constexpr double bottomDb = -60.0, topDb = 6.0, tickStepDb = 6.0;
// The rail (HANDOFF.md §4, "Window"): padded 10 at the top and 12 at the bottom, its contents centred
// with an 8 px gap between the Clip Lights and the bars.
constexpr float gap = 8.0f;
constexpr float barWidth = 6.0f, barGap = 3.0f, corner = 1.0f, clipLightHeight = 4.0f;
constexpr float tickWidth = 4.0f, tickLeftOfBars = 7.0f;
constexpr float peakAlpha = 0.45f;
} // namespace

class OutputMeter::ClipLight final : public juce::Component
{
public:
    ClipLight (OutputMeter& m, int ch) : meter (m), channel (ch) { setInterceptsMouseClicks (false, false); }

private:
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return accessibility::handler (
            *this,
            juce::AccessibilityRole::button,
            [this] { return juce::String (meter.source.isClipLit (channel) ? "Lit" : "Off"); },
            [this] { meter.clearClipLights(); });
    }

    OutputMeter& meter;
    const int channel;
};

OutputMeter::OutputMeter (OutputLevelSource& s) : EditorTick::Client (static_cast<juce::Component&> (*this)), source (s)
{
    setName ("Output Meter");
    setTitle ("Output Meter");
    staple::setHelp (*this, "Click the lights or press Space to clear clips.", "Output Meter");
    for (int ch = 0; ch < static_cast<int> (clipLights.size()); ++ch)
    {
        clipLights[static_cast<size_t> (ch)] = std::make_unique<ClipLight> (*this, ch);
        addChildComponent (*clipLights[static_cast<size_t> (ch)]);
    }
    setTooltip ("Output Meter: click a Clip Light to put both out");
    // Tab reaches the Clip Lights, which Space or Return puts out; a click leaves focus where it was.
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    // The peak held since the last editor closed is old: it is dropped, but an over in it still
    // lights its Clip Light. The RMS is the last 300 ms whenever it is read.
    for (int ch = 0; ch < source.outputLevelChannels(); ++ch)
        source.readOutputLevel (ch);
    tick (1.0 / EditorTick::activeHz);
}

OutputMeter::~OutputMeter() = default;

double OutputMeter::position (double db)
{
    return juce::jlimit (0.0, 1.0, (db - bottomDb) / (topDb - bottomDb));
}

juce::Rectangle<float> OutputMeter::clipLightArea() const
{
    return { 0.0f, numberRoom(), static_cast<float> (getWidth()), paddingTop + clipLightHeight + gap };
}

juce::Rectangle<float> OutputMeter::barsArea() const
{
    const float top = numberRoom() + paddingTop + clipLightHeight + gap;
    return { 0.0f, top, static_cast<float> (getWidth()), juce::jmax (0.0f, static_cast<float> (getHeight()) - paddingBottom - top) };
}

bool OutputMeter::Drawn::operator== (const Drawn& other) const
{
    if (numChannels != other.numChannels || clipLit != other.clipLit)
        return false;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        const auto &a = channels[static_cast<size_t> (ch)], &b = other.channels[static_cast<size_t> (ch)];
        if (! juce::exactlyEqual (a.peakDb(), b.peakDb()) || ! juce::exactlyEqual (a.heldPeakDb(), b.heldPeakDb())
            || ! juce::exactlyEqual (a.rmsDb(), b.rmsDb()))
            return false;
    }
    return true;
}

void OutputMeter::resetPeaks()
{
    // The unread interval can contain both signals. Read it once so a
    // pending over still reaches the Clip Lights, then start fresh.
    for (int ch = 0; ch < source.outputLevelChannels(); ++ch)
        source.readOutputLevel (ch);
    channels = {};
    // During the monitor crossfade the output still contains the previous
    // signal. Show each live frame but start holding peaks only after it
    // settles. For a two-pole glide, (1 + 18) * exp (-18) is below 1e-6.
    monitorFadeLeft = 18 * glideTimeConstantSeconds;
    wake();
    repaint();
}

void OutputMeter::tick (double seconds)
{
    // Read even while hidden, so an over lights its Clip Light when it happens.
    const int shownChannels = juce::jlimit (0, static_cast<int> (channels.size()), source.outputLevelChannels());
    if (shownChannels != numChannels)
    {
        channels = {};
        numChannels = shownChannels;
        placeClipLights();
    }
    // Include the first complete frame after the glide. The last frame
    // touching the fade can still contain a peak from the outgoing signal.
    const bool refresh = monitorFadeLeft >= 0;
    if (refresh)
    {
        // A delayed UI callback can contain a whole audio block from
        // before the switch. Avoid consuming the entire glide in one tick.
        const auto elapsed = std::min (seconds, 1.0 / EditorTick::activeHz);
        monitorFadeLeft = monitorFadeLeft > 0 ? std::max (0.0, monitorFadeLeft - elapsed) : -1.0;
    }
    Drawn now { .numChannels = numChannels };
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto level = source.readOutputLevel (ch);
        auto& channel = channels[static_cast<size_t> (ch)];
        if (refresh) channel = {};
        const float activity = GlobalBypassFade::signalActivity (*this);
        if (activity < 1.0f)
        {
            // Drain the source without showing stale holds or changing its clip latch.
            channel = {};
            level.peakDb = bottomDb + activity * std::max (0.0, level.peakDb - bottomDb);
            level.rmsDb = bottomDb + activity * std::max (0.0, level.rmsDb - bottomDb);
            if (activity <= 0) level = {};
        }
        channel.update (level, seconds);
        now.channels[static_cast<size_t> (ch)] = channels[static_cast<size_t> (ch)];
        now.clipLit[static_cast<size_t> (ch)] = source.isClipLit (ch);
    }
    moving = ! (now == drawn);
    if (! moving)
        return;
    drawn = now;
    if (isShowing())
        repaint();
}

void OutputMeter::paint (juce::Graphics& g)
{
    namespace colour = staple::tokens::colour;
    if (numChannels == 0)
        return;
    const auto area = barsArea();
    const auto yOf = [&] (double db) { return area.getBottom() - static_cast<float> (position (db)) * area.getHeight(); };

    // A tick every 6 dB, left of the bars, 0 dBFS marked; or, with the number above, the number and no ticks.
    const float tickX = columnOf (0).getStart() - tickLeftOfBars;
    if (numberAbove)
        paintMeterNumber (g, getLocalBounds().removeFromTop (meterNumberHeight), numberText());
    for (double db = bottomDb; ! numberAbove && db <= topDb; db += tickStepDb)
    {
        g.setColour (juce::exactlyEqual (db, 0.0) ? colour::text3 : colour::line3);
        g.fillRect (juce::Rectangle<float> (tickX, std::floor (yOf (db)), tickWidth, 1.0f).constrainedWithin (area));
    }

    // The gradient is fixed to the scale, not to the bar's height: meter1 at the bottom, meter2 at
    // -16 dBFS, meter3 at -6 dBFS and meterClip from 0 dBFS up.
    const auto stop = [] (double db) { return (db - bottomDb) / (0.0 - bottomDb); };
    const auto gradient = staple::meterGradient (yOf (bottomDb), yOf (0.0), stop (-16.0), stop (-6.0));

    for (int ch = 0; ch < numChannels; ++ch)
    {
        const auto& channel = channels[static_cast<size_t> (ch)];
        const auto column = columnOf (ch);
        const auto bar = juce::Rectangle<float> (column.getStart(), area.getY(), column.getLength(), area.getHeight());

        g.setColour (colour::meterTrack);
        g.fillRoundedRectangle (bar, corner);

        juce::Graphics::ScopedSaveState clipped (g);
        juce::Path track;
        track.addRoundedRectangle (bar, corner);
        g.reduceClipRegion (track);
        const float rmsTop = yOf (channel.rmsDb());
        if (channel.peakDb() > channel.rmsDb())
        {
            g.setGradientFill (gradient);
            g.setOpacity (peakAlpha);
            g.fillRect (bar.withTop (yOf (channel.peakDb())).withBottom (rmsTop));
        }
        g.setGradientFill (gradient);
        g.setOpacity (1.0f);
        g.fillRect (bar.withTop (rmsTop));
        if (channel.heldPeakDb() > bottomDb)
        {
            g.setColour (colour::text1);
            g.fillRect (bar.withTop (std::floor (yOf (channel.heldPeakDb()))).withHeight (1.0f));
        }
    }

    if (overLights || hasKeyboardFocus (false))
    {
        const auto ink = staple::LookAndFeel::accent (*this, colour::curveMain);
        const auto outline = clipLightArea().reduced (2.0f, 3.0f).translated (0, 1.0f);
        g.setColour (ink.withMultipliedAlpha (hasKeyboardFocus (false) ? 0.8f : 0.42f));
        g.drawRoundedRectangle (outline, 4.0f, 1.0f);
    }

    for (int ch = 0; ch < numChannels; ++ch)
    {
        const auto column = columnOf (ch);
        g.setColour (GlobalBypassFade::signalActivity (*this) > 0 && source.isClipLit (ch) ? colour::meterClip : colour::meterClipOff);
        g.fillRoundedRectangle ({ column.getStart(), numberRoom() + paddingTop, column.getLength(), clipLightHeight }, corner);
    }
}

juce::Range<float> OutputMeter::columnOf (int channel) const
{
    // The bars and the Clip Lights over them, centred in the rail on a whole pixel.
    const int shown = juce::jmax (1, numChannels);
    const float total = barWidth * static_cast<float> (shown) + barGap * static_cast<float> (shown - 1);
    const float x = std::floor ((static_cast<float> (getWidth()) - total) * 0.5f) + static_cast<float> (channel) * (barWidth + barGap);
    return { x, x + barWidth };
}

float OutputMeter::numberRoom() const { return numberAbove ? static_cast<float> (meterNumberHeight + meterNumberGap) : 0.0f; }

void OutputMeter::showNumberAbove (bool shown)
{
    if (numberAbove == shown)
        return;
    numberAbove = shown;
    placeClipLights();
    repaint();
}

juce::String OutputMeter::numberText() const
{
    double held = levelFloorDb;
    for (int ch = 0; ch < numChannels; ++ch)
        held = std::max (held, channels[static_cast<size_t> (ch)].heldPeakDb());
    return meterNumberText (held > levelFloorDb ? held : -std::numeric_limits<double>::infinity());
}

juce::String OutputMeter::peakReadout() const
{
    if (numChannels == 0) return {};
    const auto value = [this] (size_t index) {
        const auto held = channels[index].heldPeakDb();
        return meterNumberText (held > levelFloorDb ? held : -std::numeric_limits<double>::infinity());
    };
    return "Peak  " + (numChannels == 1 ? value (0) : "L " + value (0) + "    R " + value (1)) + " dBFS";
}

void OutputMeter::resized()
{
    placeClipLights();
}

void OutputMeter::placeClipLights()
{
    const auto lights = clipLightArea();
    for (int ch = 0; ch < static_cast<int> (clipLights.size()); ++ch)
    {
        auto& light = *clipLights[static_cast<size_t> (ch)];
        light.setVisible (ch < numChannels);
        light.setTitle (numChannels == 1 ? "Clip Light" : ch == 0 ? "Clip Light Left" : "Clip Light Right");
        const auto column = columnOf (ch);
        light.setBounds (lights.withX (column.getStart()).withWidth (column.getLength()).getSmallestIntegerContainer());
    }
}

void OutputMeter::clearClipLights()
{
    source.clearClipLights();
    repaint();
}

bool OutputMeter::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress::spaceKey && key != juce::KeyPress::returnKey)
        return false;
    clearClipLights();
    return true;
}

void OutputMeter::mouseMove (const juce::MouseEvent& e)
{
    const bool inside = clipLightArea().contains (e.position);
    if (inside == overLights) return;
    overLights = inside;
    setMouseCursor (inside ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void OutputMeter::mouseExit (const juce::MouseEvent&)
{
    overLights = false;
    setMouseCursor (juce::MouseCursor::NormalCursor);
    repaint();
}

void OutputMeter::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu() && clipLightArea().contains (e.position))
        clearClipLights();
}

} // namespace plugkit::ui
