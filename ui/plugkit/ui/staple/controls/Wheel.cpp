// New in plugkit (plugkit#345).
#include "Wheel.h"

#include "LabelledKnob.h"

#include "../Fonts.h"
#include "../Help.h"
#include "../Tokens.h"

#include <algorithm>
#include <cmath>

namespace staple
{

namespace colour = tokens::colour;
namespace knobTokens = tokens::knob;
namespace size = tokens::size;

// --- WheelDots ---------------------------------------------------------------------------------------------------------

WheelDots::WheelDots (juce::RangedAudioParameter& p, const juce::String& hint)
    : parameter (p), choices (p.getAllValueStrings()),
      attachment (p, [this] (float value) { setChosen (juce::roundToInt (value)); }), accent (colour::curveMain)
{
    jassert (choices.size() > 1);
    setName (p.getName (64));
    setTitle (p.getName (64));
    setWantsKeyboardFocus (true);
    setRepaintsOnMouseActivity (true);
    setHelp (*this, hint, p.getName (64));
    attachment.sendInitialUpdate();
}

WheelDots::~WheelDots() = default;

void WheelDots::setChosen (int index)
{
    const int clamped = juce::jlimit (0, choices.size() - 1, index);
    if (clamped == choice)
        return;
    choice = clamped;
    repaint();
    if (auto* handler = getAccessibilityHandler())
        handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
    if (auto* wheel = getParentComponent())
        wheel->repaint();
}

void WheelDots::pick (int index)
{
    const int clamped = juce::jlimit (0, choices.size() - 1, index);
    attachment.setValueAsCompleteGesture (static_cast<float> (clamped));
    setChosen (clamped);
}

void WheelDots::setCentres (std::vector<juce::Point<float>> newCentres)
{
    jassert (static_cast<int> (newCentres.size()) == choices.size());
    centres = std::move (newCentres);
    repaint();
}

void WheelDots::setRefined (bool on)
{
    refined = on;
    repaint();
}

void WheelDots::setAccent (juce::Colour colour)
{
    accent = colour;
    repaint();
}

int WheelDots::dotAt (juce::Point<float> position) const
{
    for (std::size_t i = 0; i < centres.size(); ++i)
        if (centres[i].getDistanceFrom (position) <= knobTokens::wheelDotHit / 2.0f)
            return static_cast<int> (i);
    return -1;
}

bool WheelDots::hitTest (int x, int y) { return dotAt ({ static_cast<float> (x) + 0.5f, static_cast<float> (y) + 0.5f }) >= 0; }

void WheelDots::mouseDown (const juce::MouseEvent& e)
{
    const int dot = dotAt (e.position);
    if (dot >= 0)
        pick (dot);
}

bool WheelDots::keyPressed (const juce::KeyPress& key)
{
    const int code = key.getKeyCode();
    if (code == juce::KeyPress::rightKey || code == juce::KeyPress::upKey)
    {
        pick (choice + 1);
        return true;
    }
    if (code == juce::KeyPress::leftKey || code == juce::KeyPress::downKey)
    {
        pick (choice - 1);
        return true;
    }
    return false;
}

void WheelDots::paint (juce::Graphics& g)
{
    const auto mouse = isMouseOver() ? dotAt (getMouseXYRelative().toFloat()) : -1;
    for (std::size_t i = 0; i < centres.size(); ++i)
    {
        const bool on = static_cast<int> (i) == choice;
        const float d = on ? knobTokens::wheelDotChosen : knobTokens::wheelDot;
        const auto rest = refined ? colour::structureLine : tokens::readout::hint;
        g.setColour (on ? accent : (static_cast<int> (i) == mouse ? colour::text2 : rest));
        g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (centres[i]));
    }
    if (hasKeyboardFocus (false) && ! centres.empty())
    {
        const float d = knobTokens::wheelDotChosen + 2.0f * (size::focusOffset + size::focusWidth / 2.0f);
        g.setColour (accent.withAlpha (0.6f));
        g.drawEllipse (juce::Rectangle<float> (d, d).withCentre (centres[static_cast<std::size_t> (choice)]), size::focusWidth / 2.0f);
    }
}

