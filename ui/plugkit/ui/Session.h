#pragma once

// New in plugkit, lifted from eq1's plugin/PluginProcessor.h and plugin/PluginProcessor.cpp (eq1 at dbb1127): the
// edit history, A/B Compare, the Preset Library and the window's state its processor holds, with presetState,
// loadPreset and the save and restore order of its getStateInformation and setStateInformation. The restore rule is
// comp1's: an infinity at a parameter's own range end is kept, where eq1's restores the default, and a parameter the
// state lacks is added at its default explicitly, which eq1 leaves to replaceState (PresetSettings.h). Lock Mix is
// plugkit's own.

#include "ABCompare.h"
#include "EditHistory.h"
#include "PresetLibrary.h"
#include "PresetSettings.h"
#include "UserSettings.h"

#include <optional>

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <functional>
#include <vector>

namespace plugkit::ui
{

// The Plugin Shell's session state, which a plugin's processor owns, built after its parameters: the undo
// history of the editor's edits (EditHistory), A/B Compare (ABCompare), the Preset Library (PresetLibrary), and the
// editor window's logical size and UI Scale. The editor's widgets (PresetBar, CompareGroup, UiScaleMenu) take it.
//
// Saved with the session: every host parameter, A/B Compare's side, the other side's settings and each side's
// Loaded Preset, the window's size (each view's), the UI Scale once the instance has one, the view when it is Compact (as editorView, leaving a plugin its own "view"), Lock Mix when the plugin names a Mix, the
// version, and what the plugin adds itself (its view). Not saved: the undo history, which empties on restore, the Loaded Preset's folder, and the
// plugin's transient state, which the plugin clears itself before restoring.
//
// A Preset holds every Preset setting (Config::isPresetSetting) as plain values with the version, and nothing of the
// view, UI Scale or window size. Loading one is one undo step: the settings it lacks go to their defaults, the rest
// (Global Bypass, the view) is untouched, an older format migrates first, and anything that isn't a Preset changes
// nothing. Modified compares only Preset settings. Neither the window's size nor its UI Scale is an undo step or
// makes a side Modified.
//
// Lock Mix, offered when the plugin names its Mix parameter (Config::mixParameterId), keeps Mix where it is while a
// Preset loads, from the browser, ‹ › or a file alike: everything else loads as saved, and the Loaded Preset holds
// Mix's value as kept, so the side isn't Modified. Off, Mix loads as saved. Lock Mix is in no Preset or A/B side, and
// switching it is no undo step and doesn't make a side Modified; undoing a load leaves it as it is.
//
// Message thread only, except compareSide(), the window's size, saved() and restore().
class Session
{
public:
    // The window's logical size (as at 100% UI Scale): a new instance's, and the limits a restored one is held to.
    struct Window
    {
        juce::Point<int> defaultSize, minimum, maximum;
    };

    struct Config
    {
        // The settings a Preset and each A/B side hold: by default every parameter but Global Bypass.
        IsPresetSetting isPresetSetting = everyParameterButGlobalBypass;
        // Names the User Preset folder (Documents/<productName>/Presets), the per-user settings' folder and their
        // lock (UserSettings).
        juce::String productName;
        // A Preset file's extension, with its dot, and a Preset's root type, the saved state's type (empty for the
        // parameters' state's type).
        juce::String presetFileExtension;
        juce::Identifier presetType;
        // The plugin's Factory Presets, from its own juce_add_binary_data.
        std::vector<PresetLibrary::FactoryPresetData> factoryPresets;
        // The version of the saved state's format, which saved() and presetState() write, and the plugin's
        // migration, which brings an older state up to it one version at a time (ABCompare::initialState() is the
        // A/B Compare child of a state from before it). Each plugin owns its version history.
        int stateVersion = 1;
        std::function<void (juce::ValueTree&)> migrate;
        Window window;
        // Where User Presets are kept (empty for Documents/<productName>/Presets) and the per-user settings file
        // (empty for none, so nothing is kept: UserSettings::defaultFile (productName) is the plugin's).
        juce::File presetFolder, userSettingsFile;
        // The ID of the plugin's Mix parameter, the Dry/Wet balance Lock Mix keeps; empty for none, so the plugin
        // offers no Lock Mix. It must name a Preset setting, or Lock Mix isn't offered.
        juce::String mixParameterId;
        // The Compact view's window, as window is the Full view's: its logical size in a new instance and its limits.
        // Limits that are its size keep it to that one size, not resizable (limiter1's). None (a default size of 0, 0)
        // for a plugin that offers only its Full view.
        Window compactWindow {};
        // Non-parameter settings shared by Presets, A/B Compare and undo.
        // A settings-only Preset preserves these. A session replaces them.
        PresetData presetData {};
        // Keep a single logical window when both layouts have identical size limits.
        bool sharedViewSize = false;
    };

    // The editor's two views, as FabFilter Pro-L 2 has them (Pat, 2026-12-13). Full, every plugin's and the one a new
    // instance opens in, is the whole editor: its display, main row and panels, within Config::window. Compact, for a
    // plugin that offers it (Config::compactWindow), is its main controls and meters alone, for when the plugin should
    // take little of the screen, within its own window. The UI Scale menu switches them; the UI Scale applies to both.
    // Each view keeps its own size. Saved with the session, not in Presets, not undoable.
    enum class View
    {
        full,
        compact
    };

    Session (juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& parameters, Config config);
    juce::AudioProcessorValueTreeState& parameterState() { return parameters; }

    // The undo history of the editor's edits. It outlives the editor, and restoring a session empties it.
    EditHistory& editHistory() { return history; }

