// New in plugkit, lifted from gate1's plugin/Body.cpp (gate1 at bb30112) and delay1's plugin/Controls.cpp (delay1 at
// 7ada278).
#include "HeroControl.h"
#include "HeroRow.h"
#include "Wheel.h"

#include "LabelledKnob.h"

#include "../Fonts.h"
#include "../Help.h"
#include "../Tokens.h"

namespace staple
{

namespace colour = tokens::colour;
namespace size = tokens::size;

HeroControl::HeroControl (const juce::String& t, const juce::String& h, float knobDiameter)
    : dial (knobDiameter, t), title (t), hint (h), diameter (knobDiameter)
{
    setName (t);
    setTitle (t);
    dial.setTitle (t);
    dial.setArcColour (colour::curveMain);
    // The Readout reads the value its owner sets, else the knob's own text.
    dial.spokenValue = [this] (double v) { return value.isNotEmpty() ? value : dial.getTextFromValue (v); };
    addAndMakeVisible (dial);
    titleSpot.setInterceptsMouseClicks (false, false);
    titleSpot.setAccessible (false);
    addAndMakeVisible (titleSpot);
    dial.setLabel (&titleSpot);
    setHelp (*this, hint);
}

void HeroControl::setValueText (const juce::String& text)
{
    value = text;
}

void HeroControl::setHint (const juce::String& text)
{
    hint = text;
    setHelp (*this, hint);
}

void HeroControl::setEnds (const juce::String& low, const juce::String& high)
{
    lowEnd = low;
    highEnd = high;
    resized();
    repaint();
}

void HeroControl::setTopIcons (std::vector<juce::Component*> icons)
{
    for (auto* icon : topIcons)
        removeChildComponent (icon);
    topIcons = std::move (icons);
    for (auto* icon : topIcons)
        addAndMakeVisible (icon);
    setFocusOrders();
    resized();
}

void HeroControl::addRing (juce::Component& r)
{
    ring = &r;
    ringSize = dial.getIdealSize();
    addAndMakeVisible (r);
    setFocusOrders();
    resized();
}

void HeroControl::setFocusOrders()
{
    // As they read: the toggles over the knob, the knob, then its ring.
    int order = 0;
    for (auto* icon : topIcons)
        icon->setExplicitFocusOrder (++order);
    dial.setExplicitFocusOrder (++order);
    if (ring != nullptr)
        ring->setExplicitFocusOrder (++order);
}

int HeroControl::titleTop() const
{
    // Only the row reserves extra space under a short dial for a shared baseline.
    if (dynamic_cast<HeroRow*> (getParentComponent()) != nullptr)
        return std::max (naturalTitleTop(), getHeight() - titleHeight);
    return naturalTitleTop();
}

void HeroControl::resized()
{
    auto area = getLocalBounds().withTrimmedTop (knobTop());
    const int side = knobSize();
    dial.setBounds (area.removeFromTop (side).withSizeKeepingCentre (side, side));
    if (ring != nullptr)
        ring->setBounds (dial.getBounds());
    if (topIcons.size() == 1 || topIcons.size() == 2)
    {
        const auto radius = ring != nullptr || dial.hasRing() ? static_cast<float> (side) * 0.5f : dial.getFaceRadius();
        for (size_t i = 0; i < topIcons.size(); ++i)
        {
            const auto corner = topIcons.size() == 2 && i == 0 ? Wheel::Corner::upperLeft : Wheel::Corner::upperRight;
            topIcons[i]->setBounds (Wheel::cornerBounds (dial, *this, corner, radius).constrainedWithin (getLocalBounds()));
        }
    }
    else if (! topIcons.empty())
    {
        const int count = static_cast<int> (topIcons.size());
        int x = (getWidth() - count * topIcon - (count - 1) * topIconGap) / 2;
        for (auto* icon : topIcons)
        {
            icon->setBounds (x, 0, topIcon, topIcon);
            x += topIcon + topIconGap;
        }
    }
    titleSpot.setBounds (getLocalBounds().withTop (titleTop()).withHeight (titleHeight));
}

void HeroControl::paint (juce::Graphics& g)
{
    paintKnobName (g, { title, isEnabled(), KnobName::Size::hero, dial.getLook() == Knob::Look::refined }, titleSpot.getBounds());
    if (lowEnd.isNotEmpty())
    {
        // The ends' words under the knob's two ends, where its arc starts and stops.
        const auto face = dial.getBounds().toFloat();
        const float cx = face.getCentreX();
        const float y = endRowHeight() > 0 ? face.getBottom() : face.getY() + (face.getHeight() + diameter) / 2.0f - 6.0f;
        // Each word keeps endGap from the centre where it has the room, and comes in towards the centre (to
        // minEndGap) only as far as it needs to fit its half of the column: in mainPanel::heroColumn, 92 px, gate1's
        // "Natural" would otherwise lose its last letter.
        const auto endFont = font (size::fs1, Weight::medium);
        const auto gapFor = [&endFont] (const juce::String& word, float half) {
            const float width = juce::GlyphArrangement::getStringWidth (endFont, word);
            return juce::jlimit (minEndGap, endGap, half - width);
        };
        const float lowGap = gapFor (lowEnd, cx), highGap = gapFor (highEnd, static_cast<float> (getWidth()) - cx);
        g.setFont (endFont);
        g.setColour (colour::text3);
        g.drawText (lowEnd, juce::Rectangle<float> (0.0f, y, cx - lowGap, 14.0f), juce::Justification::centredRight, false);
        g.drawText (highEnd, juce::Rectangle<float> (cx + highGap, y, static_cast<float> (getWidth()) - cx - highGap, 14.0f),
                    juce::Justification::centredLeft, false);
    }
}

} // namespace staple
