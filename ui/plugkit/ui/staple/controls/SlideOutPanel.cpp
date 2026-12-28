#include "plugkit/ui/GlobalBypassFade.h"
#include "plugkit/ui/staple/LookAndFeel.h"
#include "SlideOutPanel.h"
#include "Wheel.h"
#include "LabelledKnob.h"

#include "../../ValueText.h"
#include "../Fonts.h"
#include "../Help.h"
#include "../Painting.h"
#include "../Tokens.h"
#include "ParameterRing.h"
#include "ParseValue.h"

#include <cmath>
#include <tuple>

namespace staple
{
namespace
{
namespace colour = tokens::colour;
namespace slideOut = tokens::slideOut;
} // namespace

//==============================================================================
ThresholdFader::ThresholdFader (double low, double top)
    : KeyboardSlider ("Threshold"), plugkit::ui::EditorTick::Client (static_cast<juce::Component&> (*this)), lowDb (low), topDb (top),
      level (plugkit::levelFloorDb)
{
    setSliderStyle (juce::Slider::LinearVertical);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setHasFocusOutline (true);
    // Between the range's top and the automatic step there are no values: a step up from the top is the automatic
    // step, a step down from it the top.
    landStep = [this] (double from, double to) {
        if (isAuto (from))
            return to < from ? topDb : from;
        return isAuto (to) ? autoPosition() : to;
    };
    showRange();
}

void ThresholdFader::setAuto (const juce::String& name, const juce::String& letter)
{
    autoName = name;
    autoLetter = letter;
    showRange();
}

void ThresholdFader::showRange()
{
    const double top = hasAuto() ? autoPosition() : topDb;
    setRange (lowDb, top, 0.1);
    setDoubleClickReturnValue (true, top);
    textFromValueFunction = [this] (double value) {
        return isAuto (value) ? autoName : plugkit::ui::valueText::signedDb (value);
    };
    valueFromTextFunction = [this] (const juce::String& text) {
        if (hasAuto() && (text.trim().equalsIgnoreCase (autoName) || text.trim().equalsIgnoreCase ("Auto")))
            return autoPosition();
        return juce::jmin (topDb, parseValue (text, "dB").value_or (text.getDoubleValue()));
    };
}

void ThresholdFader::resetLevel()
{
    ballistics.reset();
    level = plugkit::levelFloorDb;
    repaint();
}

juce::Rectangle<float> ThresholdFader::track() const
{
    return getLocalBounds().toFloat().withSizeKeepingCentre (static_cast<float> (slideOut::faderTrackWidth), static_cast<float> (getHeight()));
}

float ThresholdFader::thumbCentreY (double position)
{
    const float thumb = slideOut::faderThumbHeight;
    const auto travel = static_cast<float> (getHeight()) - thumb;
    return thumb / 2.0f
         + (1.0f - static_cast<float> (valueToProportionOfLength (juce::jlimit (getMinimum(), getMaximum(), position)))) * travel;
}

float ThresholdFader::levelTopY (double levelDb)
{
    if (levelDb < getMinimum())
        return static_cast<float> (getHeight());
    return thumbCentreY (std::min (levelDb, topDb));
}

void ThresholdFader::tick (double seconds)
{
    if (! readLevel)
    {
        moving = false;
        return;
    }
    const double raw = ballistics.update (readLevel(), seconds);
    const auto activity = plugkit::ui::GlobalBypassFade::signalActivity (*this);
    const double read = activity >= 1 ? raw : std::min (raw, plugkit::levelFloorDb * (1.0 - activity));
    moving = ! juce::exactlyEqual (read, level);
    if (isShowing() && std::abs (levelTopY (read) - levelTopY (level)) > 0.1f)
        repaint();
    level = read;
}

void ThresholdFader::paint (juce::Graphics& g)
{
    const bool dimmed = ! isEnabled();
    if (dimmed)
        g.beginTransparencyLayer (tokens::motion::disabledAlpha);

    // The track, with the meter's colours faint behind it and the level filling it.
    const auto bar = track();
    juce::Path shape;
    shape.addRoundedRectangle (bar, tokens::size::r1);
    g.setColour (colour::faderTrack);
    g.fillPath (shape);
    {
        const juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (shape);
        const auto gradient = meterGradient (bar.getBottom(), bar.getY(), slideOut::meterStop2, slideOut::meterStop3);
        auto faint = gradient;
        faint.multiplyOpacity (slideOut::meterBehindAlpha);
        g.setGradientFill (faint);
        g.fillRect (bar);
        g.setGradientFill (gradient);
        g.fillRect (bar.withTop (levelTopY (level)));
    }

    // The thumb: the automatic step's letter there, else a line.
    const float thumbY = thumbCentreY (getValue());
    const auto thumb = juce::Rectangle<float> (static_cast<float> (getWidth()), static_cast<float> (slideOut::faderThumbHeight))
                           .withCentre ({ static_cast<float> (getWidth()) / 2.0f, thumbY });
    drawPillThumb (g, thumb, tokens::size::r1, colour::thumbTop, colour::thumbBottom, tokens::size::r1);
    if (isAuto (getValue()))
    {
        g.setColour (colour::text1);
        g.setFont (font (tokens::size::fs1, Weight::semiBold));
        g.drawText (autoLetter, thumb, juce::Justification::centred, false);
    }
    else
    {
        g.setColour (colour::thumbLine);
        g.fillRoundedRectangle (juce::Rectangle<float> (12.0f, 2.0f).withCentre (thumb.getCentre()), slideOut::faderThumbLineRadius);
    }
    if (dimmed)
        g.endTransparencyLayer();
}

void ThresholdFader::mouseDown (const juce::MouseEvent& e)
{
    if (isEnabled() && e.mods.isLeftButtonDown())
        startMouseDrag (e);
}

void ThresholdFader::mouseDrag (const juce::MouseEvent& e)
{
    continueMouseDrag (e);
}

void ThresholdFader::mouseUp (const juce::MouseEvent&)
{
    endMouseDrag();
}

double ThresholdFader::valueDraggedBy (double from, float pixels, bool)
{
    const auto travel = static_cast<float> (getHeight() - slideOut::faderThumbHeight);
    const double value = proportionOfLengthToValue (juce::jlimit (0.0, 1.0, valueToProportionOfLength (from) + pixels / travel));
    // The top step is the automatic one, whole.
    return isAuto (value) ? autoPosition() : value;
}

//==============================================================================
ThresholdAttachment::ThresholdAttachment (ThresholdFader& f, juce::RangedAudioParameter& threshold, juce::RangedAudioParameter* automatic,
                                          plugkit::ui::EditHistory* h)
    : fader (f), thresholdParameter (threshold), automaticParameter (automatic), history (h)
{
    thresholdAttachment = std::make_unique<juce::ParameterAttachment> (thresholdParameter, [this] (float) { show(); });
    if (automaticParameter != nullptr)
        automaticAttachment = std::make_unique<juce::ParameterAttachment> (*automaticParameter, [this] (float) { show(); });
    fader.onDragStart = [this] {
        dragging = true;
        thresholdAttachment->beginGesture();
        if (automaticAttachment != nullptr)
            automaticAttachment->beginGesture();
    };
    fader.onDragEnd = [this] {
        thresholdAttachment->endGesture();
        if (automaticAttachment != nullptr)
            automaticAttachment->endGesture();
        dragging = false;
    };
    fader.onValueChange = [this] { store(); };
    show();
}

ThresholdAttachment::~ThresholdAttachment()
{
    fader.onDragStart = nullptr;
    fader.onDragEnd = nullptr;
    fader.onValueChange = nullptr;
}

void ThresholdAttachment::show()
{
    // From the parameters themselves: while their listeners are told of a change, the raw values may not have caught up.
    const bool automatic = automaticParameter != nullptr && automaticParameter->getValue() >= 0.5f;
    const double value = automatic && fader.hasAuto() ? fader.autoPosition()
                                                      : thresholdParameter.convertFrom0to1 (thresholdParameter.getValue());
    fader.setValue (value, juce::dontSendNotification);
}

void ThresholdAttachment::store()
{
    const double value = fader.getValue();
    const bool automatic = fader.isAuto (value);
    // A drag is one gesture on both parameters; a key step or a typed value is one undo step too.
    if (dragging)
    {
        if (automaticAttachment != nullptr)
            automaticAttachment->setValueAsPartOfGesture (automatic ? 1.0f : 0.0f);
        if (! automatic)
            thresholdAttachment->setValueAsPartOfGesture (static_cast<float> (value));
    }
    else
    {
        if (history != nullptr)
            history->beginTransaction();
        if (automaticAttachment != nullptr)
            automaticAttachment->setValueAsCompleteGesture (automatic ? 1.0f : 0.0f);
        if (! automatic)
            thresholdAttachment->setValueAsCompleteGesture (static_cast<float> (value));
        if (history != nullptr)
            history->endTransaction();
    }
    // The attachments don't call back for their own changes: a key step shows what was stored, such as the automatic
    // step at its top position. A mouse drag carries on from where it is.
    if (! fader.isMouseButtonDown())
        show();
}

//==============================================================================
struct SlideOutPanel::Dynamics
{
    Dynamics (double low, double high, const juce::String& firstName, const juce::String& secondName)
        : fader (low, high), first (tokens::knob::small, firstName), second (tokens::knob::small, secondName) {}

