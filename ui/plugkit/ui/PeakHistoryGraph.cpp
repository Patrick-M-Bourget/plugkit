// New in plugkit, for limiter1: see PeakHistoryGraph.h.

#include "plugkit/ui/GlobalBypassFade.h"
#include "plugkit/ui/PeakHistoryGraph.h"
#include "plugkit/ui/PeakMeter.h"

#include "plugkit/OutputLevel.h"
#include "plugkit/RunGrid.h"
#include "plugkit/ui/Accessibility.h"
#include "plugkit/ui/AssumedSampleRate.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/display/DisplayFades.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/LookAndFeel.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/HandlePainting.h"
#include "plugkit/ui/staple/controls/Knob.h"
#include "plugkit/ui/staple/controls/ParseValue.h"
#include "plugkit/ui/staple/controls/TypeIn.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <tuple>
#include <utility>

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

using Half = PeakHistoryGraph::Half;

constexpr double gridDb[] = { 0.0, -12.0, -24.0 };
constexpr double combinedGridDb[] = { 0.0, -6.0, -12.0, -18.0, -24.0, -30.0 };
// The peak before the limiter behind the combined output, faint.
constexpr float inputFillAlpha = 0.10f;
constexpr float tagHeight = 15.0f, tagGap = 3.0f;
constexpr float labelHeight = 12.0f, edgeLineWidth = 1.25f;
// The output peak's fill: this strong at 0 dB, fading to this at the middle.
constexpr float fillAlphaAtZero = 0.30f, fillAlphaAtMiddle = 0.04f;
constexpr float removedFillAlpha = 0.65f;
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

float PeakHistoryGraph::yOfCombined (double db, juce::Rectangle<float> plot)
{
    const auto up = static_cast<float> (std::clamp ((db - bottomDb) / (topDb - bottomDb), 0.0, 1.0));
    return plot.getBottom() - up * plot.getHeight();
}

void PeakHistoryGraph::setLayout (Layout l)
{
    if (std::exchange (shownLayout, l) != l)
    {
        inspection.reset();
        setInterceptsMouseClicks (l == Layout::combined, false);
        repaint();
        if (auto* handler = getAccessibilityHandler())
            handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
    }
}

void PeakHistoryGraph::setLoudnessLine (std::function<double()> now)
{
    loudnessNow = std::move (now);
    repaint();
}

double PeakHistoryGraph::loudnessAgo (int runsAgo) const
{
    if (runsAgo < 0 || runsAgo >= held)
        return std::numeric_limits<double>::quiet_NaN();
    return static_cast<double> (heldAgo (runsAgo).loudness);
}

juce::String PeakHistoryGraph::tagText (double db) { return minus + juce::String (std::abs (db), 1); }

std::vector<PeakHistoryGraph::ReductionTag> PeakHistoryGraph::reductionTags() const
{
    // Windows of half a second, counted from the first record ever taken, so a tag stays on its peak as the plot moves.
    const auto window = std::max<std::uint64_t> (1, static_cast<std::uint64_t> (std::llround (tagSeconds * sampleRate() / plugkit::runSamples)));
    const int shown = std::min (held, static_cast<int> (std::ceil (spanRecords())));
    std::vector<ReductionTag> tags;
    std::uint64_t current = std::numeric_limits<std::uint64_t>::max();
    ReductionTag deepest { -1, 0.0 };
    const auto close = [&] {
        if (deepest.runsAgo >= 0 && deepest.db >= tagLeastDb)
            tags.push_back (deepest);
        deepest = { -1, 0.0 };
    };
    for (int ago = 0; ago < shown; ++ago)
    {
        const auto index = (taken - 1 - static_cast<std::uint64_t> (ago)) / window;
        if (index != current)
        {
            close();
            current = index;
        }
        const auto& p = heldAgo (ago);
        const auto removed = p.gainReductionDb >= 0.0f ? p.gainReductionDb
                             : monoOn                  ? p.leftInputDb - p.leftOutputDb
                                                       : std::max (p.leftInputDb - p.leftOutputDb, p.rightInputDb - p.rightOutputDb);
        if (removed > deepest.db)
            deepest = { ago, removed };
    }
    close();
    return tags;
}

