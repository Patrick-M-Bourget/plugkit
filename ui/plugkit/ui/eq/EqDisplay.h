#pragma once

// Copied from eq1's plugin/EqDisplay.h (eq1 at d715e43), made generic: it edits any plugin's Bands through BandEditing
// and asks EqHost for the rest, and a Band set of any size draws as eq1's 24 do. Listed in eq1#231. Opt-in for a
// plugin beyond eq1: paintUnder and paintOver draw its own curves under the Bands' and over them (reverb1's decay per
// Frequency), and fixed Bands (BandParameters::setFixed) show its own controls as Bands.

#include "plugkit/ui/display/CachedGradientFill.h"
#include "plugkit/ui/display/DisplayFades.h"
#include "plugkit/ui/display/GridLayer.h"
#include "plugkit/ui/eq/BandEditing.h"
#include "plugkit/ui/eq/CurvesLayer.h"
#include "plugkit/ui/eq/EqHost.h"
#include "plugkit/ui/eq/GhostLayer.h"
#include "plugkit/ui/eq/HoverCard.h"
#include "plugkit/ui/AnalyzerSettings.h"
#include "plugkit/ui/AnalyzerSpectrum.h"
#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/GlobalBypassFade.h"
#include "plugkit/ui/staple/Painting.h"
#include "plugkit/ui/staple/Tokens.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <optional>
#include <set>
#include <vector>

namespace staple { class DisplayRangeChip; }
namespace plugkit::ui::display { struct AnalyzerFrame; }

namespace plugkit::ui::eq
{
class BandPanel;
class DetectionRangeBar;


// The EQ curve with a handle per Band, over the Analyzer's pre-EQ, post-EQ and Sidechain spectra.
// Double-click adds a Bell; a ghost Bell follows the mouse over empty space to show where. Click a
// handle, or inside a Band's filled curve, to select it (a click on empty space clears the selection);
// drag moves the selected Bands (Shift or Cmd-click to select several, or drag a box around them, or
// Cmd/Ctrl+A for all); the wheel changes Q; Delete removes the selected Bands; Cmd/Ctrl+X, C and V Cut,
// Copy and Paste them, as the Band menu does, while the display has keyboard focus (a host may take
// these keys first). The arrow keys move the selected Bands, a semitone or 0.5 dB as heard per press
// (0.1 semitone or 0.05 dB with Shift), a held key being one undo step. Tab reaches each Band in use, in
// Frequency order (the order kept while a Band has focus), which selects it alone, then its Dynamic
// Range Handle if shown; Delete then moves focus to the next Band. Right-click opens the Band menu
// (BandMenu.h) for the selection, which a Band outside it becomes first; on empty space it offers Paste
// and Select All. Holding a handle still Solos its Band until the mouse is released. Pressing on the
// spectrum, away from the handles, grabs its peak there (Spectrum Grab). The ▲▼ Dynamic Range Handle of
// the selected Band, and of each Dynamic Band, sets its Dynamic Range: drag it, double-click it to clear
// it, or ↑/↓ while it has focus. A Dynamic Band's curve follows its Live Gain, and the selected one has
// a wash between its curves at Gain and Gain + Dynamic Range. Hovering a handle or a curve lights the
// Band's curve. Resting on a handle shows its Hover Card (HoverCard.h): another handle's replaces it at
// once, and it hides a moment after the pointer leaves handle and card unless held there, or at once on
// a press elsewhere or when its Band goes. Global Bypass fades every curve and handle to its bypassed
// look (plugin/display/).
// The curve comes from the Engine's own response maths (eq1/Response.h). A handle beyond the Display
// Range sits at its edge; a Heard Gain changed to beyond it zooms the range out, once any drag has
// ended. A screen reader reads the display as a group, "EQ display", of the Bands in use, each named
// "Band 4" with its stored settings as its value (spokenBand), announced again whenever the Band moves,
// and each shown Dynamic Range Handle, "Band 4 Dynamic Range Handle". It paints no background: the
// window's (staple/WindowBackground.h) shows through, and its edges fade into it, so its parent is the
// window's content. It follows the Bands, the Analyzer and the Live Gains on the editor's tick
// (EditorTick), which it keeps at 60 Hz while the Analyzer shows, a curve fades, a Live Gain moves, a
// handle is held, the pointer rests on a handle, the Hover Card is up or a message shows.
class EqDisplay final : public juce::Component, private EditorTick::Client
{
public:
    EqDisplay (EqHost& host, BandEditing& editing);

