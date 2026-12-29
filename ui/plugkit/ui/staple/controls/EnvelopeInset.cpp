// New in plugkit: gate1's TimingInset (gate1 main e443ce5), made general. See EnvelopeInset.h.

#include "EnvelopeInset.h"
#include "../LookAndFeel.h"

#include "../Fonts.h"
#include "../Help.h"
#include "../Tokens.h"
#include "HandlePainting.h"

#include <algorithm>
#include <cmath>

namespace staple
{

namespace
{
namespace colour = tokens::colour;
namespace size = tokens::size;

// The names' and times' rows under the plot.
constexpr float captionBlock = 30.0f;
} // namespace

EnvelopeInset::EnvelopeInset (std::vector<Part> p)
    : plugkit::ui::EditorTick::Client (static_cast<juce::Component&> (*this)), parts (std::move (p)), shown (parts.size(), 0.0f),
      shownTimes (parts.size(), 0.0)
{
    setName ("Envelope Inset");
    setPointedAt (*this);
    setHelp (*this, "Drag a part's handle sideways to set its time", "Timing");
    for ([[maybe_unused]] const auto& part : parts)
        jassert (part.parameter != nullptr && part.positionOf && part.timeAt);
    readTimes();
}

EnvelopeInset::~EnvelopeInset() = default;

juce::String EnvelopeInset::millisecondsText (double ms)
{
    if (ms >= 1000.0)
        return juce::String (ms / 1000.0, 2) + " s";
    const double tenths = std::round (ms * 10.0) / 10.0;
    if (ms >= 10.0 && (ms >= 100.0 || juce::exactlyEqual (tenths, std::round (tenths))))
        return juce::String (juce::roundToInt (ms)) + " ms";
    return juce::String (tenths, 1) + " ms";
}

double EnvelopeInset::timeNow (size_t index) const
{
    const auto& part = parts[index];
    if (part.timeNow)
        return part.timeNow();
    return part.parameter->convertFrom0to1 (part.parameter->getValue());
}

void EnvelopeInset::readTimes()
{
    for (size_t i = 0; i < parts.size(); ++i)
    {
        shownTimes[i] = timeNow (i);
        shown[i] = juce::jlimit (0.0f, 1.0f, parts[i].positionOf (shownTimes[i]));
    }
}

juce::Rectangle<float> EnvelopeInset::plotArea() const
{
    return getLocalBounds().toFloat().reduced (padding).withTrimmedTop (4.0f).withTrimmedBottom (captionBlock);
}

juce::Point<float> EnvelopeInset::handleCentre (size_t index) const
{
    // Equal parts. A handle ends its part's segment: at the top after a rise or a hold, at the bottom after a fall. It
    // never sits right on its part's start, so two handles never meet.
    const auto plot = plotArea();
    const float part = plot.getWidth() / static_cast<float> (std::max<size_t> (1, parts.size()));
    const auto kind = parts[index].kind;
    const float least = kind == Part::Kind::hold ? 0.02f : 0.04f;
    const float x = plot.getX() + static_cast<float> (index) * part + std::max (least, shown[index]) * part;
    return { x, kind == Part::Kind::fall ? plot.getBottom() : plot.getY() };
}

void EnvelopeInset::tick (double)
{
    if (dragging)
        return;
    std::vector<double> now (parts.size());
    for (size_t i = 0; i < parts.size(); ++i)
        now[i] = timeNow (i);
    if (now == shownTimes)
        return;
    readTimes();
    repaint();
}

void EnvelopeInset::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    // A raised card floating on the display, with no outline (no rectangular outlines on a visualizer).
    const auto accent = staple::LookAndFeel::accent (*this, colour::curveMain);
    const bool refined = staple::LookAndFeel::usesRefinedSurfaces (*this);
    if (refined)
        g.setGradientFill (juce::ColourGradient::vertical (staple::LookAndFeel::surface (*this, colour::refinedFaceMid), bounds.getY(), staple::LookAndFeel::surface (*this, colour::refinedFaceEdge), bounds.getBottom()));
    else
        g.setColour (colour::raised.withAlpha (0.9f));
    g.fillRoundedRectangle (bounds, size::r3);

    const auto plot = plotArea();
    const float part = plot.getWidth() / static_cast<float> (std::max<size_t> (1, parts.size()));

