// New in plugkit, lifted from eq1's plugin/PluginProcessor.cpp (eq1 at dbb1127): presetState, loadPreset, the
// window's size and UI Scale, and the save and restore of getStateInformation and setStateInformation, with comp1's
// restore rule (Session.h), and plugkit's own Lock Mix.

#include "Session.h"

#include "UiScale.h"

namespace plugkit::ui
{

namespace
{
const juce::Identifier versionProperty { "version" }, editorWidthProperty { "editorWidth" }, editorHeightProperty { "editorHeight" },
    uiScaleProperty { "uiScalePercent" }, lockMixProperty { "lockMix" }, viewProperty { "editorView" },
    compactWidthProperty { "compactWidth" }, compactHeightProperty { "compactHeight" };
// What a session saved in the Compact view holds as its view.
const juce::String compactViewText { "compact" };
// Where sessions saved on Dec 13 2026, before editorView, held it. A plugin's own "view" (delay1's Trail or Field,
// reverb1's, comp1's) is its own: only "compact" there is the Session's, and anything else is left for the plugin.
const juce::Identifier formerViewProperty { "view" };

// The parameter named id, when it is a Preset setting: the Mix Lock Mix keeps.
juce::RangedAudioParameter* presetSettingNamed (juce::AudioProcessorValueTreeState& parameters,
                                                const juce::String& id,
                                                const IsPresetSetting& isPresetSetting)
{
    auto* parameter = id.isEmpty() ? nullptr : parameters.getParameter (id);
    return parameter != nullptr && isPresetSetting (*parameter) ? parameter : nullptr;
}
} // namespace

Session::Session (juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& p, Config c)
    : parameters (p),
      config (std::move (c)),
      presetType (config.presetType.isValid() ? config.presetType : parameters.state.getType()),
      history (processor),
      compare (parameters, history, config.isPresetSetting, config.presetData),
      library ({ config.productName,
                 config.presetFileExtension,
                 presetType,
                 config.factoryPresets },
               config.presetFolder),
      userSettings (config.productName, config.userSettingsFile),
      editorWidth (config.window.defaultSize.x),
      editorHeight (config.window.defaultSize.y),
      compactWidth (config.compactWindow.defaultSize.x),
      compactHeight (config.compactWindow.defaultSize.y),
      mix (presetSettingNamed (parameters, config.mixParameterId, config.isPresetSetting))
{
}

juce::ValueTree Session::presetState()
{
    auto result = capturePresetSettings (parameters, config.isPresetSetting, presetType);
    if (config.presetData)
        result.appendChild (config.presetData.capture().createCopy(), nullptr);
    return result.setProperty (versionProperty, config.stateVersion, nullptr);
}

bool Session::loadPreset (const juce::ValueTree& preset, const juce::String& name, const juce::String& folder)
{
    if (! preset.hasType (presetType))
        return false;
    auto settings = preset.createCopy();
    if (config.migrate)
        config.migrate (settings);
    compare.loadPreset (settings, name, folder, isMixLocked() ? mix : nullptr);
    return true;
}

void Session::setMixLocked (bool locked)
{
    if (offersLockMix())
        mixLocked = locked;
}

juce::Point<int> Session::editorSize (View which) const
{
    if (which == View::compact && offersCompactView() && ! config.sharedViewSize)
        return { compactWidth.load(), compactHeight.load() };
    return { editorWidth.load(), editorHeight.load() };
}

void Session::setEditorSize (juce::Point<int> logical, View which)
{
    if (logical.x <= 0 || logical.y <= 0)
        return;
    if (which == View::compact && ! config.sharedViewSize)
    {
        if (offersCompactView())
        {
            compactWidth = logical.x;
            compactHeight = logical.y;
        }
        return;
    }
    editorWidth = logical.x;
    editorHeight = logical.y;
}

int Session::uiScalePercent()
{
    if (uiScale.load() == 0)
        uiScale = userSettings.uiScalePercent();
    return uiScale.load();
}

bool Session::isHelpStripOpen()
{
    if (! helpStripOpen.has_value())
        helpStripOpen = userSettings.helpStripOpen();
    return *helpStripOpen;
}

void Session::setHelpStripOpen (bool open)
{
    helpStripOpen = open;
    userSettings.setHelpStripOpen (open);
}

void Session::setView (View view)
{
    currentView = view == View::compact && offersCompactView() ? View::compact : View::full;
}

void Session::pickUiScale (int percent)
{
    if (! uiScale::isOffered (percent))
        return;
    uiScale = percent;
    userSettings.setUiScalePercent (percent);
}

juce::ValueTree Session::saved() const
{
    auto state = compare.savedState();
    state.setProperty (versionProperty, config.stateVersion, nullptr);
    state.setProperty (editorWidthProperty, editorWidth.load(), nullptr);
    state.setProperty (editorHeightProperty, editorHeight.load(), nullptr);
    if (const int percent = uiScale.load(); percent != 0)
        state.setProperty (uiScaleProperty, percent, nullptr);
    if (offersCompactView())
    {
        state.setProperty (compactWidthProperty, editorSize (View::compact).x, nullptr);
        state.setProperty (compactHeightProperty, editorSize (View::compact).y, nullptr);
    }
    if (view() == View::compact)
        state.setProperty (viewProperty, compactViewText, nullptr);
    if (offersLockMix())
        state.setProperty (lockMixProperty, isMixLocked(), nullptr);
    return state;
}

bool Session::restore (juce::ValueTree state, const ViewReader& readView)
{
    if (! state.hasType (parameters.state.getType()))
        return false;
    if (config.migrate)
        config.migrate (state);
    state.removeProperty (versionProperty, nullptr);
    // A session saved before them opens like a new instance; a size that isn't a finite number too, and one outside
    // the window's limits opens at the nearer limit.
    {
        const auto& [defaultSize, minimum, maximum] = config.window;
        setEditorSize ({ juce::roundToInt (restoredNumber (state.getProperty (editorWidthProperty, defaultSize.x), defaultSize.x, minimum.x, maximum.x)),
                         juce::roundToInt (restoredNumber (state.getProperty (editorHeightProperty, defaultSize.y), defaultSize.y, minimum.y, maximum.y)) });
    }
    // For older sessions with independent sizes, keep the size of the layout saved on screen.
    const bool savedCompact = state.getProperty (formerViewProperty).toString() == compactViewText
                           || state.getProperty (viewProperty).toString() == compactViewText;
    if (offersCompactView() && (! config.sharedViewSize || (savedCompact && state.hasProperty (compactWidthProperty)
                                                           && state.hasProperty (compactHeightProperty))))
    {
        const auto& [defaultSize, minimum, maximum] = config.compactWindow;
        setEditorSize ({ juce::roundToInt (restoredNumber (state.getProperty (compactWidthProperty, defaultSize.x), defaultSize.x, minimum.x, maximum.x)),
                         juce::roundToInt (restoredNumber (state.getProperty (compactHeightProperty, defaultSize.y), defaultSize.y, minimum.y, maximum.y)) },
                       View::compact);
    }
    const int percent = state.getProperty (uiScaleProperty, 0);
    uiScale = uiScale::isOffered (percent) ? percent : 0;
    // Off unless the session saved it on: a session from before it, or from a plugin without a Mix.
    mixLocked = offersLockMix() && static_cast<bool> (state.getProperty (lockMixProperty, false));
    // Full unless the session saved Compact and the plugin offers it.
    const bool formerCompact = state.getProperty (formerViewProperty).toString() == compactViewText;
    if (formerCompact)
        state.removeProperty (formerViewProperty, nullptr);
    setView (formerCompact || state.getProperty (viewProperty).toString() == compactViewText ? View::compact : View::full);
    for (const auto& property :
         { editorWidthProperty, editorHeightProperty, uiScaleProperty, lockMixProperty, viewProperty, compactWidthProperty, compactHeightProperty })
        state.removeProperty (property, nullptr);
    if (readView)
        readView (state);
    // Without one (from a newer version that saves it elsewhere), the settings are side A's.
    const auto savedCompare = state.getChildWithName (ABCompare::stateType);
    compare.restore (savedCompare);
    state.removeChild (savedCompare, nullptr);
    // A value a file holds reaches a parameter restored, and every parameter gets one.
    sanitiseSavedSettings (parameters, state);
    parameters.replaceState (state);
    history.sessionRestored();
    return true;
}

} // namespace plugkit::ui