    // Set once before the first frame. A loop can show subsequent passes of the summed response.
    EqFrame::Response responseDb = nullptr;
    int passes = 1;
    // Time effects use one editable card for both hover and a single-node drag.
    bool cardDuringDrag = false;

    // A plugin's own curves, in the display's coordinates: under the Bands' curves (over the Analyzer) and over them
    // (under the handles). Each is called on every paint; call repaint() when what it draws changes.
    std::function<void (juce::Graphics&, const DisplayGeometry&)> paintUnder, paintOver;

    // The built-in Analyzer or a spectrum supplied by another layer in paintUnder,
    // sharing this display's fill cache and device-pixel alignment.
    void paintAnalyzer (juce::Graphics&, const DisplayGeometry&, const display::AnalyzerFrame&);

    // Opt-in: the help strip's line for the display itself, over empty space and once the pointer leaves (eq1's
    // "Double-click to add a Band..."), and its title. Without one the strip asks for a pointer on a control there.
    void setDisplayHelp (const juce::String& text, const juce::String& title);
    ~EqDisplay() override;

    // Called with the Band Slot to show in the Band panel, or 0 when none is selected, when that slot
    // changes.
    std::function<void (int)> onSelectionChanged;
    // Selects one Band alone, as a click on its handle does (the Band panel's ‹ and ›).
    void selectBand (int slot) { select ({ slot }); }
    const std::set<int>& selection() const { return selected; }
    // A right-click at position, short of showing its menu: a Band there outside the selection is selected
    // alone first. Returns the Band menu for the selection, or Paste and Select All on empty space.
    juce::PopupMenu rightClickAt (juce::Point<float> position);
    // A press anywhere in the editor, which hides the Hover Card unless it is on the card or its strip.
    void pressedInEditor (const juce::Component* pressed);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    bool keyPressed (const juce::KeyPress& key) override;
    bool keyStateChanged (bool isKeyDown) override;
    void focusLost (FocusChangeType cause) override;
    void resized() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;

    // What a screen reader reads as a Band's value: "Bell, 1000.0 Hz, +3.50 dB, Q 0.707", Gain left
    // out on Shapes without one, then "Bypassed" and "Dynamic Band" when they apply.
    juce::String spokenBand (int slot) const;

    // The ghost Bell, while it shows: following the mouse over empty space (no handle, Dynamic Range
    // Handle or Band's curve under it), or resting at 1 kHz with no Bands; never while the mouse is pressed, a menu is
    // open, the Hover Card is up or every Band Slot is in use.
    std::optional<Ghost> ghost() const;

    // The Band whose handle draws the Solo cue: the Soloed one, whichever holder Solos it, or 0.
    int soloCueSlot() const { return frame().soloedSlot; }
    // Cancel a pending or active node audition without changing the band or its drag.
    void releaseSolo();

    // What the display has built since it opened, for a test of what a frame does: the curves it has
    // designed (display::CurveCache) and how many times it has placed its handles, reading out what
    // changed (placeHandles). An Analyzer frame with the Bands unchanged does neither.
    const CurveCache& curveCache() const { return curves; }
    int handlePlacements() const { return placements; }
    // The spectrum the Analyzer shows for a tap, for a test of what it shows.
    const AnalyzerSpectrum& spectrum (Tap tap) const;

private:
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    // A Band's place in Tab's order: an element at its handle that takes keyboard focus. The display
    // keeps the mouse.
    class BandHandle;
    std::vector<std::unique_ptr<BandHandle>> handles;
    // A Dynamic Range Handle's place in Tab's order, after its Band's: an element over the handle, shown
    // while it is, that takes keyboard focus. ↑/↓ step the Band's Dynamic Range.
    class DynamicRangeHandleElement;
    std::vector<std::unique_ptr<DynamicRangeHandleElement>> dynamicRangeHandleElements;
    // Puts each Band in use's element at its handle, and each shown Dynamic Range Handle's over it, and
    // orders them by Frequency, each Dynamic Range Handle after its Band, unless one has focus. Each
    // element announces its value if it changed.
    void placeHandles();
    int placements = 0; // how many times
    int dynamicRangeHandleAt (juce::Point<float> position) const; // the Band whose Dynamic Range Handle is there, or 0
    // The Dynamic Range Handle's arrow keys: Dynamic Range by dB, one undo step until the key is released.
    void stepDynamicRange (int slot, double db);
    int focusedSlot() const; // the Band whose element has keyboard focus, or 0
    // Moves the selected Bands by the arrow keys; the undo step lasts until the key is released or the
    // display and its Bands lose focus.
    void nudgeSelection (double semitones, double heardDb);
    void endHeldNudge();
    bool nudging = false;

