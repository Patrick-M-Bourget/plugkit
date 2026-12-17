#pragma once

#include "plugkit/ui/LoudnessSource.h"
#include "plugkit/ui/LoudnessPanel.h"
#include "plugkit/ui/staple/controls/ChoiceChip.h"
#include "plugkit/ui/staple/controls/PillButton.h"
#include "plugkit/ui/staple/Help.h"
#include "GalleryProcessor.h"
#include <array>

namespace gallery::preview
{
struct LoudnessFeed final : plugkit::ui::LoudnessSource
{
    explicit LoudnessFeed (GalleryProcessor& p) : target (dynamic_cast<juce::AudioParameterChoice&> (p.parameter ("limiter_target"))),
                                                   gain (p.parameter ("limiter_gain"))
    {
        meter.prepare (48000, 2);
    }
    // Same ordering as limiter1 Settings.h. Off has no finite target.
    static constexpr std::array<double, 6> levels { -14, -16, -16, -23, -9, plugkit::loudness::silence };
    static constexpr std::array<const char*, 6> names { "Strm", "Apple", "Pod", "Bcast", "Loud", "" };
    juce::String shortName() const { return names.at (static_cast<size_t> (target.getIndex())); }
    juce::AudioParameterChoice& target;
    juce::RangedAudioParameter& gain;
    double loudest = plugkit::loudness::silence;

    void push (const float* const* samples)
    {
        if (paused) return;
        meter.process (samples, 2, 16);
        loudest = std::max (loudest, meter.reading().shortTerm);
    }
    plugkit::loudness::Reading readLoudness() override { return meter.reading(); }
    void restartLoudness() override
    {
        meter.resetIntegrated();
        loudest = plugkit::loudness::silence;
    }
    double loudnessTargetLufs() const override { return levels.at (static_cast<size_t> (target.getIndex())); }
    void match (plugkit::ui::EditHistory& history)
    {
        const double goal = loudnessTargetLufs();
        if (! std::isfinite (goal) || ! std::isfinite (loudest)) return;
        const auto db = gain.convertFrom0to1 (gain.getValue()) + goal - loudest;
        const auto& range = gain.getNormalisableRange();
        const auto limited = juce::jlimit (range.start, range.end, static_cast<float> (db));
        history.setAsOneEdit ({ { &gain, gain.convertTo0to1 (limited) } });
        restartLoudness();
    }
    bool canPauseLoudness() const override { return true; }
    void pauseLoudness (bool hold) override { paused = hold; }
    bool loudnessPaused() const override { return paused; }

private:
    plugkit::loudness::Meter meter;
    bool paused = false;
};

// Wiring only. The production LoudnessPanel owns the layout in both orientations.
struct LoudnessBindings
{
    static staple::ChoiceChip::Config labels (LoudnessFeed& feed)
    {
        staple::ChoiceChip::Config config;
        config.text = [] (int index) {
            const auto i = static_cast<size_t> (index);
            const auto db = LoudnessFeed::levels.at (i);
            if (! std::isfinite (db)) return juce::String ("Off");
            return juce::String::fromUTF8 ("−") + juce::String (-db, 0) + " (" + LoudnessFeed::names.at (i) + ")";
        };
        config.item = [&feed] (int index) {
            const auto db = LoudnessFeed::levels.at (static_cast<size_t> (index));
            if (! std::isfinite (db)) return juce::String ("Off");
            return feed.target.choices[index] + juce::String::fromUTF8 (" −") + juce::String (-db, 0);
        };
        return config;
    }

    LoudnessBindings (plugkit::ui::LoudnessPanel& panel, LoudnessFeed& feed, plugkit::ui::EditHistory& history)
        : target (feed.target, history, labels (feed)),
          follow (feed.target, [this, &feed] (float) { match.setEnabled (std::isfinite (feed.loudnessTargetLufs())); })
    {
        staple::setHelp (target, "Choose a loudness target or turn targeting off.", "Target");
        match.setCompact (std::nullopt);
        staple::setHelp (match, "Adjust Gain using the loudest short-term reading since restart.", "Match");
        match.onClick = [&feed, &history] { feed.match (history); };
        panel.setTargetChip (&target);
        panel.setAccessory (&match);
        follow.sendInitialUpdate();
    }
    staple::ChoiceChip target;
    staple::PillButton match { "Match" };
    juce::ParameterAttachment follow;
};
}
