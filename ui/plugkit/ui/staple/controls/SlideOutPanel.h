#pragma once

// Lifted from eq1's dynamics section (eq1's plugin/DynamicsSection.h, eq1 at 9f171ae): its Threshold fader and its
// panel, made general so every plugin in the suite slides out the same panel, at eq1's size and with eq1's look. What
// eq1 wires to a Band (which Band's parameters, Detection Audition, the Detection Range switch) stays with the caller:
// it attaches the parameters, owns the buttons and puts them in the panel.

#include "../../EditHistory.h"
#include "../../EditorTick.h"
#include "../../KeyboardSlider.h"
#include "../../LevelBallistics.h"
#include "Knob.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace staple
{

// Threshold as a vertical fader over the level it is set against (eq1's Detection Level): its range up its travel,
// and, when it has one (setAuto), one more step at the top for an automatic Threshold, its own host parameter
// (eq1's Auto Threshold, comp1's Follows Comp). Dragged only, with no jump on a click; a double-click sets the
// automatic step, or the top of the range without one. The level fills the track from the bottom up to the thumb
// position of the Threshold it equals, so Threshold is set against what the detector hears; it rises at once and falls
// at 20 dB/s (LevelBallistics), and never reaches the automatic step. It reads the level (readLevel) on the editor's
// tick, which it keeps at 60 Hz while the level moves.
class ThresholdFader final : public plugkit::ui::KeyboardSlider, private plugkit::ui::EditorTick::Client
{
public:
    // How far above the range's top the automatic step sits, in the range's units.
    static constexpr double autoStep = 3.0;

    ThresholdFader (double lowDb, double topDb);

    // Gives it the automatic step at the top, named name (its text, "Auto" in eq1) and shown on the thumb as letter.
    void setAuto (const juce::String& name, const juce::String& letter);
    bool hasAuto() const { return autoName.isNotEmpty(); }
    // The position of the automatic step, and whether a position is it.
    double autoPosition() const { return topDb + autoStep; }
    bool isAuto (double position) const { return hasAuto() && position > topDb + 0.05; }
    double top() const { return topDb; }

    // The level it is set against, in dB, read on the editor's tick; without it the track shows no level.
    std::function<double()> readLevel;
    // Shows no level, as before the first read: when what it reads changes (eq1's metered Band).
    void resetLevel();

    // Where the thumb's centre sits for a position, in the fader's coordinates.
    float thumbCentreY (double position);
    // How high the level fills the track: the y of its top, or the track's bottom when it is below the fader's
    // bottom. Above the range's top it stops there, short of the automatic step.
    float levelTopY (double levelDb);
    // The level as last painted, in dB.
    double levelShown() const { return level; }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent&) override {}

private:
    void tick (double seconds) override;
    bool isActive() const override { return moving; }
    double valueDraggedBy (double from, float pixels, bool fine) override;
    juce::Rectangle<float> track() const;
    void showRange();

    double lowDb, topDb;
    juce::String autoName, autoLetter;
    plugkit::ui::LevelBallistics ballistics;
    double level;
    bool moving = false; // the last tick moved the level
};

// A ThresholdFader attached to its parameters: Threshold, and, when the fader has an automatic step, the switch that
// is it (eq1's Auto Threshold, comp1's Follows Comp). A drag is one gesture on both, and a key step or a typed value
// one undo step (through history, when given). It shows what the parameters hold as they change.
class ThresholdAttachment final
{
public:
    ThresholdAttachment (ThresholdFader& fader, juce::RangedAudioParameter& threshold, juce::RangedAudioParameter* automatic,
                         plugkit::ui::EditHistory* history);
    ~ThresholdAttachment();

    // Shows the parameters' values on the fader.
    void show();

private:
    void store();

    ThresholdFader& fader;
    juce::RangedAudioParameter& thresholdParameter;
    juce::RangedAudioParameter* automaticParameter;
    plugkit::ui::EditHistory* history;
    std::unique_ptr<juce::ParameterAttachment> thresholdAttachment, automaticAttachment;
    bool dragging = false;
};

class LabelledKnob;

// Inline drawers and floating cards share one surface. For a pair of existing
// LabelledKnobs, use the constructor without a threshold. For a detector, use
// EQ1's dynamics layout (HANDOFF.md §5.3), a surface1 card of
// slideOut::width × height with the ThresholdFader at its left and a column to its right, top to bottom: up to two
// icon buttons at its right (eq1's Detection Source and Detection Audition), one control under them (eq1's Detection
// Range switch), and two small bipolar knobs labelled under their faces (eq1's "A" and "R"). The caller owns the
// buttons and the control it puts in, and attaches every parameter. Tab's order: the fader, then the column top to
// bottom, left to right. While a caller slides it open or closed, it is laid out at its full width and its own bounds
// clip it.
//
// With Knobs::oneWithRing (comp1's Ratio with Knee on its ring: Pat, 2026-12-14) the second knob and its label are
// hidden, and the first knob sits in a column of its own right of the icons' column, wide and tall enough for a
// ParameterRing's lane around it, so the panel is ringColumn + slideOut::gap wider (idealWidth) and as tall. The caller
// owns the ring and gives it to addRing, which keeps it on the first knob's bounds, after the knob in Tab's order, as
// HeroControl::addRing does. Knobs::two, the default, is eq1's layout, unchanged.
//
// It can open as a card instead (showAsCard: reverb1's Duck & Gate over Mix, Pat 2026-12-14, so the strip never widens):
// floating just above a control, kept inside an area, on an opaque card with a hairline round it. Escape, a click
// outside it, or the caller's hideCard closes it, and onCardClosed says so. The slide-out use is unchanged.
class SlideOutPanel final : public juce::Component
{
public:
    enum class Knobs
    {
        two,        // two small knobs under the column's middle control (eq1's)
        oneWithRing // the first knob alone, in a column of its own with room for a ring round it
    };
    // The one-knob column: a small knob with a ParameterRing (lane and offset 8 px each side) and its label under it.
    static constexpr int ringColumn = 64;

