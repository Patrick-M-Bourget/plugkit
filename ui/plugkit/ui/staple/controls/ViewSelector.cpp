#include "ViewSelector.h"
#include "../LookAndFeel.h"

#include "../Fonts.h"
#include "../Icons.h"
#include "../Tokens.h"
#include "../Help.h"
#include "SectionTab.h"

namespace staple
{

namespace colour = tokens::colour;
namespace tab = tokens::tab;

ViewSelector::ViewSelector (const juce::String& title) : juce::Button (title)
{
    setTitle (title);
    setHasFocusOutline (true);
    setWantsKeyboardFocus (true);
    setTriggeredOnMouseDown (true);
}

namespace
{
class ViewArrow final : public juce::Button
{
public:
    ViewArrow (const juce::String& title, Icon symbol) : juce::Button (title), icon (symbol) { setTitle (title); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto tint = staple::LookAndFeel::accent (*this, colour::structureLit);
        const auto area = getLocalBounds().toFloat();
        if (over || down || hasKeyboardFocus (false))
        {
            g.setColour (tint.withAlpha (down ? 0.22f : 0.12f));
            g.fillRoundedRectangle (area.reduced (3), 5);
        }
        drawIcon (g, icon, area.withSizeKeepingCentre (13, 13),
                  tint.withMultipliedAlpha (isEnabled() ? 1.0f : tokens::motion::disabledAlpha));
    }
private:
    Icon icon;
};
}

void ViewSelector::step (int direction)
{
    const int count = choices.size();
    if (count > 1)
        pick ((current + direction + count) % count);
}

void ViewSelector::setNavigationEnabled (bool enabled)
{
    if (enabled == (previous != nullptr))
        return;
    if (enabled)
    {
        previous = std::make_unique<ViewArrow> ("Previous view", Icon::previous);
        next = std::make_unique<ViewArrow> ("Next view", Icon::next);
        previous->onClick = [this] { step (-1); };
        next->onClick = [this] { step (1); };
        addAndMakeVisible (*previous);
        addAndMakeVisible (*next);
    }
    else
    {
        previous.reset();
        next.reset();
    }
    resized();
    repaint();
}

void ViewSelector::resized()
{
    if (previous == nullptr)
        return;
    auto box = boxArea().toNearestInt();
    const bool show = box.getWidth() >= 184 && choices.size() > 1;
    previous->setVisible (show);
    next->setVisible (show);
    previous->setBounds (box.removeFromLeft (32));
    next->setBounds (box.removeFromRight (32));
}

void ViewSelector::setChoices (const juce::StringArray& names)
{
    choices = names;
    resized();
    current = juce::jlimit (0, std::max (0, choices.size() - 1), current);
    repaint();
}

void ViewSelector::setCurrent (int index)
{
    current = juce::jlimit (0, std::max (0, choices.size() - 1), index);
    updateHelp();
    if (auto* handler = getAccessibilityHandler())
        handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
    repaint();
}

void ViewSelector::pick (int index)
{
    if (index < 0 || index >= choices.size() || index == current)
        return;
    setCurrent (index);
    if (attachment != nullptr)
        attachment->setValueAsCompleteGesture (static_cast<float> (current));
    if (onChange != nullptr)
        onChange (current);
}

void ViewSelector::attach (juce::AudioParameterChoice& parameter, juce::UndoManager* undoManager)
{
    attachment.reset();
    setChoices (parameter.choices);
    attachment = std::make_unique<juce::ParameterAttachment> (
        parameter, [this] (float value) { setCurrent (juce::roundToInt (value)); }, undoManager);
    attachment->sendInitialUpdate();
}

void ViewSelector::setCaption (const juce::String& newCaption)
{
    caption = newCaption;
    resized();
    repaint();
}

void ViewSelector::setChoiceHelp (const juce::StringArray& lines)
{
    choiceHelp = lines;
    updateHelp();
}

void ViewSelector::updateHelp()
{
    if (choiceHelp.isEmpty())
        return;
    const auto line = choiceHelp[current];
    setHelp (*this, line.isEmpty() ? getTitle() : getTitle() + ": " + line, getTitle());
}

int ViewSelector::idealHeight() const
{
    return static_cast<int> (tab::selectorHeight) + (caption.isEmpty() ? 0 : captionHeight);
}

juce::Rectangle<float> ViewSelector::boxArea() const
{
    auto area = getLocalBounds().toFloat();
    if (caption.isNotEmpty())
        area.removeFromTop (static_cast<float> (captionHeight));
    return area.withSizeKeepingCentre (area.getWidth(), std::min (area.getHeight(), tab::selectorHeight));
}

void ViewSelector::showMenu()
{
    if (choices.isEmpty())
        return;
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    for (int i = 0; i < choices.size(); ++i)
        menu.addItem (i + 1, choices[i], true, i == current);
    menuOpen = true;
    repaint();
    juce::Component::SafePointer<ViewSelector> safe (this);
    const auto box = boxArea().toNearestInt();
    menu.showMenuAsync (juce::PopupMenu::Options()
                            .withTargetComponent (this)
                            .withDeletionCheck (*this)
                            .withInitiallySelectedItem (current + 1)
                            .withTargetScreenArea (localAreaToGlobal (box))
                            .withMinimumWidth (tab::menuWidth)
                            .withMaximumNumColumns (1),
                        [safe] (int result) {
                            if (safe == nullptr)
                                return;
                            safe->menuOpen = false;
                            safe->repaint();
                            if (result > 0)
                                safe->pick (result - 1);
                        });
}

bool ViewSelector::keyPressed (const juce::KeyPress& key)
{
    if (previous != nullptr && (key == juce::KeyPress::leftKey || key == juce::KeyPress::rightKey))
    {
        step (key == juce::KeyPress::leftKey ? -1 : 1);
        return true;
    }
    if (key == juce::KeyPress::spaceKey || key == juce::KeyPress::returnKey)
    {
        showMenu();
        return true;
    }
    return juce::Button::keyPressed (key);
}

void ViewSelector::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const bool lit = highlighted || down || menuOpen;
    const auto box = boxArea();
    if (caption.isNotEmpty())
    {
        namespace refined = tokens::knob::refined;
        g.setFont (font (tokens::size::fs1, Weight::bold).withExtraKerningFactor (refined::labelTracking));
        g.setColour (colour::text3);
        g.drawText (caption.toUpperCase(), getLocalBounds().toFloat().withHeight (static_cast<float> (captionHeight)),
                    juce::Justification::centred, false);
    }
    if (previous != nullptr || staple::LookAndFeel::usesRefinedSurfaces (*this))
    {
        const auto tint = staple::LookAndFeel::accent (*this, colour::structureLit);
        const auto base = staple::LookAndFeel::surface (*this, colour::refinedFaceMid);
        const auto frame = box.reduced (0.5f);
        g.setColour (base.interpolatedWith (tint, lit ? 0.12f : 0.0f));
        g.fillRoundedRectangle (frame, tab::selectorRadius);
        g.setColour (tint.withAlpha (lit ? 0.85f : 0.38f));
        g.drawRoundedRectangle (frame, tab::selectorRadius, 1);
        auto centre = box;
        if (previous != nullptr && previous->isVisible())
        {
            centre.reduce (32, 0);
            g.setColour (tint.withAlpha (0.23f));
            for (float x : { centre.getX(), centre.getRight() })
                g.drawVerticalLine (juce::roundToInt (x), centre.getY() + 6, centre.getBottom() - 6);
        }
        auto label = centre.reduced (10, 0);
        const auto arrow = label.removeFromRight (14).withSizeKeepingCentre (11, 11);
        g.setColour (isEnabled() ? colour::text1 : colour::text3);
        g.setFont (font (staple::tokens::size::selectorValue, Weight::semiBold));
        g.drawText (currentName(), label.withTrimmedRight (4), juce::Justification::centredLeft, true);
        drawIcon (g, menuOpen ? Icon::chevronUp : Icon::dropdown, arrow, tint.withMultipliedAlpha (isEnabled() ? 1.0f : tokens::motion::disabledAlpha));
        return;
    }
    if (lit)
    {
        g.setColour (colour::fill2);
        g.fillRoundedRectangle (box, tab::selectorRadius);
    }
    paintTabUnderline (g, box.withTrimmedBottom (-1.0f), lit ? 1.0f : tab::selectorRestGlow, staple::LookAndFeel::accent (*this, colour::structureLit));
    const auto ink = lit ? colour::text1 : colour::text2;
    g.setColour (ink);
    g.setFont (font (tokens::size::fs4, Weight::semiBold));
    g.drawText (currentName(), box.reduced (26.0f, 0.0f), juce::Justification::centred, false);
    // The chevron, pinned 10 px in from the right, turned up while open.
    const auto chevron = juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ box.getRight() - 16.0f, box.getCentreY() });
    juce::Graphics::ScopedSaveState state (g);
    if (menuOpen)
        g.addTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::pi, chevron.getCentreX(), chevron.getCentreY()));
    drawIcon (g, Icon::dropdown, chevron, ink);
}

std::unique_ptr<juce::AccessibilityHandler> ViewSelector::createAccessibilityHandler()
{
    // A combo box: its title, and the current choice as its value.
    struct Value final : juce::AccessibilityTextValueInterface
    {
        explicit Value (ViewSelector& s) : selector (s) {}
        bool isReadOnly() const override { return true; }
        juce::String getCurrentValueAsString() const override { return selector.currentName(); }
        void setValueAsString (const juce::String&) override {}
        ViewSelector& selector;
    };
    return std::make_unique<juce::AccessibilityHandler> (
        *this, juce::AccessibilityRole::comboBox,
        juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { showMenu(); }),
        juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

} // namespace staple
