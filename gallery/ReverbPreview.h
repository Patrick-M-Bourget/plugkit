#pragma once

#include "StereoOutput.h"
#include "plugkit/BandEq.h"
#include "plugkit/DelayTime.h"
#include "plugkit/Diffuser.h"
#include "plugkit/Ducker.h"
#include "plugkit/EarlyReflections.h"
#include "plugkit/Freeze.h"
#include "plugkit/InputStage.h"
#include "plugkit/NoteValue.h"
#include "plugkit/PitchShifter.h"
#include "plugkit/ReverbTank.h"
#include "plugkit/WetGate.h"
#include "plugkit/ui/eq/BandParameters.h"
#include "plugkit/ui/ReverbVisualizer.h"
#include <memory>

namespace gallery::preview
{
inline double trebleDecay (double multiplier, double tone)
{
    return multiplier * (1.0 - 0.5 * std::log (20000.0 / tone) / std::log (20.0));
}

// Reverb1's Settings.cpp interpolates lengths geometrically between adjacent
// spaces, and modulation and the reflection blend linearly.
struct Room
{
    plugkit::ReflectionPattern pattern;
    double shortest, longest, scale, modulation, rate;
};

inline Room roomAt (double space, plugkit::EarlyReflections& early)
{
    using P = plugkit::ReflectionPattern;
    static constexpr Room rooms[] {
        { P::Room, 0.011, 0.037, 0.5, 0.35, 0.9 }, { P::Chamber, 0.019, 0.053, 0.7, 0.5, 0.7 },
        { P::Hall, 0.029, 0.083, 1.0, 1.0, 0.5 }, { P::None, 0.0071, 0.031, 0.35, 0.6, 1.1 }
    };
    const int index = static_cast<int> (space);
    const auto a = rooms[index], b = rooms[std::min (3, index + 1)];
    const double t = space - index;
    early.setPattern (a.pattern);
    early.setBlend (b.pattern, t);
    const auto blend = [t] (double x, double y) { return x * std::pow (y / x, t); };
    return { a.pattern, blend (a.shortest, b.shortest), blend (a.longest, b.longest), blend (a.scale, b.scale),
             std::lerp (a.modulation, b.modulation, t), std::lerp (a.rate, b.rate, t) };
}

// Both EQ layers and the standalone study read this frame on the UI thread.
// Each display has its own cursor so it never drains another view's samples.
struct ReverbAnalysis
{
    static constexpr int rate = 48000, frame = rate / 30;
    std::array<float, frame> input {}, wet {};
    uint64_t sequence = 0;
};

// The Gallery owns one silent stereo tank per playable editor. Keep processing
// between hits, including under bypass, so edits act on the existing field.
class ReverbField
{
public:
    explicit ReverbField (GalleryProcessor& p, std::shared_ptr<ReverbAnalysis> frames = std::make_shared<ReverbAnalysis>(),
                          plugkit::ui::eq::BandParameters* filters = nullptr)
        : output (p), analysis (std::move (frames)), processor (p), bands (filters)
    {
        inputStage.prepare (rate, 2);
        tank.prepare (rate, 2, 0.18);
        diffuser.prepare (rate, 2, 8);
        early.prepare (rate);
        pitch.prepare (rate, 2);
        freeze.prepare (rate);
        delay.prepare (2, 2.03, rate);
        for (auto* time : { &pre, &late })
        {
            time->prepare (rate, 1);
            time->setMode (plugkit::DelayTimeMode::crossfade);
        }
        post.prepare (rate, 2);
        gate.prepare (rate, 2);
        duck.prepare (rate);
    }

    StereoOutput output;
    double duckReductionDb() const { return read ("bypass") > 0 || read ("reverb_gate_bypass") > 0 ? 0.0 : duck.lastGainReductionDb(); }
    const std::shared_ptr<ReverbAnalysis> analysis;
    double midPower = 0, sidePower = 0;