    // A/B Compare: which side the host parameters hold, from any thread; selecting a side and copying the side
    // you're on to the other side, each one undo step.
    CompareSide compareSide() const { return compare.side(); }
    void selectCompareSide (CompareSide side) { compare.select (side); }
    void copyToOther() { compare.copyToOther(); }

    PresetLibrary& presetLibrary() { return library; }
    // The settings a Preset holds, from the side you're on, in the saved state's format.
    juce::ValueTree presetState();
    // Puts a Preset's settings on the side you're on and makes it the side's Loaded Preset, named name, as one undo
    // step, bringing an older version of the format up to date first. Anything that isn't a Preset changes nothing
    // and returns false. folder is where the browser lists it, empty for a Preset from elsewhere
    // (ABCompare::loadedPresetFolder).
    bool loadPreset (const juce::ValueTree& preset, const juce::String& name, const juce::String& folder = {});
    // The side you're on was saved as a Preset (presetState()) named name, into folder: it becomes the side's Loaded
    // Preset, as one undo step.
    void presetSaved (const juce::ValueTree& preset, const juce::String& name, const juce::String& folder = {})
    {
        compare.presetSaved (preset, name, folder);
    }
    // Lock Mix: whether the plugin offers it (it names a Mix parameter that a Preset holds), and whether it is on,
    // from any thread. Off in a new instance and in a session saved without it; setting it does nothing without a
    // Mix. Saved with the session, not in Presets, not undoable.
    bool offersLockMix() const { return mix != nullptr; }
    bool isMixLocked() const { return mixLocked.load(); }
    void setMixLocked (bool locked);

    // The Loaded Preset of the side you're on, or an empty name for none; the folder it was last loaded or saved
    // in, in memory only (ABCompare); and whether the side is Modified.
    juce::String loadedPresetName() const { return compare.loadedPresetName(); }
    juce::String loadedPresetFolder() const { return compare.loadedPresetFolder(); }
    bool isLoadedPresetModified() const { return compare.isModified(); }

    // The editor's window: its size in logical pixels (as at 100%), from any thread, and its UI Scale in percent
    // (one of uiScale::percents). Saved with the session, not in Presets, not undoable.
    const Window& window() const { return config.window; }
    const Window& windowFor (View view) const { return view == View::compact && offersCompactView() ? config.compactWindow : config.window; }
    // The window's size in a view, which each view keeps: editorSize() and setEditorSize() are the Full view's.
    juce::Point<int> editorSize (View view = View::full) const;
    void setEditorSize (juce::Point<int> logical, View view = View::full);
    // The view, from any thread, and whether the plugin offers Compact. Setting Compact does nothing without it.
    bool offersCompactView() const { return config.compactWindow.defaultSize.x > 0 && config.compactWindow.defaultSize.y > 0; }
    View view() const { return currentView.load(); }
    void setView (View view);
    // The view's window, its size and limits: the Full view's (window()) or the Compact view's.
    // An instance that has never had a UI Scale, new or from a session saved before it, takes the one last picked
    // in any instance here (UserSettings), and keeps it from then on.
    int uiScalePercent();
    // The UI Scale picked by hand: this instance's, and the default for new ones.
    void pickUiScale (int percent);
    // Whether the help strip is open: the user's, across instances (UserSettings), open until they first close it.
    // Message thread only; not saved with the session, not undoable.
    bool isHelpStripOpen();
    void setHelpStripOpen (bool open);

    // The session to save, from any thread: A/B Compare's race-safe copy of the parameters' state
    // (ABCompare::savedState), with the version, the window's size, the UI Scale once the instance has one, the view
    // when it is Compact and Lock Mix when the plugin offers it. The
    // plugin adds its view's properties and children to it, then writes it out.
    juce::ValueTree saved() const;

    // Reads and removes the plugin's own view properties and children from a state being restored.
    using ViewReader = std::function<void (juce::ValueTree& state)>;
    // Restores a saved session, from any thread, as hosts restore from theirs: one of another type (not the saved
    // state's) changes nothing and returns false. In order, it runs the plugin's migration, takes off the version,
    // reads and takes off the window's size, UI Scale, view and Lock Mix (Full unless the session saved Compact and
    // the plugin offers it), calls readView, takes off the A/B Compare child and
    // restores it (none puts the settings on A, with B a copy), restores the parameters, and empties the undo
    // history. A parameter's saved value restores as restoredPlainValue() gives it, one the state lacks at its
    // default, and what the state holds that this version doesn't know is kept and saved again as it was
    // (sanitiseSavedSettings). Clearing the plugin's transient state is the plugin's, before it calls this.
    bool restore (juce::ValueTree state, const ViewReader& readView = {});

private:
    juce::AudioProcessorValueTreeState& parameters;
    const Config config;
    const juce::Identifier presetType; // config's, or the saved state's type
    EditHistory history;
    ABCompare compare;
    PresetLibrary library;
    UserSettings userSettings;
    // Kept out of the parameter state, which a host may save from another thread, and written into a copy of it
    // when saving.
    std::atomic<int> editorWidth, editorHeight, compactWidth, compactHeight;
    std::atomic<int> uiScale { 0 }; // 0 until the instance has one
    std::atomic<View> currentView { View::full };
    std::optional<bool> helpStripOpen; // read from UserSettings when first asked
    juce::RangedAudioParameter* const mix; // the Mix Lock Mix keeps, or nullptr when the plugin offers no Lock Mix
    std::atomic<bool> mixLocked { false };

    JUCE_DECLARE_NON_COPYABLE (Session)
};

} // namespace plugkit::ui
