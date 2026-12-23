#pragma once

// Copied from eq1's plugin/HoverCard.h (eq1 at d715e43), over BandEditing and EqHost; listed in eq1#231. A fixed node shows its
// own name and only the fields it can change.

#include "plugkit/ui/KeyboardSlider.h"
#include "plugkit/ui/eq/BandEditing.h"
#include "plugkit/ui/eq/EqHost.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/Tween.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <memory>

namespace plugkit::ui::eq
{

// The Hover Card (eq1's HANDOFF.md, "HoverCard"): quick controls for the Band whose handle the
// pointer rests on, which edit that Band alone and never select it. Left, Bypass and the Shape; in the
// middle Frequency, Gain, Slope and Q as applicable; right, Delete and ▾, which opens the Band menu (BandMenu.h) for that
// one Band. Every edit is one undo step. The EQ display shows, places and hides it (EqDisplay.h).
// Enter or F2 on a focused node opens the card for keyboard editing. Escape cancels typing first,
// then closes the card and returns to the node. A screen reader reads the card as a group.
class HoverCard final : public juce::Component
{
public:
    HoverCard (EqHost& host, BandEditing& editing);
    ~HoverCard() override;

    // The Band it shows, or 0 while hidden.
    int shownSlot() const { return slot; }

    // Shows the card for a Band whose handle is at handle, or moves it there: centred 18 px above it, or
    // below it when the handle is near the top of display, and kept 6 px inside its left and
    // right; both in the card's parent's coordinates. It reads the Band afresh each time. Hides it.
    void show (int slot, juce::Point<float> handle, juce::Rectangle<int> display);
    void hide();

    // The card itself, in its parent's coordinates: the component is wider, for its shadow and arrow tip.
    juce::Rectangle<int> body() const { return bodyArea() + getPosition(); }

    // The component is the card, its strip or inside one of them.
    bool contains (const juce::Component* component) const;

    // The pointer is over the card.
    bool isPointerOver() const { return pointerOver; }
    // It stays up, whatever the pointer does, while its menu is open or a value is dragged or typed in;
    // it stays where it is, too, while a value is dragged or typed in.
    bool isHeld() const;
    // Focus the first available control. Pointer-only cards stay out of Tab order.
    void focusValues();

    // Frequency, Gain, Slope or Q, as text attached to its parameter: a vertical drag moves it as a knob does
    // (staple::draggedAlongRange), one undo step, and a double-click opens a field to type it in
    // (staple/controls/TypeIn.h: Enter sets it as one undo step, Esc or a click away cancels). There is
    // no reset gesture. Disabled, it shows readOnlyText dimmed. It has no Tooltip, so nothing pops up
    // over the card's other rows; it is named for its Band and parameter ("Band 4 Frequency").
    class Value;

    // The strip of every Shape that its Shape opens, 32 x 28 px each, 6 px under the card or above it
    // where there is no room, kept 6 px inside the display; a Shape picked there sets the Band's, one
    // undo step, and closes it. Nothing while closed.
    juce::Component* shapeStrip() const { return strip != nullptr && strip->isVisible() ? strip.get() : nullptr; }

    // What ▾ opens: the Band menu for the shown Band alone, which never changes the selection: its Delete
    // deletes that Band, its Split and Paste leave the selection as it is, and it has no Select All.
    juce::PopupMenu menu();

    void paint (juce::Graphics& g) override;
    void resized() override;
    bool hitTest (int x, int y) override;
    void mouseEnter (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;

private:
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    // Attaches the values to a Band's parameters (0: none), ending any drag or type-in, and names the
    // card and its controls for it.
    void attach (int slot);
    // The controls' states for the shown Band, as it is now.
    void refresh();
    void keyboardMode (bool);
    void openMenu();
    void openStrip();
    void closeStrip();
    void placeStrip();
    bool isFrozen() const;
    juce::Colour bandColour() const;

    // Room around the body for its shadow and arrow tip, which the pointer passes through.
    static constexpr int margin = 32;
    juce::Rectangle<int> bodyArea() const { return getLocalBounds().reduced (margin); }

    EqHost& host;
    BandEditing& editing;
    int slot = 0;
    bool pointerOver = false, menuOpen = false, keyboard = false, lastBypassed = false;
    juce::Rectangle<int> within; // the display, in the parent's coordinates
    bool above = true; // the card is above its handle, its tip pointing down
    float tipX = 0.0f; // the handle's x, in the card's coordinates

    // Named apart from the Band panel's buttons; titled for the shown Band by refresh().
    staple::IconButton bypass { "Hover Card Bypass", staple::Icon::power }, deleteButton { "Hover Card Delete", staple::Icon::close },
        more { "Hover Card Menu", staple::Icon::dropdown };
    // A Shape's icon as a button: the card's Shape, and each of the strip's.
    class ShapeChoice;
    std::unique_ptr<ShapeChoice> shape;
    std::unique_ptr<juce::Component> strip;
    juce::String fixedTitle, lastMappedValue;
    std::unique_ptr<Value> frequency, gain, q, slope;
    std::array<Value*, 4> values() const
    {
        // Layout, initial focus and Tab order all follow the same rows.
        if (fixedTitle.isNotEmpty()) return { frequency.get(), gain.get(), q.get(), slope.get() };
        return { frequency.get(), gain.get(), slope.get(), q.get() };
    }
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SliderAttachment> frequencyAttachment, gainAttachment, qAttachment, slopeAttachment;
    // The values' Bypassed fade.
    staple::Tween fade { staple::tokens::motion::dur2Ms, 1.0f };
};

class HoverCard::Value final : public KeyboardSlider
{
public:
    enum class Kind
    {
        frequency,
        gain,
        q,
        slope
    };
    explicit Value (Kind kind);
    ~Value() override;

    // What it shows: "1.00 kHz" or "85.0 Hz", "+3.00 dB", "Q 0.707"; readOnlyText instead while disabled,
    // unless empty.
    juce::String text();
    juce::String readOnlyText;
    std::function<juce::String (double)> parameterText;
    // Attached to a parameter; without one it shows readOnlyText, disabled.
    bool hasParameter = true;
    std::function<void()> activate;
    bool commitTypedText (const juce::String&);
    bool keyPressed (const juce::KeyPress&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    bool isTypingIn() const { return field != nullptr; }
    juce::TextEditor* getTypeInField() const { return field.get(); }
    bool isBusy() const { return pendingDrag || isMouseDragging() || isTypingIn(); }
    // Ends a drag or a type-in at once, the typed text unused: its Band went.
    void stop();

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void enablementChanged() override;

private:
    double valueDraggedBy (double from, float pixels, bool fine) override;
    void closeField (bool commit);

    void beginTyping();
    void valueChanged() override;
    bool pendingDrag = false;
    bool editingValue = false;
    juce::String original;
    const Kind kind;
    std::unique_ptr<juce::TextEditor> field;
};

} // namespace plugkit::ui::eq
