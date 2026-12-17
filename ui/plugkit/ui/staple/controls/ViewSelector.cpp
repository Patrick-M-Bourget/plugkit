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

void ViewSelector::setChoices (const juce::StringArray& names)
{
    choices = names;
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
    for (int i = 0; i < choices.size(); ++i)
        menu.addItem (i + 1, choices[i], true, i == current);
    menuOpen = true;
    repaint();
    juce::Component::SafePointer<ViewSelector> safe (this);
    const auto box = boxArea().toNearestInt();
    menu.showMenuAsync (juce::PopupMenu::Options()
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