float PeakHistoryGraph::xOfRunsAgo (int runsAgo, juce::Rectangle<float> area) const
{
    const double index = std::floor (static_cast<double> (runsAgo) * area.getWidth() / spanRecords());
    return area.getRight() - static_cast<float> (index) - 0.5f;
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
        inspection.reset();
        repaint();
        if (auto* handler = getAccessibilityHandler())
            handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
    }
}

double PeakHistoryGraph::sampleRate() const { return std::min (sampleRateOrAssumed (processor), fastestSampleRate); }

double PeakHistoryGraph::spanRecords() const { return spanNow * sampleRate() / plugkit::runSamples; }

void PeakHistoryGraph::setSpeed (Speed speed)
{
    if (std::exchange (shownSpeed, speed) == speed)
        return;
    inspection.reset();
    if (speed != Speed::off)
        spanNow = speed == Speed::fast ? fastSpan : speed == Speed::slow ? slowSpan : spanSeconds;
    sizeFor (sampleRate());
    repaint();
}

void PeakHistoryGraph::sizeFor (double rate)
{
    const auto needed = static_cast<size_t> (std::ceil (spanNow * rate / plugkit::runSamples)) + 1;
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
    if (GlobalBypassFade::signalActivity (*this) <= 0.0f) held = 0;
    // The fade follows Global Bypass whether it shows or not, so it is right whenever it next shows.
    if (bypassFade.step (seconds) && isShowing())
        repaint();
}

float PeakHistoryGraph::removedAlpha() const { return bypassFade.dim (removedFillAlpha); }

const PeakHistoryGraph::Held& PeakHistoryGraph::heldAgo (int runsAgo) const
{
    // Every visible record is within one turn of the ring.
    jassert (runsAgo >= 0 && runsAgo < held);
    const int index = newest - runsAgo;
    return peaks[static_cast<size_t> (index < 0 ? index + static_cast<int> (peaks.size()) : index)];
}

PeakHistoryGraph::Peaks PeakHistoryGraph::peaksAgo (int runsAgo) const
{
    jassert (runsAgo >= 0 && runsAgo < held);
    const auto& p = heldAgo (runsAgo);
    return { .leftOutputDb = p.leftOutputDb, .rightOutputDb = p.rightOutputDb, .leftInputDb = p.leftInputDb, .rightInputDb = p.rightInputDb,
             .gainReductionDb = p.gainReductionDb };
}

