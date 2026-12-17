// New in plugkit (plugkit#370): a knob's name line that is also its Tap button.

#include "plugkit/ui/staple/LookAndFeel.h"
#include "TapLabel.h"

#include "../Tokens.h"
#include "LabelledKnob.h"

namespace staple
{

TapLabel::TapLabel (const juce::String& n) : name (n), accent (tokens::colour::curveMain)
{
    setName ("Tap " + n);
    setTitle ("Tap " + n);
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

TapLabel::~TapLabel() = default;

void TapLabel::setNameText (const juce::String& text)
{
    name = text;
    setName ("Tap " + text);
    setTitle ("Tap " + text);
    repaint();
}

void TapLabel::setTapEnabled (bool enabled)
{
    tapEnabled = enabled;
    setInterceptsMouseClicks (enabled, false);
    setMouseCursor (enabled ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (! enabled)
    {
        times.clear();
        droppedTaps = 0;
        stopTimer();
    }
    repaint();
}

void TapLabel::setAccent (juce::Colour colour)
{
    accent = colour;
    repaint();
}

double TapLabel::now() { return juce::Time::getMillisecondCounterHiRes() / 1000.0; }

void TapLabel::tapAt (double seconds)
{
    if (! tapEnabled)
        return;
    if (! times.empty() && seconds - times.back() > timeoutSeconds)
    {
        times.clear();
        droppedTaps = 0;
    }
    times.push_back (seconds);
    if (static_cast<int> (times.size()) > maxIntervals + 1)
    {
        times.erase (times.begin());
        ++droppedTaps;
    }
    if (times.size() >= 2 && onTapped != nullptr)
        onTapped ((times.back() - times.front()) / static_cast<double> (times.size() - 1));
    startTimer (static_cast<int> (timeoutSeconds * 1000.0) + 50);
    repaint();
}

int TapLabel::litDots() const
{
    const int taps = tapsInRun();
    return taps == 0 ? 0 : (taps - 1) % dotCount + 1;
}

juce::String TapLabel::shownText() const { return isShowingTap() ? juce::String ("Tap") : name; }

void TapLabel::timerCallback()
{
    stopTimer();
    times.clear();
    droppedTaps = 0;
    repaint();
}

void TapLabel::paint (juce::Graphics& g)
{
    const bool live = isEnabled();
    if (! isShowingTap())
    {
        paintKnobName (g, { name, live }, getLocalBounds());
        return;
    }
    // TAP in the accent where the name was, and the run's dots under it.
    paintKnobName (g, { "Tap", live }, getLocalBounds());
    const float rowWidth = dotCount * dotSize + (dotCount - 1) * dotGap;
    float x = (static_cast<float> (getWidth()) - rowWidth) / 2.0f;
    const float y = static_cast<float> (getHeight()) - dotSize - 1.0f;
    for (int i = 0; i < dotCount; ++i, x += dotSize + dotGap)
    {
        g.setColour (i < litDots() ? staple::LookAndFeel::accent (*this, accent) : tokens::colour::text3.withMultipliedAlpha (0.5f));
        g.fillEllipse (x, y, dotSize, dotSize);
    }
}

void TapLabel::mouseEnter (const juce::MouseEvent&)
{
    hovered = true;
    repaint();
}

void TapLabel::mouseExit (const juce::MouseEvent&)
{
    hovered = false;
    repaint();
}

void TapLabel::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isLeftButtonDown() && isEnabled())
        tapAt (now());
}

bool TapLabel::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey && isEnabled())
    {
        tapAt (now());
        return true;
    }
    return false;
}

std::unique_ptr<juce::AccessibilityHandler> TapLabel::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::button,
                                                         juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] {
                                                             if (isEnabled())
                                                                 tapAt (now());
                                                         }));
}

} // namespace staple
