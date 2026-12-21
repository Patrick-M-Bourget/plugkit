// New in plugkit, lifted from gate1's plugin/Body.cpp (gate1 at bb30112) and delay1's plugin/Controls.cpp (delay1 at
// 7ada278).
#include "SegmentedSwitch.h"
#include "../LookAndFeel.h"
#include "../Light.h"

#include "../Fonts.h"

namespace staple
{

namespace colour = tokens::colour;
namespace size = tokens::size;

namespace
{
juce::Font segmentFont (bool selected = true) { return font (size::fs3, selected ? Weight::semiBold : Weight::medium); }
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

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const bool on = getToggleState();
        const auto alpha = enabledAlpha (*this);
        if (! on && highlighted && isEnabled())
        {
            g.setColour (colour::text1.withAlpha (down ? 0.09f : 0.04f));
            g.fillRoundedRectangle (getLocalBounds().toFloat(), tokens::controls::segmentFocusRadius);
        }
        const auto ink = on || down ? colour::text1 : highlighted ? colour::text2 : colour::text3;
        g.setColour (ink.withMultipliedAlpha (alpha));
        g.setFont (segmentFont (on));
        g.drawText (getName(), getLocalBounds(), juce::Justification::centred, false);
        // EditorShell already provides the keyboard outline on adopted controls.
        if (! hasFocusOutline() && hasKeyboardFocus (false))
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
    if (segments.empty() || getWidth() <= 4 || getHeight() <= 4)
        return;

    // A quiet recess keeps the choices together without outlining every edge.
    const auto track = getLocalBounds().toFloat();
    const auto radius = tokens::controls::segmentFocusRadius;
    const auto alpha = enabledAlpha (*this);
    g.setColour (colour::faderTrack.withMultipliedAlpha (0.72f * alpha));
    g.fillRoundedRectangle (track, radius + 2.0f);

    const auto& selected = *segments[static_cast<size_t> (choice)];
    const auto thumb = selected.getBounds().toFloat();
    if (thumb.isEmpty()) return;
    const bool themed = refined || LookAndFeel::usesRefinedSurfaces (*this);
    const auto surface = themed ? LookAndFeel::surface (*this, colour::refinedFaceTop) : colour::knobFaceTop;
    const auto accent = LookAndFeel::accent (*this, colour::curveMain);
    const auto face = surface.interpolatedWith (accent, 0.045f);
    g.setGradientFill (juce::ColourGradient (face.withAlpha (0.90f * alpha), 0, thumb.getY(),
                                             face.withAlpha (0.48f * alpha), 0, thumb.getBottom(), false));
    g.fillRoundedRectangle (thumb, radius);

    // Centre the accent under the word. Soft ends keep short choices like
    // L/R and numeric slopes visually balanced with longer view names.
    const auto length = std::min (thumb.getWidth() * 0.8f, static_cast<float> (textWidth (segmentFont(), selected.getName())) + 16.0f);
    const auto x = thumb.getCentreX() - length * 0.5f;
    const auto y = thumb.getBottom() - 1.0f;
    const auto clear = accent.withAlpha (0.0f);
    juce::ColourGradient line (clear, x, y, clear, x + length, y, false);
    line.addColour (0.32, accent.withAlpha (0.82f * alpha));
    line.addColour (0.68, accent.withAlpha (0.82f * alpha));
    g.setGradientFill (line);
    g.fillRect (x, y, length, 1.0f);
}

} // namespace staple
