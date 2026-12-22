// Copied from eq1's plugin/ABCompare.cpp (eq1 at dbb1127), in namespace plugkit::ui, with the plugin's IsPresetSetting
// and the shared preset routing policy (ABCompare.h).

#include "ABCompare.h"

#include "PresetSettings.h"

#include <utility>

namespace plugkit::ui
{

namespace
{
const juce::Identifier dataType { "PresetData" };
const juce::Identifier activeProperty { "active" }, sideType { "Side" }, idProperty { "id" }, valueProperty { "value" },
    loadedPresetType { "LoadedPreset" }, sideProperty { "side" }, nameProperty { "name" };

juce::String nameOf (CompareSide side) { return side == CompareSide::A ? "A" : "B"; }
} // namespace

const juce::Identifier ABCompare::stateType { "ABCompare" };

ABCompare::ABCompare (juce::AudioProcessorValueTreeState& p, EditHistory& h, IsPresetSetting presetSetting, PresetData payload)
    : parameters (p), history (h), isPresetSetting (std::move (presetSetting)), data (std::move (payload))
{
    history.track (this);
}

ABCompare::~ABCompare()
{
    history.track (nullptr);
}

CompareSide ABCompare::side() const
{
    const juce::SpinLock::ScopedLockType hold (lock);
    return state.active;
}

ABCompare::State ABCompare::current() const
{
    const juce::SpinLock::ScopedLockType hold (lock);
    return state;
}

void ABCompare::set (State next)
{
    const juce::SpinLock::ScopedLockType hold (lock);
    state = std::move (next);
    ++changes;
}

// Keep the signal chain intact while browsing. A/B and session recall still restore every setting.
static bool isUtility (const juce::String& id)
{
    return id == "input_gain" || id == "input_pan" || id == "output_gain" || id == "output_pan"
        || id == "pan_mode" || id == "phase_invert";
}

// Only controls recalled by a preset contribute to its modified mark. A host can supply a
// normalised trim or toggle that changes on a plain-value round trip, even without an edit.
static IsPresetSetting recalledSettings (const IsPresetSetting& included)
{
    return [&included] (const juce::RangedAudioParameter& p) {
        return ! isUtility (p.getParameterID()) && included (p);
    };
}

void ABCompare::putOnParameters (const juce::ValueTree& settings, State next, bool presetLoad)
{
    {
        const juce::SpinLock::ScopedLockType hold (lock);
        state = std::move (next);
        arriving = settings;
        ++changes;
    }
    if (data)
        data.apply (settings.getChildWithName (dataType));
    if (! presetLoad)
        applyPresetSettings (parameters, isPresetSetting, settings);
    else
        applyPresetSettings (parameters, recalledSettings (isPresetSetting), settings);
    const juce::SpinLock::ScopedLockType hold (lock);
    arriving = {};
    ++changes;
}

void ABCompare::appendData (juce::ValueTree& tree, const juce::ValueTree& source) const
{
    if (! data)
        return;
    // Settings-only presets keep the current payload, including in the
    // Loaded Preset baseline used for Modified, undo and session saves.
    auto child = source.getChildWithName (dataType);
    if (! child.isValid() && source.hasType (sideType))
        return; // A legacy side has no payload, even during a concurrent host save.
    if (! child.isValid())
        child = data.capture();
    jassert (child.hasType (dataType));
    tree.appendChild (child.createCopy(), nullptr);
}

juce::ValueTree ABCompare::captureSide() const
{
    auto side = capturePresetSettings (parameters, isPresetSetting, sideType);
    appendData (side);
    return side;
}

void ABCompare::select (CompareSide side)
{
    if (side == this->side())
        return;
    history.beginTransaction();
    auto next = current();
    const auto target = std::exchange (next.other, captureSide());
    next.active = side;
    if (target.isValid())
        putOnParameters (target, std::move (next));
    else
    {
        // B, still a copy of A, is selected for the first time: it takes A's Loaded Preset too.
        if (data)
            data.apply (next.other.getChildWithName (dataType));
        next.loadedOn (CompareSide::B) = next.loadedOn (CompareSide::A);
        loadedFrom[indexOf (CompareSide::B)] = loadedFrom[indexOf (CompareSide::A)];
        set (std::move (next));
    }
    history.endTransaction();
}

void ABCompare::copyToOther()
{
    history.beginTransaction();
    auto next = current();
    const auto to = next.active == CompareSide::A ? CompareSide::B : CompareSide::A;
    next.loadedOn (to) = next.loadedOn (next.active);
    loadedFrom[indexOf (to)] = loadedFrom[indexOf (next.active)];
    next.other = captureSide();
    set (std::move (next));
    history.endTransaction();
}

void ABCompare::loadPreset (const juce::ValueTree& preset,
                            const juce::String& name,
                            const juce::String& folder)
{
    loadedFrom[indexOf (side())] = { name, folder };
    auto loaded = loadedPresetOf (preset, name);
    // Snapshot the effective preset for undo and concurrent saves.
    for (auto setting : loaded)
    {
        const auto id = setting.getProperty (idProperty).toString();
        if (isUtility (id))
            if (auto* parameter = parameters.getParameter (id))
                setting.setProperty (valueProperty, parameter->convertFrom0to1 (parameter->getValue()), nullptr);
    }
    history.beginTransaction();
    auto next = current();
    next.loadedOn (next.active) = loaded;
    putOnParameters (loaded, std::move (next), true);
    history.endTransaction();
}

void ABCompare::presetSaved (const juce::ValueTree& preset, const juce::String& name, const juce::String& folder)
{
    loadedFrom[indexOf (side())] = { name, folder };
    history.beginTransaction();
    auto next = current();
    next.loadedOn (next.active) = loadedPresetOf (preset, name);
    set (std::move (next));
    history.endTransaction();
}

juce::ValueTree ABCompare::loadedPresetOf (const juce::ValueTree& preset, const juce::String& name)
{
    auto result = presetSettingsAsLoaded (parameters, isPresetSetting, preset, loadedPresetType);
    appendData (result, preset);
    return result.setProperty (nameProperty, name, nullptr);
}

juce::String ABCompare::loadedPresetName() const
{
    const juce::SpinLock::ScopedLockType hold (lock);
    return state.loadedOn (state.active).getProperty (nameProperty).toString();
}

juce::String ABCompare::loadedPresetFolder() const
{
    const auto& from = loadedFrom[indexOf (side())];
    return from.name == loadedPresetName() ? from.folder : juce::String();
}

bool ABCompare::isModified() const
{
    const auto s = current();
    const auto& loaded = s.loadedOn (s.active);
    if (! loaded.isValid())
        return false;
    if (loaded != loadedIndex.tree)
        loadedIndex = { loaded, presetSettingValues (parameters, recalledSettings (isPresetSetting), loaded) };
    return ! parametersHold (loadedIndex.values)
        || (data && ! data.capture().isEquivalentTo (loaded.getChildWithName (dataType)));
}

juce::ValueTree ABCompare::treeOf (const State& s)
{
    auto tree = juce::ValueTree (stateType).setProperty (activeProperty, nameOf (s.active), nullptr);
    if (s.other.isValid())
        tree.appendChild (s.other.createCopy(), nullptr);
    for (const auto side : { CompareSide::A, CompareSide::B })
        if (const auto& loaded = s.loadedOn (side); loaded.isValid())
            tree.appendChild (loaded.createCopy().setProperty (sideProperty, nameOf (side), nullptr), nullptr);
    return tree;
}

juce::ValueTree ABCompare::capture() const
{
    auto result = treeOf (current());
    appendData (result);
    return result;
}

juce::ValueTree ABCompare::savedState() const
{
    // Copies the parameters again whenever a side began to be put on them while it copied. A side
    // already arriving may finish meanwhile: it is whole in comingIn either way.
    for (;;)
    {
        int changesBefore;
        State kept;
        juce::ValueTree comingIn;
        {
            const juce::SpinLock::ScopedLockType hold (lock);
            changesBefore = changes;
            kept = state;
            comingIn = arriving;
        }
        auto saved = parameters.copyState();
        auto comparison = treeOf (kept);
        appendData (comparison, comingIn);
        {
            const juce::SpinLock::ScopedLockType hold (lock);
            const int changed = changes - changesBefore;
            if (changed > (comingIn.isValid() ? 1 : 0))
                continue;
        }
        for (const auto& setting : comingIn)
            if (setting.hasType ("PARAM"))
                saved.getChildWithProperty (idProperty, setting.getProperty (idProperty))
                    .setProperty (valueProperty, setting.getProperty (valueProperty), nullptr);
        saved.appendChild (comparison, nullptr);
        return saved;
    }
}

void ABCompare::restore (const juce::ValueTree& saved)
{
    State next;
    next.active = saved.getProperty (activeProperty).toString() == nameOf (CompareSide::B) ? CompareSide::B : CompareSide::A;
    if (const auto otherSaved = saved.getChildWithName (sideType); otherSaved.isValid())
        next.other = otherSaved.createCopy();
    for (const auto side : { CompareSide::A, CompareSide::B })
        if (const auto loaded = saved.getChildWithProperty (sideProperty, nameOf (side)); loaded.hasType (loadedPresetType))
            next.loadedOn (side) = loaded.createCopy();
    set (std::move (next));
    if (data)
        data.apply (saved.getChildWithName (dataType));
}

juce::ValueTree ABCompare::initialState()
{
    return treeOf ({});
}

} // namespace plugkit::ui