    SlideOutPanel (double thresholdLowDb, double thresholdTopDb, const juce::String& firstKnobName, const juce::String& firstLabel,
                   const juce::String& secondKnobName, const juce::String& secondLabel);
    // Inline fine adjustments without a detector. The caller owns the labelled
    // controls and their parameter attachments, including the optional corner action.
    SlideOutPanel (LabelledKnob& left, LabelledKnob& right, juce::Component* rightAction = nullptr);
    ~SlideOutPanel() override;

    bool hasThreshold() const { return dynamics != nullptr; }
    // A labelled pair may have a disabled first dial (e.g. Adaptive Hum).
    juce::Component* firstEditableControl();
    bool closedWithFocus() const { return hadFocus; }
    // Only the detector layout has a threshold and supports action rows.
    ThresholdFader& threshold();
    Knob& firstKnob() { return first; }
    Knob& secondKnob() { return second; }

    // The icon buttons at the column's top, left then right (either may be null); the caller owns them.
    void setIcons (juce::Component* left, juce::Component* right);
    // The control under the icons, slideOut::buttonHeight high across the column; the caller owns it.
    void setMiddle (juce::Component* control);
    // Optional readout below the middle control in the single-ring layout. Caller owns it.
    void setLower (juce::Component* control);
    // The knobs' arcs (eq1's Band colour).
    void setAccentColour (juce::Colour colour);
    // Which knobs show; Knobs::two unless set. Sets the panel's size to its idealWidth.
    void setKnobs (Knobs knobs);
    Knobs knobs() const { return shown; }
    // Width of the fully revealed panel, including any ring or action columns.
    int idealWidth() const;
    // A control over the first knob that sets its ring (ParameterRing), kept on the knob's bounds and next after it in
    // Tab's order; the caller owns it.
    void addRing (juce::Component& ring);
    // Two-dial cards may give the second dial a ring. Reserve room for its
    // lane and for wider controls in the top and middle slots.
    void addSecondRing (juce::Component& ring, int middleHeight = 0, int leftWidth = 0);
    // Upper right of the ring in oneWithRing, or of the right dial in a labelled pair.
    void setKnobIcon (juce::Component* icon);
    int idealHeight() const;

    // Opens it as a card centred over above (any component under the same top-level window), its bottom
    // tokens::slideOut::cardGap over above's top, clamped inside within (in its parent's coordinates), and in front.
    // The caller has already added it to the parent it floats in (one over the display). A press on toggle (the » that
    // opens and closes it) is left to toggle, not taken as a press outside.
    void showAsCard (juce::Component& above, juce::Rectangle<int> within, juce::Component* toggle = nullptr);
    // Closes the card, calling onCardClosed; nothing while it isn't one.
    void hideCard();
    bool isCard() const { return card; }
    std::function<void()> onCardClosed;
    // What the card's listeners hand it, from anywhere in its window: a press (outside it, it closes) and a key
    // (Escape closes it, and is used).
    void pressWhileCard (const juce::MouseEvent& e);
    bool keyWhileCard (const juce::KeyPress& key);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void parentHierarchyChanged() override;

private:
    void putInOrder();
    void listen (bool on);
    // Listens, while a card, to every press (Desktop's global mouse listener) and to its window's keys.
    struct CardWatch final : juce::MouseListener, juce::KeyListener
    {
        explicit CardWatch (SlideOutPanel& p) : panel (p) {}
        void mouseDown (const juce::MouseEvent& e) override { panel.pressWhileCard (e); }
        bool keyPressed (const juce::KeyPress& key, juce::Component*) override { return panel.keyWhileCard (key); }
        SlideOutPanel& panel;
    };
    CardWatch watch { *this };

    bool card = false, hadFocus = false;
    juce::Component::SafePointer<juce::Component> keysFrom, opener;

    struct Dynamics;
    std::unique_ptr<Dynamics> dynamics;
    LabelledKnob *leftDial = nullptr, *rightDial = nullptr;
    juce::Component *leftIcon = nullptr, *rightIcon = nullptr, *middle = nullptr, *lower = nullptr, *ring = nullptr, *knobIcon = nullptr;
    juce::Component* secondRing = nullptr;
    int middleHeight = tokens::slideOut::buttonHeight, leftWidth = tokens::slideOut::icon;
    Knob &first, &second;
    Knobs shown = Knobs::two;
};

} // namespace staple
