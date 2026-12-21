#pragma once

// Copied from eq1's plugin/PluginEditor.h (eq1 at dbb1127), in namespace plugkit::ui: its parts that aren't eq1's, as
// a base for a plugin's editor, taking the Session and the plugin's wordmark where eq1's takes eq1's PluginProcessor.
// The window's limits are the Session's (Session::Window), where eq1's are its tokens. eq1's EQ display, Band panel,
// Detection Range bar, Display Range, Output Meter and footer are a plugin's, which it lays out below the header.

#include "EditorTick.h"
#include "HeaderBar.h"
#include "HelpStrip.h"
#include "KeyboardControl.h"
#include "PresetSettings.h"
#include "Session.h"
#include "staple/CachedLayer.h"
#include "staple/LookAndFeel.h"
#include "staple/TooltipWindow.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace plugkit::ui
{

// The native editor's shell, laid out as the Staple window (HANDOFF.md §4, §9B): the header (HeaderBar), the plugin's
// body, its footer and, under the footer, the help strip (HelpStrip), open or closed as the user last left it, over bg0 and three soft highlights (staple::paintWindowBackground). The header and footer keep
// their height; the body takes the rest. The Preset browser opens as a modal over everything. Resizable within the
// Session's window limits, and drawn at the instance's UI Scale through one transform on the content component,
// marked as the overlay layer, so popovers and knob tooltips float in it scaled; everything is drawn as vectors, so it
// stays sharp at any UI Scale and display scale. A plugin that offers a Compact view (Session::View) has the window take
// that view's size and limits while it shows; layOutBody lays out for the view the window shows (showsCompactView). It owns the one tick its components follow the processor on
// (EditorTick), and follows the window's size and UI Scale on it itself, so a restored session shows its own.
//
// For one body, call open (body, footer) to share focus order and sizing.
// An editor with multiple sections adds its components to content() (and its footer's), numbers their Tab order
// from firstFocusOrder, lays them out in layOutBody, and calls open (footer) last in its constructor.
class EditorShell : public juce::AudioProcessorEditor, public EditorTick::Host, private EditorTick::Client
{
public:
    struct Config
    {
        // The plugin's name, which the header shows as its wordmark.
        juce::String wordmark;
        // The parameter Cmd-B toggles: Global Bypass. None when the processor has no parameter with this ID.
        juce::String globalBypassId = plugkit::ui::globalBypassId;
    };

    EditorShell (juce::AudioProcessor& processor, Session& session, Config config);
    ~EditorShell() override;

    // Shared by every editor and by isolated footer studies in the Gallery.
    static void paintFooterBackground (juce::Graphics&, const juce::Component& theme, juce::Rectangle<int> bounds);

    // Restore just the cached window under a panel, in the panel's local coordinates.
    void paintPanelBackground (juce::Graphics&, const juce::Component& panel);
    void paint (juce::Graphics& g) override;
    void paintOverChildren (juce::Graphics&) override;

    // Only live signal graphics follow this fade. Unhosted controls remain active.
    static float signalActivity (const juce::Component& child);
    template <typename Paint>
    static void paintSignal (const juce::Component& child, juce::Graphics& g, Paint draw)
    {
        const float alpha = signalActivity (child);
        if (alpha <= 0.0f) return;
        if (alpha < 1.0f) g.beginTransparencyLayer (alpha);
        draw();
        if (alpha < 1.0f) g.endTransparencyLayer();
    }
    void resized() override;
    // Cmd-Z undoes, Shift-Cmd-Z (or Cmd-Y) redoes and Cmd-B toggles Global Bypass; Ctrl on Windows.
    // With nothing focused, Tab focuses the first control and Shift+Tab the last.
    bool keyPressed (const juce::KeyPress& key) override;
    // Any click in the editor hides the focus ring until a key brings it back. A plugin's override calls this.
    void mouseDown (const juce::MouseEvent& e) override;

    EditorTick& editorTick() override { return ticker; }

    HeaderBar& header() { return headerBar; }
    // The thin strip under the footer that says what the control under the pointer does (Pat, 2026-12-13).
    HelpStrip& helpStrip() { return help; }
    // Sizes the window to the Session's view and UI Scale: the view's logical size, kept within its limits, and
    // resizable unless the view is held to one size. What the plugin's UI Scale menu calls after a pick
    // (UiScaleMenu::onPicked), so the window doesn't wait for the tick.
    void applyUiScale();
    // Whether the window shows the Compact view (Session::View): what the plugin's layOutBody lays out for. It follows
    // the Session's view when the window takes it, on a pick or the tick.
    bool showsCompactView() const { return shownView == Session::View::compact; }
    // Global Bypass on or off, as one undo step: what Cmd-B does.
    void toggleGlobalBypass();

    // The Tab order of the plugin's first component in content(): the header and the Preset browser come before it.
    static constexpr int firstFocusOrder = 3;
    // The space between the footer and the help strip under it.
    static constexpr int helpGap = 4;

protected:
    // Everything the editor shows, laid out in logical pixels (as at 100%) and drawn at the UI Scale through one
    // transform on it. The plugin adds its components here.
    juce::Component& content() { return contentComponent; }
    staple::LookAndFeel& stapleLookAndFeel() { return lookAndFeel; }

    // The last call in the plugin editor's constructor, once its components are in content(): adds footer along the
    // bottom, after them in Tab's order, then takes the LookAndFeel, takes in every control for the editor-wide keys
    // (KeyboardControl) and sizes the window (applyUiScale).
    void open (juce::Component& footer);
    void open (juce::Component& body, juce::Component& footer);

    // Lays out the plugin's components in area: content()'s logical pixels between the header and the footer, inside
    // the window's padding, with a gap above and below. A component may reach outside it (to the window's edge).
    virtual void layOutBody (juce::Rectangle<int> area);

private:
    // Follows the window's size and UI Scale, restored with the plugin's state.
    void tick (double seconds) override;
    bool isActive() const override { return bypassAmount > 0 && bypassAmount < 1; }
    float bypassAmount = 0;

    Session& session;
    const Config config;
    // First, so it outlives every Client below.
    EditorTick ticker;
    // Every component below, and the plugin's, draws with it, so it outlives them all.
    staple::LookAndFeel lookAndFeel;
    // It holds every component below, and the plugin's.
    juce::Component contentComponent;
    // The window's background, drawn again only when the window's size or the scale it is drawn at
    // changes: whatever repaints over it then costs a copy of it.
    staple::CachedLayer<int> background;
    HeaderBar headerBar;
    // Only explicit displayTip requests may use this overlay. Hover descriptions
    // belong to HelpStrip. KnobTooltip manages editable values independently.
    staple::TooltipWindow tooltips { &contentComponent, [] (juce::Component&) { return juce::String {}; } };
    juce::Component* singleBody = nullptr; // owned by the derived editor, like the footer
    juce::Component* footer = nullptr; // the plugin's, once open
    HelpStrip help { contentComponent };
    float scale = 1.0f;
    // What the window last took from the Session, to follow a restored session.
    int shownScalePercent = 0;
    juce::Point<int> shownSize;
    Session::View shownView = Session::View::full;
    bool applyingScale = true; // until the window first takes its size

    // Last, so it lets go of the shell's controls before they go; the plugin's go first, and it holds them safely.
    KeyboardControl keyboard;
};

} // namespace plugkit::ui
