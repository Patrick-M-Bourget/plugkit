#pragma once

#include "plugkit/ui/LoudnessSource.h"
#include "plugkit/ui/LoudnessMatch.h"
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
                                                   gain (p.parameter ("limiter_gain")), mix (p.parameter ("mix")), autoGain (p.parameter ("auto_gain"))
    {
        meter.prepare (48000, 2);
    }
    // Same ordering as limiter1 Settings.h. Off has no finite target.
    static constexpr std::array<double, 6> levels { -14, -16, -16, -23, -9, plugkit::loudness::silence };
    static constexpr std::array<const char*, 6> names { "Strm", "Apple", "Pod", "Bcast", "Loud", "" };
    juce::String shortName() const { return names.at (static_cast<size_t> (target.getIndex())); }
    juce::AudioParameterChoice& target;
    juce::RangedAudioParameter &gain, &mix, &autoGain;
    double loudest = plugkit::loudness::silence;

    void push (const float* const* samples)
    {
        if (paused || monitoring) return;
        meter.process (samples, 2, 16);
        loudest = meter.reading().loudestShortTerm;
    }
    plugkit::loudness::Reading readLoudness() override { return meter.reading(); }
    void restartLoudness() override
    {
        meter.resetIntegrated();
        loudest = plugkit::loudness::silence;
    }
    double loudnessTargetLufs() const override { return levels.at (static_cast<size_t> (target.getIndex())); }
    plugkit::ui::MatchPlan plan() const
    {
        if (monitoring) return { plugkit::ui::MatchPlan::State::monitoring };
        if (autoGain.getValue() > 0.5f) return { plugkit::ui::MatchPlan::State::compensated };
        if (mix.getValue() < 1.0f) return { plugkit::ui::MatchPlan::State::parallel };
        const auto& range = gain.getNormalisableRange();
        return plugkit::ui::planMatch (loudnessTargetLufs(), loudest, gain.convertFrom0to1 (gain.getValue()), range.start, range.end);
    }
    void match (plugkit::ui::EditHistory& history)
    {
        const auto next = plan();
        if (next.state != plugkit::ui::MatchPlan::State::ready) return;
        history.setAsOneEdit ({ { &gain, gain.convertTo0to1 (static_cast<float> (next.gainDb)) } });
        restartLoudness();
    }
    void setMonitoring (bool monitor) { monitoring = monitor; }
    bool canPauseLoudness() const override { return true; }
    void pauseLoudness (bool hold) override { paused = hold; }
    bool loudnessPaused() const override { return paused || monitoring; }

private:
    plugkit::loudness::Meter meter;
    bool monitoring = false, paused = false;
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
          source (feed), display (panel), follow (feed.target, [this] (float) { refresh(); })
    {
        match.setCompact (std::nullopt);
        match.onClick = [&feed, &history] { feed.match (history); };
        panel.setTargetChip (&target);
        panel.setAccessory (&match);
        follow.sendInitialUpdate();
    }
    struct Refresh final : plugkit::ui::EditorTick::Client
    {
        explicit Refresh (LoudnessBindings& owner) : Client (owner.match), bindings (owner) {}
        void tick (double) override { bindings.refresh(); }
        LoudnessBindings& bindings;
    };
    void refresh()
    {
        const auto next = source.plan();
        if (last == next) return;
        last = next;
        display.setMatchPlan (next);
        display.pauseButton().setEnabled (next.state != plugkit::ui::MatchPlan::State::monitoring);
        match.setEnabled (next.state == plugkit::ui::MatchPlan::State::ready);
        const auto help = plugkit::ui::matchHelp (next);
        staple::setHelp (match, help, "Match");
        staple::setHelp (target, match.isEnabled() ? "The loudness to aim for" : "Match unavailable. " + help, "Target");
    }
    staple::ChoiceChip target;
    staple::PillButton match { "Match" };
    LoudnessFeed& source;
    plugkit::ui::LoudnessPanel& display;
    std::optional<plugkit::ui::MatchPlan> last;
    juce::ParameterAttachment follow;
    Refresh poll { *this };
};
}
