#include "plugkit/ui/WheelInput.h"
#include "DetectionHandles.h"

#include "ValueText.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Tokens.h"

#include <algorithm>
#include <cmath>

namespace plugkit::ui
{

namespace
{
namespace knob = staple::tokens::knob;

// How far one wheel notch moves the Free band's Q, in its travel: as a knob's wheel.
constexpr double wheelStep = 0.05;

const char* nameOf (DetectionHandles::Band band)
{
    switch (band)
    {
        case DetectionHandles::Band::highPass: return "Detection High-Pass";
        case DetectionHandles::Band::freeBand: return "Detection Free Band";
        case DetectionHandles::Band::lowPass: return "Detection Low-Pass";
    }
    return "";
}

double plainOf (const juce::RangedAudioParameter& parameter) { return parameter.convertFrom0to1 (parameter.getValue()); }
} // namespace

DetectionHandles::DetectionHandles (EditHistory& edits, Parameter& hpOn, Parameter& hp, Parameter& lpOn, Parameter& lp, FreeBand middle)
    : plugkit::ui::EditorTick::Client (static_cast<juce::Component&> (*this)), history (edits),
      highPassOn (hpOn), highPassFrequency (hp), lowPassOn (lpOn), lowPassFrequency (lp), free (middle)
{
    setName ("Detection handles");
    setAccessible (false);
    setWantsKeyboardFocus (false);
    // Only the handles take the mouse.
    setInterceptsMouseClicks (false, true);
    // The Free band last, over the high-pass and low-pass where they meet.
    for (const auto band : { Band::highPass, Band::lowPass, Band::freeBand })
    {
        auto& h = handles[static_cast<std::size_t> (band)];
        h = std::make_unique<staple::DragHandle> (static_cast<staple::DragHandle::Owner&> (*this), juce::String (nameOf (band)) + " handle", hitRadius,
                                                  band == Band::freeBand ? juce::MouseCursor::DraggingHandCursor
                                                                         : juce::MouseCursor::LeftRightResizeCursor);
        addAndMakeVisible (*h);
    }
}

DetectionHandles::~DetectionHandles() { endEdit(); }

plugkit::ui::display::DisplayGeometry DetectionHandles::geometry() const
{
    return { .width = getWidth(), .height = getHeight(), .rangeDb = juce::roundToInt (free.gain.getNormalisableRange().end) };
}

DetectionHandles::Band DetectionHandles::whichIs (const staple::DragHandle& handle) const
{
    for (const auto band : { Band::highPass, Band::freeBand, Band::lowPass })
        if (handles[static_cast<std::size_t> (band)].get() == &handle)
            return band;
    return Band::freeBand;
}

juce::RangedAudioParameter& DetectionHandles::onOf (Band band) const
{
    return band == Band::highPass ? highPassOn : band == Band::lowPass ? lowPassOn : free.enabled;
}

juce::RangedAudioParameter& DetectionHandles::frequencyOf (Band band) const
{
    return band == Band::highPass ? highPassFrequency : band == Band::lowPass ? lowPassFrequency : free.frequency;
}

bool DetectionHandles::isOn (Band band) const { return onOf (band).getValue() >= 0.5f; }

void DetectionHandles::resized() { layOutHandles(); }

void DetectionHandles::layOutHandles()
{
    const auto shape = geometry();
    for (const auto band : { Band::highPass, Band::freeBand, Band::lowPass })
    {
        const float x = shape.xOf (plainOf (frequencyOf (band)));
        const float y = shape.yOf (band == Band::freeBand ? plainOf (free.gain) : 0.0);
        auto& h = *handles[static_cast<std::size_t> (band)];
        const auto reach = juce::roundToInt (std::max (hitRadius, staple::handles::paintedReach (radius * 1.375f)));
        h.setSize (2 * reach, 2 * reach);
        h.place ({ x, y });
        h.setMouseCursor (! isOn (band) ? juce::MouseCursor::PointingHandCursor
                          : band == Band::freeBand ? juce::MouseCursor::DraggingHandCursor
                                                   : juce::MouseCursor::LeftRightResizeCursor);
        staple::setHelp (h, ! isOn (band) ? "Select this band and turn on its power to edit."
                             : band == Band::freeBand ? "Drag to move the detector's band and set its Gain; scroll for Q."
                             : band == Band::highPass ? "Drag right so the detector hears less bass, and pumps less."
                                                      : "Drag left so the detector hears fewer highs, and bright hits push it less.",
                         juce::String (nameOf (band)));
    }
    const std::array<float, 8> now { highPassOn.getValue(), highPassFrequency.getValue(), lowPassOn.getValue(), lowPassFrequency.getValue(),
                                     free.enabled.getValue(), free.frequency.getValue(),
                                     free.gain.getValue(), free.q.getValue() };
    followed = now;
    for (auto& h : handles)
        if (h) h->repaint();
    repaint();
}

void DetectionHandles::tick (double)
{
    const std::array<float, 8> now { highPassOn.getValue(), highPassFrequency.getValue(), lowPassOn.getValue(), lowPassFrequency.getValue(),
                                     free.enabled.getValue(), free.frequency.getValue(),
                                     free.gain.getValue(), free.q.getValue() };
    if (drag && ! isOn (drag->band)) letGo();
    if (now != followed) layOutHandles();
}

staple::handles::Look DetectionHandles::lookOf (const staple::DragHandle& handle) const
{
    const auto band = whichIs (handle);
    return { .radius = radius,
             .selected = drag.has_value() && drag->band == band,
             .hovered = handle.hovered,
             .alpha = isOn (band) ? 1.0f : staple::handles::offAlpha };
}

std::optional<DetectionHandles::Readout> DetectionHandles::readout() const
{
    std::optional<Band> shown;
    if (drag)
        shown = drag->band;
    else
        for (const auto band : { Band::highPass, Band::freeBand, Band::lowPass })
            if (const auto& node = handles[static_cast<std::size_t> (band)]; node && node->hovered)
                shown = band;
    if (! shown)
        return std::nullopt;
    const auto& h = *handles[static_cast<std::size_t> (*shown)];
    const auto valueOf = [] (const juce::RangedAudioParameter& parameter) { const auto value = plainOf (parameter);
        if (parameter.getLabel() == "Hz") return valueText::frequency (value);
        if (parameter.getLabel() == "dB") return valueText::signedDb (value);
        return parameter.getCurrentValueAsText(); };
    juce::String value = valueOf (frequencyOf (*shown));
    if (*shown == Band::freeBand)
    {
        const bool q = drag ? drag->setting == Setting::q : h.altHeld;
        value = q ? "Q " + valueOf (free.q) : value + "  " + valueOf (free.gain);
    }
    if (! isOn (*shown))
        value += "  (off)";
    return Readout { nameOf (*shown), value, *shown };
}

void DetectionHandles::paintOverChildren (juce::Graphics& g)
{
    if (const auto card = readout())
        staple::handles::paintReadout (g, centreOf (card->at), radius, static_cast<float> (getWidth()), card->title, card->value, this);
}

void DetectionHandles::beginEdit()
{
    if (std::exchange (editOpen, true))
        return;
    history.beginTransaction();
}

void DetectionHandles::endEdit()
{
    if (! std::exchange (editOpen, false))
        return;
    for (auto* parameter : gestures)
        parameter->endChangeGesture();
    gestures.clear();
    history.endTransaction();
}

void DetectionHandles::set (juce::RangedAudioParameter& parameter, double value)
{
    if (std::find (gestures.begin(), gestures.end(), &parameter) == gestures.end())
    {
        parameter.beginChangeGesture();
        gestures.push_back (&parameter);
    }
    const auto range = parameter.getNormalisableRange();
    parameter.setValueNotifyingHost (parameter.convertTo0to1 (static_cast<float> (std::clamp (value, static_cast<double> (range.start), static_cast<double> (range.end)))));
}

void DetectionHandles::anchorAt (const juce::MouseEvent& e)
{
    drag->from = centreOf (drag->band);
    drag->fromQ = free.q.getValue();
    drag->offset = e.getOffsetFromDragStart().toFloat();
}

void DetectionHandles::grab (staple::DragHandle& handle, const juce::MouseEvent& e)
{
    const auto band = whichIs (handle);
    if (onSelect) onSelect (band);
    if (! isOn (band))
        return;
    drag = Drag { .band = band, .setting = band == Band::freeBand && e.mods.isAltDown() ? Setting::q : Setting::frequency };
    beginEdit();
    fine = e.mods.isShiftDown();
    anchorAt (e);
    repaint();
}

void DetectionHandles::dragTo (const juce::MouseEvent& e)
{
    if (! drag)
        return;
    if (! isOn (drag->band))
    {
        letGo();
        return;
    }
    // Shift or Alt pressed or let go mid-drag carries on from where the band is, at the new speed or setting.
    const auto settingNow = drag->band == Band::freeBand && e.mods.isAltDown() ? Setting::q : Setting::frequency;
    if (std::exchange (fine, e.mods.isShiftDown()) != e.mods.isShiftDown() || settingNow != drag->setting)
    {
        drag->setting = settingNow;
        anchorAt (e);
    }
    const auto speed = fine ? knob::dragPixels / knob::fineDragPixels : 1.0f;
    const auto moved = (e.getOffsetFromDragStart().toFloat() - drag->offset) * speed;
    const auto shape = geometry();
    if (drag->setting == Setting::q)
        set (free.q, free.q.convertFrom0to1 (static_cast<float> (std::clamp (drag->fromQ - moved.y / knob::dragPixels, 0.0, 1.0))));
    else
    {
        set (frequencyOf (drag->band), shape.frequencyAt (drag->from.x + moved.x));
        if (drag->band == Band::freeBand)
            set (free.gain, shape.dbAt (drag->from.y + moved.y));
    }
    layOutHandles();
}

void DetectionHandles::letGo()
{
    if (! drag)
        return;
    drag.reset();
    endEdit();
    repaint();
}

void DetectionHandles::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! isOn (Band::freeBand) || e.originalComponent != handles[static_cast<std::size_t> (Band::freeBand)].get() || drag
        || ! isEnabled() || ! wheelTargetsValue (e, wheel))
    {
        Component::mouseWheelMove (e, wheel);
        return;
    }
    // One undo step for each move.
    beginEdit();
    const double by = ((wheel.deltaY > 0.0f) != wheel.isReversed ? 1.0 : -1.0) * wheelStep * (e.mods.isShiftDown() ? knob::dragPixels / knob::fineDragPixels : 1.0);
    set (free.q, free.q.convertFrom0to1 (static_cast<float> (std::clamp (free.q.getValue() + by, 0.0, 1.0))));
    endEdit();
    layOutHandles();
}

} // namespace plugkit::ui
