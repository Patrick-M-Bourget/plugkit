// Copied from eq1's plugin/DetectionRangeBar.cpp (eq1 at 9f171ae), in namespace staple, without what ties it to eq1's
// Bands; listed in eq1#231.

#include "plugkit/ui/staple/LookAndFeel.h"
#include "RangeBar.h"

#include "../../ValueText.h"
#include "../Fonts.h"
#include "../Painting.h"
#include "../Tokens.h"

#include <cmath>

namespace staple
{

namespace
{
namespace colour = tokens::colour;
namespace bar = tokens::rangeBar;
namespace valueText = plugkit::ui::valueText;

// Room round a pill handle for its shadow and focus ring.
constexpr int handleMargin = 6;
constexpr float nudgeOctaves = 1.0f / 6.0f;
} // namespace

//==============================================================================
RangeBar::Handle::Handle (RangeBar& b, const juce::String& name, bool lowLimit) : KeyboardSlider (name), bar (b), isLow (lowLimit)
{
    setSliderStyle (juce::Slider::LinearHorizontal);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setHasFocusOutline (true);
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    // A nudge is 1/6 octave towards the key, within the bar's limits.
    landStep = [this] (double from, double to) {
        const double moved = from * std::pow (2.0, (to > from ? 1.0 : -1.0) * nudgeOctaves);
        const double other = (isLow ? bar.high : bar.low)->getValue();
        return isLow ? clampLow (moved, other, bar.limits) : clampHigh (moved, other, bar.limits);
    };
    onValueChange = [this] { bar.place(); };
}

bool RangeBar::Handle::keyPressed (const juce::KeyPress& key)
{
    if (key.isKeyCode (juce::KeyPress::upKey) || key.isKeyCode (juce::KeyPress::downKey))
        return false;
    return KeyboardSlider::keyPressed (key);
}

void RangeBar::Handle::paint (juce::Graphics& g)
{
    const auto pill = getLocalBounds().toFloat().reduced (static_cast<float> (handleMargin));
    const float radius = pill.getWidth() / 2.0f;
    drawPillThumb (g, pill, radius, colour::pillTop, colour::pillBottom, radius / 2.0f);
}

void RangeBar::Handle::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isLeftButtonDown())
        gesture = std::make_unique<ScopedDragNotification> (*this);
}

void RangeBar::Handle::mouseDrag (const juce::MouseEvent& e)
{
    if (gesture == nullptr)
        return;
    const double frequency = bar.frequencyAt (e.getEventRelativeTo (&bar).position.x);
    setValue (isLow ? clampLow (frequency, bar.high->getValue(), bar.limits) : clampHigh (frequency, bar.low->getValue(), bar.limits),
              juce::sendNotificationSync);
}

void RangeBar::Handle::mouseUp (const juce::MouseEvent&)
{
    gesture.reset();
}

//==============================================================================
RangeBar::Segment::Segment (RangeBar& b, const juce::String& name) : bar (b)
{
    setName (name);
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

juce::String RangeBar::Segment::valueText() const
{
    return valueText::frequency (bar.low->getValue()) + juce::String::fromUTF8 (" \xe2\x80\x93 ") + valueText::frequency (bar.high->getValue());
}

void RangeBar::Segment::paint (juce::Graphics& g)
{
    g.setColour (staple::LookAndFeel::accent (bar, colour));
    g.fillRoundedRectangle (getLocalBounds().toFloat().withSizeKeepingCentre (static_cast<float> (getWidth()), bar::segmentHeight), bar::segmentRadius);
}

void RangeBar::Segment::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown())
        return;
    startFrequency = bar.frequencyAt (e.getEventRelativeTo (&bar).position.x);
    startLow = bar.low->getValue();
    startHigh = bar.high->getValue();
    // Both limits in one gesture each, overlapping: one undo step.
    lowGesture = std::make_unique<juce::Slider::ScopedDragNotification> (*bar.low);
    highGesture = std::make_unique<juce::Slider::ScopedDragNotification> (*bar.high);
}

void RangeBar::Segment::mouseDrag (const juce::MouseEvent& e)
{
    if (lowGesture == nullptr)
        return;
    const auto [lowLimit, highLimit]
        = RangeBar::moved (startLow, startHigh, bar.frequencyAt (e.getEventRelativeTo (&bar).position.x) / startFrequency, bar.limits);
    bar.low->setValue (lowLimit, juce::sendNotificationSync);
    bar.high->setValue (highLimit, juce::sendNotificationSync);
}

void RangeBar::Segment::mouseUp (const juce::MouseEvent&)
{
    lowGesture.reset();
    highGesture.reset();
}

