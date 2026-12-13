// New in plugkit, for limiter1: see PeakHistoryGraph.h.

#include "plugkit/ui/PeakHistoryGraph.h"

#include "plugkit/OutputLevel.h"
#include "plugkit/RunGrid.h"
#include "plugkit/ui/Accessibility.h"
#include "plugkit/ui/AssumedSampleRate.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/display/DisplayFades.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/HandlePainting.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

using Half = PeakHistoryGraph::Half;

constexpr double gridDb[] = { 0.0, -12.0, -24.0 };
constexpr float labelHeight = 12.0f, edgeLineWidth = 1.25f;
// The output peak's fill: this strong at 0 dB, fading to this at the middle.
constexpr float fillAlphaAtZero = 0.30f, fillAlphaAtMiddle = 0.04f;
constexpr float removedFillAlpha = 0.85f;
// Less taken off than this draws no red, so a limiter letting go doesn't leave a red thread along the output peak.
constexpr double removedTraceDb = 0.05;

const juce::String minus = juce::String::fromUTF8 ("\xe2\x88\x92");

// A level as a screen reader reads it: "−1.0 dBFS", and the floor (silence) "−inf dBFS".
juce::String spokenLevel (double db)
{
    const double shown = db <= plugkit::levelFloorDb ? -std::numeric_limits<double>::infinity() : db;
    return valueText::signedDb (shown, { .decimals = 1, .unit = false }) + " dBFS";
}

juce::String spokenChannel (const juce::String& name, double outputDb, double inputDb)
{
    return name + " " + spokenLevel (outputDb) + ", " + juce::String (std::max (0.0, inputDb - outputDb), 1) + " dB removed";
}

juce::Font pillFont() { return staple::font (size::fs2, staple::Weight::semiBold); }
} // namespace

// ---- PeakHistoryGraph ------------------------------------------------------------------------------------------

PeakHistoryGraph::PeakHistoryGraph (const juce::AudioProcessor& p, const std::atomic<float>& globalBypass)
    : EditorTick::Client (static_cast<juce::Component&> (*this)), processor (p), bypassFade (globalBypass)
{
    setName ("Peak History");
    setTitle ("Peak History Graph");
    setWantsKeyboardFocus (false);
    setInterceptsMouseClicks (false, false);
    sizeFor (sampleRate());
}

PeakHistoryGraph::~PeakHistoryGraph() = default;

juce::Rectangle<float> PeakHistoryGraph::plotIn (juce::Rectangle<float> bounds)
{
    return bounds.withTrimmedLeft (labelsLeft).withTrimmedRight (labelsRight).withTrimmedBottom (labelsBottom);
}

float PeakHistoryGraph::yOf (double db, juce::Rectangle<float> plot, Half half)
{
    const float halfHeight = plot.getHeight() / 2.0f;
    const auto fromEdge = static_cast<float> (std::clamp ((topDb - db) / (topDb - bottomDb), 0.0, 1.0)) * halfHeight;
    return half == Half::left ? plot.getY() + fromEdge : plot.getBottom() - fromEdge;
}

void PeakHistoryGraph::setDelta (bool shouldShowDelta)
{
    if (std::exchange (deltaOn, shouldShowDelta) != shouldShowDelta)
        repaint();
}

void PeakHistoryGraph::setMono (bool shouldShowMono)
{
    if (std::exchange (monoOn, shouldShowMono) != shouldShowMono)
    {
        repaint();
        if (auto* handler = getAccessibilityHandler())
            handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
    }
}

double PeakHistoryGraph::sampleRate() const { return std::min (sampleRateOrAssumed (processor), fastestSampleRate); }

double PeakHistoryGraph::spanRecords() const { return spanSeconds * sampleRate() / plugkit::runSamples; }

void PeakHistoryGraph::sizeFor (double rate)
{
    const auto needed = static_cast<size_t> (std::ceil (spanSeconds * rate / plugkit::runSamples)) + 1;
    if (needed <= peaks.size())
        return;
    // Oldest first, then the room to grow.
    std::vector<Held> grown;
    grown.reserve (needed);
    for (int ago = held - 1; ago >= 0; --ago)
        grown.push_back (heldAgo (ago));
    newest = static_cast<int> (grown.size()) - 1;
    grown.resize (needed);
    peaks = std::move (grown);
}