    void tick (double seconds) override;
    bool isActive() const override { return wantsFrames; }
    bool wantsFrames = false; // as the last tick found it (isActive)
    // Keep the initial decay smooth across large host blocks, then let idle ticks
    // finish the decay and check for resumed processing.
    double analyzerQuietSeconds = 0.0;
    // Drain even hidden taps. Returns whether the display needs repainting.
    bool updateAnalyzer (double seconds);
    // Where a spectrum is drawn at x, with Analyzer Tilt: the top of the display is 0 dB, the bottom
    // the Analyzer's range below.
    float spectrumYAt (const AnalyzerSpectrum& spectrum, float x) const;
    // The spectrum Spectrum Grab reads peaks from, and Peak Hold holds: post-EQ when shown, else
    // pre-EQ, else none.
    AnalyzerSpectrum* spectrumToGrab();

    // Frequency runs on a log scale from 10 Hz to 30 kHz; dB over +/- the display range. The layers in
    // plugin/display/ draw with it.
    DisplayGeometry geometry() const;
    float xOf (double frequency) const;
    double frequencyAt (float x) const;
    float yOf (double db) const;
    double dbAt (float y) const;
    juce::Point<float> handleOf (const DisplayBand& band) const;
    // The Gain a Band is drawn with: its Live Gain from the Engine while it is a Dynamic Band.
    double drawnGain (int slot, const DisplayBand& band) const;
    int slotAt (juce::Point<float> position) const; // 0 when no handle is there
    // What the help strip under the footer says with the pointer at position: a handle's help, else none.
    void showHelpAt (juce::Point<float> position);
    // What the layers draw this frame, and the Band whose filled curve is at a point, or 0.
    EqFrame frame() const;
    int bandAreaAt (juce::Point<float> position) const;
    // The Band curves as paths, designed again only when what they show changes (display::CurveCache),
    // brought up to date wherever they are read: a cache, so from const reads too.
    mutable CurveCache curves;
    // The Band whose filled curve is under the pointer (bandAreaAt), found once per pointer position
    // and set of curves rather than on every frame the ghost or the hover asks.
    struct PointerArea
    {
        juce::Point<float> pointer;
        int generation = 0; // curves.generation() it was found at
        int slot = 0;
    };
    mutable std::optional<PointerArea> pointerArea;
    int areaUnderPointer() const; // while the pointer is over the display

    void select (std::set<int> slots);
    void selectAll();
    void deleteSelection();
    // The selected Bands onto the system clipboard, and the clipboard's Bands into the free Band
    // Slots, selected; false when the clipboard holds no eq1 Bands (true with them, even when no free
    // slot leaves nothing to paste).
    void copySelection();
    bool paste();
    void showMenu (const juce::MouseEvent& e);
    juce::PopupMenu menuForSlot (int slot);

    EqHost& host;
    BandEditing& editing;
    const int slots;

    AnalyzerSpectrum preEq, postEq, sidechain;
    AnalyzerSettings analyzer; // taken once a frame
    AnalyzerSpectrum* held = nullptr; // the spectrum Peak Hold is drawn for, if any
    std::array<bool, 3> spectrumShown {}; // Pre-EQ, Post-EQ and Sidechain, as the last frame showed them
    std::vector<float> tapSamples; // read from the taps each frame
    // The Bands as heard: their Gain and Dynamic Range under Gain Scale. The display draws, and the
    // mouse moves, these (BandEditing takes Gains as heard).
    std::vector<DisplayBand> heardSettings() const;
    std::vector<DisplayBand> shown; // what was drawn last, as heard, refreshed on the tick
    std::vector<double> shownLiveGains;
    mutable std::vector<double> drawnGains;  // written by frame(), read by the layers it hands them to