    // Dashed guides between the parts, and the floor.
    const float dashes[] = { 3.0f, 3.0f };
    for (size_t i = 1; i < parts.size(); ++i)
    {
        juce::Path guide;
        const float x = plot.getX() + static_cast<float> (i) * part;
        guide.startNewSubPath (x, plot.getY());
        guide.lineTo (x, plot.getBottom());
        juce::Path dashed;
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, guide, dashes, 2);
        g.setColour (colour::line3);
        g.fillPath (dashed);
    }
    g.setColour (colour::line2);
    g.fillRect (juce::Rectangle<float> (plot.getX(), plot.getBottom() - 0.5f, plot.getWidth(), 1.0f));

    // The envelope: from the floor at the left, through each handle in turn.
    juce::Path shape;
    shape.startNewSubPath (plot.getX(), plot.getBottom());
    if (riseAt && ! parts.empty() && parts.front().kind == Part::Kind::rise)
    {
        const auto end = handleCentre (0);
        for (int step = 1; step < 32; ++step)
        {
            const float t = static_cast<float> (step) / 32.0f;
            shape.lineTo (juce::jmap (t, plot.getX(), end.x), juce::jmap (riseAt (t), plot.getBottom(), end.y));
        }
    }
    for (size_t i = 0; i < parts.size(); ++i)
        shape.lineTo (handleCentre (i));
    juce::Path filled (shape);
    filled.lineTo (shape.getCurrentPosition().withY (plot.getBottom()));
    filled.lineTo (plot.getX(), plot.getBottom());
    filled.closeSubPath();
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (refined ? 0.19f : 0.32f), 0.0f, plot.getY(), accent.withAlpha (0.04f), 0.0f,
                                             plot.getBottom(), false));
    g.fillPath (filled);
    g.setColour (accent);
    g.strokePath (shape, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Each part's name under it, and its time under that while its handle is hovered or dragged.
    for (size_t i = 0; i < parts.size(); ++i)
    {
        const juce::Rectangle<float> caption { plot.getX() + static_cast<float> (i) * part, plot.getBottom() + 6.0f, part, 13.0f };
        const bool lit = hovered == i || dragging == i;
        namespace style = tokens::knob::refined;
        g.setFont (refined ? font (staple::tokens::size::fs1, Weight::medium).withExtraKerningFactor (style::labelTracking) : readoutLabelFont());
        g.setColour (refined ? colour::refinedLabel : lit ? colour::text1 : tokens::readout::label);
        g.drawText (refined ? parts[i].name.toUpperCase() : parts[i].name, caption, juce::Justification::centred, false);
        if (! lit)
            continue;
        g.setFont (refined ? font (tokens::size::fs2, Weight::regular) : readoutValueFont());
        g.setColour (refined ? colour::text1 : tokens::readout::value);
        const auto text = parts[i].text ? parts[i].text (shownTimes[i]) : millisecondsText (shownTimes[i]);
        g.drawText (text, refined ? caption.translated (0.0f, 14.0f).withHeight (14.0f) : caption.translated (0.0f, 13.0f), juce::Justification::centred, false);
    }

    for (size_t i = 0; i < parts.size(); ++i)
        handles::paint (g, handleCentre (i), { handleRadius, dragging == i, hovered == i, 1.0f, accent });
}

std::optional<size_t> EnvelopeInset::handleAt (juce::Point<float> p) const
{
    std::optional<size_t> nearest;
    float best = hitRadius;
    for (size_t i = 0; i < parts.size(); ++i)
    {
        const float d = p.getDistanceFrom (handleCentre (i));
        if (d <= best)
        {
            best = d;
            nearest = i;
        }
    }
    return nearest;
}

bool EnvelopeInset::hitTest (int x, int y) { return handleAt ({ static_cast<float> (x), static_cast<float> (y) }).has_value(); }

void EnvelopeInset::mouseMove (const juce::MouseEvent& e)
{
    const auto now = handleAt (e.position);
    if (now != hovered)
    {
        hovered = now;
        setMouseCursor (now ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void EnvelopeInset::mouseExit (const juce::MouseEvent&)
{
    hovered.reset();
    repaint();
}

void EnvelopeInset::mouseDown (const juce::MouseEvent& e)
{
    if (! isEnabled() || ! e.mods.isLeftButtonDown() || e.mods.isPopupMenu() || e.mods.isMiddleButtonDown()) return;
    dragging = handleAt (e.position);
    if (! dragging)
        return;
    dragFrom = shown[*dragging];
    parts[*dragging].parameter->beginChangeGesture();
    repaint();
}

void EnvelopeInset::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    // Across one part is the time's whole travel; the handle follows the pointer until the parameter runs out.
    const auto which = *dragging;
    const auto& part = parts[which];
    const float width = plotArea().getWidth() / static_cast<float> (parts.size());
    const float scale = e.mods.isShiftDown() ? 0.25f : 1.0f;
    const float position = juce::jlimit (0.0f, 1.0f, dragFrom + static_cast<float> (e.getDistanceFromDragStartX()) / width * scale);
    const double time = part.timeAt (position);
    const double value = part.valueFor ? part.valueFor (time) : time;
    auto& parameter = *part.parameter;
    parameter.setValueNotifyingHost (parameter.convertTo0to1 (static_cast<float> (value)));
    shownTimes[which] = timeNow (which);
    shown[which] = juce::jlimit (0.0f, 1.0f, part.positionOf (shownTimes[which]));
    repaint();
}

void EnvelopeInset::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;
    parts[*dragging].parameter->endChangeGesture();
    dragging.reset();
    tick (0.0);
    repaint();
}

void EnvelopeInset::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! isEnabled() || e.mods.isPopupMenu() || e.mods.isMiddleButtonDown()) return;
    const auto which = handleAt (e.position);
    if (! which)
        return;
    auto& parameter = *parts[*which].parameter;
    parameter.beginChangeGesture();
    parameter.setValueNotifyingHost (parameter.getDefaultValue());
    parameter.endChangeGesture();
    readTimes();
    repaint();
}

std::unique_ptr<juce::AccessibilityHandler> EnvelopeInset::createAccessibilityHandler()
{
    return createIgnoredAccessibilityHandler (*this);
}

} // namespace staple