PeakHistoryGraph::Peaks PeakHistoryGraph::column (int index, int columns, double floorDb) const
{
    // The runs it covers, ago, from its right edge to its left: those whose time ago falls in it.
    const double perColumn = spanRecords() / columns;
    const int from = static_cast<int> (std::ceil (index * perColumn));
    const int to = std::min (held, static_cast<int> (std::ceil ((index + 1) * perColumn)));
    Peaks drawn { floorDb, floorDb, floorDb, floorDb };
    for (int ago = from; ago < to; ++ago)
    {
        const auto& p = heldAgo (ago);
        drawn.leftOutputDb = std::max (drawn.leftOutputDb, static_cast<double> (p.leftOutputDb));
        drawn.rightOutputDb = std::max (drawn.rightOutputDb, static_cast<double> (p.rightOutputDb));
        drawn.leftInputDb = std::max (drawn.leftInputDb, static_cast<double> (p.leftInputDb));
        drawn.rightInputDb = std::max (drawn.rightInputDb, static_cast<double> (p.rightInputDb));
        drawn.gainReductionDb = std::max (drawn.gainReductionDb, static_cast<double> (p.gainReductionDb));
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

void PeakHistoryGraph::mouseMove (const juce::MouseEvent& e)
{
    const auto area = plot();
    if (shownLayout != Layout::combined || ! area.contains (e.position) || ! isEnabled())
    {
        mouseExit (e);
        return;
    }
    const int width = static_cast<int> (area.getWidth());
    const int index = std::clamp (static_cast<int> (std::ceil (area.getRight() - e.position.x)) - 1, 0, width - 1);
    // Inspect the real sample peak even if the trace has fallen below the plot.
    const auto hit = column (index, width, plugkit::levelFloorDb);
    if (hit.gainReductionDb < 0.0)
    {
        mouseExit (e);
        return;
    }
    const auto ago = static_cast<std::uint64_t> (std::ceil (index * (spanRecords() / width)));
    inspection = Inspection { taken - ago, std::max (hit.leftOutputDb, hit.rightOutputDb), hit.gainReductionDb };
    repaint();
}

void PeakHistoryGraph::mouseExit (const juce::MouseEvent&)
{
    if (std::exchange (inspection, std::nullopt)) repaint();
}

juce::String PeakHistoryGraph::inspectionText() const
{
    if (! inspection || taken - inspection->record >= static_cast<std::uint64_t> (held)
        || static_cast<double> (taken - inspection->record) >= spanRecords())
        return {};
    const auto peak = deltaOn ? juce::String() : "Peak " + spokenLevel (inspection->peakDb) + "    ";
    return peak + "GR " + juce::String (inspection->reductionDb, 1) + " dB";
}

void PeakHistoryGraph::paintInspection (juce::Graphics& g, juce::Rectangle<float> area) const
{
    const auto text = inspectionText();
    if (text.isEmpty()) return;
    const float x = xOfRunsAgo (static_cast<int> (taken - inspection->record), area);
    const auto font = staple::labelFont();
    const float width = static_cast<float> (staple::textWidth (font, text)) + 18.0f;
    if (area.getWidth() < width + 8.0f || area.getHeight() < 60.0f) return;
    const auto box = juce::Rectangle<float> (x - width * 0.5f, area.getBottom() - 29.0f, width, 21.0f)
                         .constrainedWithin (area.reduced (4.0f));
    g.setColour (colour::text1.withAlpha (0.36f));
    g.drawLine (x, area.getY(), x, box.getY());
    g.setColour (colour::menu.withAlpha (0.96f));
    g.fillRoundedRectangle (box, 6.0f);
    g.setFont (font);
    g.setColour (colour::text1);
    g.drawText (text, box, juce::Justification::centred, false);
}

juce::String PeakHistoryGraph::valueText() const
{
    // Before any record, silence.
    const auto latest = held > 0 ? peaksAgo (0)
                                 : Peaks { .leftOutputDb = plugkit::levelFloorDb,
                                           .rightOutputDb = plugkit::levelFloorDb,
                                           .leftInputDb = plugkit::levelFloorDb,
                                           .rightInputDb = plugkit::levelFloorDb };
    if (shownLayout == Layout::combined && latest.gainReductionDb >= 0.0)
    {
        const auto peak = monoOn ? latest.leftOutputDb : std::max (latest.leftOutputDb, latest.rightOutputDb);
        return "Peak " + spokenLevel (peak) + ", " + juce::String (latest.gainReductionDb, 1) + " dB gain reduction";
    }
    if (monoOn)
        return spokenChannel ("Peak", latest.leftOutputDb, latest.leftInputDb);
    if (shownLayout == Layout::combined)
        return spokenChannel ("Peak", std::max (latest.leftOutputDb, latest.rightOutputDb), std::max (latest.leftInputDb, latest.rightInputDb));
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
        g.setGradientFill (juce::ColourGradient (staple::LookAndFeel::accent (*this, colour::curveMain).withAlpha (fillAlphaAtZero), 0.0f, yOf (0.0, area, half),
                                                 staple::LookAndFeel::accent (*this, colour::curveMain).withAlpha (fillAlphaAtMiddle), 0.0f, middle, false));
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
        g.setColour (staple::LookAndFeel::accent (*this, colour::curveMain));
        g.strokePath (output, juce::PathStrokeType (edgeLineWidth));
    }
}

void PeakHistoryGraph::paintCombined (juce::Graphics& g, juce::Rectangle<float> area, int columns, int width)
{
    // Each column the louder channel's: its output peak, its peak before the limiter, and what was taken off.
    juce::Path output, input, removed, reductionEdge;
    const bool measured = heldAgo (0).gainReductionDb >= 0.0f;
    const auto reductionY = [&] (double db) {
        if (! measured)
            return yOfCombined (topDb - db, area);
        return area.getY() + area.getHeight() * static_cast<float> (std::clamp (db / reductionSpanDb, 0.0, 1.0));
    };
    const auto xOf = [&area] (int c) { return area.getRight() - static_cast<float> (c) - 0.5f; };
    const auto at = [&] (int c) {
        const auto drawn = column (c, width);
        const double out = std::max (drawn.leftOutputDb, drawn.rightOutputDb), in = std::max (drawn.leftInputDb, drawn.rightInputDb);
        // A difference between peaks can include trim, clipping and monitoring. Prefer the limiter's actual attenuation.
        const double gone = drawn.gainReductionDb >= 0.0 ? drawn.gainReductionDb
                                                        : std::max ({ 0.0, drawn.leftInputDb - drawn.leftOutputDb, drawn.rightInputDb - drawn.rightOutputDb });
        return std::tuple { out, in, gone };
    };
    for (int c = 0; c < columns; ++c)
    {
        const auto [out, in, gone] = at (c);
        const float x = xOf (c);
        if (c == 0)
            removed.startNewSubPath (x, area.getY());
        if (! deltaOn)
        {
            const auto outputY = yOfCombined (out, area), inputY = yOfCombined (in, area);
            if (c == 0)
            {
                output.startNewSubPath (x, outputY);
                input.startNewSubPath (x, inputY);
            }
            output.lineTo (x, outputY);
            input.lineTo (x, inputY);
        }
        const auto y = gone < removedTraceDb ? area.getY() : reductionY (gone);
        removed.lineTo (x, y);
        if (measured)
        {
            if (c == 0) reductionEdge.startNewSubPath (x, y);
            else reductionEdge.lineTo (x, y);
        }
    }
    const float newestX = xOf (0), oldestX = xOf (columns - 1);

    if (! deltaOn)
    {
        input.lineTo (oldestX, area.getBottom());
        input.lineTo (newestX, area.getBottom());
        input.closeSubPath();
        g.setColour (colour::text1.withAlpha (bypassFade.dim (inputFillAlpha)));
        g.fillPath (input);

        auto outputArea = output;
        outputArea.lineTo (oldestX, area.getBottom());
        outputArea.lineTo (newestX, area.getBottom());
        outputArea.closeSubPath();
        const auto accent = staple::LookAndFeel::accent (*this, colour::curveMain);
        outputFill.fill (g, outputArea, accent.withAlpha (fillAlphaAtZero), accent.withAlpha (fillAlphaAtMiddle),
                         area.getBottom(), display::DisplayFades::originInWindow (*this), yOfCombined (0.0, area));
        g.setColour (accent);
        g.strokePath (output, juce::PathStrokeType (edgeLineWidth));
    }

    // What was taken off, hanging from the top.
    removed.lineTo (oldestX, area.getY());
    removed.closeSubPath();
    // A deep reduction must leave the output trace legible. Keep the definition on the edge.
    g.setColour (colour::dynRange.withAlpha (removedAlpha() * (measured && ! deltaOn ? 0.33f : 1.0f)));
    g.fillPath (removed);
    if (measured)
    {
        g.setColour (colour::dynRange.withAlpha (bypassFade.dim (0.92f)));
        g.strokePath (reductionEdge, juce::PathStrokeType (edgeLineWidth));
    }

    // The loudness line, where the records carry one.
    if (loudnessNow)
    {
        juce::Path line;
        bool drawing = false;
        const double perColumn = spanRecords() / width;
        for (int c = 0; c < columns; ++c)
        {
            const double lufs = loudnessAgo (static_cast<int> (c * perColumn));
            if (! std::isfinite (lufs) || lufs < bottomDb)
            {
                drawing = false;
                continue;
            }
            const float y = yOfCombined (lufs, area);
            if (drawing)
                line.lineTo (xOf (c), y);
            else
                line.startNewSubPath (xOf (c), y);
            drawing = true;
        }
        g.setColour (colour::loudnessLine.withAlpha (bypassFade.dim (0.9f)));
        g.strokePath (line, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Inspection temporarily replaces the automatic maximum.
    if (inspectionText().isNotEmpty()) return;
    // Keep peak measurements intact. Give visible readouts breathing room
    // at slower speeds and fade them toward the history edge.
    float nextRight = area.getRight();
    g.setFont (staple::font (size::fs1, staple::Weight::semiBold));
    const auto tags = reductionTags();
    const auto largest = std::max_element (tags.begin(), tags.end(), [] (const ReductionTag& a, const ReductionTag& b) { return a.db < b.db; });
    for (const auto& tag : tags)
    {
        if (measured && &tag != &*largest) continue;
        const auto text = measured ? "GR " + juce::String (tag.db, 1) + " dB" : tagText (tag.db);
        const float w = static_cast<float> (staple::textWidth (staple::font (size::fs1, staple::Weight::semiBold), text)) + 10.0f;
        const float x = xOfRunsAgo (tag.runsAgo, area);
        const float edge = reductionY (tag.db);
        const float y = edge + tagGap + tagHeight <= area.getBottom() - edgeFades.bottom
                            ? edge + tagGap : edge - tagGap - tagHeight;
        juce::Rectangle<float> box (x - w / 2.0f, y, w, tagHeight);
        if (measured && area.getWidth() >= w + edgeFades.left + edgeFades.right)
            box = box.constrainedWithin (area.withTrimmedLeft (edgeFades.left).withTrimmedRight (edgeFades.right)
                                             .withTrimmedBottom (edgeFades.bottom));
        if (box.getRight() > nextRight || box.getX() < area.getX()) continue;
        nextRight = box.getX() - 40.0f;
        const float age = juce::jlimit (0.0f, 1.0f, (x - area.getX()) / area.getWidth());
        g.setColour (colour::menu.withAlpha (bypassFade.dim (0.58f)));
        g.fillRoundedRectangle (box, tagHeight / 2.0f);
        g.setColour (colour::text1.withAlpha (bypassFade.dim (0.55f + 0.4f * age)));
        g.drawText (text, box, juce::Justification::centred, false);
    }
}

void PeakHistoryGraph::paint (juce::Graphics& g)
{
    const bool combinedLayout = shownLayout == Layout::combined;
    const auto area = plot();
    const int width = static_cast<int> (area.getWidth());
    if (width <= 0 || area.getHeight() <= 0.0f)
        return;

    // The grid: 0, -12 and -24 dB in each half, and the middle between them; combined, every 6 dB.
    if (combinedLayout)
        for (const double db : combinedGridDb)
        {
            g.setColour (db >= 0.0 ? colour::gridZero : colour::gridMajor);
            g.fillRect (juce::Rectangle<float> (area.getX(), std::round (yOfCombined (db, area)) - 0.5f, area.getWidth(), 1.0f));
        }
    else
    {
        for (const auto half : { Half::left, Half::right })
            for (const double db : gridDb)
            {
                g.setColour (db >= 0.0 ? colour::gridZero : colour::gridMajor);
                g.fillRect (juce::Rectangle<float> (area.getX(), std::round (yOf (db, area, half)) - 0.5f, area.getWidth(), 1.0f));
            }
        g.setColour (colour::gridMajor);
        g.fillRect (juce::Rectangle<float> (area.getX(), std::round (area.getCentreY()) - 0.5f, area.getWidth(), 1.0f));
    }

    plugkit::ui::GlobalBypassFade::paintSignal (*this, g, [&] {
        // The columns holding records, from the right edge.
        const double perColumn = spanRecords() / width;
        const int columns = std::min (width, static_cast<int> (std::ceil (held / perColumn)));
        if (columns > 0)
        {
            g.saveState();
            g.reduceClipRegion (area.toNearestIntEdges());
            if (combinedLayout)
                paintCombined (g, area, columns, width);
            else
            {
                paintHalf (g, area, Half::left, columns, width);
                paintHalf (g, area, Half::right, columns, width);
            }
            g.restoreState();
        }
        // The plot's edges dissolve into the window: no box.
    });
    fades.paint (g, *this, area.toNearestIntEdges());
    if (inspection)
        GlobalBypassFade::paintSignal (*this, g, [&] { paintInspection (g, area); });

    // The labels: dB at the right of the top half, L and R at the left, seconds along the bottom.
    std::vector<display::Label> text;
    if (combinedLayout)
        for (const double db : combinedGridDb)
            text.push_back ({ valueText::signedDb (db, { .decimals = 0, .unit = false }),
                              { area.getRight() + 4.0f, yOfCombined (db, area) - labelHeight / 2.0f, labelsRight - 4.0f, labelHeight },
                              juce::Justification::centredLeft,
                              colour::text3,
                              size::fs1 });
    else
    {
        for (const double db : gridDb)
            text.push_back ({ valueText::signedDb (db, { .decimals = 0, .unit = false }),
                              { area.getRight() + 4.0f, yOf (db, area, Half::left) - labelHeight / 2.0f, labelsRight - 4.0f, labelHeight },
                              juce::Justification::centredLeft,
                              colour::text3,
                              size::fs1 });
        const float halfHeight = area.getHeight() / 2.0f;
        text.push_back ({ "L", { 0.0f, area.getY(), labelsLeft, halfHeight }, juce::Justification::centred, colour::text3, size::fs1 });
        text.push_back ({ "R", { 0.0f, area.getCentreY(), labelsLeft, halfHeight }, juce::Justification::centred, colour::text3, size::fs1 });
    }
    const float perSecond = area.getWidth() / static_cast<float> (spanNow), timeY = area.getBottom() + 2.0f, timeWidth = 40.0f;
    // A label each second, or each other second over the slow span.
    const int step = spanNow > spanSeconds ? 2 : 1;
    for (int s = step; s <= static_cast<int> (spanNow); s += step)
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
    staple::useUnitEntry (*this, "dB");
    onValueChange = [this] { repaint(); };
}

CeilingLine::~CeilingLine() { staple::closeTypeInField (field); }

void CeilingLine::setTruePeak (bool enabled)
{
    if (truePeak == enabled) return;
    truePeak = enabled;
    staple::useUnitEntry (*this, "dB", enabled ? "dBTP" : "dBFS");
    spokenValue = [this] (double db) { return valueWithUnit (db); };
    repaint();
}

juce::String CeilingLine::unit() const
{
    return ! truePeak.has_value() ? "dB" : *truePeak ? "dBTP" : "dBFS";
}

juce::String CeilingLine::valueWithUnit (double db) const
{
    const int decimals = std::abs (db * 10.0 - std::round (db * 10.0)) < 0.001 ? 1 : 2;
    return valueText::signedDb (db, { .decimals = decimals, .unit = false }) + " " + unit();
}

juce::String CeilingLine::displayedValue() const { return valueWithUnit (getValue()); }

void CeilingLine::beginEntry()
{
    if (field || ! isEnabled() || isMouseDragging()) return;
    initialText = juce::String (getValue(), 2);
    field = staple::makeTypeInField ("Ceiling value", initialText, [this] { finishEntry (true); }, [this] { finishEntry (false); });
    addAndMakeVisible (*field);
    field->setAccessible (true);
    field->setBounds (pillBounds().withTrimmedLeft (labelWidth() + 4.0f).toNearestInt());
    staple::focusTypeInField (*field);
    repaint();
}

void CeilingLine::finishEntry (bool apply)
{
    if (! field) return;
    const bool restoreFocus = field->hasKeyboardFocus (true);
    const auto text = field->getText();
    if (apply && text != initialText && text.trim().isNotEmpty() && ! commitTypedText (text))
    {
        invalidEntry = true;
        field->setTitle ("Ceiling value. Enter " + unit());
        field->setColour (juce::TextEditor::focusedOutlineColourId, colour::dynRange);
        field->selectAll();
        repaint();
        return;
    }
    invalidEntry = false;
    staple::closeTypeInField (field);
    if (restoreFocus && isShowing()) grabKeyboardFocus();
    repaint();
}

void CeilingLine::resized()
{
    KeyboardSlider::resized();
    if (field) field->setBounds (pillBounds().withTrimmedLeft (labelWidth() + 4.0f).toNearestInt());
}

bool CeilingLine::keyPressed (const juce::KeyPress& key)
{
    if (field) return false;
    if (combinedOn && isEnabled() && key == juce::KeyPress::returnKey)
    {
        beginEntry();
        return true;
    }
    return KeyboardSlider::keyPressed (key);
}

void CeilingLine::mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (field || ! applyWheelStep (event, wheel))
        juce::Component::mouseWheelMove (event, wheel);
}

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

void CeilingLine::setCombined (bool c)
{
    combinedOn = c;
    repaint();
}

juce::Rectangle<float> CeilingLine::plot() const
{
    const auto graph = output ? getLocalBounds().withWidth (graphWidth) : getLocalBounds();
    return PeakHistoryGraph::plotIn (graph.toFloat().withTrimmedTop (graphTop));
}

std::optional<float> CeilingLine::lineY (PeakHistoryGraph::Half half) const
{
    if (getValue() < PeakHistoryGraph::bottomDb)
        return std::nullopt;
    if (combinedOn)
        return PeakHistoryGraph::yOfCombined (getValue(), plot());
    return PeakHistoryGraph::yOf (getValue(), plot(), half);
}

juce::Point<float> CeilingLine::handleCentre() const
{
    return { plot().getRight() - handleInset, lineY (PeakHistoryGraph::Half::left).value_or (plot().getCentreY()) };
}

void CeilingLine::placeOnMeter (PeakMeter& meter, juce::Rectangle<int> graph, juce::Rectangle<int> readout)
{
    // The slider spans most of the window. Highlight its value and handles
    // on Tab instead of putting a focus outline around the entire plot.
    setHasFocusOutline (false);
    output = &meter;
    graphWidth = graph.getWidth();
    meterReadout = (readout - graph.getPosition()).toFloat();
    setBounds (graph.getUnion (readout));
}

juce::Point<float> CeilingLine::meterHandleCentre() const
{
    if (! output) return {};
    const auto bars = output->barsArea();
    const auto y = bars.getBottom() - bars.getHeight() * static_cast<float> (output->position (getValue()));
    return getLocalPoint (output.getComponent(), juce::Point<float> (static_cast<float> (output->getWidth()) - 6.0f, y));
}

bool CeilingLine::onMeterHandle (juce::Point<float> p) const
{
    if (! output) return false;
    const auto bars = getLocalArea (output.getComponent(), output->barsArea());
    const auto centre = meterHandleCentre();
    return p.getDistanceFrom (centre) <= 6.0f
        || (p.x >= bars.getX() - 2.0f && p.y >= bars.getY() - 2.0f && std::abs (p.y - centre.y) <= grabDistance + 2.0f);
}

juce::Rectangle<float> CeilingLine::pillBounds() const
{
    if (output) return meterReadout;
    // Keep the combined view's readout clear of the live graph. It stays put while the handle moves.
    if (combinedOn && graphTop >= pillHeight)
        return plot().withY (0).withHeight (pillHeight).removeFromRight (150.0f);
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
    g.setColour (staple::LookAndFeel::accent (*this, colour::curveMain).withMultipliedAlpha (lit ? 0.95f : 0.7f));
    const float thickness = lit ? 2.0f : 1.0f;
    const auto lineAt = [&] (float y) { g.fillRect (juce::Rectangle<float> (area.getX(), y - thickness / 2.0f, area.getWidth(), thickness)); };
    if (lineVisible) lineAt (*top);
    if (! combinedOn) lineAt (*bottom);
    if (output)
    {
        const auto marker = meterHandleCentre();
        const auto bars = getLocalArea (output.getComponent(), output->barsArea());
        g.drawHorizontalLine (juce::roundToInt (marker.y), bars.getX() - 2.0f, marker.x);
        staple::handles::paint (g, marker, { 3.5f, draggingMeter || hasKeyboardFocus (false), isMouseOver(), 1.0f, staple::LookAndFeel::accent (*this, colour::curveMain) });
    }
    if (combinedOn)
    {
        auto pill = pillBounds();
        if (lit || field)
        {
            g.setColour (colour::fill2);
            g.fillRoundedRectangle (pill, 4.0f);
        }
        const auto label = pill.removeFromLeft (labelWidth());
        g.setColour (invalidEntry ? colour::dynRange : colour::text2);
        g.setFont (staple::readoutLabelFont());
        g.drawText (invalidEntry ? "Use " + unit() : juce::String ("Ceiling"), label, juce::Justification::centredRight, false);
        if (! field)
        {
            g.setColour (lit ? staple::LookAndFeel::accent (*this, colour::curveMain) : colour::text1);
            g.setFont (staple::readoutValueFont());
            g.drawText (displayedValue(), pill, juce::Justification::centred, false);
        }
    }
    else if (lit)
    {
        const auto pill = pillBounds();
        g.setColour (colour::menu.withAlpha (0.92f));
        g.fillRoundedRectangle (pill, pill.getHeight() / 2.0f);
        g.setColour (staple::LookAndFeel::accent (*this, colour::curveMain));
        g.drawRoundedRectangle (pill.reduced (0.5f), pill.getHeight() / 2.0f, 1.0f);
        g.setFont (pillFont());
        g.drawText (pillText (getValue()), pill, juce::Justification::centred, false);
    }
    if (lineVisible) staple::handles::paint (g, handleCentre(), { handleRadius, dragging || hasKeyboardFocus (false), isMouseOver(), 1.0f, staple::LookAndFeel::accent (*this, colour::curveMain) });
}

bool CeilingLine::hitTest (int x, int y)
{
    const auto top = lineY (PeakHistoryGraph::Half::left), bottom = lineY (PeakHistoryGraph::Half::right);
    if (! top || ! bottom)
        return false;
    const juce::Point<float> p { static_cast<float> (x), static_cast<float> (y) };
    if (onMeterHandle (p)) return true;
    if (! lineVisible) return pillBounds().contains (p);
    const auto area = plot();
    const bool across = p.x >= area.getX() && p.x <= area.getRight();
    return (across && (std::abs (p.y - *top) <= grabDistance || std::abs (p.y - *bottom) <= grabDistance))
           || p.getDistanceFrom (handleCentre()) <= hitRadius || ((combinedOn || isLit()) && pillBounds().contains (p));
}

void CeilingLine::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown() || e.mods.isPopupMenu() || e.mods.isMiddleButtonDown()) return;
    readoutPressed = combinedOn && isEnabled() && e.mods.isLeftButtonDown() && pillBounds().contains (e.position);
    if (readoutPressed) return;
    if (field) finishEntry (false);
    draggingMeter = onMeterHandle (e.position);
    draggingRight = ! combinedOn && e.position.y > plot().getCentreY() && e.position.getDistanceFrom (handleCentre()) > hitRadius;
    if (isEnabled() && e.mods.isLeftButtonDown())
        startMouseDrag (e);
    repaint();
}

