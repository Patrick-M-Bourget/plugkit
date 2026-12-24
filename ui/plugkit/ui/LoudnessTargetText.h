#pragma once

#include "plugkit/LoudnessTargets.h"
#include "LoudnessPanel.h"
#include "ParameterTable.h"
#include "ValueText.h"
#include "staple/Help.h"
#include "staple/controls/ChoiceChip.h"
#include "staple/controls/ParseValue.h"
#include "staple/controls/TypeIn.h"

#include <cmath>

namespace plugkit::ui
{
inline juce::StringArray loudnessTargetNames()
{
    return parameterTable::choiceNames (loudness::targets, +[] (loudness::TargetInfo target) { return target.name; });
}

inline std::unique_ptr<juce::AudioParameterFloat> makeCustomTargetParameter (const juce::ParameterID& id)
{
    return std::make_unique<juce::AudioParameterFloat> (id, "Custom Target",
        parameterTable::stepped (loudness::minCustomLufs, loudness::maxCustomLufs, loudness::customLufsStep),
        loudness::defaultCustomLufs, parameterTable::fixedText (1, "LUFS"));
}

inline juce::String loudnessTargetText (loudness::Target id, bool menu = false)
{
    using loudness::Target;
    const auto& target = loudness::infoOf (id);
    if (id == Target::off || id == Target::custom)
        return target.name;
    const bool shared = id == Target::appleMusic || id == Target::podcast;
    const auto name = shared ? (menu ? "Apple Music / Podcast" : "Music / Podcast") : target.name;
    return juce::String (name) + " " + valueText::signedDb (target.lufs, { .decimals = 0, .unit = false, .plus = false }) + " LUFS";
}

inline staple::ChoiceChip::Config loudnessTargetLabels (juce::RangedAudioParameter& choice)
{
    using loudness::Target;
    staple::ChoiceChip::Config config;
    // Both historic presets still recall and automate their own ID. Re-selecting
    // the shared reference must not rewrite a recalled Podcast choice.
    config.offered = [&choice] {
        const auto current = static_cast<Target> (staple::choiceOf (choice));
        const auto shared = current == Target::podcast ? Target::podcast : Target::appleMusic;
        std::vector<int> items;
        for (auto id : { Target::streaming, shared, Target::broadcast, Target::loudMaster, Target::custom, Target::off })
            items.push_back (static_cast<int> (id));
        return items;
    };
    config.text = [] (int i) { return loudnessTargetText (static_cast<Target> (i)); };
    config.item = [] (int i) { return loudnessTargetText (static_cast<Target> (i), true); };
    return config;
}

// The production editor and isolated studies use the same choice, numeric
// entry and single-step reference-line gesture. Neither control writes Gain.
struct LoudnessTargetBinding
{
    LoudnessTargetBinding (LoudnessPanel& panel, juce::RangedAudioParameter& preset,
                           juce::RangedAudioParameter& level, EditHistory& edits)
        : chip (preset, edits, loudnessTargetLabels (preset)), choice (preset), custom (level), history (edits),
          follow (level, [this] (float value) { numeric.setButtonText (valueText::lufs (value)); })
    {
        chip.setInlineLabel ("Target");
        chip.setChevron (staple::TextChip::footerChevron (8.0f));
        staple::setHelp (chip, "Compare Integrated with a reference. Drag its line or choose Custom to set a value. Gain stays unchanged.", "Target");
        numeric.setName ("Custom Target");
        numeric.setTitle ("Custom Target");
        numeric.setTextIsValue (true);
        numeric.setWantsKeyboardFocus (true);
        numeric.onClick = [this] { beginEntry(); };
        staple::setHelp (numeric, "Click or press Return to enter a reference from -36 to -5 LUFS.", "Custom Target");
        follow.sendInitialUpdate();
        panel.customTarget = [&preset] { return staple::choiceOf (preset) == customIndex; };
        panel.onTargetDrag = [&preset, &level, &edits] (double lufs) {
            if (! std::isfinite (lufs)) return;
            edits.setAsOneEdit ({ { &level, level.convertTo0to1 (static_cast<float> (lufs)) },
                                 { &preset, preset.convertTo0to1 (static_cast<float> (customIndex)) } });
        };
        panel.setTargetChip (&chip);
        panel.setAccessory (&numeric);
    }

    ~LoudnessTargetBinding() { staple::closeTypeInField (field); }

    staple::ChoiceChip chip;
    staple::TextChip numeric { {}, staple::TextChip::Look::plain };

private:
    static constexpr int customIndex = static_cast<int> (loudness::Target::custom);
    juce::RangedAudioParameter &choice, &custom;
    EditHistory& history;
    juce::ParameterAttachment follow;
    std::unique_ptr<juce::TextEditor> field;

    void beginEntry()
    {
        if (field || staple::choiceOf (choice) != customIndex) return;
        field = staple::makeTypeInField ("Custom Target in LUFS", juce::String (custom.convertFrom0to1 (custom.getValue()), 1),
                                         [this] { finishEntry (true); }, [this] { finishEntry (false); });
        numeric.addAndMakeVisible (*field);
        field->setBounds (numeric.getLocalBounds());
        staple::focusTypeInField (*field);
    }

    void finishEntry (bool apply)
    {
        if (! field) return;
        const bool restore = field->hasKeyboardFocus (true);
        if (apply && staple::choiceOf (choice) == customIndex)
        {
            const auto value = staple::parseValue (field->getText(), "LUFS");
            if (! value || ! std::isfinite (*value) || *value < loudness::minCustomLufs || *value > loudness::maxCustomLufs)
            {
                field->setTitle ("Enter -36 to -5 LUFS");
                field->setColour (juce::TextEditor::focusedOutlineColourId, staple::tokens::colour::dynRange);
                field->selectAll();
                return;
            }
            history.setAsOneEdit ({ { &custom, custom.convertTo0to1 (static_cast<float> (*value)) } });
        }
        staple::closeTypeInField (field);
        if (restore && numeric.isShowing()) numeric.grabKeyboardFocus();
    }
};
} // namespace plugkit::ui
