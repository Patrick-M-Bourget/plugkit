#pragma once

// New in plugkit (plugkit#374, after FabFilter Timeless 3's "379.1 | DELAY | 350.0"): a knob's name with a left and a
// right value beside it.

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>
#include <optional>

namespace staple
{

// A knob's name line with a value chip either side of the name, for a knob that sets a left and a right value at once
// (delay1's Time in Dual): the name centred as paintKnobName draws it, each side's value in a small chip (fill2, text2)
// left and right of it, following its parameter. A double-click on a chip types that side's value (Enter sets it as
// one gesture, Esc leaves it). A side without a parameter shows no chip; with neither it is the plain name.
//
// It goes on a knob's name line: a Wheel's (Wheel::setNameComponent), or a plugin's own.
class SplitReadout final : public juce::Component
{
public:
    using Reading = std::function<juce::String (double plain)>;
    // The plain value typed text sets, where the parameter's own getValueForText would read it wrong (a note value).
    using Parsing = std::function<std::optional<double> (const juce::String& text)>;

    explicit SplitReadout (const juce::String& name);
    ~SplitReadout() override;

    juce::String nameText() const { return name; }
    // A side's parameter, how its chip reads it, and how typed text sets it. nullptr clears the side.
    void setSide (bool leftSide, juce::RangedAudioParameter* parameter, Reading reading = {}, Parsing parsing = {});
    // The text a side's chip shows now (empty without a parameter).
    juce::String sideText (bool leftSide) const;
    // A side's chip, in its coordinates (empty without a parameter).
    juce::Rectangle<float> chipBounds (bool leftSide) const;
    // Types text into a side as Enter on its field does; false where it reads as nothing.
    bool typeInto (bool leftSide, const juce::String& text);
    bool isTyping() const { return field != nullptr; }

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    static constexpr float chipHeight = 15.0f, chipWidth = 44.0f, chipGap = 6.0f;

private:
    struct Side
    {
        juce::RangedAudioParameter* parameter = nullptr;
        Reading reading;
        Parsing parsing;
        std::unique_ptr<juce::ParameterAttachment> attachment;
    };
    Side& sideOf (bool leftSide) { return leftSide ? left : right; }
    const Side& sideOf (bool leftSide) const { return leftSide ? left : right; }
    float nameWidth() const;
    void openField (bool leftSide);

    juce::String name;
    Side left, right;
    std::unique_ptr<juce::TextEditor> field;
};

} // namespace staple
