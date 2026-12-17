#pragma once

// Global Bypass, adapted from eq1.

#include "staple/controls/IconButton.h"
#include "staple/controls/Tween.h"
#include "staple/Tokens.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace plugkit::ui
{

// The header keeps the power button at the right edge. Its status fades in to the left.
class HeaderBypass final : public juce::Component
{
public:
    HeaderBypass (juce::AudioProcessorValueTreeState& state, const juce::String& globalBypassId);
    ~HeaderBypass() override;

    // The button's side, the footer's control height.
    static constexpr int buttonSize = staple::tokens::footer::itemHeight;

    int getIdealWidth() const;
    bool isBypassedLabelShown() const { return labelShown; }
    staple::IconButton& button() { return power; }

    // Request layout when the status changes.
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