void PeakHistoryGraph::take (const Held& record)
{
    const int size = static_cast<int> (peaks.size());
    newest = (newest + 1) % size;
    peaks[static_cast<size_t> (newest)] = record;
    held = std::min (size, held + 1);
}

void PeakHistoryGraph::tick (double seconds)
{
    // The fade follows Global Bypass whether it shows or not, so it is right whenever it next shows.
    if (bypassFade.step (seconds) && isShowing())
        repaint();
}

float PeakHistoryGraph::removedAlpha() const { return bypassFade.dim (removedFillAlpha); }

const PeakHistoryGraph::Held& PeakHistoryGraph::heldAgo (int runsAgo) const
{
    const int size = static_cast<int> (peaks.size());
    return peaks[static_cast<size_t> (((newest - runsAgo) % size + size) % size)];
}

PeakHistoryGraph::Peaks PeakHistoryGraph::peaksAgo (int runsAgo) const
{
    jassert (runsAgo >= 0 && runsAgo < held);
    const auto& p = heldAgo (runsAgo);
    return { .leftOutputDb = p.leftOutputDb, .rightOutputDb = p.rightOutputDb, .leftInputDb = p.leftInputDb, .rightInputDb = p.rightInputDb };
}

PeakHistoryGraph::Peaks PeakHistoryGraph::column (int index, int columns) const
{
    // The runs it covers, ago, from its right edge to its left: those whose time ago falls in it.
    const double perColumn = spanRecords() / columns;
    const int from = static_cast<int> (std::ceil (index * perColumn));
    const int to = std::min (held, static_cast<int> (std::ceil ((index + 1) * perColumn)));
    Peaks drawn;
    for (int ago = from; ago < to; ++ago)
    {
        const auto& p = heldAgo (ago);
        drawn.leftOutputDb = std::max (drawn.leftOutputDb, static_cast<double> (p.leftOutputDb));
        drawn.rightOutputDb = std::max (drawn.rightOutputDb, static_cast<double> (p.rightOutputDb));
        drawn.leftInputDb = std::max (drawn.leftInputDb, static_cast<double> (p.leftInputDb));
        drawn.rightInputDb = std::max (drawn.rightInputDb, static_cast<double> (p.rightInputDb));
    }
    if (monoOn)
    {
        drawn.rightOutputDb = drawn.leftOutputDb;
        drawn.rightInputDb = drawn.leftInputDb;
    }
    // What was removed reaches out from the output peak, never in from it.
    drawn.leftInputDb = std::max (drawn.leftInputDb, drawn.leftOutputDb);
    drawn.rightInputDb = std::max (drawn.rightInputDb, drawn.rightOutputDb);
    return drawn;
}

PeakHistoryGraph::Peaks PeakHistoryGraph::drawnAt (double secondsAgo) const
{
    const int columns = std::max (1, static_cast<int> (plot().getWidth()));
    const int index = static_cast<int> (std::floor (secondsAgo * sampleRate() / plugkit::runSamples / (spanRecords() / columns)));
    return column (std::clamp (index, 0, columns - 1), columns);
}

juce::String PeakHistoryGraph::valueText() const
{
    // Before any record, silence.
    const auto latest = held > 0 ? peaksAgo (0)
                                 : Peaks { .leftOutputDb = plugkit::levelFloorDb,
                                           .rightOutputDb = plugkit::levelFloorDb,
                                           .leftInputDb = plugkit::levelFloorDb,
                                           .rightInputDb = plugkit::levelFloorDb };
    if (monoOn)
        return spokenChannel ("Peak", latest.leftOutputDb, latest.leftInputDb);
    return spokenChannel ("Left", latest.leftOutputDb, latest.leftInputDb) + ", "
           + spokenChannel ("Right", latest.rightOutputDb, latest.rightInputDb);
}

std::unique_ptr<juce::AccessibilityHandler> PeakHistoryGraph::createAccessibilityHandler()
{
    return accessibility::handler (*this, juce::AccessibilityRole::image, [this] { return valueText(); });
}

