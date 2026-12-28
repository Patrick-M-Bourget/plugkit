// New in plugkit, lifted from delay1's plugin/Visualizer.cpp (delay1 at 81e7f1b): its Key Meter.

#include "plugkit/ui/GlobalBypassFade.h"
#include "KeyMeter.h"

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

// The scale's span in dB, from 0 dBFS down.
constexpr double scaleDb = 60.0;
} // namespace

KeyMeter::KeyMeter (juce::RangedAudioParameter& threshold, std::function<bool()> gate, std::function<bool()> sidechain)
    : parameter (threshold),
      attachment (threshold, [this] (float) { repaint(); }),
      gateOn (std::move (gate)),
      keyIsSidechain (std::move (sidechain))
{
    setName ("Key Level");
    setTitle ("Key Level");
    staple::setPointedAt (*this);
    staple::setHelp (*this, "How loud the key the Gate and Duck listen to is; drag the red line to set Gate Threshold", "Key Level");
}

KeyMeter::~KeyMeter() = default;

double KeyMeter::position (double db) { return std::clamp ((db + scaleDb) / scaleDb, 0.0, 1.0); }

juce::Rectangle<float> KeyMeter::barArea() const
{
    auto area = getLocalBounds().toFloat().reduced (0.0f, 4.0f);
    area.removeFromLeft (static_cast<float> (scaleWidth));
    return area.withSizeKeepingCentre (std::min (barWidth, area.getWidth()), area.getHeight());
}

std::optional<float> KeyMeter::thresholdY() const
{
    if (! gateOn || ! gateOn())
        return std::nullopt;
    const auto bar = barArea();
    const auto db = static_cast<double> (parameter.convertFrom0to1 (parameter.getValue()));
    return bar.getBottom() - static_cast<float> (position (db)) * bar.getHeight();
}

void KeyMeter::update (double keyDb, double seconds)
{
    const double raw = ballistics.update (keyDb, seconds);
    const float activity = GlobalBypassFade::signalActivity (*this);
    const double now = activity >= 1 ? raw : -scaleDb + activity * std::max (0.0, raw + scaleDb);
    const bool gate = thresholdY().has_value(), sidechain = keyOnSidechain();
    if ((std::abs (now - shown) > 0.05 && (now > -61.0 || shown > -61.0)) || gate != drawnGate || sidechain != drawnSidechain)
        repaint();
    shown = now;
}

void KeyMeter::paint (juce::Graphics& g)
{
    const auto bar = barArea();
    // The scale at its left: 0 to −60 dBFS.
    g.setFont (staple::font (size::fs1));
    g.setColour (colour::text3);
    for (const int db : { 0, -20, -40, -60 })
    {
        const float y = bar.getBottom() - static_cast<float> (position (db)) * bar.getHeight();
        g.drawText (db == 0 ? juce::String ("0") : juce::String::fromUTF8 ("\xe2\x88\x92") + juce::String (-db),
                    juce::Rectangle<float> (0.0f, y - 6.0f, static_cast<float> (scaleWidth) - 6.0f, 12.0f), juce::Justification::centredRight, false);
    }
    g.setColour (colour::meterTrack);
    g.fillRect (bar);
    drawnSidechain = keyOnSidechain();
    const float level = static_cast<float> (position (shown)) * bar.getHeight();
    g.setColour (drawnSidechain ? colour::anSc.withAlpha (0.85f) : colour::text3);
    g.fillRect (bar.withTop (bar.getBottom() - level));
    const auto y = thresholdY();
    drawnGate = y.has_value();
    if (y)
    {
        // Gate Threshold: a red line across the bar, thicker while dragged, and a pointer at its right.
        g.setColour (colour::dynRange);
        g.fillRect (juce::Rectangle<float> (bar.getX() - 6.0f, *y - (dragging ? 1.0f : 0.75f), bar.getWidth() + 12.0f, dragging ? 2.0f : 1.5f));
        juce::Path pointer;
        const float x = bar.getRight() + 6.0f;
        pointer.addTriangle (x, *y, x + 7.0f, *y - 5.0f, x + 7.0f, *y + 5.0f);
        g.fillPath (pointer);
    }
}

bool KeyMeter::hitTest (int, int y)
{
    const auto line = thresholdY();
    return line && std::abs (static_cast<float> (y) - *line) <= grabDistance;
}

void KeyMeter::mouseDown (const juce::MouseEvent& e)
{
    if (! isEnabled() || ! e.mods.isLeftButtonDown() || e.mods.isPopupMenu() || e.mods.isMiddleButtonDown()) return;
    dragging = true;
    dragStartDb = parameter.convertFrom0to1 (parameter.getValue());
    attachment.beginGesture();
    repaint();
}

void KeyMeter::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float dbPerPixel = static_cast<float> (scaleDb) / std::max (1.0f, barArea().getHeight());
    const float scale = e.mods.isShiftDown() ? 0.25f : 1.0f;
    const auto range = parameter.getNormalisableRange();
    attachment.setValueAsPartOfGesture (
        juce::jlimit (range.start, range.end, dragStartDb - static_cast<float> (e.getDistanceFromDragStartY()) * dbPerPixel * scale));
    repaint();
}

void KeyMeter::mouseUp (const juce::MouseEvent&)
{
    if (! dragging) return;
    dragging = false;
    attachment.endGesture();
    repaint();
}

void KeyMeter::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! isEnabled() || e.mods.isPopupMenu() || e.mods.isMiddleButtonDown()) return;
    attachment.setValueAsCompleteGesture (parameter.convertFrom0to1 (parameter.getDefaultValue()));
}

} // namespace plugkit::ui
