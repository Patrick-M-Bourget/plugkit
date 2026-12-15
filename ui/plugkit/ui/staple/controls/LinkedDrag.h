#pragma once

// New in plugkit for limiter1 (plugkit#397, after Pro-L 2's Alt-drag of Gain against Output): a drag on one control
// with Alt held moves a second control the opposite way, so a limiter can be pushed harder at the same output level.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace staple
{

// Links two sliders (a Knob, a Wheel's knob, a FaderColumn's slider) for Alt-drags of the first: while a drag that
// began with Alt held moves lead, follow moves by -ratio times lead's change, in each slider's own units (dB for
// limiter1's Gain and Ceiling). Each stays inside its range: when follow would pass an end, lead stops where follow
// meets it. follow's parameter changes inside a gesture that overlaps lead's, so the drag is one undo step. A drag
// without Alt moves lead alone. Opt-in: nothing changes until a plugin makes one; it detaches when it goes.
class LinkedDrag final : public juce::MouseListener, private juce::Slider::Listener
{
public:
    LinkedDrag (juce::Slider& lead, juce::Slider& follow, juce::RangedAudioParameter& followParameter, double ratio = 1.0);
    ~LinkedDrag() override;

    LinkedDrag (const LinkedDrag&) = delete;
    LinkedDrag& operator= (const LinkedDrag&) = delete;

    // Whether a linked drag is under way.
    bool isLinking() const { return linking; }
    double getRatio() const { return ratio; }

    void mouseDown (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

private:
    void sliderValueChanged (juce::Slider* slider) override;
    void finish();

    juce::Slider& lead;
    juce::Slider& follow;
    juce::RangedAudioParameter& followParameter;
    const double ratio;
    double leadStart = 0.0, followStart = 0.0;
    bool linking = false, moving = false;
};

} // namespace staple