void CeilingLine::mouseDrag (const juce::MouseEvent& e)
{
    // Follow FooterReadout. Start the gesture only once a click becomes a drag.
    if (readoutPressed && ! isMouseDragging())
    {
        if (! isEnabled() || field || ! e.mouseWasDraggedSinceMouseDown() || e.getDistanceFromDragStartY() == 0) return;
        startMouseDrag (e.withNewPosition (e.mouseDownPosition));
    }
    continueMouseDrag (e);
}

void CeilingLine::mouseUp (const juce::MouseEvent& e)
{
    const bool type = readoutPressed && ! isMouseDragging() && ! e.mouseWasDraggedSinceMouseDown();
    readoutPressed = draggingMeter = false;
    endMouseDrag();
    if (type) beginEntry();
    repaint();
}

double CeilingLine::valueDraggedBy (double from, float pixels, bool fine)
{
    if (readoutPressed) return staple::draggedAlongRange (*this, from, pixels, fine);
    if (draggingMeter && output)
    {
        const auto& scale = output->config();
        const auto perPixel = (scale.highDb - scale.lowDb) / std::max (1.0f, output->barsArea().getHeight());
        return juce::jlimit (getMinimum(), getMaximum(), from + pixels * perPixel * (fine ? 0.25 : 1.0));
    }
    // Outwards is louder, on the graph's own dB scale: up in the top half, down in the bottom half.
    const float span = combinedOn ? plot().getHeight() : plot().getHeight() / 2.0f;
    const double perPixel = (PeakHistoryGraph::topDb - PeakHistoryGraph::bottomDb) / std::max (1.0f, span) * (fine ? 0.25 : 1.0);
    const double outwards = draggingRight ? -pixels : pixels;
    return juce::jlimit (getMinimum(), getMaximum(), from + outwards * perPixel);
}

} // namespace plugkit::ui
