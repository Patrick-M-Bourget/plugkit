#pragma once

// New in plugkit for limiter1's refined views (plugkit#395 and plugkit#396, after Pro-L 2's display speed and meter
// scale menus): a chip that picks one of a few named choices the editor keeps (not a parameter).

#include "../../EditorTick.h"
#include "TextChip.h"

#include <functional>

namespace staple
{

// A filled TextChip reading "<prefix><current choice>" ("Display: Fast", "-48 dB") with a chevron, whose menu offers
// the choices with the current one ticked. It follows the choice wherever it changes (a restored session) on the
// editor's tick, keeping its right edge as its width follows its text. A screen reader reads it as its title with the
// choice as its value. current reads the choice's index; pick sets it from the menu.
class MenuChip : public TextChip, private plugkit::ui::EditorTick::Client
{
public:
    MenuChip (const juce::String& title, juce::StringArray choices, std::function<int()> current, std::function<void (int)> pick,
              const juce::String& prefix = {});

    juce::String textFor (int index) const { return prefix + choices[index]; }
    const juce::StringArray& getChoices() const { return choices; }
    // The menu a click opens.
    juce::PopupMenu menu();
    // Picks a choice as its menu item does.
    void choose (int index);

    void clicked() override;

private:
    void tick (double) override { follow(); }
    void follow();

    juce::StringArray choices;
    std::function<int()> current;
    std::function<void (int)> pick;
    juce::String prefix;
};

} // namespace staple
