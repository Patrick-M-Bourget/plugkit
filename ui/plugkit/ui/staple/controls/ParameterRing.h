#pragma once

// New in plugkit: the multi-function knob's second control (Pat, 2026-12-14: where it fits, one knob sets a value in its
// centre and another around it, as eq1's band Gain does with its Dynamic Range ring), for any plugin's knob, limiter1's
// Inflate and Channel Linking pairs first. RangeRing (eq1's) sets a range from the knob's value; this sets a parameter of
// its own.

#include "../../EditorTick.h"
#include "../../KeyboardSlider.h"
#include "Knob.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace staple
{

// A second host parameter set on a knob's outer lane: the lane in knobRingLane, the parameter's value as an arc over it
// in the ring's colour, and a ▲▼ hint at the arc's end. A unipolar parameter (a percent, 0 to 100) fills from the
// sweep's start; a bipolar one (-50 to +50) fills from 12 o'clock, its centre, either way (Fill). The knob's own value
// stays on its face.
//
// Dragging the lane sets it, its whole range per tokens::knob::dragPixels (fineDragPixels with Shift), and a
// double-click on the lane sets the parameter's default, each one undo step. Alt with the arrows on the knob steps it as
// the arrows do on the ring itself. While the lane is hovered or dragged the knob's Readout shows the ring's name and
// value, and a double-click there types a value into it.
//
// The ring is its own element for the keyboard and screen readers, a slider titled and read as its parameter, over the
// knob: it paints nothing itself and lets the mouse through to the knob. Its owner adds it over the knob (a
// HeroControl takes it with addRing, after its knob in Tab's order). Its lane is narrower than RangeRing's so that a main
// row's knob (tokens::knob::gain) with its ring fits mainPanel::heroColumn.
class ParameterRing : public plugkit::ui::KeyboardSlider,
                      public Knob::RingHandler,
                      private juce::KeyListener,
                      private plugkit::ui::EditorTick::Client
{
public:
    enum class Fill
    {
        fromStart, // a unipolar value, such as a percent: from the sweep's start
        fromCentre // a bipolar value, such as -50 to +50: from 12 o'clock
    };

    ParameterRing (Knob& knob, juce::RangedAudioParameter& parameter, Fill fill = Fill::fromStart);
    ~ParameterRing() override;

    // The arc's colour; tokens::colour::text2 unless set.
    void setColour (juce::Colour colour);
    juce::Colour getColour() const { return arcColour; }
    Fill getFill() const { return fill; }

    // The arc as last laid out, as proportions of the knob's sweep: from and to, from <= to.
    juce::Range<double> filled();

    // The lane: lane wide, centred offset outside the knob's face.
    static constexpr float lane = 8.0f, offset = 8.0f;

    void paint (juce::Graphics&) override {}
    bool keyPressed (const juce::KeyPress& key) override;
    bool keyStateChanged (bool isKeyDown) override { return KeyboardSlider::keyStateChanged (isKeyDown); }
    void valueChanged() override;
    void enablementChanged() override;
    void focusGained (FocusChangeType cause) override;
    void focusLost (FocusChangeType cause) override;

    // Knob::RingHandler
    void paintRing (juce::Graphics& g, Knob& knob, juce::Point<float> centre, float inner, float outer) override;
    void ringMouseDown (Knob&, const juce::MouseEvent& e) override;
    void ringMouseDrag (Knob&, const juce::MouseEvent& e) override;
    void ringMouseUp (Knob&, const juce::MouseEvent& e) override;
    juce::String ringTitle() override;
    juce::String ringValue() override;
    bool ringAcceptsTypedText() const override { return true; }
    juce::String ringTextToType() override;
    void ringCommitTypedText (const juce::String& text) override;

private:
    // Alt with an arrow on the knob.
    bool keyPressed (const juce::KeyPress& key, juce::Component* origin) override;
    bool keyStateChanged (bool isKeyDown, juce::Component* origin) override;
    void tick (double seconds) override;
    bool isActive() const override { return false; }
    double valueDraggedBy (double from, float pixels, bool fine) override;

    Knob& knob;
    juce::SliderParameterAttachment attachment;
    const Fill fill;
    juce::Colour arcColour;
};

} // namespace staple
