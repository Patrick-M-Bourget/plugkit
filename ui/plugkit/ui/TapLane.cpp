#include "TapLane.h"
#include "ShowMenu.h"

#include "plugkit/ui/SetTogether.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Tokens.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace plugkit::ui
{
namespace
{
namespace colour = staple::tokens::colour;

constexpr int patternIds[] = { 1, 2, 3 };
constexpr int patternsWhenNone = 4;

float normalised (const juce::RangedAudioParameter& p, double value)
{
    return p.convertTo0to1 (static_cast<float> (value));
}
} // namespace

TapLane::TapLane (TimeEffectView& v, const std::array<TapParameters, maxTaps>& taps, juce::RangedAudioParameter& count)
    : view (v), parameters (taps), countParameter (count)
{
    setName ("Tap Lane");
    // The taps are host parameters, read and set by a screen reader through the host; the lane is their picture.
    setAccessible (false);
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    staple::setHelp (*this, "Drag a tap for its place and level, Alt-drag for its pan; double-click to add or remove one, right-click for patterns",
                     "Delay Taps");
    view.addControl (*this);
}

TapLane::~TapLane()
{
    endDrag();
    view.removeControl (*this);
}

double TapLane::valueOf (const juce::RangedAudioParameter* p, double fallback) const
{
    return p == nullptr ? fallback : static_cast<double> (p->convertFrom0to1 (p->getValue()));
}

int TapLane::count() const
{
    return std::clamp (static_cast<int> (std::lround (valueOf (&countParameter, 0.0))), 0, maxTaps);
}

std::array<Tap, maxTaps> TapLane::taps() const
{
    std::array<Tap, maxTaps> out {};
    for (std::size_t i = 0; i < out.size(); ++i)
        out[i] = { valueOf (parameters[i].fraction, 0.5), valueOf (parameters[i].level, 1.0), valueOf (parameters[i].pan, 0.0) };
    return out;
}

juce::Point<float> TapLane::footOf (int index) const
{
    const auto t = taps()[static_cast<std::size_t> (std::clamp (index, 0, maxTaps - 1))];
    const auto s = span();
    return { s.getX() + static_cast<float> (std::clamp (t.fraction, 0.0, 1.0)) * s.getWidth(), s.getBottom() };
}

juce::Point<float> TapLane::topOf (int index) const
{
    const auto t = taps()[static_cast<std::size_t> (std::clamp (index, 0, maxTaps - 1))];
    const auto foot = footOf (index);
    return { foot.x, foot.y - static_cast<float> (std::clamp (t.level, 0.0, 1.0)) * span().getHeight() };
}

std::optional<int> TapLane::tapAt (juce::Point<float> p) const
{
    const auto inView = p + getPosition().toFloat();
    std::optional<int> best;
    float bestDistance = hitWidth * 0.5f;
    for (int i = 0; i < count(); ++i)
    {
        const auto foot = footOf (i), top = topOf (i);
        const float dx = std::abs (inView.x - foot.x);
        if (dx <= bestDistance && inView.y >= top.y - hitRadius && inView.y <= foot.y + hitRadius * 0.5f)
        {
            best = i;
            bestDistance = dx;
        }
    }
    return best;
}

// ---- Editing ----------------------------------------------------------------------------------------------------

void TapLane::applyPattern (TapPattern pattern, std::optional<std::uint32_t> seed)
{
    const int n = count() > 0 ? count() : patternsWhenNone;
    const auto laid = tapPattern (pattern, n, seed.value_or (nextSeed++));
    std::vector<NewValue> values { { &countParameter, normalised (countParameter, n) } };
    for (std::size_t i = 0; i < static_cast<std::size_t> (n); ++i)
    {
        const auto& p = parameters[i];
        if (p.fraction != nullptr)
            values.push_back ({ p.fraction, normalised (*p.fraction, laid[i].fraction) });
        if (p.level != nullptr)
            values.push_back ({ p.level, normalised (*p.level, laid[i].level) });
        if (p.pan != nullptr)
            values.push_back ({ p.pan, normalised (*p.pan, laid[i].pan) });
    }
    setTogether (values);
    view.repaint();
}

bool TapLane::addTap (double fraction, double level)
{
    const int n = count();
    if (n >= maxTaps)
        return false;
    const auto& p = parameters[static_cast<std::size_t> (n)];
    std::vector<NewValue> values { { &countParameter, normalised (countParameter, n + 1) } };
    if (p.fraction != nullptr)
        values.push_back ({ p.fraction, normalised (*p.fraction, std::clamp (fraction, 0.0, 1.0)) });
    if (p.level != nullptr)
        values.push_back ({ p.level, normalised (*p.level, std::clamp (level, 0.0, 1.0)) });
    if (p.pan != nullptr)
        values.push_back ({ p.pan, normalised (*p.pan, 0.0) });
    setTogether (values);
    view.repaint();
    return true;
}

void TapLane::removeTap (int index)
{
    const int n = count();
    if (index < 0 || index >= n)
        return;
    const auto now = taps();
    std::vector<NewValue> values { { &countParameter, normalised (countParameter, n - 1) } };
    for (int i = index; i < n - 1; ++i)
    {
        const auto& p = parameters[static_cast<std::size_t> (i)];
        const auto& next = now[static_cast<std::size_t> (i + 1)];
        if (p.fraction != nullptr)
            values.push_back ({ p.fraction, normalised (*p.fraction, next.fraction) });
        if (p.level != nullptr)
            values.push_back ({ p.level, normalised (*p.level, next.level) });
        if (p.pan != nullptr)
            values.push_back ({ p.pan, normalised (*p.pan, next.pan) });
    }
    setTogether (values);
    hovered.reset();
    view.repaint();
}

juce::PopupMenu TapLane::patternMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader ("Pattern");
    menu.addItem (patternIds[0], "Even");
    menu.addItem (patternIds[1], "Ramp");
    menu.addItem (patternIds[2], "Random");
    return menu;
}

