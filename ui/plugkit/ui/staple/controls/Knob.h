#pragma once

// Copied from eq1's plugin/staple/controls/Knob.h (eq1 at dbb1127), its base plugkit::ui::KeyboardSlider, and with
// the plugkit additions Knob.cpp names: the Readout's watchdog check (watchTooltip), the way to the Readout
// (isOnWayToReadout) kept only while the pointer crosses it (restOnWayChecks), the ring's Readout content kept on that
// way (readoutOnRing), the ring read at the pixel JUCE hit-tests (isOnRingAsHit), and the ring's typing hooks
// (RingHandler::ringAcceptsTypedText); listed in eq1#231.

#include "../../KeyboardSlider.h"
#include "../Icons.h"
#include "../Tokens.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>

namespace staple
{

class KnobTooltip;

// Where a vertical drag of pixels from a slider's value from lands, as on a Knob: the whole range over
// knob::dragPixels, or knob::fineDragPixels when fine (Shift), within the range.
double draggedAlongRange (juce::Slider& slider, double from, float pixels, bool fine);

// Staple's knob (HANDOFF.md §4 "Knobs", §5.3): a rotary Slider of any diameter, drawn as a lit face with
// a value arc in a caller-set colour and no track. A vertical drag covers the whole range over 200 px, or
// 800 px with Shift, as one gesture; a double-click resets it to the value its attachment set
// (setDoubleClickReturnValue: SliderAttachment sets the parameter's default), and a drag on its second
// press carries on from there, as one gesture (KeyboardSlider::startMouseDrag). The arrow
// keys step it as any KeyboardSlider. While the pointer is over it, or it is dragged, a KnobTooltip shows
// its title and value text; a double-click on the tooltip types a value (the ring's, while it shows the
// ring's). Showing it hides any other knob's on the same overlay layer, unless a value is being typed into that one.
// Disabled, it dims to 35 % and ignores the mouse and keys.
//
// A knob can reserve a lane outside its face (the Gain knob's Dynamic Range ring): presses, drags and
// hovers there go to its RingHandler, which also paints the lane.
class Knob : public plugkit::ui::KeyboardSlider
{
public:
    explicit Knob (float diameter, const juce::String& name = {});
    ~Knob() override;

    void setDiameter (float size) { diameter = size; repaint(); }
    float getDiameter() const { return diameter; }
    // The side of the square it needs: its face, the shadow under it and its ring lane.
    int getIdealSize() const;

    // How it is drawn. standard is eq1's lit face on its shadow, with a glowing arc. refined (after FabFilter Pro-R 2's
    // proportions) is a flat navy face with a thin structure rim, a thin arc inset from the rim with no glow, a glyph in
    // the face where set, an end dot each side of the sweep outside the rim (or the ring), and while hovered or dragged
    // the rim lit with a soft glow; its Knob Readout is the light one. Sizes, hit areas and behaviour are the same.
    enum class Look
    {
        standard,
        refined
    };
    void setLook (Look look);
    Look getLook() const { return look; }
    // An icon drawn in the face in the arc's colour (refined only): what the knob does, as Pro-R 2's knobs show it.
    void setEndDotsVisible (bool visible) { endDots = visible; repaint(); }
    void setNumericFace (std::function<juce::String (double)> format);
    void setDecibelFace();
    void setGlyph (std::optional<Icon> glyph);
    std::optional<Icon> getGlyph() const { return glyph; }
    // Optional content inside the refined arc, in place of the glyph. Uses the face ink
    // and the same disabled opacity. Hit testing and the editable readout stay on the knob.
    std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> paintFaceContent;
    // The face and outer lane are separate targets. A drag owns its target until release.
    bool isLit() const { return ! isRingLit() && (hovered || isMouseButtonDown() || keyFeedback == KeyFeedback::face); }
    bool isRingLit() const { return ringDragging || (keyFeedback == KeyFeedback::none ? ringHovered : keyFeedback == KeyFeedback::ring); }
    // A graph can point back to an edit target without claiming a mouse
    // gesture or opening a second value readout.
    void highlightFromGraph (bool highlight, bool outer)
    {
        (outer ? graphRing : graphFace) = highlight;
        repaint();
    }
    bool ringHighlighted() const { return isRingLit() || (graphRing && ! isLit()); }
    bool faceHighlighted() const { return isLit() || (graphFace && ! isRingLit()); }
    // Called as it becomes lit or unlit (refined), so its owner can light the knob's name with it.
    std::function<void()> onLitChange;