void PeakHistoryGraph::paintHalf (juce::Graphics& g, juce::Rectangle<float> area, Half half, int columns, int width) const
{
    const bool left = half == Half::left;
    const float middle = area.getCentreY();
    juce::Path output, input;
    for (int c = 0; c < columns; ++c)
    {
        const auto drawn = column (c, width);
        const float x = area.getRight() - static_cast<float> (c) - 0.5f;
        const juce::Point<float> out { x, yOf (left ? drawn.leftOutputDb : drawn.rightOutputDb, area, half) },
            in { x, yOf (left ? drawn.leftInputDb : drawn.rightInputDb, area, half) };
        if (c == 0)
        {
            output.startNewSubPath (out);
            input.startNewSubPath (in);
        }
        else
        {
            output.lineTo (out);
            input.lineTo (in);
        }
    }
    const float newestX = area.getRight() - 0.5f, oldestX = area.getRight() - static_cast<float> (columns) + 0.5f;

    // The output peak: amber, strongest at 0 dB and fading towards the middle, over to the middle.
    if (! deltaOn)
    {
        auto outputArea = output;
        outputArea.lineTo (oldestX, middle);
        outputArea.lineTo (newestX, middle);
        outputArea.closeSubPath();
        g.setGradientFill (juce::ColourGradient (colour::curveMain.withAlpha (fillAlphaAtZero), 0.0f, yOf (0.0, area, half),
                                                 colour::curveMain.withAlpha (fillAlphaAtMiddle), 0.0f, middle, false));
        g.fillPath (outputArea);
    }

    // What was removed: from the output peak out to the peak before the limiter, wherever the limiter took off more
    // than a trace, each stretch the input's edge then the output's back.
    juce::Path removed;
    const auto removedAt = [&] (int c) {
        const auto drawn = column (c, width);
        return std::pair { left ? drawn.leftOutputDb : drawn.rightOutputDb, left ? drawn.leftInputDb : drawn.rightInputDb };
    };
    const auto xOf = [&area] (int c) { return area.getRight() - static_cast<float> (c) - 0.5f; };
    for (int c = 0; c < columns;)
    {
        if (const auto [out, in] = removedAt (c); in - out < removedTraceDb)
        {
            ++c;
            continue;
        }
        // From the column before the stretch to the one after it, so it rises from the edge rather than standing on it.
        const int first = std::max (0, c - 1);
        int last = c;
        while (last + 1 < columns && removedAt (last + 1).second - removedAt (last + 1).first >= removedTraceDb)
            ++last;
        last = std::min (columns - 1, last + 1);
        for (int i = first; i <= last; ++i)
        {
            const juce::Point<float> in { xOf (i), yOf (removedAt (i).second, area, half) };
            if (i == first)
                removed.startNewSubPath (in);
            else
                removed.lineTo (in);
        }
        for (int i = last; i >= first; --i)
            removed.lineTo (xOf (i), yOf (removedAt (i).first, area, half));
        removed.closeSubPath();
        c = last + 1;
    }
    g.setColour (colour::dynRange.withAlpha (removedAlpha()));
    g.fillPath (removed);

    // The output peak's edge, over both.
    if (! deltaOn)
    {
        g.setColour (colour::curveMain);
        g.strokePath (output, juce::PathStrokeType (edgeLineWidth));
    }
}