std::unique_ptr<juce::AccessibilityHandler> RangeBar::Segment::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityTextValueInterface
    {
        explicit Value (Segment& s) : segment (s) {}
        bool isReadOnly() const override { return true; }
        juce::String getCurrentValueAsString() const override { return segment.valueText(); }
        void setValueAsString (const juce::String&) override {}
        Segment& segment;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::group, juce::AccessibilityActions(),
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

//==============================================================================
RangeBar::RangeBar (const juce::String& lowName, const juce::String& highName, const juce::String& rangeName, Limits l)
    : limits (l), low (std::make_unique<Handle> (*this, lowName, true)), high (std::make_unique<Handle> (*this, highName, false)),
      segment (std::make_unique<Segment> (*this, rangeName))
{
    setInterceptsMouseClicks (false, true);
    addAndMakeVisible (*segment);
    addAndMakeVisible (*low);
    addAndMakeVisible (*high);
    low->setExplicitFocusOrder (1);
    high->setExplicitFocusOrder (2);
}

RangeBar::~RangeBar() = default;

double RangeBar::clampLow (double low, double high, const Limits& limits)
{
    return juce::jlimit (limits.lowest, std::max (limits.lowest, std::min (limits.highest, high / limits.minimumRatio)), low);
}

double RangeBar::clampHigh (double high, double low, const Limits& limits)
{
    return juce::jlimit (std::min (limits.highest, std::max (limits.lowest, low * limits.minimumRatio)), limits.highest, high);
}

std::pair<double, double> RangeBar::moved (double low, double high, double ratio, const Limits& limits)
{
    low *= ratio;
    high *= ratio;
    if (low < limits.lowest)
    {
        high *= limits.lowest / low;
        low = limits.lowest;
    }
    if (high > limits.highest)
    {
        low *= limits.highest / high;
        high = limits.highest;
    }
    return { std::max (low, limits.lowest), high };
}

void RangeBar::setAxis (double lowestFrequency, double highestFrequency)
{
    axis.lowestFrequency = lowestFrequency;
    axis.highestFrequency = highestFrequency;
    place();
}

float RangeBar::xOf (double frequency) const
{
    auto geometry = axis;
    geometry.width = getWidth();
    geometry.height = 1;
    return geometry.xOf (frequency);
}

double RangeBar::frequencyAt (float x) const
{
    auto geometry = axis;
    geometry.width = getWidth();
    geometry.height = 1;
    return geometry.frequencyAt (x);
}

float RangeBar::lineY() const { return static_cast<float> (bar::columnHeight); }

juce::Rectangle<int> RangeBar::boundsAbove (juce::Rectangle<int> display, int lineY)
{
    return { display.getX(), lineY - bar::columnHeight, display.getWidth(), bar::columnHeight + bar::pillHeight / 2 + handleMargin };
}

plugkit::ui::KeyboardSlider& RangeBar::lowHandle() { return *low; }

plugkit::ui::KeyboardSlider& RangeBar::highHandle() { return *high; }

void RangeBar::setRangeColour (juce::Colour c)
{
    rangeColour = c;
    segment->colour = c;
    segment->repaint();
    repaint();
}

void RangeBar::setRangeTitle (const juce::String& title) { segment->setTitle (title); }

void RangeBar::resized() { place(); }

void RangeBar::place()
{
    const float y = lineY();
    const float x1 = xOf (low->getValue()), x2 = xOf (high->getValue());
    const auto handleAt = [y] (float x) {
        return juce::Rectangle<float> (bar::pillWidth + 2.0f * handleMargin, bar::pillHeight + 2.0f * handleMargin).withCentre ({ x, y }).toNearestInt();
    };
    low->setBounds (handleAt (x1));
    high->setBounds (handleAt (x2));
    const float left = std::min (x1, x2), width = std::max (4.0f, std::abs (x2 - x1));
    segment->setBounds (
        juce::Rectangle<float> (left, y - bar::segmentHitHeight / 2.0f, width, static_cast<float> (bar::segmentHitHeight)).toNearestInt());
    repaint();
}

void RangeBar::paint (juce::Graphics& g)
{
    const float y = lineY();
    const float x1 = xOf (low->getValue()), x2 = xOf (high->getValue());
    const float left = std::min (x1, x2), width = std::max (4.0f, std::abs (x2 - x1));

    // The column of its colour, fading upward from the segment.
    const auto column = juce::Rectangle<float> (left, y - bar::columnHeight, width, static_cast<float> (bar::columnHeight));
    const auto tint = staple::LookAndFeel::accent (*this, rangeColour).withAlpha (bar::columnAlpha);
    g.setGradientFill (juce::ColourGradient::vertical (tint.withAlpha (0.0f), column.getY(), tint, column.getBottom()));
    g.fillRect (column);

    // The line across the display.
    g.setColour (colour::line3);
    g.fillRect (0.0f, y - 0.5f, static_cast<float> (getWidth()), 1.0f);

    // Each limit's Frequency above its handle.
    g.setColour (colour::text3);
    g.setFont (font (tokens::size::fs1));
    for (auto [x, value] : { std::pair { x1, low->getValue() }, std::pair { x2, high->getValue() } })
        g.drawText (valueText::frequency (value), juce::Rectangle<float> (80.0f, 12.0f).withCentre ({ x, y - bar::labelAbove + 6.0f }),
                    juce::Justification::centred, false);
}

} // namespace staple