    void setArcColour (juce::Colour colour);
    // Optional context colour for the refined rim, end dots and hover light.
    void setRimColour (std::optional<juce::Colour> colour)
    {
        rimColour = colour;
        repaint();
    }
    juce::Colour getArcColour() const { return arcColour; }
    // The arc starts from 12 o'clock.
    void setBipolar (bool bipolar);
    // The arc starts from this value, such as 0 dB on Output Gain's skewed range.
    void setArcOrigin (double value);

    // The outer lane, taken over by a RingHandler.
    struct RingHandler
    {
        virtual ~RingHandler() = default;
        // An independently bound parameter can stay editable when automation owns the face.
        virtual bool enabledWithoutFace() const { return false; }
        virtual bool isInteractive() const { return true; }
        // The lane is the annulus from inner to outer around centre, in the knob's coordinates.
        virtual void paintRing (juce::Graphics& g, Knob& knob, juce::Point<float> centre, float inner, float outer) = 0;
        virtual void ringMouseDown (Knob&, const juce::MouseEvent&) {}
        virtual void ringMouseDrag (Knob&, const juce::MouseEvent&) {}
        virtual void ringMouseUp (Knob&, const juce::MouseEvent&) {}
        virtual void ringHover (Knob&, bool over) { juce::ignoreUnused (over); }
        // What the tooltip shows while the lane is hovered or dragged ("Band 4 Dynamic Range", "+6.0 dB").
        virtual juce::String ringTitle() { return {}; }
        virtual juce::String ringValue() { return {}; }
        // Whether a double-click on the Readout, while it shows the ring's content, opens a field that types into the
        // ring; without it the double-click does nothing there.
        virtual bool ringAcceptsTypedText() const { return false; }
        // What that field starts with: the ring's value as typed, without its unit.
        virtual juce::String ringTextToType() { return {}; }
        // The text typed into that field, on Enter: the ring sets its value from it, as one gesture.
        virtual void ringCommitTypedText (const juce::String& text) { juce::ignoreUnused (text); }
        // Whether a drag with Alt held on the knob's face sets the ring rather than the knob, as Alt with the arrows does.
        virtual bool ringTakesAltDrag() const { return false; }
    };
    // A lane width wide, centred offset outside the face's edge (the Gain knob's 12 px lane at r + 10), taking presses
    // on a band hitWidth wide centred on it where that is wider (a lane drawn thin is still easy to hit: the rings that
    // set a value pass tokens::knob::ringHitWidth), though never inside the face. nullptr removes it.
    void setRing (RingHandler* handler, float width = tokens::knob::ringLane, float offset = tokens::knob::ringOffset,
                  float hitWidth = 0.0f);
    // A passive meter occupies a lane but never advertises an edit target.
    bool hasRing() const { return ring != nullptr; }
    bool isInRingLane (juce::Point<float> position) const;
    bool isOnRing (juce::Point<float> position) const;
    // The ring's value changed: repaints it, and the tooltip while it shows the ring.
    void ringChanged();

