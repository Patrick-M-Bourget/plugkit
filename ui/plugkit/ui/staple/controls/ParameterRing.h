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

#include <optional>

namespace staple
{

// A second host parameter set on a knob's outer lane: the lane in knobRingLane, the parameter's value as an arc over it
// in the ring's colour, and a ▲▼ hint at the arc's end. A unipolar parameter (a percent, 0 to 100) fills from the
// sweep's start; a bipolar one (-50 to +50) fills from 12 o'clock, its centre, either way (Fill). Where the ring's
// parameter shares a scale with the knob's (delay1's Low Cut with its Tone, both in Hz), the arc is the band between
// the two values on that scale (Fill::band, setBandScale): a cut at the scale's end leaves that end open, and values
// that cross light nothing. A choice parameter (reverb1's Shimmer Pitch) makes a stepped ring: a detent tick per choice
// evenly over the sweep, the chosen one lit, a drag snapping between them and a click on a tick picking it. The knob's
// own value stays on its face. Where the arc is empty, a short stub at the value still shows the ring is there.
//
// Dragging the lane sets it, its whole range per tokens::knob::dragPixels (fineDragPixels with Shift), and a
// double-click on the lane sets the parameter's default, each one undo step. The lane takes presses on a band
// tokens::knob::ringHitWidth wide, wider than it is drawn. Alt with the arrows on the knob steps it as the arrows do on
// the ring itself, and a drag with Alt on the knob's face drags the ring. While the lane is hovered or dragged the knob's Readout shows the ring's name and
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
        fromCentre, // a bipolar value, such as -50 to +50: from 12 o'clock
        band        // between the ring's value and the knob's, on a scale they share (setBandScale)
    };

    ParameterRing (Knob& knob, juce::RangedAudioParameter& parameter, Fill fill = Fill::fromStart);
    ~ParameterRing() override;

    // How it is drawn. lane is the standard: a lane in knobRingLane with the value as an arc over it and a ▲▼ hint.
    // hairline is the refined look's (Knob::Look::refined): a 1 px structureLine track, the value as a thin arc in
    // colour::refinedRing (unless setColour says otherwise) and a dot at the value, tokens::knob::refined's ring sizes.
    // Presses, keys and the Readout are the same.
    enum class Style
    {
        lane,
        hairline
    };
    void setStyle (Style style);
    Style getStyle() const { return style; }

    // The arc's colour; tokens::colour::text2 unless set (refinedRing in the hairline style).
    void setColour (juce::Colour colour);
    juce::Colour getColour() const { return arcColour; }
    // Optional activity, normalized to the full unipolar sweep. The end dot stays at the stored setting.
    void setLiveAmount (double fraction);
    double liveAmount() const { return activity.value_or (0.0); }
    Fill getFill() const { return fill; }
    // For Fill::band: the scale both values sit on, which the sweep spans (20 Hz to 20 kHz for two filter corners), and
    // whether the ring's value is the band's low end (Low Cut under Tone) or its high end. Without a scale, the knob's
    // own range.
    void setBandScale (juce::NormalisableRange<double> scale, bool ringIsLowEnd = true);
    // Whether it is stepped: its parameter is a choice, one detent per choice.
    bool isStepped() const { return choices > 0; }
    int numChoices() const { return choices; }
    // Where a choice's detent sits, as a proportion of the sweep.
    double detentAt (int choice) const;

    // The arc as last laid out, as proportions of the knob's sweep: from and to, from <= to.
    juce::Range<double> filled();

    // The lane: lane wide, centred offset outside the knob's face.
    static constexpr float lane = 8.0f, offset = 8.0f;

    void paint (juce::Graphics&) override {}
    bool keyPressed (const juce::KeyPress& key) override;
    bool keyStateChanged (bool isKeyDown) override { return KeyboardSlider::keyStateChanged (isKeyDown); }
    void valueChanged() override;
    void enablementChanged() override;
    void visibilityChanged() override;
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
    bool isInteractive() const override { return isEnabled() && isVisible(); }
    bool enabledWithoutFace() const override { return isInteractive(); }
    bool ringTakesAltDrag() const override { return isEnabled() && isVisible(); }
    juce::String ringTextToType() override;
    void ringCommitTypedText (const juce::String& text) override;

private:
    // Alt with an arrow on the knob.
    bool keyPressed (const juce::KeyPress& key, juce::Component* origin) override;
    bool keyStateChanged (bool isKeyDown, juce::Component* origin) override;
    void tick (double seconds) override;
    bool isActive() const override { return false; }
    double valueDraggedBy (double from, float pixels, bool fine) override;

    void paintHairline (juce::Graphics& g, juce::Point<float> centre, float radius);

    Knob& knob;
    juce::SliderParameterAttachment attachment;
    Style style = Style::lane;
    bool colourSet = false;
    const Fill fill;
    juce::Colour arcColour;
    std::optional<juce::NormalisableRange<double>> bandScale;
    std::optional<double> activity;
    bool ringLow = true;
    int choices = 0;
    // Where a value sits on the band's scale, as a proportion of the sweep.
    double onBandScale (double value);
    // The choice nearest a press at position, in the knob's coordinates.
    double choiceNearest (juce::Point<float> position);
};

} // namespace staple
