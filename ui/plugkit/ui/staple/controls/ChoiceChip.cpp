// Moved from comp1's plugin/ChoiceChip.cpp (comp1 at fb13add), in namespace staple.

#include "ChoiceChip.h"

#include "../../ShowMenu.h"
#include "../Accessibility.h"
#include "../LookAndFeel.h"

#include <algorithm>
#include <utility>

namespace staple
{

int choiceOf (const juce::RangedAudioParameter& parameter) { return juce::roundToInt (parameter.convertFrom0to1 (parameter.getValue())); }

ChoiceChip::ChoiceChip (juce::RangedAudioParameter& p, plugkit::ui::EditHistory& h, Config c)
    : TextChip ({}, c.look), plugkit::ui::EditorTick::Client (static_cast<juce::Component&> (*this)), history (&h),
      choices (p.getAllValueStrings()), config (std::move (c))
{
    if (! config.shown)
        config.shown = [&p] { return choiceOf (p); };
    if (! config.choose)
        config.choose = [&p] (int choice) {
            p.beginChangeGesture();
            p.setValueNotifyingHost (p.convertTo0to1 (static_cast<float> (choice)));
            p.endChangeGesture();
        };
    initialise (p.getName (100));
}

ChoiceChip::ChoiceChip (const juce::String& title, juce::StringArray names, std::function<int()> read,
                        std::function<void (int)> write, plugkit::ui::EditHistory* h, float fontSize)
    : TextChip ({}, Look::filled, fontSize), plugkit::ui::EditorTick::Client (static_cast<juce::Component&> (*this)),
      history (h), choices (std::move (names))
{
    config.shown = std::move (read);
    config.choose = [this, setChoice = std::move (write)] (int index) {
        if (juce::isPositiveAndBelow (index, choices.size()))
            setChoice (index);
    };
    setTextIsValue (true);
    initialise (title);
}

void ChoiceChip::initialise (const juce::String& title)
{
    setName (title);
    setTitle (title);
    setTooltip (title);
    setChevron (true);
    onClick = [this] {
        plugkit::ui::showChoiceMenu (menu(), *this, juce::PopupMenu::Options().withTargetComponent (this));
    };
    show();
}

ChoiceChip::~ChoiceChip() { endStep(); }

std::vector<int> ChoiceChip::offered() const
{
    if (config.offered != nullptr)
        return config.offered();
    std::vector<int> all (static_cast<size_t> (choices.size()));
    for (int i = 0; i < choices.size(); ++i)
        all[static_cast<size_t> (i)] = i;
    return all;
}

int ChoiceChip::shownChoice() const { return config.shown(); }

juce::String ChoiceChip::textOf (int choice) const { return config.text != nullptr ? config.text (choice) : choices[choice]; }

juce::String ChoiceChip::itemOf (int choice) const { return config.item != nullptr ? config.item (choice) : choices[choice]; }

std::unique_ptr<juce::AccessibilityHandler> ChoiceChip::createAccessibilityHandler()
{
    return accessibility::handler (*this, juce::AccessibilityRole::button, [this] { return itemOf (shownChoice()); }, [this] { triggerClick(); });
}

juce::PopupMenu ChoiceChip::menu()
{
    juce::PopupMenu popup;
    const int shown = shownChoice();
    for (const int choice : offered())
        popup.addItem (itemOf (choice), true, choice == shown, [safe = juce::Component::SafePointer<ChoiceChip> (this), choice] { if (safe) safe->pick (choice); });
    return popup;
}

void ChoiceChip::pick (int choice)
{
    config.choose (choice);
    show();
}

bool ChoiceChip::keyPressed (const juce::KeyPress& key)
{
    const int code = key.getKeyCode();
    const int direction = code == juce::KeyPress::downKey ? 1 : code == juce::KeyPress::upKey ? -1 : 0;
    if (direction == 0 || ! config.steps || key.getModifiers().isAnyModifierKeyDown() || ! isEnabled())
        return TextChip::keyPressed (key);
    LookAndFeel::keyUsed (*this);
    const auto choicesOffered = offered();
    const auto at = std::find (choicesOffered.begin(), choicesOffered.end(), shownChoice());
    const auto index = (at == choicesOffered.end() ? 0 : static_cast<int> (at - choicesOffered.begin())) + direction;
    if (index >= 0 && index < static_cast<int> (choicesOffered.size()))
    {
        if (history && ! std::exchange (stepping, true))
            history->beginTransaction();
        pick (choicesOffered[static_cast<size_t> (index)]);
    }
    return true;
}

bool ChoiceChip::keyStateChanged (bool isKeyDown)
{
    if (! isKeyDown)
        endStep();
    return TextChip::keyStateChanged (isKeyDown);
}

void ChoiceChip::focusLost (FocusChangeType cause)
{
    endStep();
    TextChip::focusLost (cause);
}

void ChoiceChip::endStep()
{
    if (std::exchange (stepping, false))
        history->endTransaction();
}

int ChoiceChip::widestIdealWidth() const
{
    juce::StringArray texts;
    for (int choice = 0; choice < choices.size(); ++choice)
        texts.add (textOf (choice));
    return widestIdealWidth (texts);
}

void ChoiceChip::show()
{
    const auto text = textOf (shownChoice());
    if (getButtonText() != text)
    {
        setButtonText (text);
        if (isShowing())
            if (auto* handler = getAccessibilityHandler())
                handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
    }
    const bool available = config.available == nullptr || config.available();
    if (isEnabled() != available)
        setEnabled (available);
}

} // namespace staple