void TapLane::showPatternMenu()
{
    showMenu (patternMenu(), *this, juce::PopupMenu::Options().withMousePosition(),
                                 [safe = juce::Component::SafePointer<TapLane> (this)] (int id) {
                                     if (safe == nullptr)
                                         return;
                                     if (id == patternIds[0])
                                         safe->applyPattern (TapPattern::even);
                                     else if (id == patternIds[1])
                                         safe->applyPattern (TapPattern::ramp);
                                     else if (id == patternIds[2])
                                         safe->applyPattern (TapPattern::random);
                                 });
}

// ---- Mouse ------------------------------------------------------------------------------------------------------

bool TapLane::hitTest (int x, int y)
{
    const auto p = juce::Point<float> (static_cast<float> (x), static_cast<float> (y));
    if (tapAt (p).has_value())
        return true;
    // The span's inside, away from the main echoes at its ends.
    return p.x >= edgeRoom && p.x <= static_cast<float> (getWidth()) - edgeRoom;
}

void TapLane::setHovered (std::optional<int> now)
{
    if (hovered == now)
        return;
    hovered = now;
    view.repaint();
}

void TapLane::setAddButton (bool shown)
{
    addButton = shown;
    if (! shown)
        setAddAt ({});
}

void TapLane::setAddAt (std::optional<float> x)
{
    if (addAt == x)
        return;
    addAt = x;
    view.repaint();
}

std::optional<juce::Point<float>> TapLane::addButtonCentre() const
{
    if (! addButton || ! addAt.has_value() || dragged.has_value() || count() >= maxTaps)
        return {};
    return juce::Point<float> (*addAt, addBand / 2.0f);
}

void TapLane::paintAddButton (juce::Graphics& g) const
{
    const auto at = addButtonCentre();
    if (! at.has_value())
        return;
    const auto centre = *at + span().getPosition();
    const float h = addSize / 2.0f;
    g.setColour (colour::anSc);
    g.drawLine (centre.x - h, centre.y, centre.x + h, centre.y, 1.5f);
    g.drawLine (centre.x, centre.y - h, centre.x, centre.y + h, 1.5f);
}

void TapLane::mouseMove (const juce::MouseEvent& e)
{
    const auto at = tapAt (e.position);
    setHovered (at);
    setAddAt (addButton && ! at.has_value() && e.position.y <= addBand ? std::optional<float> (e.position.x) : std::nullopt);
}

void TapLane::mouseExit (const juce::MouseEvent&)
{
    setHovered ({});
    setAddAt ({});
}

void TapLane::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showPatternMenu();
        return;
    }
    if (! e.mods.isLeftButtonDown())
        return;
    const auto at = tapAt (e.position);
    if (! at.has_value())
    {
        // A click on the +: a tap there at full level.
        if (const auto plus = addButtonCentre(); plus.has_value() && e.position.y <= addBand && getWidth() > 0)
        {
            addTap (e.position.x / static_cast<double> (getWidth()), 1.0);
            setAddAt ({});
        }
        return;
    }
    dragged = at;
    draggingPan = e.mods.isAltDown();
    atPress = taps()[static_cast<std::size_t> (*at)];
    const auto& p = parameters[static_cast<std::size_t> (*at)];
    for (auto* q : draggingPan ? std::vector { p.pan } : std::vector { p.fraction, p.level })
        if (q != nullptr)
            q->beginChangeGesture();
    view.repaint();
}