    // Click the centre or press Space/Return to toggle. Drag to set the amount when on.
    // Double-click on the rim resets the amount. Double-click the readout or use F2 to type.
    // Empty callbacks detach the toggle.
    void setPowerToggle (std::function<bool()> isOn, std::function<void (bool)> setOn, juce::String stage = {});
    bool hasPowerToggle() const { return powerIsOn != nullptr && powerSetOn != nullptr; }
    bool canEditFace() const { return isPowerOn() || activateOnChange != nullptr; }
    void cancelUserEdit() override;
    bool isPowerOn() const { return ! hasPowerToggle() || powerIsOn(); }
    // Turns it on or off as a click does; nothing without a power toggle.
    void togglePower();
    // How far a press may move and still count as a click on the power toggle, in px.
    static constexpr float powerClickSlop = 3.0f;

    // Marks under the knob's two ends (plugkit#373, after Timeless 3's "0% 100" and its Dynamics icons): words or an
    // icon under each end of its sweep, just below the face, in text3, within its ideal size. Empty ends remove them.
    struct EndLabel
    {
        EndLabel() = default;
        EndLabel (juce::String words) : text (std::move (words)) {}
        EndLabel (const char* words) : text (words) {}
        EndLabel (Icon glyph) : icon (glyph) {}
        juce::String text;
        std::optional<Icon> icon;
        bool isEmpty() const { return text.isEmpty() && ! icon.has_value(); }
    };
    void setEndLabels (EndLabel lowest, EndLabel highest);
    // Where an end's mark is centred, in the knob's coordinates (lowest when low, else highest).
    juce::Point<float> endLabelCentre (bool low) const;
    static constexpr float endLabelGap = 6.0f, endLabelHeight = 10.0f, endLabelWidth = 26.0f;

    // The face's centre and radius in the knob's coordinates.
    juce::Point<float> getFaceCentre() const;
    float getFaceRadius() const { return diameter / 2.0f; }

    // What the tooltip shows: the title, else the name, and the value text with its unit, as a screen
    // reader reads it (KeyboardSlider::describe), else its text; the ring's while its lane is hovered or
    // dragged, and after, until the pointer is next on the face or ring (on the way to the Readout, its content stays).
    juce::String tooltipTitle() const;
    // How long the Readout stays while the pointer rests on the way to it, off the face, ring and Readout: its
    // watchdog's checks (TipWatchdog::periodMs, so 480 ms) after the one that finds the pointer there. The way keeps
    // the Readout while the pointer crosses it, not while it rests there.
    static constexpr int restOnWayChecks = 6;
    bool isTooltipOnRing() const { return ring != nullptr && (ringDragging || (keyFeedback == KeyFeedback::none ? readoutOnRing : keyFeedback == KeyFeedback::ring)); }
    // A ring receives gestures through the knob, but has its own help and value.
    const juce::Component* pointerHelpTarget() const;
    void showRingKeyFeedback() { showKeyFeedback (KeyFeedback::ring); }
    void endRingKeyFeedback() { endKeyFeedback(); }
    // Return or F2 targets the focused part, regardless of where the pointer rests.
    bool editFromKeyboard (bool onRing);
    juce::String tooltipValue();
    bool isTooltipShown() const;
    KnobTooltip* getKnobTooltip() const { return tooltip.get(); }
    // The label under the knob, which its Knob Readout covers from the label's top; without one the
    // Knob Readout sits just under the face.
    void setLabel (juce::Component* newLabel) { label = newLabel; }
    juce::Component* getLabel() const { return label.getComponent(); }

