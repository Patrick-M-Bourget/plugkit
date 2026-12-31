#pragma once

// New in plugkit, lifted from comp1's engine/src/Gate.h (comp1 at 754016a): the Gate, in namespace plugkit::dynamics,
// with its settings (GateSettings, from comp1's engine/include/comp1/Settings.h) beside it. Changed from comp1's: the
// level hold and the hysteresis are settings, with dyn-lab's figures as their defaults, where comp1 fixed them; Gate
// Position stays in comp1, which moves the stage with setOn() and isOff(); and the gain applied at each sample is
// handed to a callback, in place of comp1's meters. New in plugkit: Gate Ratio and Gate Knee, which make it a downward
// expander; at their defaults (a hard gate, no knee) it is comp1's Gate exactly. And Gate Lookahead, through plugkit's
// Lookahead stage (plugkit/Lookahead.h), with no latency unless it is switched on with a budget given at prepare().
//
// A downward expander, a hard gate at its default Gate Ratio of infinity. It listens to its own detection stage
// (plugkit/Detection.h), fed the audio it gates and the Sidechain with the Detection Source and Detection EQ it is
// given. So it never listens to its own output or any feedback path. One gain goes on every channel, from the louder
// channel's Detection Level.
//
// The held level is the loudest Detection Level over the sample and the level hold before it, so a low tone, whose
// samples near each zero crossing fall far under Gate Threshold, doesn't open and close it every cycle. The Gate opens
// when the held level reaches Gate Threshold and closes once it is the hysteresis under it. Gate Hold keeps it open for
// Gate Hold after it would close, before Gate Release begins; a held level back above the closing level restarts the
// count. Closed, it asks for its expansion curve's Gain Reduction (expansion(), below) at the held level, from Gate
// Threshold; open, for the same curve's from the closing level, so the hysteresis keeps an open Gate open as before;
// and while Gate Hold counts, for none. At the hard gate with no knee, that is none open and exactly Gate Range closed.
// Gate Attack is how fast it opens and Gate Release how fast it closes, each one pole in dB. With External and no
// Sidechain connected it is open.
//
// Gate Lookahead lets the Gate open early, so a drum hit keeps its first edge: prepared with a Lookahead budget and
// switched on, the Gate delays the audio it gates by the whole budget, its latency, and what it hears by the budget
// less Gate Lookahead. Switched off, the default, or prepared with no budget, it delays nothing and has no latency.
// Switching it crossfades the audio between undelayed and delayed over the glide time, so it makes no click, and the
// Gate hears from then on as the new setting says.
//
// New in plugkit: Gate Mode. Duck turns the Gate around: it lowers the audio while its Detection Level is loud, for a
// key-ducked bed under a voice. Ducking starts when the held level reaches Gate Threshold and stops when the Gate
// would close: the held level the hysteresis under Gate Threshold and Gate Hold run out, a held level back above the
// closing level restarting the count. While ducking it asks for exactly Gate Range of Gain Reduction, else none; Gate
// Ratio and Gate Knee do nothing in Duck. Gate Attack is how fast the Gain Reduction comes in when ducking starts, and
// Gate Release how fast it goes. Everything it listens with is the same in both modes; with External and no Sidechain
// connected it does not duck. Gate, the default, is the Gate as above, bit for bit. Switching modes, Host Automation
// included, glides the Gain Reduction to the new mode's at Gate Attack or Gate Release, so it makes no click.
//
// New in plugkit: a plugin can read the detection signal the Gate listened to (detectionSignal()), for Detection
// Audition (a key listen) with no second detection stage, and how far it ran ahead of the audio
// (detectionLeadSamples()), to play it in time with the audio.