void PeakHistoryGraph::paint (juce::Graphics& g)
{
    const auto area = plot();
    const int width = static_cast<int> (area.getWidth());
    if (width <= 0 || area.getHeight() <= 0.0f)
        return;

    // The grid: 0, -12 and -24 dB in each half, and the middle between them.
    for (const auto half : { Half::left, Half::right })
        for (const double db : gridDb)
        {
            g.setColour (db >= 0.0 ? colour::gridZero : colour::gridMajor);
            g.fillRect (juce::Rectangle<float> (area.getX(), std::round (yOf (db, area, half)) - 0.5f, area.getWidth(), 1.0f));
        }
    g.setColour (colour::gridMajor);
    g.fillRect (juce::Rectangle<float> (area.getX(), std::round (area.getCentreY()) - 0.5f, area.getWidth(), 1.0f));

    // The columns holding records, from the right edge.
    const double perColumn = spanRecords() / width;
    const int columns = std::min (width, static_cast<int> (std::ceil (held / perColumn)));
    if (columns > 0)
    {
        g.saveState();
        g.reduceClipRegion (area.toNearestIntEdges());
        paintHalf (g, area, Half::left, columns, width);
        paintHalf (g, area, Half::right, columns, width);
        g.restoreState();
    }
    // The plot's edges dissolve into the window: no box.
    fades.paint (g, *this, area.toNearestIntEdges());

    // The labels: dB at the right of the top half, L and R at the left, seconds along the bottom.
    std::vector<display::Label> text;
    for (const double db : gridDb)
        text.push_back ({ valueText::signedDb (db, { .decimals = 0, .unit = false }),
                          { area.getRight() + 4.0f, yOf (db, area, Half::left) - labelHeight / 2.0f, labelsRight - 4.0f, labelHeight },
                          juce::Justification::centredLeft,
                          colour::text3,
                          size::fs1 });
    const float halfHeight = area.getHeight() / 2.0f;
    text.push_back ({ "L", { 0.0f, area.getY(), labelsLeft, halfHeight }, juce::Justification::centred, colour::text3, size::fs1 });
    text.push_back ({ "R", { 0.0f, area.getCentreY(), labelsLeft, halfHeight }, juce::Justification::centred, colour::text3, size::fs1 });
    const float perSecond = area.getWidth() / static_cast<float> (spanSeconds), timeY = area.getBottom() + 2.0f, timeWidth = 40.0f;
    for (int s = 1; s <= static_cast<int> (spanSeconds); ++s)
    {
        const float x = area.getRight() - static_cast<float> (s) * perSecond;
        // The oldest second keeps inside the plot's left edge; the rest centre on their time.
        const bool oldest = x - timeWidth / 2.0f < area.getX();
        text.push_back ({ minus + juce::String (s) + " s",
                          oldest ? juce::Rectangle<float> (area.getX(), timeY, timeWidth, labelsBottom - 2.0f)
                                 : juce::Rectangle<float> (x - timeWidth / 2.0f, timeY, timeWidth, labelsBottom - 2.0f),
                          oldest ? juce::Justification::centredLeft : juce::Justification::centred,
                          colour::text3,
                          size::fs1 });
    }
    text.push_back ({ "now", { area.getRight() - timeWidth, timeY, timeWidth, labelsBottom - 2.0f }, juce::Justification::centredRight,
                      colour::text3, size::fs1 });
    labels.paint (g, display::DisplayFades::originInWindow (*this), text);
}

// ---- CeilingLine -----------------------------------------------------------------------------------------------

CeilingLine::CeilingLine (juce::RangedAudioParameter& ceiling) : KeyboardSlider ("Ceiling Line"), attachment (ceiling, *this)
{
    setName ("Ceiling Line");
    setSliderStyle (juce::Slider::LinearVertical);
    setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setDoubleClickReturnValue (true, ceiling.convertFrom0to1 (ceiling.getDefaultValue()));
    setArrowSteps (0.1, 0.01);
    describe (ceiling);
    onValueChange = [this] { repaint(); };
}

CeilingLine::~CeilingLine() = default;

juce::String CeilingLine::pillText (double db)
{
    const auto magnitude = juce::String (std::abs (db), 1);
    return juce::String::fromUTF8 ("Ceiling \xc2\xb7 ") + (db < -0.05 ? minus : juce::String()) + magnitude + " dB";
}

void CeilingLine::setGraphTop (float y)
{
    graphTop = std::max (0.0f, y);
    repaint();
}

juce::Rectangle<float> CeilingLine::plot() const
{
    return PeakHistoryGraph::plotIn (getLocalBounds().toFloat().withTrimmedTop (graphTop));
}

std::optional<float> CeilingLine::lineY (PeakHistoryGraph::Half half) const
{
    if (getValue() < PeakHistoryGraph::bottomDb)
        return std::nullopt;
    return PeakHistoryGraph::yOf (getValue(), plot(), half);
}