    void paint (juce::Graphics& g) override;
    bool hitTest (int x, int y) override;
    void mouseEnter (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override {}
    bool keyPressed (const juce::KeyPress& key) override;
    void focusLost (FocusChangeType cause) override;
    void valueChanged() override;
    void enablementChanged() override;
    void parentHierarchyChanged() override;

protected:
    // Shows the tooltip in the knob's overlay layer, where its type-in field opens.
    void showTooltip();

private:
    double valueDraggedBy (double from, float pixels, bool fine) override;
    friend class KnobTooltip;
    friend class Wheel;
    // A Wheel reserves the middle for its permanent numeric readout.
    bool wheelFace = false;
    juce::Rectangle<float> wheelPowerBounds() const;
    juce::String powerStage;
    // Hides the Readout unless the pointer at screenPosition is over the face (or ring) of the knob, enabled, or on its
    // way from there to the Readout, or on the Readout.
    void hideTooltipUnlessHovered (juce::Point<int> screenPosition);
    // The Readout's watchdog's check, with the pointer as the OS has it: hides the Readout as the pointer leaving would,
    // or once the pointer has rested on the way to it (restOnWayChecks), unless the knob is being dragged.
    void watchTooltip (juce::Point<float> pointer);
    // Whether the pointer at screenPosition is over the face (or ring) of the knob, enabled, or over the Readout.
    bool isOverKnobOrReadout (juce::Point<float> screenPosition);
    void hideTooltip();
    // Whether e is on the ring as JUCE found the knob under it: at the whole pixel nearest its position (hitTest), so
    // the face and ring it reaches agree with the hit test at fractional positions (the UI Scale's).
    void paintOuterRing (juce::Graphics&, juce::Point<float> centre, float radius);
    bool ringEnabled() const { return ring && (isEnabled() || ring->enabledWithoutFace()); }
    bool isOnRingAsHit (const juce::MouseEvent& e) const;
    // The face's square, in the knob's coordinates.
    juce::Rectangle<float> faceArea() const;
    // The radius round the face's centre that the hit area reaches: the face's, or the ring's outer edge.
    float hitRadius() const;
    // Whether the pointer at screenPosition crosses between the hit area and the Readout showing, in the Readout's
    // window: in the convex hull of the hit area's circle and the Readout.
    bool isOnWayToReadout (juce::Point<float> screenPosition);
    float arcRadius() const;
    float arcStartProportion();

    // The refined look's end dots' radius round the centre: outside the rim, or the ring where there is one.
    float endDotRadius() const;
    void paintRefined (juce::Graphics& g);
    void setHovered (bool over);
    // Repaints a refined knob and calls onLitChange.
    void litChanged();

    float diameter;
    bool endDots = true;
    Look look = Look::standard;
    std::optional<Icon> glyph;
    bool hovered = false;
    std::optional<juce::Colour> rimColour;
    juce::Colour arcColour = tokens::colour::text1;
    bool bipolar = false;
    std::optional<double> arcOrigin;

    RingHandler* ring = nullptr;
    float ringWidth = 0.0f, ringOffset = 0.0f, ringHitWidth = 0.0f;
    // How far out from the face's centre the ring reaches, drawn or taking presses.
    float ringReach() const { return ringOffset + std::max (ringWidth, ringHitWidth) / 2.0f; }
    bool graphFace = false, graphRing = false;
    bool ringHovered = false;
    // Whether the pointer was on the ring when last on the face or ring: the Readout shows the ring's content.
    bool readoutOnRing = false;

    bool ringDragging = false;
    enum class KeyFeedback { none, face, ring };
    KeyFeedback keyFeedback = KeyFeedback::none;
    double keyUntil = 0;
    bool showKeyFeedback (KeyFeedback target);
    void endKeyFeedback();

    // Where the watchdog last found the pointer on the way to the Readout, and only there, and its checks since then
    // with the pointer still at that whole pixel.
    std::optional<juce::Point<int>> wayRestAt;
    int wayRestChecks = 0;

    std::unique_ptr<KnobTooltip> tooltip;
    juce::Component::SafePointer<juce::Component> label;

    std::function<bool()> powerIsOn;
    std::function<void (bool)> powerSetOn;
    // Where a press on the face landed while it may still be a click on the power toggle.
    std::optional<juce::Point<float>> powerPress;

    EndLabel lowestLabel, highestLabel;
    bool hasEndLabels() const { return ! lowestLabel.isEmpty() || ! highestLabel.isEmpty(); }
    void paintEndLabels (juce::Graphics& g) const;
};

} // namespace staple