void TapLane::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragged.has_value())
        return;
    const auto& p = parameters[static_cast<std::size_t> (*dragged)];
    const double fine = e.mods.isShiftDown() ? fineFactor : 1.0;
    const double dx = e.getDistanceFromDragStartX() * fine, dy = e.getDistanceFromDragStartY() * fine;
    if (draggingPan)
    {
        if (p.pan != nullptr)
            p.pan->setValueNotifyingHost (normalised (*p.pan, std::clamp (atPress.pan + dx * panPerPixel, -1.0, 1.0)));
    }
    else
    {
        if (p.fraction != nullptr && getWidth() > 0)
            p.fraction->setValueNotifyingHost (normalised (*p.fraction, std::clamp (atPress.fraction + dx / getWidth(), 0.0, 1.0)));
        if (p.level != nullptr && getHeight() > 0)
            p.level->setValueNotifyingHost (normalised (*p.level, std::clamp (atPress.level - dy / getHeight(), 0.0, 1.0)));
    }
    view.repaint();
}

void TapLane::endDrag()
{
    if (! dragged.has_value())
        return;
    const auto& p = parameters[static_cast<std::size_t> (*dragged)];
    for (auto* q : draggingPan ? std::vector { p.pan } : std::vector { p.fraction, p.level })
        if (q != nullptr)
            q->endChangeGesture();
    dragged.reset();
    draggingPan = false;
}

void TapLane::mouseUp (const juce::MouseEvent& e)
{
    endDrag();
    hovered = tapAt (e.position);
    view.repaint();
}

void TapLane::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    if (const auto at = tapAt (e.position))
    {
        removeTap (*at);
        return;
    }
    if (getWidth() <= 0 || getHeight() <= 0)
        return;
    addTap (e.position.x / static_cast<double> (getWidth()), 1.0 - e.position.y / static_cast<double> (getHeight()));
}

// ---- Painting ---------------------------------------------------------------------------------------------------

void TapLane::paintTapsIn (juce::Graphics& g, juce::Rectangle<float> s, float scale, float alpha) const
{
    const auto now = taps();
    for (int i = 0; i < count(); ++i)
    {
        const auto& t = now[static_cast<std::size_t> (i)];
        const bool lit = alpha >= 1.0f && litTap() == i && s == span();
        const float x = s.getX() + static_cast<float> (std::clamp (t.fraction, 0.0, 1.0)) * s.getWidth();
        const float top = s.getBottom() - static_cast<float> (std::clamp (t.level, 0.0, 1.0)) * s.getHeight() * scale;
        const float w = lit ? litBarWidth : barWidth;
        g.setColour (colour::anSc.withMultipliedAlpha (alpha * (lit ? 1.0f : 0.8f)));
        g.fillRoundedRectangle (juce::Rectangle<float> (x - w * 0.5f, top, w, s.getBottom() - top), w * 0.5f);
        const float r = lit ? dotRadius + 1.0f : dotRadius;
        g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre ({ x, top }));
        if (lit && dragged.has_value())
        {
            g.setColour (colour::text1);
            g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre ({ x, top }), 1.5f);
        }
    }
}

void TapLane::paintTaps (juce::Graphics& g) const
{
    paintTapsIn (g, span(), 1.0f, 1.0f);
}

juce::String TapLane::pillText (int index) const
{
    const auto& p = parameters[static_cast<std::size_t> (std::clamp (index, 0, maxTaps - 1))];
    const auto textOf = [] (const juce::RangedAudioParameter* q) { return q == nullptr ? juce::String() : q->getCurrentValueAsText(); };
    juce::StringArray parts { "Tap " + juce::String (index + 1) };
    for (const auto* q : { p.fraction, p.level, p.pan })
        if (q != nullptr)
            parts.add (textOf (q));
    return parts.joinIntoString (juce::String::fromUTF8 (" \xc2\xb7 "));
}

void TapLane::paintPill (juce::Graphics& g) const
{
    // Over the view's fades, as the pill, so the + reads at the lane's top edge.
    paintAddButton (g);
    if (const auto lit = litTap(); lit.has_value() && *lit < count())
    {
        const auto top = topOf (*lit);
        // Right of the tap in the span's left half, left of it in the right half, so it stays over the lane.
        view.paintPill (g, top, pillText (*lit), true, top.x < span().getCentreX());
    }
}

} // namespace plugkit::ui
