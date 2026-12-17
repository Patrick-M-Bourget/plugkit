#pragma once

// New in plugkit for the refined look (after FabFilter Pro-R 2's Modern and Auto Gate tabs, 2026-12-14): reverb1's Sync
// over Pre-delay and its Duck & Gate over Mix.

#include "../Tokens.h"
#include "IconButton.h"
#include "SlideOutPanel.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>

namespace staple
{

// The curved underline under a section tab or the view selector: along the bottom of pill, curving up into its corners,
// in colour::structureLit with a soft glow, at alpha.
void paintTabUnderline (juce::Graphics& g, juce::Rectangle<float> pill, float alpha, juce::Colour light = tokens::colour::structureLit);

// A small tab over a group of knobs on a refined strip: a dark pill with a curved underline that lights while the tab is
// on, open or hovered. Its face is a label or an icon. As a toggle (setToggle) a click on the face turns a bool
// parameter on and off, the face lit in curveMain while on (reverb1's Sync, a music note over Pre-delay). As a section
// (setOpener) it has a » that turns as it opens, and a click on the face opens it too (reverb1's Duck & Gate over Mix,
// opening its card); setPower adds a power icon at its left for the section's bypass. Tab reaches power, the face, then
// ». isOn lights it while the section does something.
class SectionTab final : public juce::Component
{
public:
    // name: the section's, for titles ("Sync", "Duck & Gate").
    explicit SectionTab (const juce::String& name);
    ~SectionTab() override;

    // Its face: the name as a label (the default), or an icon.
    void setIcon (std::optional<Icon> icon);
    // A click on the face toggles parameter (a bool), the face lit while it is on.
    void setToggle (juce::RangedAudioParameter& parameter);
    // A power icon at the left on bypass: on (Off look) while the parameter is on.
    void setPower (juce::RangedAudioParameter& bypass);
    // A » at the right; it and the face open and close the section, onOpenChange told.
    void setOpener (std::function<void (bool open)> onOpenChange);
    // Opening shows panel as a card over above, inside within() (SlideOutPanel::showAsCard), as SectionIcons::setCard
    // does: Escape, a click outside it, or the tab again closes it; opened from the keyboard, focus moves into it and
    // comes back to the tab as it closes. Call after setOpener.
    void setCard (SlideOutPanel& panel, juce::Component& above, std::function<juce::Rectangle<int>()> within);
    bool isOpen() const { return opened; }
    void setOpen (bool open);
    // Whether the section does something: its underline lit while it does.
    std::function<bool()> isOn;

    juce::Button& face();
    IconButton* powerButton() { return power.get(); }
    IconButton* openButton() { return chevron.get(); }

    // Whether its underline is lit: on, open, isOn or hovered.
    bool isLit() const;
    int idealWidth() const;
    // The pill and the underline under it.
    static int idealHeight();

    void resized() override;
    void paint (juce::Graphics& g) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    class Face;
    void showOpen();

    juce::String section;
    std::unique_ptr<Face> faceButton;
    std::unique_ptr<IconButton> power, chevron;
    std::unique_ptr<juce::ButtonParameterAttachment> toggleAttachment, powerAttachment;
    std::function<void (bool)> openChanged;
    SlideOutPanel* card = nullptr;
    juce::Component::SafePointer<juce::Component> cardAbove;
    std::function<juce::Rectangle<int>()> cardWithin;
    bool opened = false;
};

} // namespace staple
