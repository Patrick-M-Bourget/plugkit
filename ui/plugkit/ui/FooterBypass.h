#pragma once

// New in plugkit, lifted from eq1's plugin/FooterBar.cpp (eq1 at 87399bc): its Global Bypass button and the
// "Bypassed" label that fades in beside it, as one footer piece every plugin's footer starts with; listed in eq1#231.

#include "staple/controls/IconButton.h"
#include "staple/controls/Tween.h"
#include "staple/Tokens.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace plugkit::ui
{

// The footer's Global Bypass: the power button at the footer's far left, attached to the Global Bypass parameter,
// in its Off look while on, with "Bypassed" in stateOff fading in beside it over dur2 while Global Bypass is on.
// Its width (getIdealWidth) is the button's alone, or the button and the label while the label shows: a footer lays
// it out first and its other pieces gap px after it, and lays out again on onChange.
class FooterBypass final : public juce::Component
{
public:
    FooterBypass (juce::AudioProcessorValueTreeState& state, const juce::String& globalBypassId);
    ~FooterBypass() override;

    // The button's side, the footer's control height.
    static constexpr int buttonSize = staple::tokens::footer::itemHeight;
    // The space a footer leaves after it, before its next piece.
    static constexpr int gap = staple::tokens::footer::gap;

    int getIdealWidth() const;
    bool isBypassedLabelShown() const { return labelShown; }
    staple::IconButton& button() { return power; }

    // After Global Bypass switches, once the label shows or hides: the footer lays itself out again and marks its
    // readouts not applied.
    std::function<void (bool on)> onChange;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void show();

    staple::IconButton power { "Global Bypass", staple::Icon::power };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    bool labelShown = false;
    staple::Tween labelFade;
};

} // namespace plugkit::ui
