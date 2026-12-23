#pragma once

// New in plugkit, lifted from delay1's plugin/Visualizer.cpp and plugin/Body.cpp (delay1 at 923bc0d): the frame its
// visualizer and body drew around the Trail and Field views (the well, Freeze's tint and caption, the edge, the
// missing-Sidechain message, the value pills), its view switch and state light, as one component a time effect's
// view derives from. The view switch is Staple's SegmentedSwitch, where delay1 had a copy of its own; the drag handles
// are sliders on the kit's shared drag (KeyboardSlider), where delay1's moved its parameters itself; and the frame can
// name the view's sound at its top right (reverb1's Space), which delay1's did not.

#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/KeyboardSlider.h"
#include "plugkit/ui/display/DisplayFades.h"
#include "plugkit/ui/staple/controls/SegmentedSwitch.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/Tween.h"
#include "plugkit/ui/staple/Painting.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace plugkit::ui
{

// The Time-effect View: the picture at the top of a time effect's editor (delay1's, reverb1's), with the same frame in
// every plugin, so the suite's views never drift. A plugin derives from it and paints its own views in paintView, on the
// frame's ground and inside its edge.
//
// The frame has no well and no outline: the view lies open on the window's ground, as eq1's display does, and its edges
// dissolve into it (plugkit-ui's Display Fades, at edgeFades), so the picture and the slab floating over its lower part
// read as one surface (Pat, Dec 13: no rectangular outlines on a visualizer). On it: the View Switch in its top-left corner, one
// segment a view ("Trail", "Field"; "Tail", "Room", "Field"); the State Light right of it, a dot and a word ("ECHOING",
// "RINGING"), curve-main while the sound runs and ice blue (colour::freeze) while Freeze holds it; and, if the plugin
// gives one, a name at its top right ("ROOM", the Space). While Freeze holds, an ice tint lies over the well, the state
// light reads the frozen word ("FROZEN") and a caption says what Freeze is doing, across the top or at the bottom right.
// With a message (missingSidechainText while the key is a Sidechain that isn't connected) a card in its centre says it.
//
// What the user drags on the view are Handles: each a slider on one host parameter, placed by the plugin where its
// picture stands (an echo, a tail, an arrow). A press on a handle and its drag are one gesture, one undo step, through
// the kit's shared drag (KeyboardSlider: Shift for fine, the second press of a double-click returning the default); Tab
// reaches each one, the arrow keys step it, and a screen reader reads it as a slider titled as the plugin says, with its
// parameter's value. The frame itself is skipped by a screen reader: its switch and handles are read on their own. The
// frame takes only presses on its switch and handles, and lets every other one through.
class TimeEffectView : public juce::Component
{
public:
    // A drag handle on the view (above).
    class Handle final : public KeyboardSlider
    {
    public:
        enum class Axis
        {
            vertical,  // dragged up for more, as the plugin's dragged says
            horizontal // dragged right
        };

        // Where a drag of pixels (up, or right) from the value from lands, fine while Shift is held; the plugin's
        // mapping from its picture to the parameter.
        using Dragged = std::function<double (double from, float pixels, bool fine)>;

        Handle (TimeEffectView& view, juce::RangedAudioParameter& parameter, const juce::String& title, Axis axis, Dragged dragged);
        ~Handle() override;

        // Attaches it to another parameter (delay1's Time handle to the Note Value while Sync is on), titled as before.
        void attachTo (juce::RangedAudioParameter& parameter);
        juce::RangedAudioParameter& parameter() const { return *attached; }
        // Dragged along another axis (delay1's Time handle: sideways in Trail, up and down the floor in Field).
        void setAxis (Axis now);
        Axis dragAxis() const { return axis; }

        // Centred at centre, in the view, taking presses within hitRadius of it and, if given, inside grab (in the view
        // too: an arrow's length).
        void place (juce::Point<float> centre, juce::Rectangle<float> grab = {});
        juce::Point<float> centre() const { return at; }

        // Lit: hovered, dragged or focused. Dragged: held by a press. Hovered: the pointer over it.
        bool isLit() const { return hovered || isMouseDragging() || hasKeyboardFocus (false); }
        bool isDragged() const { return isMouseDragging(); }
        bool isHovered() const { return hovered; }

        // Dragged on two axes: a press on this handle drags other too, along other's own axis (delay1's first echo on
        // Trail: sideways for Time, this handle's, and up and down for Feedback, other's). other stays a handle of its
        // own, for Tab, the keys and a screen reader; nullptr undoes it. The pointer shows both axes meanwhile.
        void alsoDrags (Handle* other);
        Handle* alsoDragged() const { return partner; }

        // Called as a press takes it, and as the release lets it go (delay1 holds its span meanwhile).
        std::function<void()> onGrab, onLetGo;

        bool hitTest (int x, int y) override;
        void paint (juce::Graphics&) override {}
        void mouseEnter (const juce::MouseEvent&) override { setHovered (true); }
        void mouseMove (const juce::MouseEvent&) override { setHovered (true); }
        void mouseExit (const juce::MouseEvent&) override { setHovered (false); }
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
        // A double-click the release didn't already reset returns the default, as one gesture.
        void mouseDoubleClick (const juce::MouseEvent& e) override;
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    private:
        double valueDraggedBy (double from, float pixels, bool fine) override;
        void setHovered (bool now);
        // The event in the view's own coordinates, which stay still as the handle moves under the pointer.
        juce::MouseEvent inView (const juce::MouseEvent& e) const;

        TimeEffectView& view;
        juce::RangedAudioParameter* attached = nullptr;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        const juce::String title;
        Axis axis;
        const Dragged dragged;
        juce::Point<float> at;
        juce::Rectangle<float> grabArea;
        bool hovered = false;
        Handle* partner = nullptr;
    };

    // Named name (for its owner and tests), with one view a name in views.
    TimeEffectView (const juce::String& name, const juce::StringArray& views);
    ~TimeEffectView() override;

    // The View Switch, the view picked (an index into views) and what a pick calls: the owner keeps the view (delay1's
    // processor saves it with the session) and shows it with setView.
    staple::SegmentedSwitch& viewSwitch() { return views; }
    int view() const { return views.chosen(); }
    void setView (int index);
    std::function<void (int)> onViewPicked;

    // The State Light's words while the sound runs and while Freeze holds it ("Echoing", "Frozen"), and Freeze's
    // caption. The light shows one or the other as setFrozen says. A view given no words (or empty ones) draws no State
    // Light at all: its Freeze button, lit while Freeze holds, already says which it is (reverb1's, Pat's note of
    // Dec 13), and a pill on the top row then starts afterSwitch.
    void setStateWords (const juce::String& running, const juce::String& frozen);
    void setFrozenCaption (const juce::String& caption);
    // Where Freeze's caption goes: centred across the top row (the default, delay1's), or at the bottom right, its right
    // edge cornerRight in from the view's and its row as far up from the bottom as the top row is down from the top
    // (reverb1's, whose top row names its Space).
    enum class CaptionPlace
    {
        top,
        bottomRight
    };
    void setCaptionPlace (CaptionPlace place);
    CaptionPlace captionPlace() const { return captionAt; }
    // The area the caption is drawn in, where it is placed now.
    juce::Rectangle<float> captionArea() const;
    // Freeze holds: the ice tint, the caption, the frozen word, and the accent ice blue.
    void setFrozen (bool frozen);
    bool isFrozen() const { return frozen; }
    // The word the State Light shows now.
    juce::String stateText() const { return frozen ? frozenWord : runningWord; }
    // The colour the view draws its handles, pills and paths in: curve-main, or ice blue while Freeze holds.
    juce::Colour accent() const;

    // How much of the view's bottom a floating control slab covers: the view runs on behind the slab's bell (as eq1's
    // display does) and draws its picture, its caption and its card in the open area above it. 0 by default; under a
    // floating ControlSlab, ControlSlab::coveredDisplay. A view's own labels and readouts go in openArea() too.
    void setCoveredBottom (int pixels);
    int coveredBottom() const { return covered; }
    // The view's bounds above what the slab covers.
    juce::Rectangle<float> openArea() const;

    // The name at the top right (reverb1's Space, drawn in capitals), or none while empty.
    void setCornerName (const juce::String& name);
    juce::String cornerName() const { return cornerWord; }

    // The card in the centre (empty for none).
    void setMessage (const juce::String& text);
    juce::String message() const { return shownMessage; }
    static const char* missingSidechainText;

    // A handle on parameter, titled title for a screen reader, dragged along axis as dragged says; the frame owns it.
    // Handles added later lie over earlier ones, and take a press where they overlap.
    Handle& addHandle (juce::RangedAudioParameter& parameter, const juce::String& title, Handle::Axis axis, Handle::Dragged dragged);
    // The handle under p (in the view), or nullptr: the topmost visible one taking a press there.
    Handle* handleAt (juce::Point<float> p) const;
    // A control of the plugin's own on the view (a Tap Lane, TapLane.h): the view makes it a child behind its switch and
    // handles, and lets through to it the presses its own hitTest takes, as it does for a handle's. The plugin owns it
    // and places it; it must outlive the view or be taken off with removeControl.
    void addControl (juce::Component& control);
    void removeControl (juce::Component& control);

    // Tap Lane and other non-slider anchors use the same card, without a drag arrow.
    // A middle dot separates the name from the value. Later dots belong to the value.
    void paintPill (juce::Graphics& g, juce::Point<float> anchor, const juce::String& text, bool lit, bool rightOf = true) const;
    // A handle's disc (staple::handles::paint): curve-main, ringed white while dragged or focused, lit while hovered.
    static void paintHandle (juce::Graphics& g, const Handle& handle);
    // A hollow handle: a ring in the accent (thicker while lit), on the window's ground where filled.
    void paintRing (juce::Graphics& g, juce::Point<float> centre, bool lit, bool filled) const;

    // The hints' fade, 0 to 1: what a view draws its hints at ("your input", the Width arrows at rest, L and R, a
    // caption that only explains), so they show only while someone is looking at the view, as eq1 shows nothing beyond
    // its handles until the pointer is over its display. It eases to 1 over motion::hoverFadeMs while the pointer is
    // over the view (its switch and handles included) or the view or one of its handles has keyboard focus, and back to
    // 0 once neither holds. The view reads the pointer on the editor's tick, as the frame lets presses through.
    float hintAlpha() const { return hintFade.value(); }
    // Where the pointer is on the screen; the mouse's unless set (a test sets it).
    std::function<juce::Point<int>()> pointerOnScreen;
    // Reads the pointer and focus now and eases the hints towards what they show (the tick calls it).
    void updateHints();

    void paint (juce::Graphics& g) override;
    void focusOfChildComponentChanged (FocusChangeType) override { updateHints(); }
    void paintOverChildren (juce::Graphics& g) override;
    void resized() override;
    bool hitTest (int x, int y) override;
    // A press, drag, release or double-click on the view itself goes to the handle under it.
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    // The switch's inset from the top-left corner, the State Light's gap after it and its width, and the corner name's
    // inset from the right edge, in px. The switch, the light, the corner name and Freeze's caption share one row.
    static constexpr int switchLeft = 12, switchTop = 10, lightGap = 16, lightWidth = 120, cornerRight = 16;
    // Where a pill on the top row after the State Light starts (Freeze, in delay1 and reverb1): a light gap after the
    // longest of the light's words, given its width in px, or after the light's whole width if that word is wider.
    // switchRight is the right edge of the switch the light follows.
    static constexpr int afterStateLight (int switchRight, int longestWordWidth)
    {
        const int word = staple::stateLightWordInset + longestWordWidth;
        return switchRight + lightGap + (word < lightWidth ? word : lightWidth) + lightGap;
    }
    // Where a pill on the top row starts in a view with no State Light: a light gap after the switch.
    static constexpr int afterSwitch (int switchRight) { return switchRight + lightGap; }
    // Shared Freeze gesture and target beside either kind of view selector.
    static void configureFreeze (staple::IconButton& button, const juce::String& help);
    static juce::Rectangle<int> freezeBounds (juce::Rectangle<int> selector)
    {
        constexpr int side = 26;
        return { afterSwitch (selector.getRight()), selector.getCentreY() - side / 2, side, side };
    }
    // Sibling controls live in the view's parent. The Duck & Gate card can use the
    // whole display below the actions, down to the line where the strip begins.
    juce::Rectangle<int> freezeTarget() const { return freezeBounds (views.getBounds() + getPosition()); }
    juce::Rectangle<int> tapsTarget() const
    {
        const auto listen = keyListenTarget();
        return listen.translated (listen.getWidth() + lightGap / 2, 0);
    }
    juce::Rectangle<int> keyListenTarget() const
    {
        const auto freeze = freezeTarget();
        return freeze.translated (freeze.getWidth() + lightGap / 2, 0);
    }
    juce::Rectangle<int> duckGateArea() const
    {
        constexpr int gap = staple::tokens::layout::gap;
        const int top = freezeTarget().getBottom() + gap;
        return getBounds().reduced (gap, 0).withTop (juce::jmin (top, getBottom()));
    }
    // Whether the State Light is drawn: it has a running word.
    bool hasStateLight() const { return runningWord.isNotEmpty(); }
    // A handle's disc and how near it a press takes it; a value pill's height, the text's padding and its gap from the
    // handle, in px.
    static constexpr float handleRadius = 7.0f, hitRadius = 13.0f, pillHeight = 24.0f, pillPadding = 28.0f, pillGap = 18.0f;

protected:
    // One live readout across the view. A two-axis drag belongs to its initiating handle.
    Handle* readoutHandle() const;
    enum class Placement { above, below, right, left, leftArrow, rightArrow };
    struct LabelSpace
    {
        using Box = juce::Rectangle<float>;
        Box safe;
        std::span<const Box> occupied;
        bool fits (Box box) const;
        // Static names yield when crowded. A live value searches farther and can keep
        // its previous side through a drag as long as that space remains free.
        Box place (juce::Point<float> anchor, float width, float height, Placement preferred,
                   float below = 0, bool live = false, std::optional<std::size_t>* side = nullptr) const;
    };
    juce::Rectangle<float> paintReadout (juce::Graphics& g, juce::Point<float> anchor, const juce::String& text,
                                         LabelSpace space, Placement preferred, const Handle* handle = nullptr,
                                         const juce::String& secondAxis = {}) const;

    // The plugin's view, painted over the tint, clipped to the frame; its edges then dissolve (edgeFades).
    virtual void paintView (juce::Graphics& g) = 0;
    // What the plugin draws over the faded edges, crisp to the frame's edge: its handles, value pills and labels, as
    // eq1's handles and Display Range chip sit over its display's fades. Nothing by default.
    virtual void paintOverFades (juce::Graphics&) {}

public:
    // How far in from each edge the view dissolves into the window's ground, in px: lighter than eq1's display's
    // (DisplayFades::designFades) at the sides and bottom, where a time effect's picture runs closer to its edges; the
    // bottom one covers what a floating slab's bell and ControlSlab::underBell hide.
    static constexpr display::EdgeFades edgeFades { .top = 18.0f, .bottom = 56.0f, .left = 24.0f, .right = 24.0f };

protected:

    // The row the switch, the light and the caption share.
    juce::Rectangle<float> topRow() const;
    // Called when the covered bottom changes, so a plugin can lay its picture out in the new open area.
    virtual void openAreaChanged() {}

private:
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    void paintMessage (juce::Graphics& g) const;
    juce::Rectangle<float> lightArea() const;

    staple::SegmentedSwitch views;
    std::vector<std::unique_ptr<Handle>> handles;
    std::vector<juce::Component*> controls;
    Handle* pressed = nullptr;
    mutable std::optional<std::size_t> readoutSide;
    juce::String runningWord, frozenWord, caption, cornerWord, shownMessage;
    bool frozen = false;
    CaptionPlace captionAt = CaptionPlace::top;
    int covered = 0;
    display::DisplayFades fades { edgeFades };

    // Reads the pointer on the editor's tick (the frame takes no hover of its own where it lets presses through).
    struct HintWatch final : EditorTick::Client
    {
        explicit HintWatch (TimeEffectView& v) : Client (v), view (v) {}
        void tick (double) override { view.updateHints(); }
        TimeEffectView& view;
    };
    staple::Tween hintFade { staple::tokens::motion::hoverFadeMs, 0.0f };
    HintWatch hintWatch { *this };
};

} // namespace plugkit::ui