    ThresholdFader fader;
    Knob first, second;
    juce::Label firstLabel, secondLabel;
};

ThresholdFader& SlideOutPanel::threshold()
{
    jassert (hasThreshold());
    return dynamics->fader;
}

SlideOutPanel::SlideOutPanel (LabelledKnob& left, LabelledKnob& right, juce::Component* rightAction)
    : leftDial (&left), rightDial (&right), first (left.knob()), second (right.knob())
{
    addAndMakeVisible (left);
    addAndMakeVisible (right);
    setKnobIcon (rightAction);
}

SlideOutPanel::SlideOutPanel (double thresholdLowDb, double thresholdTopDb, const juce::String& firstKnobName,
                              const juce::String& firstText, const juce::String& secondKnobName, const juce::String& secondText)
    : dynamics (std::make_unique<Dynamics> (thresholdLowDb, thresholdTopDb, firstKnobName, secondKnobName)),
      first (dynamics->first), second (dynamics->second)
{
    addAndMakeVisible (threshold());
    const std::tuple<Knob*, juce::Label*, juce::String> knobLabels[] = { { &first, &dynamics->firstLabel, firstText },
                                                                         { &second, &dynamics->secondLabel, secondText } };
    for (const auto& [knob, label, text] : knobLabels)
    {
        knob->setLook (Knob::Look::refined);
        knob->setLabel (label); // its Knob Readout covers it
        label->setText (text, juce::dontSendNotification);
        label->setFont (font (tokens::size::fs1));
        label->setColour (juce::Label::textColourId, colour::refinedLabel);
        label->setJustificationType (juce::Justification::centredTop);
        label->setBorderSize ({});
        // The knob is titled with its parameter's name, so a screen reader doesn't stop at the label too.
        label->setAccessible (false);
        label->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (*label);
        knob->setBipolar (true);
        addAndMakeVisible (*knob);
    }
    putInOrder();
    setSize (slideOut::width, slideOut::height);
}

void SlideOutPanel::setIcons (juce::Component* left, juce::Component* right)
{
    if (! hasThreshold()) { jassertfalse; return; }
    for (auto* old : { leftIcon, rightIcon })
        if (old != nullptr && old != left && old != right)
            removeChildComponent (old);
    leftIcon = left;
    rightIcon = right;
    for (auto* icon : { leftIcon, rightIcon })
        if (icon != nullptr)
            addAndMakeVisible (*icon);
    putInOrder();
    setSize (idealWidth(), idealHeight());
    resized();
}

void SlideOutPanel::setMiddle (juce::Component* control)
{
    if (! hasThreshold()) { jassertfalse; return; }
    if (middle != nullptr && middle != control)
        removeChildComponent (middle);
    middle = control;
    if (middle != nullptr)
        addAndMakeVisible (*middle);
    putInOrder();
    setSize (idealWidth(), idealHeight());
    resized();
}

void SlideOutPanel::setLower (juce::Component* control)
{
    if (! hasThreshold()) { jassertfalse; return; }
    if (lower != nullptr && lower != control)
        removeChildComponent (lower);
    lower = control;
    if (lower != nullptr)
        addChildComponent (lower);
    setKnobs (shown);
}

void SlideOutPanel::setAccentColour (juce::Colour colour)
{
    first.setArcColour (colour);
    second.setArcColour (colour);
}

void SlideOutPanel::setKnobs (Knobs knobs)
{
    if (! hasThreshold()) { jassertfalse; return; }
    shown = knobs;
    const bool two = shown == Knobs::two;
    first.setDiameter (two ? tokens::knob::small : 40.0f);
    if (lower) lower->setVisible (! two);
    second.setVisible (two);
    dynamics->secondLabel.setVisible (two);
    // Unused, it needs no help line (staple::controlsWithoutHelp passes it).
    setNeedsNoHelp (second, ! two);
    putInOrder();
    setSize (idealWidth(), idealHeight());
    resized();
}

void SlideOutPanel::addRing (juce::Component& r)
{
    if (! hasThreshold()) { jassertfalse; return; }
    if (ring != nullptr && ring != &r)
        removeChildComponent (ring);
    ring = &r;
    addAndMakeVisible (r);
    putInOrder();
    resized();
}

void SlideOutPanel::setKnobIcon (juce::Component* icon)
{
    if (knobIcon != nullptr && knobIcon != icon)
        removeChildComponent (knobIcon);
    knobIcon = icon;
    if (knobIcon != nullptr)
        addAndMakeVisible (*knobIcon);
    putInOrder();
    setSize (idealWidth(), idealHeight());
    resized();
}

void SlideOutPanel::addSecondRing (juce::Component& r, int middleRowHeight, int leftControlWidth)
{
    jassert (shown == Knobs::two);
    if (secondRing != nullptr && secondRing != &r) removeChildComponent (secondRing);
    secondRing = &r;
    middleHeight = middleRowHeight;
    leftWidth = leftControlWidth;
    addAndMakeVisible (r);
    putInOrder();
    setSize (idealWidth(), idealHeight());
    resized();
}

int SlideOutPanel::idealHeight() const
{
    if (leftDial)
        return std::max (slideOut::height, std::max (leftDial->idealHeight(), rightDial->idealHeight()) + 2 * slideOut::paddingY);
    return slideOut::height + (secondRing ? slideOut::gap + middleHeight : 0);
}

int SlideOutPanel::idealWidth() const
{
    if (leftDial)
    {
        namespace refined = tokens::knob::refined;
        const auto caption = font (refined::labelSize, Weight::bold).withExtraKerningFactor (refined::labelTracking);
        const int longest = std::max (textWidth (caption, leftDial->labelText().toUpperCase()),
                                      textWidth (caption, rightDial->labelText().toUpperCase()));
        const int column = std::max ({ slideOut::columnWidth, first.getIdealSize(), second.getIdealSize(), longest + slideOut::gap });
        return 2 * (slideOut::paddingX + column);
    }
    if (secondRing)
        return slideOut::width - slideOut::columnWidth + std::max (2 * ringColumn, leftWidth + slideOut::iconGap + slideOut::icon);
    // A single switch shares the selector row. Keep the full selector width.
    if (shown == Knobs::two)
        return slideOut::width + (middle && ! leftIcon && rightIcon ? slideOut::iconGap + slideOut::icon : 0);
    // A lone ring with a threshold fader (Gate1) needs no empty action column.
    const int actions = (leftIcon || rightIcon || middle || lower) ? slideOut::columnWidth + slideOut::gap : 0;
    return slideOut::width - slideOut::columnWidth + actions + ringColumn;
}

void SlideOutPanel::putInOrder()
{
    int order = 0;
    if (leftDial)
    {
        leftDial->setExplicitFocusOrder (++order);
        rightDial->setExplicitFocusOrder (++order);
        if (secondRing) secondRing->setExplicitFocusOrder (++order);
        if (knobIcon) knobIcon->setExplicitFocusOrder (++order);
        return;
    }
    juce::Component* secondShown = shown == Knobs::two ? &second : nullptr;
    for (juce::Component* control : std::initializer_list<juce::Component*> { &threshold(), leftIcon, rightIcon, middle, secondShown ? nullptr : lower, knobIcon, &first, ring, secondShown, secondRing })
        if (control != nullptr)
            control->setExplicitFocusOrder (++order);
}

void SlideOutPanel::paint (juce::Graphics& g)
{
    const auto shape = juce::Rectangle<int> (idealWidth(), idealHeight()).toFloat();
    if (card)
    {
        // Opaque over the display, with a hairline round it.
        g.setColour (staple::LookAndFeel::surface (*this, colour::menu));
        g.fillRoundedRectangle (shape, tokens::size::r3);
        g.setColour (colour::line2);
        g.drawRoundedRectangle (shape.reduced (0.5f), tokens::size::r3, 1.0f);
    }
    g.setColour (staple::LookAndFeel::surface (*this, colour::surface1));
    g.fillRoundedRectangle (shape, tokens::size::r3);
}

juce::Component* SlideOutPanel::firstEditableControl()
{
    if (hasThreshold() && threshold().isEnabled()) return &threshold();
    if (first.isEnabled() && first.isVisible()) return &first;
    if (second.isEnabled() && second.isVisible()) return &second;
    return nullptr;
}

void SlideOutPanel::showAsCard (juce::Component& above, juce::Rectangle<int> within, juce::Component* toggle)
{
    auto* parent = getParentComponent();
    jassert (parent != nullptr);
    if (parent == nullptr)
        return;
    // Keyboard and accessibility actions can open a sibling without a mouse press.
    if (! card)
        for (auto* child : parent->getChildren())
            if (auto* other = dynamic_cast<SlideOutPanel*> (child); other && other != this && other->isCard())
                other->hideCard();
    const auto anchor = parent->getLocalArea (&above, above.getLocalBounds());
    const auto bounds = juce::Rectangle<int> (idealWidth(), idealHeight())
                            .withCentre ({ anchor.getCentreX(), anchor.getY() - slideOut::cardGap - idealHeight() / 2 })
                            .constrainedWithin (within);
    opener = toggle;
    const bool wasCard = card;
    card = true;
    setBounds (bounds);
    setVisible (true);
    toFront (false);
    repaint();
    if (! wasCard)
        listen (true);
}

SlideOutPanel::~SlideOutPanel()
{
    if (card)
        listen (false);
}

void SlideOutPanel::hideCard()
{
    if (! card)
        return;
    hadFocus = hasKeyboardFocus (true);
    card = false;
    listen (false);
    setVisible (false);
    if (onCardClosed != nullptr)
        onCardClosed();
}

void SlideOutPanel::listen (bool on)
{
    if (on)
    {
        juce::Desktop::getInstance().addGlobalMouseListener (&watch);
        keysFrom = getTopLevelComponent();
        if (keysFrom != nullptr)
            keysFrom->addKeyListener (&watch);
    }
    else
    {
        juce::Desktop::getInstance().removeGlobalMouseListener (&watch);
        if (keysFrom != nullptr)
            keysFrom->removeKeyListener (&watch);
        keysFrom = nullptr;
    }
}

void SlideOutPanel::parentHierarchyChanged()
{
    // A card taken out of its window closes, leaving nothing listening.
    if (card && getTopLevelComponent() != keysFrom.getComponent())
        hideCard();
}

void SlideOutPanel::pressWhileCard (const juce::MouseEvent& e)
{
    // The global listener's events: inside the card, or on anything over it (its menus), it stays.
    if (! card || e.eventComponent == nullptr)
        return;
    if (e.eventComponent == this || isParentOf (e.eventComponent))
        return;
    // The opener toggles it itself.
    if (opener != nullptr && (e.eventComponent == opener.getComponent() || opener->isParentOf (e.eventComponent)))
        return;
    if (getScreenBounds().contains (e.getScreenPosition()))
        return;
    // A press on a floating window (a menu the card opened) leaves it open.
    if (e.eventComponent->getTopLevelComponent() != getTopLevelComponent())
        return;
    hideCard();
}

bool SlideOutPanel::keyWhileCard (const juce::KeyPress& key)
{
    if (card && key == juce::KeyPress::escapeKey)
    {
        hideCard();
        return true;
    }
    return false;
}

void SlideOutPanel::resized()
{
    // Laid out at the panel's full width; while it slides open or closed its own bounds clip it.
    auto area = juce::Rectangle<int> (idealWidth(), idealHeight()).reduced (slideOut::paddingX, slideOut::paddingY);
    if (leftDial)
    {
        // Align captions and keep the faces full size while the parent clips the reveal.
        auto leftColumn = area.removeFromLeft (area.getWidth() / 2);
        if (secondRing)
        {
            const int labelY = area.getBottom() - LabelledKnob::labelHeight;
            const int centreY = labelY - LabelledKnob::gap - std::max (first.getIdealSize(), second.getIdealSize()) / 2;
            leftDial->alignInColumn (leftColumn, centreY, labelY);
            rightDial->alignInColumn (area, centreY, labelY);
            secondRing->setBounds (getLocalArea (&second, second.getLocalBounds()));
        }
        else
        {
            leftDial->setBounds (leftColumn.removeFromBottom (leftDial->idealHeight()));
            rightDial->setBounds (area.removeFromBottom (rightDial->idealHeight()));
        }
        if (knobIcon)
            knobIcon->setBounds (Wheel::cornerBounds (second, *this, Wheel::Corner::upperRight));
        return;
    }
    auto& firstLabel = dynamics->firstLabel;
    auto& secondLabel = dynamics->secondLabel;
    threshold().setBounds (area.removeFromLeft (slideOut::faderWidth).withSizeKeepingCentre (slideOut::faderWidth, slideOut::faderTrack));
    area.removeFromLeft (slideOut::gap);
    const int actions = shown == Knobs::oneWithRing ? area.getWidth() - ringColumn : slideOut::columnWidth;
    auto column = area.removeFromLeft (shown == Knobs::two ? area.getWidth() : std::min (actions, slideOut::columnWidth));
    const int knob = static_cast<int> (tokens::knob::small);

    if (shown == Knobs::oneWithRing)
    {
        // Centre the occupied rows together. A readout (e.g. Duck) gets its own row,
        // so it never depends on hand-positioned bounds in the editor.
        const int icons = (leftIcon ? 1 : 0) + (rightIcon ? 1 : 0);
        const int gap = slideOut::iconGap * 2;
        const int rows = (icons ? 1 : 0) + (middle ? 1 : 0) + (lower ? 1 : 0);
        const int stack = (icons ? slideOut::icon : 0) + (middle ? slideOut::buttonHeight : 0)
                        + (lower ? slideOut::icon : 0) + std::max (0, rows - 1) * gap;
        column = column.withSizeKeepingCentre (column.getWidth(), stack);
        if (icons)
        {
            auto toggles = column.removeFromTop (slideOut::icon).withSizeKeepingCentre (
                icons * slideOut::icon + (icons - 1) * gap, slideOut::icon);
            if (leftIcon) leftIcon->setBounds (toggles.removeFromLeft (slideOut::icon));
            if (rightIcon) rightIcon->setBounds (toggles.removeFromRight (slideOut::icon));
            column.removeFromTop (gap);
        }
        if (middle) middle->setBounds (column.removeFromTop (slideOut::buttonHeight));
        if (lower) lower->setBounds (column.removeFromBottom (slideOut::icon));
        if (actions > 0) area.removeFromLeft (slideOut::gap);
        auto ringArea = area.removeFromLeft (ringColumn);
        const int reach = juce::roundToInt (first.getFaceRadius()) + juce::roundToInt (ParameterRing::offset + ParameterRing::lane);
        const juce::Point<int> centre { ringArea.getCentreX(), ringArea.getCentreY() - (slideOut::knobLabelGap + slideOut::knobLabelHeight) / 2 };
        const int side = first.getIdealSize();
        first.setBounds (juce::Rectangle<int> (side, side).withCentre (centre));
        if (knobIcon != nullptr)
            knobIcon->setBounds (Wheel::cornerBounds (first, *this, Wheel::Corner::upperRight, static_cast<float> (reach))
                                     .constrainedWithin (getLocalBounds().reduced (2)));
        firstLabel.setBounds (ringArea.getX(), centre.y + reach + slideOut::knobLabelGap, ringArea.getWidth(), slideOut::knobLabelHeight);
        if (ring != nullptr)
            ring->setBounds (first.getBounds());
        return;
    }

    if (secondRing || column.getWidth() > slideOut::columnWidth)
    {
        auto top = column.removeFromTop (slideOut::buttonHeight);
        if (rightIcon) rightIcon->setBounds (top.removeFromRight (slideOut::icon).withSizeKeepingCentre (slideOut::icon, slideOut::icon));
        if (leftIcon) leftIcon->setBounds (top.removeFromLeft (leftWidth));
        if (middle)
        {
            if (secondRing)
            {
                column.removeFromTop (slideOut::iconGap);
                middle->setBounds (column.removeFromTop (middleHeight));
            }
            else
                middle->setBounds (top.removeFromLeft (slideOut::columnWidth));
        }
        // Group the captions with the faces, including the outer lane on Release.
        const int lane = secondRing ? juce::roundToInt (ParameterRing::offset + ParameterRing::lane) : 0;
        const int group = knob + 2 * lane + slideOut::knobLabelGap + slideOut::knobLabelHeight;
        column = column.withSizeKeepingCentre (column.getWidth(), group);
        auto labels = column.removeFromBottom (slideOut::knobLabelHeight);
        firstLabel.setBounds (labels.removeFromLeft (labels.getWidth() / 2));
        secondLabel.setBounds (labels);
        const int centre = column.getCentreY();
        first.setBounds (juce::Rectangle<int> (first.getIdealSize(), first.getIdealSize()).withCentre ({ firstLabel.getBounds().getCentreX(), centre }));
        second.setBounds (juce::Rectangle<int> (second.getIdealSize(), second.getIdealSize()).withCentre ({ secondLabel.getBounds().getCentreX(), centre }));
        if (secondRing) secondRing->setBounds (second.getBounds());
        if (ring) ring->setBounds (first.getBounds());
        return;
    }

    // The column, top to bottom with the space between: the icons at its right, the control under them, and the two
    // knobs with their labels.
    const int icon = slideOut::icon;
    const int knobRow = knob + slideOut::knobLabelGap + slideOut::knobLabelHeight;
    const int spare = (column.getHeight() - icon - slideOut::buttonHeight - knobRow) / 2;
    auto toggles = column.removeFromTop (icon);
    if (rightIcon != nullptr)
        rightIcon->setBounds (toggles.removeFromRight (icon));
    toggles.removeFromRight (slideOut::iconGap);
    if (leftIcon != nullptr)
        leftIcon->setBounds (toggles.removeFromRight (icon));
    column.removeFromTop (spare);
    const auto middleRow = column.removeFromTop (slideOut::buttonHeight);
    if (middle != nullptr)
        middle->setBounds (middleRow);
    auto knobs = column.removeFromBottom (knobRow).withSizeKeepingCentre (2 * knob + slideOut::knobGap, knobRow);
    const std::pair<Knob*, juce::Label*> columns[] = { { &first, &firstLabel }, { &second, &secondLabel } };
    for (auto [k, label] : columns)
    {
        auto place = knobs.removeFromLeft (knob);
        knobs.removeFromLeft (slideOut::knobGap);
        const int side = k->getIdealSize();
        k->setBounds (juce::Rectangle<int> (side, side).withCentre ({ place.getCentreX(), place.getY() + knob / 2 }));
        // Give captions such as Release the full column without moving the face.
        label->setBounds (place.withTop (place.getY() + knob + slideOut::knobLabelGap)
                               .withSizeKeepingCentre (slideOut::columnWidth / 2, slideOut::knobLabelHeight));
    }
    if (ring != nullptr)
        ring->setBounds (first.getBounds());
}

} // namespace staple
