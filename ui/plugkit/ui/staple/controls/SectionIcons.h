#pragma once

// New in plugkit (plugkit#346), lifted from eq1's dynamics icons over a dynamic Band's Gain (eq1's plugin/BandPanel.cpp,
// eq1 at 5c69ae8): one version for any small knob that heads a section (reverb1's Mix heading Duck & Gate).

#include "../../EditorTick.h"
#include "IconButton.h"
#include "SlideOutPanel.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>

namespace staple
{

// A section's three icons in a row over the knob that heads it, as eq1's over a dynamic Band's Gain: X clears the
// section (onClear), power bypasses it (an off-look toggle on a bool parameter, attachBypass), and » opens and closes
// it, turning to show it open. They fade in while isOn() holds (the section does something: reverb1's Duck above 0 or
// its Gate on) or the section is open, and hide when neither does, checked on the editor's tick. Without isOn they
// always show.
//
// With setCard, » opens a SlideOutPanel as a card over a component (the row itself, so the card sits over the icons and
// the knob under them: SlideOutPanel::showAsCard), kept inside within(); a press on the row leaves it open;
// Escape, a click outside it, » again, or a clear that leaves the section off closes it. Opened from the keyboard, the
// focus moves into the card, and back to » as it closes. Tab's order: X, power, », as they read; the caller puts the
// row before the knob.
class SectionIcons final : public juce::Component, private plugkit::ui::EditorTick::Client
{
public:
    // name: the section's, for the icons' titles ("Clear Duck & Gate", "Duck & Gate Bypass", "Show Duck & Gate").
    explicit SectionIcons (const juce::String& name);
    ~SectionIcons() override;

    IconButton& clearButton() { return clear; }
    IconButton& powerButton() { return power; }
    IconButton& openButton() { return open; }

    // Whether the section does something; the icons show while it does (or the section is open).
    std::function<bool()> isOn;
    // X: the caller puts the section's settings back.
    std::function<void()> onClear;
    // » opened or closed the section (without a card, the caller shows it).
    std::function<void (bool open)> onOpenChange;

    // Power as the section's bypass: on (Off look, in stateOff) while the parameter is on.
    void attachBypass (juce::RangedAudioParameter& bypass);
    // » opens panel as a card over above (usually this row), inside within() (in the panel's parent's coordinates).
    void setCard (SlideOutPanel& panel, juce::Component& above, std::function<juce::Rectangle<int>()> within);

    bool isOpen() const { return opened; }
    void setOpen (bool open);
    // Shows or hides the row as isOn and the section say: what the tick does.
    void refresh();

    // The row's width: three icons and two gaps.
    static int idealWidth();
    static constexpr int height = tokens::sectionIcons::icon;

    void resized() override;

private:
    void tick (double) override { refresh(); }
    bool shouldShow() const;
    // »'s title, turn and colour for whether the section is open.
    void showOpen();

    juce::String section;
    IconButton clear, power, open;
    std::unique_ptr<juce::ButtonParameterAttachment> bypassAttachment;
    SlideOutPanel* card = nullptr;
    juce::Component::SafePointer<juce::Component> cardAbove;
    std::function<juce::Rectangle<int>()> cardWithin;
    bool opened = false;
};

} // namespace staple