    plugkit::ui::ReverbVisualizer::Levels advance (double sidechainDb, bool excite = true)
    {
        using namespace plugkit;
        const bool bypass = read ("bypass") > 0, frozen = read ("reverb_freeze") > 0;
        const double decay = read ("decay"), distance = read ("distance") / 100;
        const bool infinite = decay >= 20;
        const double level = configureRoom (decay, distance, frozen, bypass);
        configureDynamics();
        inputStage.setSettings (bypass ? InputSettings {} : InputSettings { read ("input_gain"), read ("input_pan") / 100.0 }, first);
        first = false;
        const bool listen = processor.wetListen.get() && ! bypass;
        output.begin (bypass, listen);
        const double width = read ("reverb_width") / 100, mix = read ("mix") / 100;
        const double cut = read ("reverb_lowcut");
        const auto hp = onePole (cut, rate), lp = onePole (12000 * std::pow (5.0 / 12, distance), rate);
        const bool external = read ("reverb_key") > 0.5f;
        const bool missing = external && processor.send() == GalleryProcessor::Send::disconnected;
        if (external && processor.send() != GalleryProcessor::Send::offbeat) sidechainDb = -90.0;
        const double keyGain = external && processor.send() != GalleryProcessor::Send::offbeat ? 0 : decibelsToGain (sidechainDb);
        double dryPeak = 0, tailPeak = 0;
        midPower = sidePower = 0;
        for (int offset = 0; offset < frame; offset += runSamples)
        {
            float dry[2][runSamples], taps[2][runSamples], wet[2][runSamples], tail[2][runSamples], key[runSamples];
            float* input[] { dry[0], dry[1] };
            float* reflections[] { taps[0], taps[1] };
            float* signal[] { wet[0], wet[1] };
            float* result[] { tail[0], tail[1] };
            float* detector[] { key };
            for (int i = 0; i < runSamples; ++i)
            {
                const double t = double (sample) / rate;
                sample = (sample + 1) % (3 * rate);
                // A short, repeatable hit with energy on both sides of the decay crossovers.
                const double x = excite && t < 0.5 ? std::exp (-22 * t) * (0.24 * std::sin (630 * t)
                    + 0.22 * std::sin (4200 * t) + 0.14 * std::sin (39000 * t)) : 0;
                dry[0][i] = static_cast<float> (x);
                dry[1][i] = static_cast<float> (0.85 * x);
                if (external)
                    key[i] = static_cast<float> (keyGain * std::sin (1500 * t));
            }
            // As in Reverb1, input gain and balance precede the dry path, tank and internal key.
            inputStage.process ({ input, 2, runSamples });
            for (int i = 0; i < runSamples; ++i)
            {
                const float louder = std::abs (dry[0][i]) >= std::abs (dry[1][i]) ? dry[0][i] : dry[1][i];
                dryPeak = std::max (dryPeak, std::abs (static_cast<double> (louder)));
                if (! external)
                    key[i] = louder;
                const double send = freeze.next().input;
                for (int ch = 0; ch < 2; ++ch)
                {
                    const auto value = send * dry[ch][i];
                    delay.write (ch, static_cast<float> (cut > 20 ? highPass[ch].highPass (hp, value) : value));
                }
                delay.advance();
                pre.next();
                late.next();
                for (int ch = 0; ch < 2; ++ch)
                {
                    taps[ch][i] = pre.read (delay, ch, Interpolation::linear);
                    wet[ch][i] = late.read (delay, ch, Interpolation::linear);
                }
            }
            early.process ({ reflections, 2, runSamples });
            diffuser.process ({ signal, 2, runSamples });
            // Reverb1 holds Infinite just below -6 dB, with 1 dB hysteresis.
            if (! infinite || frozen || energy < decibelsToGain (-7.0) * decibelsToGain (-7.0))
                limitInput = false;
            else if (energy > decibelsToGain (-6.0) * decibelsToGain (-6.0))
                limitInput = true;
            if (limitInput)
                for (auto& channel : wet) std::fill_n (channel, runSamples, 0.0f);
            tank.process ({ signal, 2, runSamples }, { result, 2, runSamples }, [this] (float& l, float& r) {
                float pair[] { l, r };
                pitch.processFrame (pair);
                l = pair[0];
                r = pair[1];
            });
            double power = 0;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < runSamples; ++i)
                {
                    const double bloom = level * tail[ch][i];
                    power += bloom * bloom;
                    const auto reflection = taps[ch][i];
                    wet[ch][i] = static_cast<float> (bloom + (distance > 0 ? lowPass[ch].lowPass (lp, reflection) : reflection));
                }
            static const double smoothing = 1 - std::exp (-runSamples / (rate * 0.05));
            energy += smoothing * (power / (2 * runSamples) - energy);
            post.process (signal, 2, runSamples);
            for (int i = 0; i < runSamples; ++i)
            {
                const double l = wet[0][i], r = wet[1][i];
                const auto index = static_cast<size_t> (offset + i);
                analysis->input[index] = 0.5f * (dry[0][i] + dry[1][i]);
                analysis->wet[index] = static_cast<float> ((l + r) * 0.5);
                tailPeak = std::max ({ tailPeak, std::abs (l), std::abs (r) });
                const double mid = (l + r) * 0.5, side = width * (l - r) * 0.5;
                midPower += mid * mid;
                sidePower += side * side;
                wet[0][i] = static_cast<float> (mid + side);
                wet[1][i] = static_cast<float> (mid - side);
            }
            const ConstAudioBlock trigger { detector, 1, runSamples };
            gate.startRun();
            duck.startRun();
            gate.process ({ signal, 2, runSamples }, missing ? nullptr : &trigger);
            duck.process ({ signal, 2, runSamples }, missing ? nullptr : &trigger);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < runSamples; ++i)
                    wet[ch][i] = listen ? (external ? key[i] : dry[ch][i]) : static_cast<float> ((bypass ? 1 : 1 - mix) * dry[ch][i] + mix * wet[ch][i]);
            output.process ({ input, 2, runSamples }, { signal, 2, runSamples });
        }
        ++analysis->sequence;
        const double db = juce::Decibels::gainToDecibels (dryPeak, -90.0);
        return { db, external ? sidechainDb : db, juce::Decibels::gainToDecibels (tailPeak, -90.0) };
    }

