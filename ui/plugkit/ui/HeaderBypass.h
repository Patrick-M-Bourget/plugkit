#pragma once

// Global Bypass, adapted from eq1.

#include "staple/controls/IconButton.h"
#include "staple/Tokens.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace plugkit::ui
{

// The header keeps the power button at the right edge.
class HeaderBypass final : public juce::Component
{
public:
    HeaderBypass (juce::AudioProcessorValueTreeState& state, const juce::String& globalBypassId);

    // The button's side, the footer's control height.
    static constexpr int buttonSize = staple::tokens::footer::itemHeight;

    bool isBypassed() const { return power.getToggleState(); }
    staple::IconButton& button() { return power; }

    void resized() override;

private:
    staple::IconButton power { "Global Bypass", staple::Icon::power };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

} // namespace plugkit::ui