juce::Point<float> CeilingLine::handleCentre() const
{
    return { plot().getRight() - handleInset, lineY (PeakHistoryGraph::Half::left).value_or (plot().getCentreY()) };
}

juce::Rectangle<float> CeilingLine::pillBounds() const
{
    // Above the handle, its right end just past it; below the line where above would leave the top.
    const auto centre = handleCentre();
    const float width = static_cast<float> (staple::textWidth (pillFont(), pillText (getValue()))) + 22.0f;
    const float above = centre.y - handleRadius - pillGap - pillHeight;
    const float y = above >= 0.0f ? above : centre.y + handleRadius + pillGap;
    const float x = std::clamp (centre.x + handleRadius + 4.0f - width, 0.0f, std::max (0.0f, static_cast<float> (getWidth()) - width));
    return { x, y, width, pillHeight };
}

bool CeilingLine::isLit() const { return isMouseDragging() || isMouseOverOrDragging() || hasKeyboardFocus (false); }

void CeilingLine::paint (juce::Graphics& g)
{
    const auto top = lineY (PeakHistoryGraph::Half::left), bottom = lineY (PeakHistoryGraph::Half::right);
    if (! top || ! bottom)
        return;
    const bool dragging = isMouseDragging();
    const bool lit = isLit();
    const auto area = plot();
    // The line across each half, brighter while it is lit.
    g.setColour (colour::curveMain.withMultipliedAlpha (lit ? 0.95f : 0.7f));
    const float thickness = lit ? 2.0f : 1.0f;
    for (const float y : { *top, *bottom })
        g.fillRect (juce::Rectangle<float> (area.getX(), y - thickness / 2.0f, area.getWidth(), thickness));
    // The pill, while lit: curve-main edge and text on menu, as the Threshold Line's.
    if (lit)
    {
        const auto pill = pillBounds();
        g.setColour (colour::menu.withAlpha (0.92f));
        g.fillRoundedRectangle (pill, pill.getHeight() / 2.0f);
        g.setColour (colour::curveMain);
        g.drawRoundedRectangle (pill.reduced (0.5f), pill.getHeight() / 2.0f, 1.0f);
        g.setFont (pillFont());
        g.drawText (pillText (getValue()), pill, juce::Justification::centred, false);
    }
    staple::handles::paint (g, handleCentre(), { handleRadius, dragging || hasKeyboardFocus (false), isMouseOver(), 1.0f });
}

bool CeilingLine::hitTest (int x, int y)
{
    const auto top = lineY (PeakHistoryGraph::Half::left), bottom = lineY (PeakHistoryGraph::Half::right);
    if (! top || ! bottom)
        return false;
    const juce::Point<float> p { static_cast<float> (x), static_cast<float> (y) };
    const auto area = plot();
    const bool across = p.x >= area.getX() && p.x <= area.getRight();
    return (across && (std::abs (p.y - *top) <= grabDistance || std::abs (p.y - *bottom) <= grabDistance))
           || p.getDistanceFrom (handleCentre()) <= hitRadius || (isLit() && pillBounds().contains (p));
}

void CeilingLine::mouseDown (const juce::MouseEvent& e)
{
    draggingRight = e.position.y > plot().getCentreY() && e.position.getDistanceFrom (handleCentre()) > hitRadius;
    if (isEnabled() && e.mods.isLeftButtonDown())
        startMouseDrag (e);
    repaint();
}

void CeilingLine::mouseDrag (const juce::MouseEvent& e)
{
    continueMouseDrag (e);
}

void CeilingLine::mouseUp (const juce::MouseEvent&)
{
    endMouseDrag();
    repaint();
}

double CeilingLine::valueDraggedBy (double from, float pixels, bool fine)
{
    // Outwards is louder, on the graph's own dB scale: up in the top half, down in the bottom half.
    const double perPixel = (PeakHistoryGraph::topDb - PeakHistoryGraph::bottomDb) / std::max (1.0f, plot().getHeight() / 2.0f) * (fine ? 0.25 : 1.0);
    const double outwards = draggingRight ? -pixels : pixels;
    return juce::jlimit (getMinimum(), getMaximum(), from + outwards * perPixel);
}

} // namespace plugkit::ui
