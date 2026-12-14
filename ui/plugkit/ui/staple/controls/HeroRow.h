#pragma once

// New in plugkit: the middle of the main panel's row (staple::mainPanel, MainPanelRow.h), the main knobs that
// limiter1's Body and comp1's Compressor section each laid out by hand (limiter1 at 45261a8, comp1 at 987322a), large
// knobs with eq1's slide-out panel opening beside one of them. One row, two pieces: MainPanelRow.h lays the row out,
// and this is always its knobs, so every plugin's main row opens its panels the same way (Pat, 2026-12-13: every UI
// piece lives in plugkit, no drift).

#include "../../EditorTick.h"
#include "HeroControl.h"
#include "IconButton.h"
#include "MainPanelRow.h"
#include "SlideOutPanel.h"
#include "Tween.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace staple
{

// The main knobs of the main panel's row (mainPanel::layOut's heroes rectangle): large controls (HeroControl) side
// by side, centred in the row, mainPanel::heroColumn wide and mainPanel::heroGap apart. Beside any of them can sit a
// slide-out panel (SlideOutPanel, eq1's dynamics section) that a » just right of its title opens and closes, as eq1's
// opens beside its Gain: the panel slides open right of its knob, centred on the knob's face, and the controls after it move aside
// as it slides; the » turns to « while open. The row's ideal width follows the slide, frame by frame, so its owner can
// widen what holds it (a floating slab) as the panel opens (onWidthChange).
//
// The heroes and panels are the caller's; the row places them and makes them its children. The side controls either
// side of the knobs are mainPanel::layOut's, outside this row. The row owns each panel's », which the caller can reach
// (opener) to put it in Tab's order. A panel starts closed, and opens or closes on a click on its », on showPanel, and
// on nothing else; whether one is open is the caller's to keep (a session's, as limiter1's and comp1's are not).
//
// A panel can hold a whole section that works whether it is open or not (delay1's Duck & Gate on its Mix). Then its »
// lights in the section's colour while the section is on (setSectionOn), closed as well as open, so a closed panel still
// shows that it is at work; a screen reader reads "On" as the »'s description. The row reads whether it is on on the
// editor's tick.
class HeroRow final : public juce::Component, private plugkit::ui::EditorTick::Client
{
public:
    HeroRow();
    ~HeroRow() override;

    // Adds hero at the row's end. With a panel, adds the » that opens it beside hero's title, named openerName (as a
    // screen reader reads it) and with help as its line in the help strip.
    void add (HeroControl& hero, SlideOutPanel* panel = nullptr, const juce::String& openerName = {},
              const juce::String& help = {});
    // The knobs' width as the panels stand now, mid-slide included (mainPanel::heroesWidth): what to give
    // mainPanel::slabWidth and mainPanel::layOut.
    int idealWidth() const;
    int idealHeight() const;
    // Where the knobs' faces are centred, from the row's top: what mainPanel::layOut centres the sides on. A hero with
    // toggles above its knob (HeroControl::setTopIcons) moves every knob down by their room, so the faces stay in line.
    int faceCentreY() const;

    // The » that opens hero's panel, or null when it has none.
    IconButton* opener (const HeroControl& hero);
    bool isPanelOpen (const HeroControl& hero) const;
    // Opens or closes hero's panel, easing over motion::dur3Ms when animate, else at once.
    void showPanel (const HeroControl& hero, bool open, bool animate);

    // Lights hero's » in colour while isOn() is true, read on the editor's tick and at once; without isOn (the default)
    // the » rests in text3 closed and text1 open, as before.
    void setSectionOn (const HeroControl& hero, std::function<bool()> isOn, juce::Colour colour);
    // Whether hero's » shows its section on, as last read.
    bool isSectionLit (const HeroControl& hero) const;

    // Told on every frame of a slide, and at once on a jump: the ideal width has changed.
    std::function<void()> onWidthChange;
    // Told when a panel starts to open or close, by its » or showPanel (comp1 lets go of Detection Audition on closing).
    std::function<void (HeroControl& hero, bool open)> onPanelShown;

    void resized() override;

    // The space either side of an open panel.
    static constexpr int panelGap = 10;
    // The room an open panel takes in the row, its gaps included.
    static int openPanelWidth() { return tokens::slideOut::width + 2 * panelGap; }
    // The room panel takes when open: its idealWidth (wider with one knob and its ring) and the gaps.
    static int openPanelWidth (const SlideOutPanel& panel) { return panel.idealWidth() + 2 * panelGap; }

private:
    // The room above the knobs: the tallest toggles any hero has over its knob.
    int knobsTop() const;
    struct Entry
    {
        HeroControl* hero = nullptr;
        SlideOutPanel* panel = nullptr;
        std::unique_ptr<IconButton> chevron;
        std::unique_ptr<Tween> slide;
        std::function<bool()> isOn;
        juce::Colour onColour;
        bool lit = false;
    };

    void tick (double seconds) override;
    // Reads whether entry's section is on and colours its » for that and for whether its panel is open.
    void showOpener (Entry& entry);

    Entry* find (const HeroControl& hero);
    const Entry* find (const HeroControl& hero) const;

    std::vector<Entry> entries;
    int focusOrder = 0;
};

} // namespace staple