    std::set<int> selected;
    int panelSlot = 0; // the slot onSelectionChanged last reported
    std::set<int> selectedBeforeMarquee; // Shift or Cmd adds the marquee to it
    bool dragging = false;
    int pendingDetector = 0; // A dim detector node activates only after an intentional drag.
    int overlapCandidate = 0; // A click on a stacked detector node can select the next one.
    // Spectrum Grab, from the press until the mouse moves: only a drag makes the Bell, so a click or a
    // double-click on the spectrum doesn't.
    std::optional<double> grabFrequency;
    bool grabbing = false; // the drag sets only the grabbed Band's Gain
    // A Dynamic Range Handle's drag: the Band, and its range's heard end when the drag began.
    int rangeDragSlot = 0;
    double rangeDragStartEnd = 0.0;

    // Solo: a handle held still this long Solos its Band until the mouse is released.
    static constexpr juce::uint32 soloHoldMilliseconds = 350;
    int heldSlot = 0; // the handle being held, before it Solos or the mouse moves
    juce::uint32 heldSince = 0;
    int soloedSlot = 0; // the Soloed Band as last drawn, whichever holder Solos it
    void showSolo();
    // How far the mouse moves before a press counts as a drag, in pixels.
    static constexpr int dragThreshold = 3;
    std::optional<juce::Rectangle<float>> marquee;
    // A press on empty space: a drag past dragThreshold draws a marquee, a click selects by curve.
    bool pressedOnEmpty = false, pressAdding = false;
    juce::Point<float> dragStart;
    int shownRangeDb = 0;
    juce::uint32 allInUseMessageUntil = 0; // shows "All 24 Bands are in use" until this time

    // The curves' fades, all stepped on the tick: each Band's hover (the handle under the
    // mouse) and Global Bypass's (plugkit::ui::GlobalBypassFade), read from its parameter each frame.
    // Each runs from 0 to 1.
    juce::String displayHelp, displayHelpTitle; // setDisplayHelp
    int hoveredSlot = 0;
    std::optional<juce::Point<float>> pointer; // the mouse, while over the display
    float ghostFade = 0.0f;                    // the ghost Bell's fade in, from when it appears
    std::vector<float> hoverFades;
    plugkit::ui::GlobalBypassFade globalBypassFade;

    // The Hover Card, in the editor's overlay layer so it draws over the Band panel. It shows once the
    // pointer has rested on a handle (restingSlot's, from restingSince) for hoverCard::restMs.
    HoverCard card;
    struct CardWatch final : juce::MouseListener, juce::KeyListener
    {
        explicit CardWatch (EqDisplay& owner) : display (owner) {}
        EqDisplay& display;
        void mouseDown (const juce::MouseEvent& event) override;
        bool keyPressed (const juce::KeyPress&, juce::Component*) override;
    } watch { *this };
    juce::Component::SafePointer<juce::Component> watching;
    void watchEditor (juce::Component*);
    bool onCardPath (int slot) const;
    int restingSlot = 0;
    juce::uint32 restingSince = 0;
    // Since when the pointer has been off the shown card and its handle: it hides hoverFadeMs later.
    std::optional<juce::uint32> cardLeftSince;
    // Shows the card for a Band at its handle, or moves it there; hides it.
    void showCard (int slot);
    void hideCard();
    // On the tick: shows the card once the pointer has rested long enough, and keeps it at its handle.
    void updateCard();
    // The mouse is pressed here: a drag, a marquee, a Dynamic Range Handle or a Spectrum Grab under way.
    bool isPressed() const;

    // The window's background under the display's edges (plugkit::ui::display::DisplayFades), built again
    // only when the display's place in the window, its size or the scale it is drawn at changes.
    plugkit::ui::display::DisplayFades edgeFades;
    // The labels, each drawn once into an image and from it on every frame until it changes
    // (display::CachedLabels): the grid's, and the Analyzer's dB scale.
    display::CachedLabels gridLabelImages, analyzerLabelImages;
    display::CachedGradientFill analyzerFill;
    // The handles' shadows, each drawn once per size, scale and place within a pixel.
    staple::SoftShadowCache handleShadows;
    // Moves every fade on by seconds, the tick's (EditorTick::Client::tick: at most 0.25 s after a
    // stall); true while any of them moved.
    bool stepFades (double seconds);
};

// EQ1's full editor and its Gallery study share the same selection, help and overlay anchoring.
// Embedded EQ displays can still supply their own editing controls.
void connectBandControls (EqDisplay&, BandPanel&, DetectionRangeBar&, staple::DisplayRangeChip&);
void layOutBandControls (const EqDisplay&, BandPanel&, DetectionRangeBar&, staple::DisplayRangeChip&);

} // namespace plugkit::ui::eq
