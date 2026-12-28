#include "plugkit/ui/GlobalBypassFade.h"
#include "DelayVisualizer.h"
#include "plugkit/FeedbackLoop.h"
#include "plugkit/InputStage.h"
#include "plugkit/ui/eq/BandEditing.h"
#include "plugkit/ui/eq/EqDisplay.h"
#include "plugkit/ui/eq/EqHost.h"

#include "plugkit/ui/DuckBand.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Tokens.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace plugkit::ui
{

namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;
using DelayMode = DelayVisualizer::DelayMode;

namespace
{
// The quietest echo drawn, in dB under the first: a bar's height runs from here to the first's.
constexpr double quietestDb = -48.0;
// How many echo times Trail shows past the input, at least 4 beats; the picture of the input keeps as long as the
// longest span can be.
constexpr double echoesShown = 5.5, minimumBeats = 4.0;
constexpr double longestSpan = 8.0 * echoesShown + 1.0;
constexpr std::size_t mostReadings = 3200;
// Field: how deep the first echo sits.
constexpr double firstDepth = 0.6;
// Tone: how many passes through the loop's filters it draws.
constexpr int tonePasses = 4;
// Across the top while Freeze holds.
const juce::String frozenCaption = juce::String::fromUTF8 ("FROZEN \xc2\xb7 THE ECHOES HOLD");
// The Gate's shading: how many bins either side of a key over Gate Threshold it counts as open.
constexpr int gateReach = 2;
// Trail's margins around its plot: the switch row above, the L and R labels at its left, the beat ticks below.
constexpr float marginTop = 46.0f, marginLeft = 34.0f, marginRight = 14.0f, marginBottom = 22.0f;

double levelDb (double level) { return level > 0.0 ? 20.0 * std::log10 (level) : -1000.0; }
// A level in dBFS as a share of the picture's 60 dB.
double share60 (double db) { return std::clamp ((db + 60.0) / 60.0, 0.0, 1.0); }

const juce::String middleDot = juce::String::fromUTF8 (" \xc2\xb7 ");

double baseDelaySeconds (const DelayVisualizer::Settings& settings, int channel, double bpm)
{
    const bool right = channel == 1 && settings.delayMode == DelayMode::dual;
    const double seconds = settings.sync ? plugkit::noteSeconds (right ? settings.noteRight : settings.noteLeft, bpm)
                                         : (right ? settings.timeRightMs : settings.timeLeftMs) / 1000.0;
    return std::min (seconds, 8.0);
}

int nearestDivision (double seconds, double bpm)
{
    int nearest = 0;
    double best = std::numeric_limits<double>::infinity();
    for (int i = 0; i < DelayVisualizer::noteCount; ++i)
    {
        const auto value = plugkit::noteValueAt (i, DelayVisualizer::noteCount);
        const double distance = std::abs (std::log (plugkit::noteSeconds (value, bpm) / seconds));
        if (distance < best)
        {
            nearest = i;
            best = distance;
        }
    }
    return nearest;
}
} // namespace

// Both nodes edit the existing delay parameters. Resonance occupies the vertical axis of the
// high cut, with full travel corresponding to its maximum 12 dB peak.
struct DelayVisualizer::Frequency final : eq::EqHost
{
    explicit Frequency (Bindings& b)
        : source (b), bands (b.state, 2, [&b] (int slot, const juce::String& field) -> juce::String {
              if (field == eq::field::frequency)
                  return (slot == 1 ? b.lowCut : b.tone).getParameterID();
              if (slot == 2 && field == eq::field::gain)
                  return b.resonance.getParameterID();
              return {};
          }), editing (bands, b.edits), display (*this, editing)
    {
        bands.setFixed (1, { .inUse = true, .shape = Shape::LowCut, .frequency = 80, .q = 0.7071, .slope = 6 });
        bands.setFixed (2, { .inUse = true, .shape = Shape::HighCut, .frequency = 6000, .q = 0.7071, .slope = 6 });
        bands.setFixedName (1, "Low Cut");
        bands.setFixedName (2, "Tone");
        bands.setGainMapping (2, { .toDb = [] (double percent) { return percent * 0.12; },
                                   .fromDb = [] (double db) { return db / 0.12; },
                                   .format = [] (double percent) { return "Res " + juce::String (percent, 1) + "%"; } });
        display.cardDuringDrag = true;
        display.passes = tonePasses;
        display.responseDb = [] (const BandSettings& band, double hz, double rate) {
            const double gain = band.shape == Shape::LowCut
                ? LoopStage::lowCutMagnitude (hz, band.frequency <= 20 ? 0 : band.frequency, DcBlocker::defaultCorner, rate)
                : LoopStage::highCutMagnitude (hz, band.frequency >= 20000 ? 0 : band.frequency, band.gain / 12.0, rate);
            return 20.0 * std::log10 (std::max (gain, 1.0e-10));
        };
        display.setDisplayHelp ("Drag Low Cut or Tone sideways. Drag Tone up for resonance. Fainter curves show later repeats.", "Frequency");
    }

    EditHistory& editHistory() override { return source.edits; }
    double sampleRate() const override
    {
        const auto rate = source.state.processor.getSampleRate();
        return rate > 0 ? rate : 48000.0;
    }
    const std::atomic<float>* globalBypass() const override { return source.bypass; }
    AnalyzerSettings analyzerSettings() const override
    {
        AnalyzerSettings analyzer;
        analyzer.showPreEq = source.input != nullptr;
        analyzer.showPostEq = source.wet != nullptr;
        analyzer.showSidechain = false;
        return analyzer;
    }
    MeanTap* tapFor (eq::Tap tap) const
    {
        return tap == eq::Tap::preEq ? source.input : tap == eq::Tap::postEq ? source.wet : nullptr;
    }
    int analysisCapacity() const override { return source.input ? source.input->capacity() : 0; }
    int readAnalysis (eq::Tap tap, float* out, int count) override
    {
        if (auto* ring = tapFor (tap)) return ring->pop (out, count);
        return 0;
    }
    void skipAnalysis (eq::Tap tap) override
    {
        if (auto* ring = tapFor (tap)) ring->skip();
    }

    Bindings& source;
    eq::BandParameters bands;
    eq::BandEditing editing;
    eq::EqDisplay display;
};

juce::Component& DelayVisualizer::frequencyDisplay() { return frequency->display; }

DelayVisualizer::DelayVisualizer (Bindings config)
    : TimeEffectView ("Visualizer", { "Trail", "Field", "Frequency" }),
      bindings (std::move (config)), noteLeft (bindings.note), timeLeft (bindings.milliseconds),
      feedback (bindings.feedback), width (bindings.width),
      history (longestSpan, mostReadings),
      // Where handles overlap, the one added later takes the press: Time over Feedback, the Width arrows over both.
      feedbackHandle (addHandle (feedback, "Feedback", Handle::Axis::vertical,
                                 [this] (double from, float pixels, bool fine) {
                                     // Up for more: the view's height is the whole range.
                                     const auto range = feedback.getNormalisableRange();
                                     const float dy = -pixels * (fine ? 0.25f : 1.0f);
                                     return static_cast<double> (juce::jlimit (range.start, range.end,
                                                                               static_cast<float> (from) - dy / std::max (1.0f, plotArea().getHeight()) * (range.end - range.start)));
                                 })),
      timeHandle (addHandle (noteLeft, "Time", Handle::Axis::horizontal,
                             [this] (double from, float pixels, bool fine) { return timeDraggedBy (from, pixels, fine); })),
      widthLeft (addHandle (width, "Width", Handle::Axis::horizontal,
                            [this] (double from, float pixels, bool fine) {
                                const auto range = width.getNormalisableRange();
                                return plugkit::ui::FieldFloor::widthDraggedBy (from, pixels, fine, false, { range.start, range.end }, plotArea().getWidth() * 0.35f);
                            })),
      widthRight (addHandle (width, "Width", Handle::Axis::horizontal, [this] (double from, float pixels, bool fine) {
          const auto range = width.getNormalisableRange();
          return plugkit::ui::FieldFloor::widthDraggedBy (from, pixels, fine, true, { range.start, range.end }, plotArea().getWidth() * 0.35f);
      })),
      frequency (std::make_unique<Frequency> (bindings))
{
    addControl (frequency->display);
    // Taps: the lane over Trail's first span, on every tap's parameters.
    {
        taps = std::make_unique<TapLane> (*this, bindings.taps, bindings.tapCount);
        addControl (*taps);
    }
    // No State Light (Pat, 2026-12-13): the Freeze button, lit while Freeze holds, already says which it is.
    onViewPicked = [this] (int index) { setView (static_cast<View> (index)); };
    viewSwitch().setRefined (true);
    setFrozenCaption (frozenCaption);
    // The left arrow is the right one's twin: one Width for a screen reader and for Tab.
    widthLeft.setAccessible (false);
    widthLeft.setWantsKeyboardFocus (false);
    // What the view switch and each handle say in the help strip.
    staple::setHelp (viewSwitch(), "Trail shows the echoes over time, Field their stereo spread, Frequency the filters on each repeat.", "View");
    staple::setHelp (feedbackHandle, "Drag up for more repeats; at the top they keep going.", "Feedback");
    staple::setHelp (timeHandle, "Drag sideways to set the time between echoes; right is longer.", "Time");
    for (auto* h : { &widthLeft, &widthRight })
        staple::setHelp (*h, "Drag outward to spread the echoes wider; inward narrows them.", "Width");
    for (auto* h : { &feedbackHandle, &timeHandle, &widthLeft, &widthRight })
    {
        h->onValueChange = [this] {
            layOut();
            repaint();
        };
        // A drag holds the span it started with, so the echoes don't rescale under the pointer.
        h->onGrab = [this] { heldSpan = spanSeconds; };
        h->onLetGo = [this] {
            heldSpan.reset();
            layOut();
            repaint();
        };
    }
    layOut();
}

DelayVisualizer::~DelayVisualizer()
{
    removeControl (frequency->display);
    removeControl (*taps);
}

void DelayVisualizer::setTimeChannel (int channel)
{
    if (rightRequested == (channel == 1))
        return;
    rightRequested = channel == 1;
    refresh();
}

// Trail and Field follow the same channel. In Ping-Pong follow each repeat's louder side.
std::vector<DelayVisualizer::Echo> DelayVisualizer::activeEchoes() const
{
    std::vector<Echo> stream;
    for (const auto& e : echoes)
        if (settings.delayMode == DelayMode::pingPong ? stream.empty() || stream.back().number != e.number : e.channel == (editingRight ? 1 : 0))
            stream.push_back (e);
    return stream;
}

DelayVisualizer::View DelayVisualizer::view() const { return static_cast<View> (TimeEffectView::view()); }

void DelayVisualizer::setView (View v)
{
    TimeEffectView::setView (static_cast<int> (v));
    staple::setHelp (timeHandle, v == View::field ? "Drag the first echo farther away for a longer delay."
                                                 : "Drag sideways to set the time between echoes; right is longer.", "Time");
    layOut();
    repaint();
}

void DelayVisualizer::update (const Levels& levels, double seconds)
{
    if (GlobalBypassFade::signalActivity (*this) <= 0)
    {
        history.clear();
        echoBallistics.reset();
        echoDb = plugkit::levelFloorDb;
        layOut();
        updateHints();
        repaint();
        return;
    }
    history.add (levels.inputDb, levels.keyDb, seconds);
    echoDb = echoBallistics.update (levels.echoDb, seconds);
    layOut();
    // The hints fade in while someone is looking at the view (TimeEffectView::hintAlpha).
    updateHints();
    if (! settings.freeze)
        wobblePhase = std::fmod (wobblePhase + seconds * 2.0 * std::numbers::pi * std::max (0.4, settings.wowRateHz),
                                 2.0 * std::numbers::pi);
    repaint();
}

bool DelayVisualizer::isMoving() const
{
    if (history.shownInputDb() > -70.0 || echoDb > -70.0)
        return true;
    return history.hasSound (spanSeconds, -60.0);
}

// ---- Layout -----------------------------------------------------------------------------------------------------

juce::Rectangle<float> DelayVisualizer::plotArea() const
{
    auto area = getLocalBounds().toFloat();
    area.removeFromTop (marginTop);
    area.removeFromLeft (marginLeft);
    area.removeFromRight (marginRight);
    area.removeFromBottom (marginBottom);
    return area;
}

void DelayVisualizer::resized()
{
    TimeEffectView::resized();
    openAreaChanged();
}

void DelayVisualizer::openAreaChanged()
{
    // Field's floor stands in the open area, its front (the L and R corners, the Width arrows and readout) clear of the
    // slab floating over the view's bottom.
    floor.setArea (openArea());
    layOut();
    repaint();
}

void DelayVisualizer::layOut()
{
    if (layingOut)
        return;
    const juce::ScopedValueSetter<bool> busy (layingOut, true);
    auto next = bindings.read();
    // Mirror the single delay line heard on a mono track without changing saved routing.
    if (next.mono)
    {
        next.delayMode = DelayMode::single;
        next.spreadMs = 0.0;
    }
    if (next.mono != settings.mono)
        staple::setHelp (viewSwitch(), next.mono ? "Trail shows repeat timing, Field shows depth, Frequency shows the filters on each repeat."
                                                 : "Trail shows the echoes over time, Field their stereo spread, Frequency the filters on each repeat.", "View");
    // Never detach an open host gesture or send its remaining motion to a new target.
    if (timeHandle.isDragged())
    {
        next.delayMode = settings.delayMode;
        next.sync = settings.sync;
    }
    else
        editingRight = rightRequested && next.delayMode == DelayMode::dual && bindings.noteRight && bindings.millisecondsRight;
    settings = next;
    bpm = std::isfinite (settings.tempo) && settings.tempo > 0 ? settings.tempo : 120;
    beatSeconds = 60.0 / bpm;
    const bool single = settings.delayMode == DelayMode::single;
    const double feel = settings.feelMs / 1000.0, spread = single ? settings.spreadMs / 1000.0 : 0.0;
    const std::array times { std::max (0.001, baseDelaySeconds (settings, 0, bpm) + feel + spread),
                             std::max (0.001, baseDelaySeconds (settings, 1, bpm) + feel - spread) };
    const double longest = std::max (times[0], times[1]);
    firstEchoAt = times[0];
    spanSeconds = heldSpan.value_or (beatSeconds * std::max (minimumBeats, std::ceil (longest * echoesShown / beatSeconds)));
    // Freeze holds what is in the line, every echo as loud as the first.
    const double fb = settings.freeze ? 1.0 : settings.feedback;

    echoes.clear();
    const auto stream = [&] (double every, int channel, bool alternate) {
        double level = 1.0;
        for (int k = 1; k <= 64; ++k)
        {
            const double at = every * k;
            const bool quiet = levelDb (level) < quietestDb;
            if (k > 2 && (at > spanSeconds * 1.02 || quiet))
                break;
            echoes.push_back ({ at, alternate ? (k - 1) % 2 : channel, level, k });
            level *= fb;
        }
    };
    if (settings.delayMode == DelayMode::pingPong)
    {
        // Each echo's level on either side: the first on Start's side, then each Feedback of the last, Cross of it
        // crossing over. The louder side is the echo the handles stand on; the quieter shows beside it, if heard.
        const double cross = std::clamp (settings.cross, 0.0, 1.0);
        const int first = settings.startRight ? 1 : 0;
        std::array<double, 2> side {};
        side[static_cast<std::size_t> (first)] = 1.0;
        for (int k = 1; k <= 64; ++k)
        {
            const double at = times[0] * k;
            const int loud = side[1] > side[0] ? 1 : 0;
            const double level = side[static_cast<std::size_t> (loud)];
            if (k > 2 && (at > spanSeconds * 1.02 || levelDb (level) < quietestDb))
                break;
            echoes.push_back ({ at, loud, level, k });
            const double quiet = side[static_cast<std::size_t> (1 - loud)];
            if (levelDb (quiet) >= quietestDb)
                echoes.push_back ({ at, 1 - loud, quiet, k });
            side = { fb * ((1.0 - cross) * side[0] + cross * side[1]), fb * ((1.0 - cross) * side[1] + cross * side[0]) };
        }
    }
    else
    {
        stream (times[0], 0, false);
        if (! settings.mono) stream (times[1], 1, false);
    }
    // Field: the echo time Trail spaces its span by stands firstDepth deep.
    floor.setTimeScale (spanSeconds / echoesShown, firstDepth);

    setFrozen (settings.freeze);
    setMessage (settings.missingKey ? juce::String (missingSidechainText) : juce::String());
    placeHandles();
}

void DelayVisualizer::placeHandles()
{
    const bool field = view() == View::field, toneShown = view() == View::tone;
    const auto stream = activeEchoes();
    auto& note = editingRight ? *bindings.noteRight : noteLeft;
    auto& milliseconds = editingRight ? *bindings.millisecondsRight : timeLeft;
    timeHandle.attachTo (settings.sync ? note : milliseconds);
    const auto title = settings.delayMode != DelayMode::dual ? "Time" : (editingRight ? "Time Right" : "Time Left");
    if (timeHandle.getTitle() != title)
        timeHandle.setTitle (title);
    timeHandle.setAxis (field ? Handle::Axis::vertical : Handle::Axis::horizontal);
    // On Trail the first echo is dragged both ways: sideways for Time, up and down for Feedback (the tail's handle,
    // which moves with it).
    timeHandle.alsoDrags (! field && ! toneShown && stream.size() > 1 ? &feedbackHandle : nullptr);
    timeHandle.setVisible (! toneShown && ! stream.empty());
    timeHandle.place (firstEchoHandle());
    feedbackHandle.setVisible (! toneShown && stream.size() > 1);
    feedbackHandle.place (tailHandle());
    // Taps: the lane from the input to the first echo, over the upper half (Left's echoes), under the first echo's
    // handle.
    const bool lane = settings.taps && ! field && ! toneShown;
    taps->setVisible (lane);
    if (lane)
    {
        const auto plot = plotArea();
        const float from = trailX (0.0), to = trailX (firstEchoAt);
        const float top = firstEchoHandle().y + hitRadius + 12.0f; // clear of the first echo's handle and its pill
        taps->setBounds (juce::Rectangle<float>::leftTopRightBottom (from, top, std::max (from + 1.0f, to), plot.getCentreY())
                             .getSmallestIntegerContainer());
    }
    const auto plot = openArea().withTop (plotArea().getY());
    frequency->display.setBounds (plot.toNearestInt());
    frequency->display.setVisible (toneShown);
    for (auto* arrow : { &widthLeft, &widthRight })
    {
        const bool right = arrow == &widthRight;
        arrow->setVisible (field && ! settings.mono);
        arrow->place (widthArrow (right), floor.widthGrab (right));
    }
}

float DelayVisualizer::trailX (double seconds) const
{
    const auto plot = plotArea();
    return plot.getX() + static_cast<float> (seconds / spanSeconds) * plot.getWidth();
}

float DelayVisualizer::barHeight (double level) const
{
    const float half = plotArea().getHeight() / 2.0f - 10.0f;
    return half * 0.92f * static_cast<float> (std::clamp (1.0 - levelDb (level) / quietestDb, 0.0, 1.0));
}

double DelayVisualizer::panOf (const Echo& echo) const
{
    const double w = settings.width;
    switch (settings.delayMode)
    {
        case DelayMode::pingPong: return (echo.channel == 0 ? -1.0 : 1.0) * w;
        case DelayMode::dual: return (echo.channel == 0 ? -0.55 : 0.55) * w;
        case DelayMode::single: break;
    }
    return settings.spreadMs > 0.0 ? (echo.channel == 0 ? -0.15 : 0.15) * w : 0.0;
}

juce::Point<float> DelayVisualizer::echoPoint (const Echo& echo) const
{
    if (view() == View::field)
        return floor.point (floor.depthOf (echo.seconds), panOf (echo));
    const float y = plotArea().getCentreY();
    return { trailX (echo.seconds), echo.channel == 0 ? y - barHeight (echo.level) : y + barHeight (echo.level) };
}

juce::Point<float> DelayVisualizer::firstEchoHandle() const
{
    const auto stream = activeEchoes();
    if (stream.empty())
        return {};
    if (view() == View::field)
        return echoPoint (stream.front());
    return { trailX (stream.front().seconds), plotArea().getY() + 12.0f };
}

juce::Point<float> DelayVisualizer::tailHandle() const
{
    const auto stream = activeEchoes();
    if (stream.size() < 2)
        return {};
    if (view() == View::field)
    {
        // The farthest echo still heard.
        auto farthest = stream[1];
        for (std::size_t i = 2; i < stream.size(); ++i)
            if (stream[i].level > 0.0 && levelDb (stream[i].level) >= quietestDb && plugkit::ui::FieldFloor::scaleOf (floor.depthOf (stream[i].seconds)) >= 0.12)
                farthest = stream[i];
        return echoPoint (farthest);
    }
    // In Trail, on the decay curve over the fourth echo, or the last drawn.
    const auto& e = stream[std::min<std::size_t> (3, stream.size() - 1)];
    const auto plot = plotArea();
    return { std::min (trailX (e.seconds), plot.getRight() - handleRadius), plot.getCentreY() - barHeight (e.level) };
}

juce::Point<float> DelayVisualizer::widthArrow (bool right) const { return floor.widthArrow (right); }

juce::String DelayVisualizer::timeReadout() const
{
    const juce::String side = settings.delayMode != DelayMode::dual ? "" : (editingRight ? "R " : "L ");
    const double ms = baseDelaySeconds (settings, editingRight ? 1 : 0, bpm) * 1000.0;
    if (settings.sync)
        return side + plugkit::ui::valueText::noteValue (editingRight ? settings.noteRight : settings.noteLeft) + middleDot + plugkit::ui::valueText::time (ms);
    return side + plugkit::ui::valueText::time (ms);
}

juce::String DelayVisualizer::feedbackReadout() const
{
    return "Feedback" + middleDot + valueText::percent (settings.feedback * 100.0);
}

juce::String DelayVisualizer::widthReadout() const { return "Width" + middleDot + valueText::percent (settings.width * 100.0); }

// ---- Painting ---------------------------------------------------------------------------------------------------

juce::Colour DelayVisualizer::echoColour (const Echo& echo) const
{
    if (settings.freeze)
        return colour::freeze;
    // Tone darkens each echo more than the one before: the High Cut works on it again each time round the loop.
    const double darkness = settings.toneHz > 0.0 ? std::clamp (std::log2 (20000.0 / settings.toneHz) / 4.3, 0.0, 1.0) : 0.0;
    const double amount = darkness * std::min (1.0, (echo.number - 1) / 4.0);
    return accent().darker (static_cast<float> (amount));
}

void DelayVisualizer::paintEcho (juce::Graphics& g, juce::Rectangle<float> shape, juce::Colour c, int number, bool round)
{
    // Wow wobbles every echo; Tape a little even without it.
    const double wobble = (settings.style == Style::tape ? 1.0 : 0.0) + 5.0 * settings.wow;
    shape = shape.translated (static_cast<float> (std::sin (wobblePhase + number * 1.7) * wobble), 0.0f);
    const float corner = round ? shape.getWidth() / 2.0f : std::min (shape.getWidth() / 2.0f, 3.0f);
    const auto fill = [&] (juce::Rectangle<float> r) {
        if (round)
            g.fillEllipse (r);
        else
            g.fillRoundedRectangle (r, corner);
    };
    switch (settings.style)
    {
        case Style::clean:
            g.setColour (c);
            fill (shape);
            break;
        case Style::analog:
            // A soft glow around it.
            for (int i = 4; i >= 1; --i)
            {
                g.setColour (c.withMultipliedAlpha (0.07f));
                fill (shape.expanded (static_cast<float> (i) * 2.5f));
            }
            g.setColour (c.withMultipliedAlpha (0.95f));
            fill (shape);
            break;
        case Style::tape:
            // A faint smear around it, centred: no offset shadow, so the bar reads as one shape.
            g.setColour (c.withMultipliedAlpha (0.12f));
            fill (shape.expanded (2.0f, 1.0f));
            g.setColour (c);
            fill (shape);
            break;
        case Style::loFi:
        {
            // Pixel grain: square cells, some dimmer than others.
            const float cell = std::max (3.0f, std::round (std::min (shape.getWidth(), 10.0f) / 2.0f));
            const auto centre = shape.getCentre();
            int n = 0;
            for (float y = shape.getY(); y < shape.getBottom() - 0.5f; y += cell + 1.0f)
                for (float x = shape.getX(); x < shape.getRight() - 0.5f; x += cell + 1.0f, ++n)
                {
                    const juce::Rectangle<float> r { x, y, cell, cell };
                    if (round)
                    {
                        const auto d = r.getCentre() - centre;
                        const float rx = shape.getWidth() / 2.0f, ry = shape.getHeight() / 2.0f;
                        if ((d.x * d.x) / (rx * rx) + (d.y * d.y) / (ry * ry) > 1.0f)
                            continue;
                    }
                    const auto grain = static_cast<float> (((n * 7919 + number * 104729) % 97) / 97.0);
                    g.setColour (c.withMultipliedAlpha (0.55f + 0.45f * grain));
                    g.fillRect (r);
                }
            break;
        }
    }
}

void DelayVisualizer::paintView (juce::Graphics& g)
{
    if (view() == View::field)
        paintField (g);
    else if (view() == View::trail)
        paintTrail (g);
}

double DelayVisualizer::passDb (double hz, int pass) const
{
    const double rate = frequency->sampleRate();
    double total = 0;
    for (int slot = 1; slot <= frequency->bands.slots(); ++slot)
        total += frequency->display.responseDb (frequency->bands.read (slot).eq, std::min (hz, rate * 0.4999), rate);
    return total * std::clamp (pass, 1, frequency->display.passes);
}

void DelayVisualizer::paintTrail (juce::Graphics& g)
{
    const auto plot = plotArea();
    const float centreY = plot.getCentreY();
    const float half = plot.getHeight() / 2.0f;

    // The picture of the input and the key, binned across the span: each bin the loudest reading of its age.
    constexpr int binCount = 180;
    std::array<double, binCount> input {}, key {};
    history.bin (spanSeconds, input, key);
    const auto binX = [&] (int bin) { return plot.getX() + plot.getWidth() * static_cast<float> (bin) / static_cast<float> (binCount - 1); };
    // The input's envelope, as drawn: each bin's share of the 60 dB scale, averaged with its neighbours, so a phrase
    // reads as one shape rather than as each block's peak.
    std::array<double, binCount> envelope {};
    plugkit::ui::InputHistory::envelope (input, envelope);

    // The Gate, while on: the stretches where the key is over Gate Threshold, where it lets the echoes through.
    if (settings.gateOn && ! settings.missingKey)
    {
        const auto teal = colour::anSc;
        // Over Gate Threshold at a bin or one within gateReach of it, so the stretches read whole, not block by block.
        const auto over = [&] (int b) {
            for (int k = -gateReach; k <= gateReach; ++k)
                if (const int at = b + k; at >= 0 && at < binCount && key[static_cast<std::size_t> (at)] >= settings.gateThresholdDb)
                    return true;
            return false;
        };
        // Each stretch open, as one shaded column with a teal line along its top.
        for (int b = 0; ! settings.gateAuto && b < binCount;)
        {
            if (! over (b))
            {
                ++b;
                continue;
            }
            const int from = b;
            while (b < binCount && over (b))
                ++b;
            const auto open = juce::Rectangle<float>::leftTopRightBottom (binX (from), plot.getY(), std::min (plot.getRight(), binX (b)), plot.getBottom());
            g.setColour (teal.withAlpha (0.07f));
            g.fillRect (open);
            g.setColour (teal.withAlpha (0.55f));
            g.fillRect (open.withHeight (2.0f));
        }
        g.setFont (staple::capsLabelFont());
        // A caption that only explains, so a hint: it shows while the pointer is over the view.
        g.setColour (teal.withAlpha (0.8f * hintAlpha()));
        // The words in capitals, the value with its unit as written ("−30.0 dB").
        g.drawText (settings.gateAuto ? juce::String ("AUTO GATE") : "GATE OPENS OVER " + valueText::signedDb (settings.gateThresholdDb),
                    juce::Rectangle<float> (plot.getX() + 8.0f, plot.getBottom() - 18.0f, 260.0f, 16.0f), juce::Justification::centredLeft, false);
    }

    // The beat grid: a line each beat (each bar on a long span), brighter on the bars, with the bars numbered.
    const double beats = spanSeconds / beatSeconds;
    const int step = beats > 16.0 ? 4 : 1;
    g.setFont (staple::font (size::fs2));
    for (int beat = 0; beat <= static_cast<int> (beats); beat += step)
    {
        const float x = trailX (beat * beatSeconds);
        const bool bar = beat % 4 == 0;
        g.setColour (bar ? colour::gridMajor : colour::gridMinor.withMultipliedAlpha (2.0f));
        g.fillRect (juce::Rectangle<float> (x, plot.getY(), 1.0f, plot.getHeight()));
        g.setColour (colour::text4);
        g.fillRect (juce::Rectangle<float> (x, plot.getBottom() + 2.0f, 1.0f, 6.0f));
        if (bar && beat > 0 && x + 50.0f < plot.getRight())
        {
            g.setColour (colour::text3);
            g.drawText ("bar " + juce::String (beat / 4 + 1), juce::Rectangle<float> (x + 5.0f, plot.getBottom() + 3.0f, 60.0f, 16.0f),
                        juce::Justification::centredLeft, false);
        }
    }

    // The input, faint, travelling along the span from the left edge: mirrored about the centre line.
    {
        juce::Path picture;
        picture.startNewSubPath (binX (0), centreY);
        for (int b = 0; b < binCount; ++b)
            picture.lineTo (binX (b), centreY - static_cast<float> (envelope[static_cast<std::size_t> (b)]) * half * 0.7f);
        for (int b = binCount - 1; b >= 0; --b)
            picture.lineTo (binX (b), centreY + static_cast<float> (envelope[static_cast<std::size_t> (b)]) * half * 0.7f);
        picture.closeSubPath();
        g.setColour (colour::text1.withAlpha (0.08f));
        g.fillPath (picture);
    }

    // Duck: plugkit's Duck band along the top and bottom edges, deeper where the key plays (the input, or the
    // Sidechain), held over the gaps between notes and ramping in and out, as a ducker's release does.
    if (settings.duck > 0.0)
        plugkit::ui::DuckBand::paint (g, plot, plugkit::ui::DuckBand::amounts (key), settings.duck);

    // The centre line (the channels' letters are drawn over the fades). The Delay Mode is the footer's Stereo selector's
    // alone.
    g.setColour (colour::line2);
    g.fillRect (juce::Rectangle<float> (plot.getX(), centreY - 0.5f, plot.getWidth(), 1.0f));

    // The echoes: each a bar as tall as its level, lit as they ring.
    const double ringing = GlobalBypassFade::signalActivity (*this) * share60 (echoDb);
    const float barWidth = std::clamp (static_cast<float> (0.12 * (echoes.size() > 1 ? (echoes[1].seconds - echoes[0].seconds) : spanSeconds)
                                                            / spanSeconds * plot.getWidth()),
                                       3.0f, 8.0f);
    for (const auto& e : echoes)
    {
        const float x = trailX (e.seconds), h = barHeight (e.level);
        if (x + barWidth / 2.0f > plot.getRight())
            continue;
        const auto c = echoColour (e).withMultipliedAlpha (static_cast<float> (0.55 + 0.45 * ringing));
        if (h < 2.0f)
        {
            // Too quiet to draw: where it would land, dashed.
            g.setColour (c.withMultipliedAlpha (0.5f));
            const float y = e.channel == 0 ? centreY - 18.0f : centreY;
            const float dashes[] { 2.0f, 3.0f };
            g.drawDashedLine (juce::Line<float> (x, y, x, y + 18.0f), dashes, 2, 1.0f);
            continue;
        }
        const auto bar = e.channel == 0 ? juce::Rectangle<float> (x - barWidth / 2.0f, centreY - h, barWidth, h)
                                        : juce::Rectangle<float> (x - barWidth / 2.0f, centreY, barWidth, h);
        paintEcho (g, settings.mono ? bar.withBottom (centreY + h) : bar, c, e.number, false);
    }

    if (taps->isVisible())
    {
        taps->paintTaps (g);
        paintLaterTaps (g);
    }

    // The decay: a dashed curve over the tops of the echoes the handles stand on.
    const auto stream = activeEchoes();
    const auto tint = accent();
    if (stream.size() > 1)
    {
        juce::Path curve;
        const auto first = firstEchoHandle();
        curve.startNewSubPath (first);
        for (const auto& e : stream)
            curve.lineTo (trailX (e.seconds), centreY - barHeight (e.level));
        juce::Path dashed;
        const float dashes[] { 4.0f, 4.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, curve, dashes, 2);
        // Fainter than the echoes: it joins them, it isn't one.
        g.setColour (tint.withAlpha (0.45f));
        g.fillPath (dashed);
    }

}

void DelayVisualizer::paintLaterTaps (juce::Graphics& g)
{
    // After each of Left's echoes the taps play again at that echo's level: the same pattern in the next span, scaled
    // as that echo's bar is, and fainter.
    const auto lane = taps->getBounds().toFloat();
    const auto plot = plotArea();
    double level = settings.freeze ? 1.0 : settings.feedback;
    for (int k = 1; k < 64 && levelDb (level) >= quietestDb; ++k)
    {
        const float from = trailX (firstEchoAt * k), to = trailX (firstEchoAt * (k + 1));
        if (from >= plot.getRight())
            break;
        const auto span = lane.withX (from).withWidth (to - from);
        // As tall, against the first span, as the echo before it stands against a full one (Trail's bars read in dB).
        const float scale = barHeight (level) / std::max (1.0f, barHeight (1.0));
        taps->paintTapsIn (g, span, scale, 0.6f);
        level *= settings.freeze ? 1.0 : settings.feedback;
    }
}

void DelayVisualizer::paintField (juce::Graphics& g)
{
    const auto tint = accent();
    floor.paintGrid (g);

    // A line across the floor at each echo of the stream, labelled with how many echo times in it is ("2× 1/4." for
    // two dotted quarters), where the label clears the one nearer and the Feedback handle's echo.
    const auto stream = activeEchoes();
    const auto every = settings.sync ? plugkit::ui::valueText::noteValue (editingRight ? settings.noteRight : settings.noteLeft).replace (" dotted", ".").replace (" triplet", "T")
                                     : plugkit::ui::valueText::time (baseDelaySeconds (settings, editingRight ? 1 : 0, bpm) * 1000.0);
    std::vector<plugkit::ui::FieldFloor::Mark> marks;
    for (const auto& e : stream)
        marks.push_back ({ floor.depthOf (e.seconds), juce::String (e.number) + juce::String::fromUTF8 ("\xc3\x97 ") + every });
    floor.paintDepthMarks (g, marks, tailHandle().y);

    // Your input, at the front centre, as big as it is loud.
    floor.paintInput (g, history.shownInputDb(), hintAlpha());
    const auto front = floor.inputPoint();

    // The path the sound takes: from the input to each echo in turn, dashed.
    std::vector<Echo> inOrder;
    for (const auto& e : echoes)
        if (! (settings.delayMode == DelayMode::single && settings.spreadMs <= 0.0 && e.channel == 1))
            inOrder.push_back (e);
    std::sort (inOrder.begin(), inOrder.end(), [] (const Echo& a, const Echo& b) { return a.seconds < b.seconds; });
    const auto scaleOf = [this] (const Echo& e) { return plugkit::ui::FieldFloor::scaleOf (floor.depthOf (e.seconds)); };
    {
        juce::Path path;
        path.startNewSubPath (front);
        for (const auto& e : inOrder)
            if (scaleOf (e) >= 0.12)
                path.lineTo (echoPoint (e));
        juce::Path dashed;
        const float dashes[] { 3.0f, 4.0f };
        juce::PathStrokeType (1.1f).createDashedStroke (dashed, path, dashes, 2);
        // The path is a hint: it shows while the pointer is over the view.
        g.setColour (tint.withAlpha (0.55f * hintAlpha()));
        g.fillPath (dashed);
    }

    // The echoes, farthest first, each as big as it is loud and smaller as it recedes.
    const double ringing = GlobalBypassFade::signalActivity (*this) * share60 (echoDb);
    for (auto it = inOrder.rbegin(); it != inOrder.rend(); ++it)
    {
        const auto& e = *it;
        const auto s = static_cast<float> (scaleOf (e));
        if (s < 0.12f || e.level <= 0.0 || levelDb (e.level) < quietestDb)
            continue;
        const auto loud = static_cast<float> (std::clamp (1.0 - levelDb (e.level) / quietestDb, 0.0, 1.0));
        const float radius = (6.0f + 18.0f * loud) * s * 1.6f + 2.0f;
        const auto c = echoColour (e).withMultipliedAlpha (static_cast<float> (0.5 + 0.5 * ringing) * (0.45f + 0.55f * loud));
        paintEcho (g, juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre (echoPoint (e)), c, e.number, true);
    }
}

// ---- Dragging ---------------------------------------------------------------------------------------------------

double DelayVisualizer::firstEchoSeconds (double from) const
{
    // Where the first echo of the stream lands with Time at from: the selected time plus what Feel and Spread add.
    auto at = settings;
    if (at.sync)
        (editingRight ? at.noteRight : at.noteLeft) = plugkit::noteValueAt (static_cast<int> (std::lround (from)), noteCount);
    else
        (editingRight ? at.timeRightMs : at.timeLeftMs) = from;
    const double spread = at.delayMode == DelayMode::single ? at.spreadMs / 1000.0 : 0.0;
    return std::max (0.001, baseDelaySeconds (at, editingRight ? 1 : 0, bpm) + at.feelMs / 1000.0 + spread);
}

double DelayVisualizer::timeValueFor (double seconds) const
{
    // The echo's time less the Feel and Spread offsets.
    const double spread = settings.delayMode == DelayMode::single ? settings.spreadMs / 1000.0 : 0.0;
    const double base = std::max (0.001, seconds - settings.feelMs / 1000.0 - spread);
    if (settings.sync)
        return static_cast<double> (nearestDivision (base, bpm));
    const auto& range = timeHandle.parameter().getNormalisableRange();
    return std::clamp (base * 1000.0, double (range.start), double (range.end));
}

double DelayVisualizer::timeDraggedBy (double from, float pixels, bool fine) const
{
    // A Feedback-only gesture must preserve the stored note even when its duration is capped.
    if (juce::approximatelyEqual (pixels, 0.0f))
        return from;
    const float moved = pixels * (fine ? 0.25f : 1.0f);
    const double startSeconds = firstEchoSeconds (from);
    if (view() == View::field)
    {
        // Nearer or farther along the floor (pixels count upwards, farther): the depth under the pointer, back to
        // seconds.
        const float startY = floor.point (floor.depthOf (startSeconds), 0.0).y;
        const float s = juce::jlimit (0.06f, 0.98f, floor.scaleAt (startY - moved));
        const double depth = 1.0 / static_cast<double> (s) - 1.0;
        return timeValueFor (depth / firstDepth * (spanSeconds / echoesShown));
    }
    return timeValueFor (startSeconds + static_cast<double> (moved / plotArea().getWidth()) * spanSeconds);
}

void DelayVisualizer::paintOverFades (juce::Graphics& g)
{
    if (view() == View::tone) return;
    const bool field = view() == View::field;
    const auto* active = readoutHandle();
    if (field)
    {
        for (const auto* h : { &timeHandle, &feedbackHandle })
            if (h->isVisible()) paintHandle (g, *h);
        if (! settings.mono)
            floor.paintWidth (g, active == &widthLeft, active == &widthRight, accent(), hintAlpha());
    }
    else
    {
        paintTrailHandles (g);
        if (taps->isVisible() && ! (active && active->isDragged()))
        {
            taps->paintPill (g);
            if (taps->litTap()) return; // Tap hover takes precedence over keyboard focus.
        }
    }
    if (active == nullptr) return;

    using Box = juce::Rectangle<float>;
    const auto safe = openArea().withTop (marginTop).reduced (4, 0);
    std::array<Box, 5> occupied {};
    std::size_t used = 0;
    for (const auto* h : { &timeHandle, &feedbackHandle })
        if (h->isVisible())
            occupied[used++] = Box (2 * hitRadius, 2 * hitRadius).withCentre (h->centre());
    if (field)
    {
        if (! settings.mono)
            for (const bool right : { false, true }) occupied[used++] = floor.widthGrab (right);
        occupied[used++] = Box (80, 18).withCentre (floor.inputPoint().translated (
            0, FieldFloor::inputRadius (history.shownInputDb()) + 9));
    }

    juce::String text, secondAxis;
    auto preferred = Placement::above;
    if (active == &timeHandle)
    {
        text = "Time" + middleDot + timeReadout();
        if (! field) preferred = Placement::right;
        // Trail's first echo drags Feedback on the other axis. Keep both values
        // together instead of drawing a second card over the tail.
        if (active->isDragged() && active->alsoDragged() && feedbackHandle.isDragged())
            secondAxis = feedbackReadout();
    }
    else if (active == &feedbackHandle)
        text = feedbackReadout();
    else
    {
        text = widthReadout();
        preferred = active == &widthLeft ? Placement::leftArrow : Placement::rightArrow;
    }
    paintReadout (g, active->centre(), text, { safe, { occupied.data(), used } }, preferred, active, secondAxis);
}

void DelayVisualizer::paintTrailHandles (juce::Graphics& g)
{
    const auto plot = plotArea();
    const float centreY = plot.getCentreY();
    const auto stream = activeEchoes();
    const auto tint = accent();

    // The channels' letters and what the grey picture is: hints, shown while the pointer is over the view.
    g.setFont (staple::font (size::fs4, staple::Weight::semiBold));
    g.setColour (colour::text3.withMultipliedAlpha (hintAlpha()));
    if (! settings.mono)
    {
        g.drawText ("L", juce::Rectangle<float> (4.0f, centreY - 26.0f, marginLeft - 8.0f, 18.0f), juce::Justification::centred, false);
        g.drawText ("R", juce::Rectangle<float> (4.0f, centreY + 8.0f, marginLeft - 8.0f, 18.0f), juce::Justification::centred, false);
    }
    g.setFont (staple::font (size::fs2));
    // At the plot's top left: its bottom runs on behind the floating slab.
    g.drawText ("your input", juce::Rectangle<float> (plot.getX() + 6.0f, plot.getY() + 3.0f, 120.0f, 16.0f), juce::Justification::centredLeft, false);

    // The first echo's handle, above it, with a dotted line down to it and arrows either side: Time. A drag on it up or
    // down sets Feedback too, the tail's handle following; the pointer shows both ways (no arrow above: it would crowd
    // the view's top row).
    if (! stream.empty())
    {
        const auto handle = firstEchoHandle();
        const float dots[] { 2.0f, 3.0f };
        g.setColour (tint.withAlpha (0.6f));
        g.drawDashedLine (juce::Line<float> (handle.x, handle.y + handleRadius, handle.x, centreY - barHeight (stream.front().level)), dots, 2, 1.0f);
        if (! timeHandle.isLit())
        {
            g.setFont (staple::font (size::fs4, staple::Weight::semiBold));
            g.drawText (juce::String::fromUTF8 ("\xe2\x86\x90"), juce::Rectangle<float> (handle.x - 30.0f, handle.y - 8.0f, 16.0f, 16.0f), juce::Justification::centred, false);
            g.drawText (juce::String::fromUTF8 ("\xe2\x86\x92"), juce::Rectangle<float> (handle.x + 14.0f, handle.y - 8.0f, 16.0f, 16.0f), juce::Justification::centred, false);
        }
        paintHandle (g, timeHandle);
    }
    // The tail's handle on the curve: Feedback.
    if (stream.size() > 1)
    {
        const auto tail = tailHandle();
        paintHandle (g, feedbackHandle);
        if (feedbackHandle.isLit()) return;
        g.setColour (tint);
        g.setFont (staple::font (size::fs3, staple::Weight::semiBold));
        g.drawText (juce::String::fromUTF8 ("\xe2\x86\x95"), juce::Rectangle<float> (tail.x - 8.0f, tail.y - 26.0f, 16.0f, 14.0f), juce::Justification::centred, false);
    }
}

} // namespace plugkit::ui