#include "plugkit/AudioBlock.h"
#include "plugkit/Detection.h"
#include "plugkit/Detector.h"
#include "plugkit/Glide.h"
#include "plugkit/Lookahead.h"
#include "plugkit/RunGrid.h"
#include "plugkit/Smoother.h"
#include "plugkit/Units.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace plugkit::dynamics
{

// Gate: lower the audio while it is quiet. Duck: lower it while it is loud.
enum class GateMode
{
    Gate,
    Duck
};

// The settings a Gate's expansion curve reads.
struct GateCurve
{
    double thresholdDb = 0.0;
    double inverseRatio = 0.0; // 1/Gate Ratio: 0 at the hard gate (∞:1), 1 at 1:1
    double kneeDb = 0.0;
    double rangeDb = 0.0;
};

// The Gain Reduction in dB a downward expander asks for at a level in dB: none at or above Gate Threshold, and below it
// Gate Ratio - 1 dB for each dB under, so the output falls Gate Ratio dB for each dB the input falls, capped at Gate
// Range; across a knee of kneeDb centred on Gate Threshold, the quadratic of the Transfer Curve's soft knee (plugkit/
// TransferCurve.h), mirrored. At the hard gate it is all of Gate Range under Gate Threshold, and across a knee the same
// quadratic rises from none at its top to all of Gate Range at its bottom. Exactly 0 at 1:1 and above the knee, and
// exactly Gate Range well under it, -infinity dB (silence) included.
inline double expansion (double levelDb, const GateCurve& curve)
{
    const double under = curve.thresholdDb - levelDb;
    const double halfKnee = curve.kneeDb / 2.0;
    if (! (under > -halfKnee) || curve.inverseRatio >= 1.0)
        return 0.0;
    const bool inKnee = under < halfKnee;
    if (curve.inverseRatio <= 0.0)
    {
        if (! inKnee)
            return curve.rangeDb;
        const double across = (under + halfKnee) / curve.kneeDb;
        return curve.rangeDb * across * across;
    }
    const double slope = 1.0 / curve.inverseRatio - 1.0;
    const double reduction = inKnee ? slope * (under + halfKnee) * (under + halfKnee) / (2.0 * curve.kneeDb) : slope * under;
    return reduction < curve.rangeDb ? reduction : curve.rangeDb;
}

// The Gate's settings. levelHoldMs and hysteresisDb default to dyn-lab's GATE_LEVEL_HOLD_MS and GATE_HYSTERESIS_DB,
// which comp1 plays; the rest to comp1's Gate defaults.
// Auto Gate (Pro-R 2's): with GateSettings::automatic on, Gate Threshold follows the key by itself, so one setting
// gates a loud and a quiet part alike. Gate Threshold sits autoGateDistanceDb under the loudest the key's held level
// has been over the last autoGateWindowMs, never under autoGateFloorDb. So the Gate opens at the start of a hit (from
// quiet, the window holds nothing loud and the hit clears the floor at once), stays open on a sustained note (it never
// falls 18 dB under its own recent peak), and closes, after Gate Hold, once a hit's ring has fallen that far (and the
// Gate's hysteresis more) under its peak: a drum's ring falling 120 dB a second does in 200 ms, while a pad fading
// slower than 80 dB a second stays open, as it should. Gate Attack is
// autoGateAttackMs, fast enough to keep a hit's front; Gate Release is a third of Gate Hold, within
// autoGateReleaseMinMs to autoGateReleaseMaxMs, so a short hold closes crisply and a long one fades.
inline constexpr double autoGateDistanceDb = 18.0;
inline constexpr double autoGateFloorDb = -60.0;
inline constexpr double autoGateWindowMs = 300.0;
inline constexpr double autoGateAttackMs = 1.0;
inline constexpr double autoGateReleaseMinMs = 10.0, autoGateReleaseMaxMs = 300.0;

// Auto Gate's Gate Release for a Gate Hold, both in ms.
inline double autoGateReleaseMs (double holdMs) { return std::clamp (holdMs / 3.0, autoGateReleaseMinMs, autoGateReleaseMaxMs); }

enum class GateStyle { Classic, Clean, Drums, Vocal, Guitar, Bass };

// Minimum peak memory. Reserve this maximum at prepare() when offering all styles.
inline constexpr double maxStyleHoldMs = 35.0;
inline constexpr double styleHoldMs (GateStyle style)
{
    switch (style)
    {
        case GateStyle::Bass: return 25.0; // one half cycle at 20 Hz
        case GateStyle::Clean: return 18.0;
        case GateStyle::Vocal: return maxStyleHoldMs; // bridge short syllable gaps
        default: return 0.0;
    }
}

// Fraction of the initial dB cut left with r of the full opening still to go.
// Classic and Bass keep the original one-pole attack. Duck and Auto always use Classic.
inline constexpr bool finiteOpening (GateStyle style)
{
    return style != GateStyle::Classic && style != GateStyle::Bass;
}

inline constexpr double openingResidual (GateStyle style, double r)
{
    switch (style)
    {
        case GateStyle::Drums: return r * r * r;
        case GateStyle::Clean: return r * r * (3.0 - 2.0 * r); // zero slope at both ends
        case GateStyle::Vocal:
        case GateStyle::Guitar: return r * r;
        default: return r;
    }
}

struct GateSettings
{
    bool on = false;
    // Auto Gate: Gate Threshold follows the key, and Gate Attack and Gate Release follow Gate Hold (autoGate...), the
    // settings' own threshold, attack and release unused. Off, the default, the Gate is as it always was.
    bool automatic = false;
    GateMode mode = GateMode::Gate;
    double thresholdDb = -40.0;
    double rangeDb = 20.0;
    double inverseRatio = 0.0; // 1/Gate Ratio: 0, the default, is the hard gate
    double kneeDb = 0.0;
    double attackMs = 1.0;
    double releaseMs = 100.0;
    double holdMs = 20.0;
    double levelHoldMs = 10.0; // up to the most given at prepare()
    double hysteresisDb = 6.0; // how far under Gate Threshold the held level falls before the Gate closes
    bool lookaheadOn = false;  // Gate Lookahead switched on: the audio delayed by the Lookahead budget
    double lookaheadMs = 0.0;  // how early the Gate hears the audio: 0 up to the Lookahead budget given at prepare()
    GateStyle style = GateStyle::Classic;

#if defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wfloat-equal" // exactly equal: settings that changed nothing are skipped
#endif
    bool operator== (const GateSettings&) const = default;
#if defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif
};

// The loudest of the last few levels: a sliding maximum over a window of the sample and holdSamples before it, kept as
// the levels each louder than every later one, oldest first, in storage sized at prepare(). The window can be changed
// without allocating, up to the most it was prepared for: a shorter one drops what falls outside it at the next
// sample, and a longer one grows as samples come.
class LevelHold
{
public:
    // Allocates for a window of up to maxHoldSamples samples before each, and sets the window to that.
    void prepare (int maxHoldSamples)
    {
        capacity = std::max (maxHoldSamples, 0);
        holdSamples = capacity;
        entries.assign (static_cast<std::size_t> (capacity) + 2, {});
        reset();
    }

    // The window from now on: holdSamples before each sample, 0 to the most prepared for.
    void setHoldSamples (int newHoldSamples) { holdSamples = std::clamp (newHoldSamples, 0, capacity); }

    void reset()
    {
        first = count = 0;
        n = 0;
    }

    // The loudest level of the window, after one more sample at level.
    double next (double level)
    {
        ++n;
        while (count > 0 && at (count - 1).level <= level)
            --count;
        at (count++) = { n, level };
        while (at (0).sample < n - holdSamples)
        {
            if (++first == entries.size())
                first = 0;
            --count;
        }
        return at (0).level;
    }

private:
    struct Entry
    {
        std::int64_t sample = 0;
        double level = 0.0;
    };

    Entry& at (std::size_t i)
    {
        // At most one turn of the ring, including the incoming sample.
        const auto index = first + i;
        return entries[index < entries.size() ? index : index - entries.size()];
    }

    int capacity = 0, holdSamples = 0;
    std::vector<Entry> entries;
    std::size_t first = 0, count = 0;
    std::int64_t n = 0;
};

// The Gate stage. Its settings glide with plugkit's Smoother a step of a run at each run's start: Gate Threshold, Gate
// Range, 1/Gate Ratio, Gate Knee and Gate Hold as they are, Gate Attack and Gate Release in log time. So a change, Host Automation included, is
// click-free and lands the same at every host block size. The level hold and the hysteresis take a new value at once:
// they only move when the Gate opens or closes, which then glides; Gate Lookahead glides as the Lookahead stage glides
// it. Switching it on or off glides its Gain Reduction in or out over the glide time, a sample at a time; its detector
// runs either way. Settled off, or open with no Gain Reduction, it leaves the audio as it is, bit for bit, but for the
// Lookahead budget's delay while Gate Lookahead is on.
//
// It is fed the pieces of each run in order, from the grid's start at prepare(), and no piece crosses a run's end; the
// caller calls startRun() before each run's first piece.
class GateStage
{
public:
    // dyn-lab's GATE_SETTLED_DB: a Gain Reduction under it is none.
    static constexpr double settledDb = 1.0e-7;

    // Allocates for up to numChannels channels of up to a run a piece, a stereo Sidechain, a level hold of up to
    // maxLevelHoldMs, and a Lookahead budget of lookaheadBudgetMs: the most Gate Lookahead can be, and the delay the
    // Gate puts on the audio while Gate Lookahead is on (latencySamples()). With no budget, the default, it has no
    // Lookahead and no latency.
    void prepare (double newSampleRate, int numChannels, double maxLevelHoldMs = GateSettings {}.levelHoldMs, double lookaheadBudgetMs = 0.0)
    {
        sampleRate = newSampleRate;
        detection.prepare (sampleRate, numChannels, plugkit::runSamples);
        levelHold.prepare (samplesOf (maxLevelHoldMs));
        // A millisecond's loudest at a time, so the window's storage is the same small size at any sample rate.
        autoPeak.prepare (autoGateWindowSteps);
        autoPeak.setHoldSamples (autoGateWindowSteps - 1);
        autoPeak.reset();
        stepSamples = std::max (1, samplesOf (1.0));
        budget = samplesOf (lookaheadBudgetMs);
        if (budget > 0)
        {
            lookahead.prepare (sampleRate, numChannels, plugkit::runSamples, budget);
            undelayed.assign (static_cast<std::size_t> (std::max (numChannels, 0)), std::vector<float> (static_cast<std::size_t> (plugkit::runSamples)));
        }
        delayShare.configure (plugkit::glideTimeConstantSeconds * sampleRate, 1.0e-6);
        delayShare.reset (0.0);
        delayed = false;
        for (auto& setting : glides)
            setting.configure (plugkit::glideTimeConstantSeconds * sampleRate, arrivalTolerance);
        share.configure (plugkit::glideTimeConstantSeconds * sampleRate, 1.0e-6);
        share.reset (0.0);
        remaining = 1.0;
        gainReductionDb = 0.0;
        open = true;
        reached = false;
        held = 0;
        followedDb = windowDb = stepDb = autoGateFloorDb;
        stepCount = 0;
    }

    // With snap, the settings take effect at once instead of gliding. The Gate listens with source and the Detection EQ.
    void setSettings (const GateSettings& gate, DetectionSource source, const DetectionEq& eq, bool snap)
    {
        detection.setSource (source);
        detection.setDetectionEq (eq, snap);
        listensTo = source;
        gateOn = gate.on;
        mode = gate.mode;
        const auto next = gate.automatic || mode == GateMode::Duck ? GateStyle::Classic : gate.style;
        if (next != style)
            remaining = 1.0;
        style = next;
        levelHold.setHoldSamples (samplesOf (std::max (gate.levelHoldMs, styleHoldMs (style))));
        hysteresisDb = std::max (gate.hysteresisDb, 0.0);
        if (budget > 0)
        {
            lookahead.setLookahead (std::clamp (gate.lookaheadMs, 0.0, budget * 1000.0 / sampleRate), snap);
            delayed = gate.lookaheadOn;
            glideTo (delayShare, delayed ? 1.0 : 0.0, snap);
        }
        automatic = gate.automatic;
        glideTo (glides[threshold], gate.thresholdDb, snap);
        glideTo (glides[range], gate.rangeDb, snap);
        glideTo (glides[inverseRatio], std::clamp (gate.inverseRatio, 0.0, 1.0), snap);
        glideTo (glides[knee], std::max (gate.kneeDb, 0.0), snap);
        glideTo (glides[hold], gate.holdMs, snap);
        glideTo (glides[logAttack], std::log (automatic ? autoGateAttackMs : gate.attackMs), snap);
        glideTo (glides[logRelease], std::log (automatic ? autoGateReleaseMs (gate.holdMs) : gate.releaseMs), snap);
        glideTo (share, gateOn ? 1.0 : 0.0, snap);
        if (snap)
            update();
    }

    // Switches the Gate on or off as setSettings does, gliding, without touching the rest: for a plugin that moves the
    // stage (comp1's Gate Position), which switches it off, waits for isOff(), moves it and switches it back on.
    void setOn (bool on) { gateOn = on; }

    // Off and faded out exactly: it applies no gain at all.
    bool isOff() const { return ! gateOn && share.isSettled() && share.value() == 0.0; }

    // With Auto Gate on, the Gate Threshold it follows now, in dB (for a display's threshold line); else Gate Threshold.
    double thresholdNowDb() const { return automatic ? std::max (followedDb - autoGateDistanceDb, autoGateFloorDb) : curve.thresholdDb; }
    bool isAutomatic() const { return automatic; }

    // The delay the Gate puts on the audio, in samples: its Lookahead budget while Gate Lookahead is on, else 0.
    int latencySamples() const { return delayed ? budget : 0; }

    // At the start of each run: the settings move on by a run.
    void startRun()
    {
        if (budget > 0)
        {
            lookahead.startRun();
            delayShare.setTarget (delayed ? 1.0 : 0.0);
        }
        share.setTarget (gateOn ? 1.0 : 0.0);
        bool moving = false;
        for (auto& setting : glides)
            if (! setting.isSettled())
            {
                setting.skip (plugkit::runSamples);
                moving = true;
            }
        if (moving)
            update();
    }

    // Gates main, a piece of at most a run, in place, listening to it and the Sidechain's piece (or none), which meets
    // main as the input meets the Sidechain; with Gate Lookahead on, main comes out delayed by the Lookahead budget. It
    // hands noteGain the gain it applies at each sample it lowers, its on/off share included.
    template <typename NoteGain>
    void process (AudioBlock main, const ConstAudioBlock* sidechain, NoteGain&& noteGain)
    {
        auto detected = detection.process ({ main.channels, main.numChannels, main.numSamples }, sidechain);
        lead = 0;
        if (budget > 0)
            detected = lookAhead (detected, main);
        heard = detected;
        const bool noSidechain = listensTo == DetectionSource::External && sidechain == nullptr;
        for (int i = 0; i < main.numSamples; ++i)
        {
            double louder = 0.0;
            for (int ch = 0; ch < main.numChannels; ++ch)
                louder = std::max (louder, std::abs (static_cast<double> (detected.channelFollowedBy (ch)[i])));
            const double reductionDb = step (noSidechain, louder);
            const double on = share.isSettled() ? share.value() : share.next();
            if (const double applied = on * reductionDb; applied > 0.0)
            {
                const double gain = plugkit::decibelsToGain (-applied);
                noteGain (gain);
                for (int ch = 0; ch < main.numChannels; ++ch)
                    main.channels[ch][i] = static_cast<float> (gain * main.channels[ch][i]);
            }
        }
    }

    void process (AudioBlock main, const ConstAudioBlock* sidechain)
    {
        process (main, sidechain, [] (double) {});
    }

    // The detection signal the Gate listened to in the last process(), sample for sample as its gain computer read
    // it: after the Detection EQ, and with Gate Lookahead on, delayed as Gate Lookahead delays it, while it crossfades
    // too. Each main channel's is channelFollowedBy (channel): the loudest of a stereo Sidechain's two under a mono
    // main. It points into the stage's own storage and holds until the next process(); reading it allocates nothing,
    // and the stage keeps it whether it is read or not, at the cost of a few pointers. What Detection Audition plays.
    const DetectionSignal& detectionSignal() const { return heard; }

    // Last held level used by the threshold comparison. Processing thread only,
    // after a nonempty block. Offline marked replay uses one sample per block.
    double heldDetectorDb() const noexcept { return heldDb; }

    // How many samples detectionSignal() ran ahead of the audio the last process() played: with Gate Lookahead on
    // (switched on, or crossfading to on), its Gate Lookahead, rounded to a whole sample as the Gate hears it; else
    // 0. Delayed by this much, the detection signal plays in time with the audio.
    int detectionLeadSamples() const { return lead; }

private:
    // Delays main by the Lookahead budget and returns the detection signal Gate Lookahead ahead of it, with Gate
    // Lookahead on; off, leaves both as they are. Between the two it crossfades main from undelayed to delayed or
    // back, a sample at a time, and hears as the setting it moves to says.
    DetectionSignal lookAhead (const DetectionSignal& detected, AudioBlock main)
    {
        const bool settled = delayShare.isSettled();
        if (settled && delayShare.value() == 0.0)
            return lookahead.process (detected, main, false);
        if (settled)
        {
            const auto ahead = lookahead.process (detected, main, true);
            lead = budget - lookahead.detectionDelaySamples();
            return ahead;
        }
        for (int ch = 0; ch < main.numChannels; ++ch)
            std::copy_n (main.channels[ch], main.numSamples, undelayed[static_cast<std::size_t> (ch)].begin());
        const auto ahead = lookahead.process (detected, main, true);
        for (int i = 0; i < main.numSamples; ++i)
        {
            const double s = delayShare.isSettled() ? delayShare.value() : delayShare.next();
            for (int ch = 0; ch < main.numChannels; ++ch)
            {
                float& sample = main.channels[ch][i];
                sample = static_cast<float> ((1.0 - s) * undelayed[static_cast<std::size_t> (ch)][static_cast<std::size_t> (i)] + s * sample);
            }
        }
        if (delayed)
            lead = budget - lookahead.detectionDelaySamples();
        return delayed ? ahead : detected;
    }

    int samplesOf (double ms) const { return static_cast<int> (std::lround (std::max (ms, 0.0) * sampleRate / 1000.0)); }

    // One sample of the Gate, from its linear detection peak (or none, with no Sidechain to listen to): its Gain
    // Reduction in dB.
    double step (bool noSidechain, double peak)
    {
        double wanted = 0.0;
        if (noSidechain)
        {
            open = true;
            reached = false;
            held = 0;
        }
        else
        {
            // Log is monotonic. Hold the linear peak so only a new maximum needs conversion.
            const double level = levelHold.next (peak);
            if (level != heldLevel)
            {
                heldLevel = level;
                heldDb = plugkit::gainToDecibels (level);
            }
            // Auto Gate: the threshold under the followed peak, which rises at once and falls at a fixed rate.
            GateCurve now = curve;
            if (automatic)
            {
                stepDb = std::max (stepDb, heldDb);
                if (++stepCount >= stepSamples)
                {
                    windowDb = autoPeak.next (stepDb);
                    stepDb = autoGateFloorDb;
                    stepCount = 0;
                }
                followedDb = std::max (windowDb, stepDb);
                now.thresholdDb = std::max (followedDb - autoGateDistanceDb, autoGateFloorDb);
            }
            if (heldDb >= now.thresholdDb)
            {
                open = true;
                reached = true;
                held = 0;
            }
            else if (heldDb >= now.thresholdDb - hysteresisDb)
                held = 0;
            else if (open)
            {
                if (held < timing.holdSamples)
                    ++held;
                else
                    open = reached = false;
            }
            if (mode == GateMode::Duck)
                wanted = open && reached ? now.rangeDb : 0.0;
            else if (! open)
                wanted = expansion (heldDb, now);
            else if (held == 0)
                wanted = expansion (heldDb, { now.thresholdDb - hysteresisDb, now.inverseRatio, now.kneeDb, now.rangeDb });
        }
        // Gate Attack's pole as the Gate opens (its Gain Reduction falls), or as Duck starts ducking (it rises).
        const bool attacking = mode == GateMode::Duck ? wanted > gainReductionDb : wanted < gainReductionDb;
        double k = attacking ? timing.attackPole : timing.releasePole;
        // On a full opening, follow the selected dB curve. Step from the current
        // reduction so a retrigger or a moving Attack never jumps to a new start.
        if (finiteOpening (style) && attacking && wanted <= 0.0 && remaining > 0.0)
        {
            const double after = std::max (0.0, remaining - advance);
            k = openingResidual (style, after) / openingResidual (style, remaining);
            remaining = after;
        }
        else
            remaining = 1.0;
        gainReductionDb = k * gainReductionDb + (1.0 - k) * wanted;
        if (gainReductionDb < settledDb)
            gainReductionDb = 0.0;
        return gainReductionDb;
    }

    void update()
    {
        curve = { .thresholdDb = glides[threshold].value(),
                  .inverseRatio = glides[inverseRatio].value(),
                  .kneeDb = glides[knee].value(),
                  .rangeDb = glides[range].value() };
        const double attackMs = std::exp (glides[logAttack].value());
        advance = 1.0 / std::max (1.0, sampleRate * attackMs / 1000.0);
        timing = dynamics::timing (attackMs, std::exp (glides[logRelease].value()), glides[hold].value(), sampleRate);
    }

    enum Glide : std::size_t { threshold, range, inverseRatio, knee, hold, logAttack, logRelease, count };

    double sampleRate = 44100.0;
    DetectionStage detection;
    DetectionSource listensTo = DetectionSource::Internal;
    LevelHold levelHold;
    double heldLevel = -1.0, heldDb = 0.0;
    LookaheadStage lookahead;
    int budget = 0; // the Lookahead budget, in samples: the delay on the audio while Gate Lookahead is on
    DetectionSignal heard; // what the last process() listened to
    int lead = 0;          // how far it ran ahead of the audio, in samples
    bool delayed = false;                     // Gate Lookahead on
    plugkit::Smoother delayShare;             // 0 undelayed, 1 delayed: the audio's crossfade between the two
    std::vector<std::vector<float>> undelayed; // a piece of main before its delay, while the crossfade moves
    plugkit::Smoother glides[count];
    plugkit::Smoother share; // 0 off, 1 on: the share of the Gain Reduction applied
    bool gateOn = false;
    GateMode mode = GateMode::Gate;
    GateStyle style = GateStyle::Classic;
    double remaining = 1.0, advance = 0.0;
    GateCurve curve;
    double hysteresisDb = 6.0;
    Timing timing; // Gate Attack's pole for opening, Gate Release's for closing, and Gate Hold
    double gainReductionDb = 0.0;
    bool open = true;     // the held level reached Gate Threshold, or Gate Hold still counts since it fell away
    bool reached = false; // ... and it did reach Gate Threshold, since prepare() or the Gate last closed: Duck ducks
    int held = 0;
    bool automatic = false;             // Auto Gate
    // Auto Gate's window over the held level, a millisecond's loudest a step; the loudest of the window and of the
    // step under way is the peak it follows, in dB.
    static constexpr int autoGateWindowSteps = static_cast<int> (autoGateWindowMs);
    LevelHold autoPeak;
    int stepSamples = 1, stepCount = 0;
    double stepDb = autoGateFloorDb, windowDb = autoGateFloorDb, followedDb = autoGateFloorDb;
};

} // namespace plugkit::dynamics
