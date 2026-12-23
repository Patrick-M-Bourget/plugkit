#pragma once

#include "plugkit/ui/LoudnessSource.h"
#include "plugkit/ui/LoudnessMatch.h"
#include "plugkit/ui/LoudnessPanel.h"
#include "plugkit/ui/staple/controls/ChoiceChip.h"
#include "plugkit/ui/staple/controls/PillButton.h"
#include "plugkit/ui/staple/Help.h"
#include "GalleryProcessor.h"
#include "plugkit/ui/LoudnessTargetText.h"

namespace gallery::preview
{
struct LoudnessFeed final : plugkit::ui::LoudnessSource
{
    explicit LoudnessFeed (GalleryProcessor& p) : target (dynamic_cast<juce::AudioParameterChoice&> (p.parameter ("limiter_target"))),
                                                   gain (p.parameter ("limiter_gain")), mix (p.parameter ("mix")), autoGain (p.parameter ("auto_gain"))
    {
        meter.prepare (48000, 2);
    }
    const plugkit::loudness::TargetInfo& targetInfo() const
    {
        return plugkit::loudness::targets.at (static_cast<std::size_t> (target.getIndex()));
    }
    juce::String shortName() const { return targetInfo().shortName; }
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
    double loudnessTargetLufs() const override { return targetInfo().lufs; }
    plugkit::ui::MatchPlan plan() const
    {
        if (monitoring) return { plugkit::ui::MatchPlan::State::monitoring };
        if (autoGain.getValue() > 0.5f) return { plugkit::ui::MatchPlan::State::compensated };
        if (mix.getValue() < 1.0f) return { plugkit::ui::MatchPlan::State::parallel };
        const auto& range = gain.getNormalisableRange();
        return plugkit::ui::planMatch (loudnessTargetLufs(), loudest, gain.convertFrom0to1 (gain.getValue()), range.start, range.end);
    }
    bool match (plugkit::ui::EditHistory& history)
    {
        const auto next = plan();
        if (next.state != plugkit::ui::MatchPlan::State::ready) return false;
        const float nextGain = gain.convertTo0to1 (static_cast<float> (next.gainDb));
        if (juce::exactlyEqual (gain.getValue(), nextGain)) return false;
        history.setAsOneEdit ({ { &gain, nextGain } });
        restartLoudness();
        return true;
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
    LoudnessBindings (plugkit::ui::LoudnessPanel& panel, LoudnessFeed& feed, plugkit::ui::EditHistory& history)
        : target (feed.target, history, plugkit::ui::loudnessTargetLabels()),
          source (feed), display (panel), follow (feed.target, [this] (float) { refresh(); })
    {
        match.setCompact (std::nullopt);
        match.onClick = [&feed, &history, &panel] { if (feed.match (history)) panel.matchApplied(); };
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
    void refresh() { display.setMatchPlan (source.plan()); }
    staple::ChoiceChip target;
    staple::PillButton match { "Match" };
    LoudnessFeed& source;
    plugkit::ui::LoudnessPanel& display;
    juce::ParameterAttachment follow;
    Refresh poll { *this };
};
}