private:
    double configureRoom (double decay, double distance, bool frozen, bool bypass)
    {
        using namespace plugkit;
        const bool infinite = decay >= 20;
        const double size = read ("size") / 100, tone = read ("reverb_tone");
        const double space = read ("reverb_space");
        const auto room = roomAt (space, early);
        const double c = read ("character") / 100;
        auto character = [c] (double a, double b, double d, double e) {
            if (c < 0.3) return std::lerp (a, b, c / 0.3);
            if (c < 0.6) return std::lerp (b, d, (c - 0.3) / 0.3);
            return std::lerp (d, e, (c - 0.6) / 0.4);
        };
        const double modulation = character (0, 0.3, 0.55, 1) * room.modulation;
        early.setSize (size);
        early.setLevel (0.5 * decibelsToGain (character (0, 0, 2, 1)) * (1 - distance));
        diffuser.setSize (size * room.scale);
        diffuser.setDiffusion (character (0.85, 0.8, 0.72, 0.6) + distance * 0.15);
        diffuser.setModulation (modulation * maxDiffuserModulationMs);
        if (first || ! juce::approximatelyEqual (lastSpace, space) || ! juce::approximatelyEqual (lastSize, size))
        {
            tank.setLengths (room.shortest, room.longest);
            tank.setSize (size);
            lastSpace = space;
            lastSize = size;
        }
        tank.setModulation (modulation * maxTankModulationMs, room.rate);
        tank.setDecay (decay);
        tank.setDecayMultipliers (read ("low_decay"), trebleDecay (read ("high_decay"), tone));
        const auto low = read ("low_decay_hz");
        tank.setCrossovers (low, std::max (low * 1.25, read ("high_decay_hz")));
        tank.setHighCut (tone);
        tank.setLossless (frozen || infinite);
        tank.setFeedbackShare (read ("reverb_shimmer") / 100);
        static constexpr int intervals[] { -12, 7, 12, 19, 24 };
        pitch.setSemitones (intervals[juce::roundToInt (read ("shimmer_pitch"))]);
        freeze.setFrozen (frozen);
        freeze.setBypassed (bypass);
        const double seconds = read ("reverb_sync") > 0
            ? std::min (2.0, noteSeconds (noteValueAt (juce::roundToInt (read ("pre_delay_note")), 18), read ("delay_tempo")))
            : read ("pre_delay_ms") / 1000;
        const double onset = 1 + std::round (seconds * rate);
        pre.setTarget (onset);
        late.setTarget (onset + std::round (distance * 0.02 * rate));
        if (first)
        {
            pre.jumpTo (onset);
            late.jumpTo (onset + std::round (distance * 0.02 * rate));
            freeze.snap();
            tank.snap();
            early.snap();
            pitch.snap();
            diffuser.snap();
        }
        if (bands != nullptr)
            for (int band = 0; band < 4; ++band)
                post.setSettings (static_cast<size_t> (band), bands->read (band + 2).eq, first);

        // Match the engine's late level normalisation for Space, Size and RT60.
        double mean = 0;
        for (int i = 0; i < reverbTankLines; ++i)
            mean += room.shortest * std::pow (room.longest / room.shortest, double (i) / (reverbTankLines - 1));
        mean *= size / reverbTankLines;
        return 2.8 * std::sqrt (1 - std::pow (10.0, -6 * mean / decay))
                           * std::pow (decay / 2.4, 0.25) * (0.5 + 0.5 * distance);
    }

    void configureDynamics()
    {
        using namespace plugkit;
        const bool live = read ("reverb_gate_bypass") < 0.5;
        const double hold = gateHoldMs (read ("reverb_hold"), read ("reverb_hold_sync") > 0,
                                        juce::roundToInt (read ("reverb_hold_note")), read ("delay_tempo"));
        gate.setSettings (dynamics::wetGateSettings (live && read ("reverb_gate") > 0, read ("reverb_threshold"),
                          read ("reverb_release"), hold, read ("reverb_gate_auto") > 0),
                          dynamics::DetectionSource::External, {}, first);
        dynamics::DuckerSettings duckSettings;
        duckSettings.depthDb = live ? 24 * read ("reverb_duck") / 100 : 0;
        duck.setSettings (duckSettings, first);
    }

    double read (const char* id) const { return processor.parameterState().getRawParameterValue (id)->load(); }
    static constexpr int rate = ReverbAnalysis::rate, frame = ReverbAnalysis::frame;
    static_assert (frame % plugkit::runSamples == 0);
    GalleryProcessor& processor;
    plugkit::ui::eq::BandParameters* bands;
    bool first = true;
    int sample = 0;
    double energy = 0, lastSpace = 0, lastSize = 0;
    bool limitInput = false;
    plugkit::InputStage inputStage;
    plugkit::ReverbTank tank;
    plugkit::Diffuser diffuser;
    plugkit::EarlyReflections early;
    plugkit::PitchShifter pitch;
    plugkit::Freeze freeze;
    plugkit::BandEq<4> post;
    plugkit::DelayLine delay;
    plugkit::DelayTime pre, late;
    plugkit::OnePoleState highPass[2], lowPass[2];
    plugkit::dynamics::GateStage gate;
    plugkit::dynamics::Ducker duck;
};
}
