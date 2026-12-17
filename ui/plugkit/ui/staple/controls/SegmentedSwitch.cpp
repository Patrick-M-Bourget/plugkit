// New in plugkit, lifted from gate1's plugin/Body.cpp (gate1 at bb30112) and delay1's plugin/Controls.cpp (delay1 at
// 7ada278).
#include "SegmentedSwitch.h"
#include "../LookAndFeel.h"

#include "../Fonts.h"

namespace staple
{

namespace colour = tokens::colour;
namespace size = tokens::size;

namespace
{
juce::Font segmentFont() { return font (size::fs3, Weight::semiBold); }
} // namespace

class SegmentedSwitch::Segment final : public juce::Button
{
public:
    explicit Segment (const juce::String& choiceText) : juce::Button (choiceText)
    {
        setTitle (choiceText);
        setToggleable (true);
        setWantsKeyboardFocus (true);
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool) override
    {
        const bool on = getToggleState();
        g.setColour (on ? colour::text1 : (highlighted ? colour::text2 : colour::text3));
        g.setFont (segmentFont());
        g.drawText (getName(), getLocalBounds(), juce::Justification::centred, false);
        if (hasKeyboardFocus (false))
        {
            g.setColour (LookAndFeel::accent (*this, colour::curveMain).withAlpha (0.6f));
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.5f), tokens::controls::segmentFocusRadius, 1.0f);
        }
    }
};

SegmentedSwitch::SegmentedSwitch (juce::RangedAudioParameter& parameter)
{
    attachment = std::make_unique<juce::ParameterAttachment> (parameter, [this] (float value) { setChosen (juce::roundToInt (value)); });
    picked = [this] (int index) { attachment->setValueAsCompleteGesture (static_cast<float> (index)); };
    addSegments (parameter.getName (64), parameter.getAllValueStrings());
    attachment->sendInitialUpdate();
}

SegmentedSwitch::SegmentedSwitch (const juce::String& name, const juce::StringArray& choices, std::function<void (int)> onPick)
    : picked (std::move (onPick))
{
    addSegments (name, choices);
    setChosen (0);
}

SegmentedSwitch::~SegmentedSwitch() = default;

void SegmentedSwitch::addSegments (const juce::String& name, const juce::StringArray& choices)
{
    setName (name);
    setTitle (name);
    setFocusContainerType (FocusContainerType::focusContainer);
    for (int i = 0; i < choices.size(); ++i)
    {
        segments.push_back (std::make_unique<Segment> (choices[i]));
        auto& s = *segments.back();
        s.setTooltip (name + ": " + choices[i]);
        s.onClick = [this, i] { pick (i); };
        addAndMakeVisible (s);
    }
}

void SegmentedSwitch::pick (int index)
{
    if (picked != nullptr)
        picked (index);
    setChosen (index);
}

juce::Button& SegmentedSwitch::segment (int index) { return *segments[static_cast<size_t> (index)]; }

int SegmentedSwitch::idealWidth() const
{
    int widest = 0;
    for (const auto& s : segments)
        widest = std::max (widest, textWidth (segmentFont(), s->getName()));
    return static_cast<int> (segments.size()) * (widest + 2 * tokens::controls::segmentPadding) + 4;
}

void SegmentedSwitch::setChosen (int index)
{
    choice = juce::jlimit (0, static_cast<int> (segments.size()) - 1, index);
    for (size_t i = 0; i < segments.size(); ++i)
        segments[i]->setToggleState (static_cast<int> (i) == choice, juce::dontSendNotification);
    repaint();
}

void SegmentedSwitch::resized()
{
    auto area = getLocalBounds().reduced (2);
    const int each = area.getWidth() / std::max (1, static_cast<int> (segments.size()));
    for (auto& s : segments)
        s->setBounds (area.removeFromLeft (each));
}

void SegmentedSwitch::paint (juce::Graphics& g)
{
    const auto track = getLocalBounds().toFloat();
    const float radius = track.getHeight() / 2.0f;
    g.setColour (colour::faderTrack);
    g.fillRoundedRectangle (track, radius);
    g.setColour (colour::line2);
    g.drawRoundedRectangle (track.reduced (0.5f), radius, 1.0f);
    if (segments.empty())
        return;
    // The chosen segment raised: a lighter face, a curveMain hairline around it.
    const auto thumb = segments[static_cast<size_t> (choice)]->getBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (refined ? staple::LookAndFeel::surface (*this, colour::refinedFaceTop) : colour::knobFaceTop, thumb.getX(), thumb.getY(),
                                             refined ? staple::LookAndFeel::surface (*this, colour::refinedFaceMid) : colour::knobFaceMid, thumb.getX(),
                                             thumb.getBottom(), false));
    g.fillRoundedRectangle (thumb, thumb.getHeight() / 2.0f);
    g.setColour (staple::LookAndFeel::accent (*this, colour::curveMain).withAlpha (0.75f));
    g.drawRoundedRectangle (thumb.reduced (0.5f), thumb.getHeight() / 2.0f, 1.0f);
}

} // namespace staple