std::unique_ptr<juce::AccessibilityHandler> WheelDots::createAccessibilityHandler()
{
    // A ranged value a screen reader steps, read as the chosen choice's name.
    struct Value final : juce::AccessibilityValueInterface
    {
        explicit Value (WheelDots& d) : dots (d) {}
        bool isReadOnly() const override { return false; }
        double getCurrentValue() const override { return dots.chosen(); }
        juce::String getCurrentValueAsString() const override { return dots.chosenName(); }
        void setValue (double value) override { dots.pick (juce::roundToInt (value)); }
        void setValueAsString (const juce::String& text) override
        {
            const int index = dots.choices.indexOf (text, true);
            if (index >= 0)
                dots.pick (index);
        }
        AccessibleValueRange getRange() const override { return { { 0.0, static_cast<double> (dots.count() - 1) }, 1.0 }; }
        WheelDots& dots;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider, juce::AccessibilityActions {},
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

// --- Wheel -------------------------------------------------------------------------------------------------------------

Wheel::Wheel (juce::RangedAudioParameter& p, const juce::String& name, float diameter, Reading r, const juce::String& hint)
    : parameter (&p), dial (diameter, p.getName (64)), attachment (std::make_unique<juce::SliderParameterAttachment> (p, dial)),
      label (name), reading (std::move (r)), accent (colour::curveMain)
{
    setName (p.getName (64));
    setTitle (p.getName (64));
    setFocusContainerType (FocusContainerType::focusContainer);
    dial.setTitle (p.getName (64));
    dial.setArcColour (accent);
    dial.spokenValue = [this] (double) { return valueText(); };
    dial.onValueChange = [this] { repaint(); };
    addAndMakeVisible (dial);
    nameSpot.setInterceptsMouseClicks (false, false);
    nameSpot.setAccessible (false);
    addAndMakeVisible (nameSpot);
    dial.setLabel (&nameSpot);
    setHelp (dial, hint, p.getName (64));
    orderFocus();
}

Wheel::~Wheel() = default;

void Wheel::setParameter (juce::RangedAudioParameter& p, Reading r, const juce::String& hint)
{
    attachment.reset();
    parameter = &p;
    reading = std::move (r);
    setName (p.getName (64));
    setTitle (p.getName (64));
    dial.setName (p.getName (64));
    dial.setTitle (p.getName (64));
    // The old parameter's typed-text reading would write the new one wrong: the caller sets its own after this.
    dial.valueFromTextFunction = nullptr;
    attachment = std::make_unique<juce::SliderParameterAttachment> (p, dial);
    setHelp (dial, hint, p.getName (64));
    repaint();
}

juce::String Wheel::valueText() const
{
    if (reading != nullptr)
        return reading (parameter->convertFrom0to1 (parameter->getValue()));
    return parameter->getText (parameter->getValue(), 64);
}

juce::String Wheel::satelliteValueText() const
{
    if (satelliteParameter == nullptr)
        return {};
    if (satelliteReading != nullptr)
        return satelliteReading (satelliteParameter->convertFrom0to1 (satelliteParameter->getValue()));
    return satelliteParameter->getText (satelliteParameter->getValue(), 64);
}

void Wheel::setSatellite (juce::RangedAudioParameter& p, const juce::String& shortName, Reading r, const juce::String& hint)
{
    satelliteAttachment.reset();
    satelliteParameter = &p;
    satelliteName = shortName;
    satelliteHint = hint;
    satelliteReading = std::move (r);
    const bool isRefined = look == Knob::Look::refined;
    satelliteDial = std::make_unique<Knob> (isRefined ? knobTokens::refined::satellite : knobTokens::small, p.getName (64));
    if (isRefined)
    {
        satelliteDial->setLook (Knob::Look::refined);
        satelliteDial->setGlyph (satelliteGlyph);
        satelliteDial->onLitChange = [this] { repaint(); };
    }
    satelliteDial->setTitle (p.getName (64));
    satelliteDial->setArcColour (accent);
    satelliteDial->spokenValue = [this] (double) { return satelliteValueText(); };
    satelliteAttachment = std::make_unique<juce::SliderParameterAttachment> (p, *satelliteDial);
    setHelp (*satelliteDial, hint, p.getName (64));
    addAndMakeVisible (*satelliteDial);
    if (dots != nullptr)
        dots->toFront (false);
    orderFocus();
    resized();
}

void Wheel::addRing (juce::Component& r)
{
    ring = &r;
    addAndMakeVisible (r);
    if (satelliteDial != nullptr)
        satelliteDial->toFront (false);
    if (dots != nullptr)
        dots->toFront (false);
    orderFocus();
    resized();
}

void Wheel::orderFocus()
{
    int order = 0;
    for (auto* c : { static_cast<juce::Component*> (&dial), ring, static_cast<juce::Component*> (satelliteDial.get()),
                     static_cast<juce::Component*> (dots.get()), static_cast<juce::Component*> (corners[0]),
                     static_cast<juce::Component*> (corners[1]), static_cast<juce::Component*> (corners[2]),
                     static_cast<juce::Component*> (corners[3]), nameLine.getComponent() })
        if (c != nullptr)
            c->setExplicitFocusOrder (++order);
}

bool Wheel::setCornerIcon (Corner corner, IconButton* button)
{
    if (button != nullptr && ((corner == Corner::upperRight && satelliteDial != nullptr) || (corner == Corner::upperLeft && dots != nullptr)))
        return false;
    auto& slot = corners[static_cast<std::size_t> (corner)];
    if (slot != nullptr && slot != button)
        removeChildComponent (slot);
    slot = button;
    if (button != nullptr)
        addAndMakeVisible (*button);
    orderFocus();
    resized();
    return true;
}

bool Wheel::hasCornerIcons() const
{
    return std::any_of (corners.begin(), corners.end(), [] (auto* c) { return c != nullptr; });
}

float Wheel::cornerDistance() const
{
    // Its square's corner just clears the rim on the diagonal.
    return rim() + cornerGap + static_cast<float> (cornerSide) / 2.0f;
}

float Wheel::cornerReach() const
{
    return cornerDistance() * juce::MathConstants<float>::sqrt2 / 2.0f + static_cast<float> (cornerSide) / 2.0f;
}

juce::Point<float> Wheel::cornerCentre (Corner corner) const
{
    constexpr float quarter = juce::MathConstants<float>::halfPi;
    const float angle = -quarter / 2.0f + quarter * static_cast<float> (corner); // upper left -45 deg, then clockwise
    return faceCentre().getPointOnCircumference (cornerDistance(), angle);
}

void Wheel::setNameComponent (juce::Component* component, int height)
{
    if (nameLine != nullptr && nameLine.getComponent() != component)
        removeChildComponent (nameLine.getComponent());
    nameLine = component;
    nameLineHeight = std::max (height, static_cast<int> (labelHeight));
    if (component != nullptr)
        addAndMakeVisible (*component);
    orderFocus();
    resized();
    repaint();
}

int Wheel::nameHeight() const { return nameLine != nullptr ? nameLineHeight : static_cast<int> (labelHeight); }

void Wheel::setChoiceDots (juce::RangedAudioParameter& p, const juce::String& hint)
{
    dots = std::make_unique<WheelDots> (p, hint);
    dots->setAccent (accent);
    dots->setRefined (look == Knob::Look::refined);
    addAndMakeVisible (*dots);
    orderFocus();
    resized();
}

void Wheel::setLook (Knob::Look l, std::optional<Icon> glyphForSatellite)
{
    look = l;
    satelliteGlyph = glyphForSatellite;
    dial.setLook (l);
    dial.onLitChange = [this] { repaint(); };
    if (dots != nullptr)
        dots->setRefined (l == Knob::Look::refined);
    // The satellite is remade at its size for the look, on the same parameter.
    if (satelliteParameter != nullptr)
    {
        auto keptReading = satelliteReading;
        setSatellite (*satelliteParameter, satelliteName, std::move (keptReading), satelliteHint);
    }
    resized();
    repaint();
}

void Wheel::setAccent (juce::Colour colour)
{
    accent = colour;
    dial.setArcColour (colour);
    if (satelliteDial != nullptr)
        satelliteDial->setArcColour (colour);
    if (dots != nullptr)
        dots->setAccent (colour);
    repaint();
}

float Wheel::rim() const
{
    return ring != nullptr ? static_cast<float> (dial.getIdealSize()) / 2.0f : dial.getFaceRadius();
}

float Wheel::satelliteDistance() const
{
    // Sunk into the face's rim; with a ring, just outside the ring's lane.
    const bool isRefined = look == Knob::Look::refined;
    const float side = isRefined ? knobTokens::refined::satellite : knobTokens::small;
    const float sink = isRefined ? knobTokens::refined::satelliteSink : knobTokens::wheelSatelliteSink;
    return rim() + side * (ring != nullptr ? 0.5f : 0.5f - sink);
}

float Wheel::dotDistance() const { return rim() + knobTokens::wheelDotGap; }

float Wheel::reachRight() const
{
    float reach = static_cast<float> (dial.getIdealSize()) / 2.0f;
    if (satelliteDial != nullptr)
        reach = std::max (reach, satelliteDistance() * std::sin (knobTokens::wheelSatelliteAngle)
                                     + static_cast<float> (satelliteDial->getIdealSize()) / 2.0f);
    if (hasCornerIcons())
        reach = std::max (reach, cornerReach());
    return reach;
}

float Wheel::reachUp() const
{
    float reach = static_cast<float> (dial.getIdealSize()) / 2.0f;
    if (satelliteDial != nullptr)
        reach = std::max (reach, satelliteDistance() * std::cos (knobTokens::wheelSatelliteAngle)
                                     + static_cast<float> (satelliteDial->getIdealSize()) / 2.0f);
    if (dots != nullptr)
        reach = std::max (reach, dotDistance() + knobTokens::wheelDotHit / 2.0f);
    if (corners[0] != nullptr || corners[1] != nullptr)
        reach = std::max (reach, cornerReach());
    return reach;
}

float Wheel::reachLeft() const
{
    float reach = static_cast<float> (dial.getIdealSize()) / 2.0f;
    if (dots != nullptr)
        reach = std::max (reach, dotDistance() * std::abs (std::sin (knobTokens::wheelDotsFrom)) + knobTokens::wheelDotHit / 2.0f);
    if (hasCornerIcons())
        reach = std::max (reach, cornerReach());
    return reach;
}

int Wheel::idealWidth() const
{
    // Symmetric round the face, so the wheel centres in its column.
    return static_cast<int> (std::ceil (2.0f * std::max (reachLeft(), reachRight())));
}

int Wheel::labelTop() const
{
    return static_cast<int> (std::ceil (reachUp())) + dial.getIdealSize() / 2 + gap;
}

int Wheel::idealHeight() const
{
    // The lower corners reach below the knob's square only on a knob without a ring; the name line sits under both.
    return labelTop() + nameHeight();
}

juce::Point<float> Wheel::faceCentre() const
{
    return dial.getBounds().toFloat().getCentre();
}

void Wheel::resized()
{
    const int side = dial.getIdealSize();
    const int centreX = getWidth() / 2;
    const int top = labelTop() - gap - side;
    dial.setBounds (centreX - side / 2, top, side, side);
    if (ring != nullptr)
        ring->setBounds (dial.getBounds());
    nameSpot.setBounds (0, labelTop(), getWidth(), labelHeight);
    if (nameLine != nullptr)
        nameLine->setBounds (0, labelTop(), getWidth(), nameHeight());
    for (std::size_t i = 0; i < corners.size(); ++i)
        if (corners[i] != nullptr)
            corners[i]->setBounds (juce::Rectangle<int> (cornerSide, cornerSide)
                                       .withCentre (cornerCentre (static_cast<Corner> (i)).roundToInt()));
    const auto centre = faceCentre();
    if (satelliteDial != nullptr)
    {
        const int satelliteSide = satelliteDial->getIdealSize();
        const auto at = centre.getPointOnCircumference (satelliteDistance(), knobTokens::wheelSatelliteAngle);
        satelliteDial->setBounds (juce::Rectangle<int> (satelliteSide, satelliteSide).withCentre (at.roundToInt()));
    }
    if (dots != nullptr)
    {
        dots->setBounds (getLocalBounds());
        std::vector<juce::Point<float>> centres;
        const int n = dots->count();
        for (int i = 0; i < n; ++i)
        {
            const float angle = knobTokens::wheelDotsFrom
                                + (knobTokens::wheelDotsTo - knobTokens::wheelDotsFrom) * static_cast<float> (i) / static_cast<float> (n - 1);
            centres.push_back (centre.getPointOnCircumference (dotDistance(), angle));
        }
        dots->setCentres (std::move (centres));
    }
}

void Wheel::paint (juce::Graphics& g)
{
    if (nameLine != nullptr)
        return;
    const bool live = isEnabled() && dial.isEnabled();
    KnobName name { label, live };
    name.refined = look == Knob::Look::refined;
    name.lit = name.refined && dial.isLit();
    paintKnobName (g, name, nameSpot.getBounds());
}

void Wheel::setFaceCaption (const juce::String& newCaption)
{
    if (caption == newCaption)
        return;
    caption = newCaption;
    repaint();
}

void Wheel::paintOverChildren (juce::Graphics& g)
{
    // The value always in the face, and the chosen dot's name small over it.
    const auto centre = faceCentre();
    const bool isRefined = look == Knob::Look::refined;
    const float width = dial.getDiameter() * 0.8f;
    const auto valueFont = isRefined ? font (dial.getDiameter() * knobTokens::refined::wheelValue, Weight::semiBold)
                                     : readoutHeroValueFont();
    const float valueHeight = valueFont.getHeight() + 4.0f;
    g.setFont (valueFont);
    g.setColour (accent);
    const bool captioned = dots == nullptr && caption.isNotEmpty();
    const float drop = dots != nullptr || captioned ? (isRefined ? 8.0f : 5.0f) : 0.0f;
    const auto valueArea = juce::Rectangle<float> (width, valueHeight).withCentre (centre.translated (0.0f, drop));
    g.drawText (valueText(), valueArea, juce::Justification::centred, false);
    if (dots != nullptr)
    {
        g.setFont (font (size::fs1, Weight::medium).withExtraKerningFactor (size::capsTracking));
        g.setColour (tokens::readout::label);
        g.drawText (dots->chosenName().toUpperCase(), valueArea.withHeight (size::fs1 + 2.0f).translated (0.0f, -size::fs1 - 2.0f),
                    juce::Justification::centred, false);
    }
    else if (captioned)
    {
        g.setFont (font (size::fs1, Weight::medium).withExtraKerningFactor (size::capsTracking));
        g.setColour (tokens::readout::label);
        g.drawText (caption.toUpperCase(), valueArea.withHeight (size::fs1 + 2.0f).translated (0.0f, -size::fs1 - 2.0f),
                    juce::Justification::centred, false);
    }
    if (satelliteDial != nullptr)
    {
        const auto face = satelliteDial->getBounds().toFloat().getCentre();
        if (isRefined)
        {
            // Its value in its face, under the glyph where there is one.
            const float valueSize = knobTokens::refined::satelliteValue;
            const auto at = satelliteGlyph.has_value() ? face.translated (0.0f, valueSize * 0.75f) : face;
            g.setFont (font (valueSize, Weight::bold));
            g.setColour (satelliteDial->isEnabled() ? accent : accent.withMultipliedAlpha (tokens::readout::offAlpha));
            g.drawText (satelliteValueText(), juce::Rectangle<float> (satelliteDial->getDiameter(), valueSize + 2.0f).withCentre (at),
                        juce::Justification::centred, false);
            return;
        }
        // Untracked, so a short name fits the small face.
        g.setFont (font (size::fs1, Weight::medium));
        g.setColour (satelliteDial->isEnabled() ? tokens::readout::label : tokens::readout::label.withMultipliedAlpha (tokens::readout::offAlpha));
        g.drawText (satelliteName.toUpperCase(), juce::Rectangle<float> (knobTokens::small + 8.0f, size::fs1 + 2.0f).withCentre (face),
                    juce::Justification::centred, false);
    }
}

} // namespace staple
