#pragma once

// New in plugkit, for the drum-bleed validation harness: the deterministic fixtures the bleed scorer
// feeds. Seeded isolated drum hits (snare, hat, kick), known-ratio and known-offset mixtures of a target stem and a
// spill stem, and the synthetic tier's CI signals: impulses, seeded filtered bursts, swept and decaying resonances,
// low kick bursts, pitched noise, cymbal-like sustained noise, DC, exact zeros, a −120 dBFS tail, clipped peaks,
// inverted stereo, phase shifts and silence then restart. Every signal is the same for the same seed, on every
// platform, from Signals.h's seeded Noise (whose sequence is fixed by the standard). Plain C++, no JUCE.

#include "plugkit/test/Signals.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <numbers>
#include <vector>

namespace plugkit::test::bleed
{

// --- Shared primitives ─────────────────────────────────────────────────────────────────────────────────────────

// The RMS of `count` samples in dB, from index `from`.
inline double rmsDbAt (const std::vector<float>& samples, int from, int count)
{
    double power = 0.0;
    for (int i = 0; i < count; ++i)
        power += static_cast<double> (samples[static_cast<std::size_t> (from + i)]) * samples[static_cast<std::size_t> (from + i)];
    return 10.0 * std::log10 (power / count);
}

// The samples' RMS in dB.
inline double rmsDb (const std::vector<float>& samples)
{
    if (samples.empty())
        return -std::numeric_limits<double>::infinity();
    return rmsDbAt (samples, 0, static_cast<int> (samples.size()));
}

// A plain one-pole filter, one state per caller, reset with reset(). lowPass: y = a * x + (1 - a) * y.
// highPass: the difference with the low-passed version, y = x - lowPass(x).
struct OnePole
{
    double a;
    double state = 0.0;

    static OnePole lowPass (double frequency, double sampleRate)
    {
        const double w = 2.0 * std::numbers::pi * frequency / sampleRate;
        return { 1.0 - std::exp (-w) };
    }

    double operator() (double x)
    {
        state = a * x + (1.0 - a) * state;
        return state;
    }

    void reset() { state = 0.0; }
};

// The envelope a drum hit applies: a linear ramp over `attackSeconds`, then an exponential decay over
// `decaySeconds`. Same for every stem, so a ratio is a ratio and not a shape difference.
inline double envelope (double seconds, double attackSeconds, double decaySeconds)
{
    if (seconds < attackSeconds)
        return seconds / attackSeconds;
    return std::exp ((attackSeconds - seconds) / decaySeconds);
}

// --- Isolated drum hits ────────────────────────────────────────────────────────────────────────────────────────

enum class StemKind
{
    Snare,
    Hat,
    Kick
};

inline std::string stemName (StemKind kind)
{
    switch (kind)
    {
    case StemKind::Snare: return "snare";
    case StemKind::Hat:   return "hat";
    case StemKind::Kick:  return "kick";
    }
    return "unknown";
}

// What a drum stem is asked to be: a kind, a length, the rate it is generated at, the seed it draws its seeded noise
// from, and the decay time of its tail. The stem is calibrated to an exact active-region RMS, so a mixture ratio is
// exact and independent of the kind's own envelope.
struct StemSpec
{
    StemKind kind = StemKind::Snare;
    int numSamples = 44100;
    double sampleRate = 48000.0;
    std::uint32_t seed = 1;
    double decaySeconds = 0.25; // how long the tail rings, seconds

    // The active region: the first samples of the stem where the signal is loud, used to calibrate the stem's level.
    // Forty milliseconds is the attack-and-body region for a drum hit; past it, the tail.
    int activeRegionSamples (double seconds = 0.040) const
    {
        return std::min (numSamples, static_cast<int> (seconds * sampleRate));
    }
};

// The isolated stem of the given kind and spec, mono, calibrated so its active region reads `levelDb` exactly.
// Returns a single channel.
inline Channels drumStem (const StemSpec& spec, double levelDb = 0.0)
{
    const int numSamples = spec.numSamples;
    const double sampleRate = spec.sampleRate;
    std::mt19937 random (spec.seed);
    std::vector<float> stem (static_cast<std::size_t> (numSamples));
    OnePole low { OnePole::lowPass (3500.0, sampleRate) };
    OnePole high { OnePole::lowPass (6000.0, sampleRate) };
    double lowValue = 0.0;
    double highValue = 0.0;
    for (int i = 0; i < numSamples; ++i)
    {
        const double t = static_cast<double> (i) / sampleRate;
        const double env = envelope (t, 0.002, spec.decaySeconds);
        const double white = static_cast<double> (random() >> 8) / static_cast<double> (1 << 24) - 0.5;
        double value = 0.0;
        switch (spec.kind)
        {
        case StemKind::Snare:
        {
            lowValue = low (white); // the noise burst under the snare's bite
            const double body = 0.35 * std::sin (2.0 * std::numbers::pi * 190.0 * t);
            value = (lowValue * 0.65 + body) * env;
            break;
        }
        case StemKind::Hat:
        {
            highValue = high (white);
            value = (white - highValue) * env; // high-passed, no body
            break;
        }
        case StemKind::Kick:
        {
            const double click = white * std::exp (-t / 0.003);
            value = (0.85 * std::sin (2.0 * std::numbers::pi * 55.0 * t) + 0.15 * click) * env;
            break;
        }
        }
        stem[static_cast<std::size_t> (i)] = static_cast<float> (value);
    }

    const int activeCount = spec.activeRegionSamples();
    const double gain = gainOf (levelDb - rmsDbAt (stem, 0, activeCount));
    for (auto& sample : stem)
        sample = static_cast<float> (sample * gain);
    return Channels { std::move (stem) };
}

// The common headroom target: the mixture's peak is normalized to exactly this level, so the fixture never
// clips. Both stems get the same gain, so the ratio between them is exactly preserved. The gain that achieves
// it is recorded in `Mixture::headroomGainDb`.
inline constexpr double kHeadroomTargetPeakDb = -3.0;

// A mixture of a target stem and a spill stem, at a known ratio and a known offset: the target (s) sits at offset 0,
// the spill (b) at `bleedOffsetSamples`, each calibrated so its active region (the first 40 ms) reads exactly
// `targetLevelDb` and `targetLevelDb + ratioDb` respectively, before any offset. The mixture is mono and
// zero-padded on either side of the earlier onset, so it reads exactly the same for the same inputs — including
// negative offsets, where the spill precedes the target and both complete stems are preserved (the fixture origin
// is shifted left so both fits, or the shift is recorded in the onsets). The mixture's peak is normalized to the
// headroom target with one common gain for both stems, recorded in `headroomGainDb`.
struct Mixture
{
    Channels audio;                   // mono, length = durationSamples
    int targetOnsetSamples = 0;       // the target's onset, in fixture coordinates
    int bleedOnsetSamples = 0;        // the spill's onset, in fixture coordinates
    double targetLevelDb = 0.0;       // the target's nominal active-region RMS, before headroom normalization
    double bleedLevelDb = 0.0;         // the spill's nominal active-region RMS, before headroom normalization
    double ratioDb = 0.0;              // the spill's ratio (preserved exactly by the common gain)
    double headroomGainDb = 0.0;       // the common gain applied to the mixture (in dB)
    int durationSamples = 0;
    Channels isolatedTargetStem;       // the calibrated target stem, before the mixture and headroom normalization
    Channels isolatedBleedStem;        // the calibrated spill stem, before the mixture and headroom normalization
};

inline Mixture mixture (const Channels& targetStem, const Channels& bleedStem, double targetLevelDb, double ratioDb, int bleedOffsetSamples, double sampleRate = 48000.0)
{
    const auto& targetChannel = targetStem.front();
    const auto& bleedChannel = bleedStem.front();
    const int activeRegion = std::min<int> (static_cast<int> (targetChannel.size()), static_cast<int> (0.040 * sampleRate));
    const double targetRms = rmsDbAt (targetChannel, 0, activeRegion);
    const double targetGain = gainOf (targetLevelDb - targetRms);

    const int activeBleed = std::min<int> (static_cast<int> (bleedChannel.size()), static_cast<int> (0.040 * sampleRate));
    const double bleedRms = rmsDbAt (bleedChannel, 0, activeBleed);
    const double bleedGain = gainOf (targetLevelDb + ratioDb - bleedRms);

    // The fixture origin is the earlier of the two onsets, so both stems fit in the fixture exactly.
    const int origin = std::min (0, bleedOffsetSamples);
    const int targetOnset = -origin;
    const int bleedOnset = bleedOffsetSamples - origin;
    const auto duration = std::max<int> (targetOnset + static_cast<int> (targetChannel.size()), bleedOnset + static_cast<int> (bleedChannel.size()));

    Channels out (1, std::vector<float> (static_cast<std::size_t> (duration)));
    for (std::size_t i = 0; i < targetChannel.size(); ++i)
        out.front()[static_cast<std::size_t> (targetOnset + static_cast<int> (i))] = static_cast<float> (targetChannel[i] * targetGain);
    for (std::size_t i = 0; i < bleedChannel.size(); ++i)
        out.front()[static_cast<std::size_t> (bleedOnset + static_cast<int> (i))] += static_cast<float> (bleedChannel[i] * bleedGain);

    // Common headroom normalization: one gain for both stems, so the ratio is preserved exactly. Only applied
    // when the mixture peaks above the target; the gain is recorded either way (0 dB when the peak already fits).
    double peak = 0.0;
    for (const auto sample : out.front())
        peak = std::max (peak, std::abs (static_cast<double> (sample)));
    const double targetPeak = std::pow (10.0, kHeadroomTargetPeakDb / 20.0);
    const double headroomGain = peak > targetPeak ? targetPeak / peak : 1.0;
    if (headroomGain != 1.0)
        for (auto& sample : out.front())
            sample = static_cast<float> (static_cast<double> (sample) * headroomGain);
    const double headroomGainDb = 20.0 * std::log10 (headroomGain);

    Channels isolatedTarget (1, std::vector<float> (targetChannel.begin(), targetChannel.end()));
    Channels isolatedBleed (1, std::vector<float> (bleedChannel.begin(), bleedChannel.end()));

    return { .audio = out,
             .targetOnsetSamples = targetOnset,
             .bleedOnsetSamples = bleedOnset,
             .targetLevelDb = targetLevelDb,
             .bleedLevelDb = targetLevelDb + ratioDb,
             .ratioDb = ratioDb,
             .headroomGainDb = headroomGainDb,
             .durationSamples = duration,
             .isolatedTargetStem = std::move (isolatedTarget),
             .isolatedBleedStem = std::move (isolatedBleed) };
}

// --- Named overlapping fixtures ─────────────────────────────────────────────────────────────────────────────────

// One labelled onset in a fixture: the sample in fixture coordinates, its kind and whether it is a ghost note
// (a quiet hit that must still be detected). The ground truth for onset matching (P9), target detection (P11)
// and articulation classification.
struct FixtureLabel
{
    int sample = 0;
    std::string label;
    bool ghost = false;
};

// A named overlapping fixture: the target and spill stems, their relative levels and onsets, the headroom gain,
// the isolated stems and the annotated onsets. Every fixture is deterministic (the same seeds read the same
// samples), so a measurement is reproducible from the records it returns.
struct NamedFixture
{
    std::string id;                                 // e.g. "synthetic/snare-hat-leading/48k/seed1,2"
    Channels audio;                                 // mono, length = durationSamples (after headroom normalization)
    int targetOnsetSamples = 0;
    int bleedOnsetSamples = 0;
    double targetLevelDb = 0.0;                     // the target's nominal active-region RMS
    double bleedLevelDb = 0.0;                      // the spill's nominal active-region RMS
    double ratioDb = 0.0;
    double headroomGainDb = 0.0;                    // the common gain recorded on the mixture
    int durationSamples = 0;
    Channels isolatedTargetStem;                    // the calibrated target stem, before the mixture/headroom
    Channels isolatedBleedStem;                     // the calibrated spill stem, before the mixture/headroom
    bool targetIsGhost = false;                     // the target is a ghost note (a deliberately quiet hit)
    std::vector<FixtureLabel> annotations;          // target (ghost if targetIsGhost) and spill onsets
};

// Build a named fixture: the target and spill stems calibrated to exact nominal active-region levels, placed at
// the given offsets, normalized with one common headroom gain and fully recorded. The fixture is produced
// through the same mixture() the synthetic tier uses, so a named fixture reads identically to hand-built ones.
inline NamedFixture namedDrumFixture (const std::string& id,
                                      StemKind targetKind,
                                      StemKind bleedKind,
                                      double targetLevelDb,
                                      double ratioDb,
                                      int bleedOffsetSamples,
                                      std::uint32_t targetSeed,
                                      std::uint32_t bleedSeed,
                                      double sampleRate = 48000.0,
                                      int stemSamples = 4800,
                                      double decaySeconds = 0.25,
                                      bool targetIsGhost = false)
{
    const StemSpec target { targetKind, stemSamples, sampleRate, targetSeed, decaySeconds };
    const StemSpec bleed { bleedKind, stemSamples, sampleRate, bleedSeed, decaySeconds };
    const auto mixture0 = mixture (drumStem (target, targetLevelDb),
                                  drumStem (bleed, targetLevelDb + ratioDb),
                                  targetLevelDb, ratioDb, bleedOffsetSamples, sampleRate);

    NamedFixture out;
    out.id = id;
    out.audio = mixture0.audio;
    out.targetOnsetSamples = mixture0.targetOnsetSamples;
    out.bleedOnsetSamples = mixture0.bleedOnsetSamples;
    out.targetLevelDb = mixture0.targetLevelDb;
    out.bleedLevelDb = mixture0.bleedLevelDb;
    out.ratioDb = mixture0.ratioDb;
    out.headroomGainDb = mixture0.headroomGainDb;
    out.durationSamples = mixture0.durationSamples;
    out.isolatedTargetStem = mixture0.isolatedTargetStem;
    out.isolatedBleedStem = mixture0.isolatedBleedStem;
    out.targetIsGhost = targetIsGhost;
    out.annotations = {
        { out.targetOnsetSamples, stemName (targetKind), targetIsGhost },
        { out.bleedOnsetSamples, stemName (bleedKind), false }
    };
    return out;
}

// The overlapping fixture set. All six are deterministic and recorded through one id; the render command keeps the
// simple snare/snare reference fixture as its frozen baseline, and this set exists so the harness exercises the
// overlapping/bleed/ghost cases. Each fixture preserves both complete stems (negative offsets included) and both
// isolated stem contributions, so a future frozen-gain attribution can add each stem back exactly.

// snare + isolated hi-hat, 0.5 s apart: the isolated-spill reference. Distinct from simultaneous onset.
inline NamedFixture isolatedHiHatFixture (double sampleRate = 48000.0)
{
    const int onset = static_cast<int> (std::round (0.5 * sampleRate));
    return namedDrumFixture ("synthetic/snare-hat-isolated/48k/seed1,3", StemKind::Snare, StemKind::Hat, 0.0, -12.0, onset, 1, 3, sampleRate);
}

// snare + simultaneous hi-hat, onset 0: fully overlapping hits.
inline NamedFixture simultaneousHiHatFixture (double sampleRate = 48000.0)
{
    return namedDrumFixture ("synthetic/snare-hat-simultaneous/48k/seed1,3", StemKind::Snare, StemKind::Hat, 0.0, -12.0, 0, 1, 3, sampleRate);
}

// hi-hat 20 ms before the snare (leading bleed): both complete stems preserved.
inline NamedFixture leadingHiHatFixture (double sampleRate = 48000.0)
{
    const int offset = -static_cast<int> (std::round (0.020 * sampleRate));
    return namedDrumFixture ("synthetic/snare-hat-leading/48k/seed1,3", StemKind::Snare, StemKind::Hat, 0.0, -12.0, offset, 1, 3, sampleRate);
}

// hi-hat 50 ms after the snare (trailing bleed).
inline NamedFixture trailingHiHatFixture (double sampleRate = 48000.0)
{
    const int offset = static_cast<int> (std::round (0.050 * sampleRate));
    return namedDrumFixture ("synthetic/snare-hat-trailing/48k/seed1,3", StemKind::Snare, StemKind::Hat, 0.0, -12.0, offset, 1, 3, sampleRate);
}

// ghost snare (a deliberately quiet target) + a louder hi-hat.
inline NamedFixture ghostSnareLouderHatFixture (double sampleRate = 48000.0)
{
    return namedDrumFixture ("synthetic/ghost-snare-louder-hat/48k/seed1,3", StemKind::Snare, StemKind::Hat, -18.0, 6.0, 0, 1, 3, sampleRate, 4800, 0.25, true);
}

// snare target + kick spill.
inline NamedFixture kickSpillFixture (double sampleRate = 48000.0)
{
    const int onset = static_cast<int> (std::round (0.5 * sampleRate));
    return namedDrumFixture ("synthetic/snare-kick-spill/48k/seed1,4", StemKind::Snare, StemKind::Kick, 0.0, -12.0, onset, 1, 4, sampleRate);
}

// --- The synthetic tier ───────────────────────────────────────────────────────────────────────────────────────

// The synthetic tier's fixture kinds: the signals the harness tests run on, each one seeded and recorded.
enum class SyntheticKind
{
    Impulse,             // a unit impulse at sample 0 (the startup impulse)
    FilteredBurst,       // a seeded filtered burst
    SweptResonance,      // a resonance swept down, decaying
    DecayingResonance,   // a resonance that decays in place
    KickBurst,           // a low kick burst
    PitchedNoise,        // a tone with seeded noise at 10%
    CymbalSustained,     // cymbal-like sustained noise
    Dc,                  // DC at a known level
    ExactZeros,          // exact zeros
    Minus120Tail,        // a tail at −120 dBFS
    ClippedPeaks,        // clipped peaks
    InvertedStereo,      // stereo, one channel inverted
    PhaseShift,          // two channels at a fixed phase offset
    SilenceThenRestart   // silence, then a restart
};

inline std::string syntheticName (SyntheticKind kind)
{
    switch (kind)
    {
    case SyntheticKind::Impulse:           return "impulse";
    case SyntheticKind::FilteredBurst:     return "filtered-burst";
    case SyntheticKind::SweptResonance:    return "swept-resonance";
    case SyntheticKind::DecayingResonance: return "decaying-resonance";
    case SyntheticKind::KickBurst:         return "kick-burst";
    case SyntheticKind::PitchedNoise:      return "pitched-noise";
    case SyntheticKind::CymbalSustained:   return "cymbal-sustained";
    case SyntheticKind::Dc:                return "dc";
    case SyntheticKind::ExactZeros:        return "exact-zeros";
    case SyntheticKind::Minus120Tail:      return "minus-120-tail";
    case SyntheticKind::ClippedPeaks:      return "clipped-peaks";
    case SyntheticKind::InvertedStereo:    return "inverted-stereo";
    case SyntheticKind::PhaseShift:        return "phase-shift";
    case SyntheticKind::SilenceThenRestart: return "silence-then-restart";
    }
    return "unknown";
}

// The seed every synthetic-tier fixture records, so the CI tier has one recorded seed per kind, not one per test.
inline constexpr std::uint32_t recordedSyntheticSeed = 20261217;

// One synthetic-tier fixture, mono unless it says stereo. `seed` is recorded (recordedSyntheticSeed by default).
inline Channels syntheticFixture (SyntheticKind kind, std::uint32_t seed, double sampleRate, int numSamples)
{
    std::mt19937 random (seed);
    const double timeStep = 1.0 / sampleRate;
    std::vector<float> mono (static_cast<std::size_t> (numSamples));
    switch (kind)
    {
    case SyntheticKind::Impulse:
        // The startup impulse: a unit impulse at sample 0.
        mono[0] = 1.0f;
        return Channels { mono };

    case SyntheticKind::FilteredBurst:
    {
        OnePole low { OnePole::lowPass (2000.0, sampleRate) };
        for (int i = 0; i < numSamples; ++i)
        {
            const double t = static_cast<double> (i) * timeStep;
            const double attack = i < static_cast<int> (0.003 * sampleRate) ? static_cast<double> (i) / (0.003 * sampleRate) : 1.0;
            const double env = attack * std::exp (-t / 0.070);
            const double white = static_cast<double> (random() >> 8) / static_cast<double> (1 << 24) - 0.5;
            mono[static_cast<std::size_t> (i)] = static_cast<float> (low (white * env));
        }
        return Channels { mono };
    }

    case SyntheticKind::SweptResonance:
    {
        // 8 kHz -> 1 kHz in 200 ms, f(t) = 8000 * exp(-t / T) with T = 0.2 / ln(8), phase the closed-form integral.
        const double T = 0.2 / std::log (8.0);
        for (int i = 0; i < numSamples; ++i)
        {
            const double t = static_cast<double> (i) * timeStep;
            const double phase = 2.0 * std::numbers::pi * 8000.0 * T * (1.0 - std::exp (-t / T));
            mono[static_cast<std::size_t> (i)] = static_cast<float> (0.5 * std::sin (phase) * std::exp (-t / 0.5));
        }
        return Channels { mono };
    }

    case SyntheticKind::DecayingResonance:
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const double t = static_cast<double> (i) * timeStep;
            mono[static_cast<std::size_t> (i)] = static_cast<float> (0.5 * std::sin (2.0 * std::numbers::pi * 3000.0 * t) * std::exp (-t / 0.080));
        }
        return Channels { mono };
    }

    case SyntheticKind::KickBurst:
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const double t = static_cast<double> (i) * timeStep;
            const double click = static_cast<double> (random() >> 8) / static_cast<double> (1 << 24) - 0.5;
            mono[static_cast<std::size_t> (i)] = static_cast<float> (0.9 * std::sin (2.0 * std::numbers::pi * 50.0 * t) * std::exp (-t / 0.120) + 0.2 * click * std::exp (-t / 0.002));
        }
        return Channels { mono };
    }

    case SyntheticKind::PitchedNoise:
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const double t = static_cast<double> (i) * timeStep;
            const double noise = static_cast<double> (random() >> 8) / static_cast<double> (1 << 24) - 0.5;
            mono[static_cast<std::size_t> (i)] = static_cast<float> (0.5 * std::sin (2.0 * std::numbers::pi * 200.0 * t) + 0.1 * noise);
        }
        return Channels { mono };
    }

    case SyntheticKind::CymbalSustained:
    {
        OnePole low { OnePole::lowPass (6000.0, sampleRate) };
        for (int i = 0; i < numSamples; ++i)
        {
            const double white = static_cast<double> (random() >> 8) / static_cast<double> (1 << 24) - 0.5;
            const double lowValue = low (white);
            mono[static_cast<std::size_t> (i)] = static_cast<float> (white - lowValue); // high-passed, sustained
        }
        return Channels { mono };
    }

    case SyntheticKind::Dc:
        return Channels { std::vector<float> (static_cast<std::size_t> (numSamples), 0.25f) };

    case SyntheticKind::ExactZeros:
        return Channels { std::vector<float> (static_cast<std::size_t> (numSamples), 0.0f) };

    case SyntheticKind::Minus120Tail:
    {
        // A tail at −120 dBFS: the loudest sample is 1e-6 (full scale is 1.0).
        for (int i = 0; i < numSamples; ++i)
            mono[static_cast<std::size_t> (i)] = static_cast<float> (1.0e-6 * ((static_cast<double> (random() >> 8) / static_cast<double> (1 << 24) - 0.5) * 2.0));
        return Channels { mono };
    }

    case SyntheticKind::ClippedPeaks:
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const double t = static_cast<double> (i) * timeStep;
            auto value = 1.5 * std::sin (2.0 * std::numbers::pi * 1000.0 * t);
            value = std::max (-1.0, std::min (1.0, value));
            mono[static_cast<std::size_t> (i)] = static_cast<float> (value);
        }
        return Channels { mono };
    }

    case SyntheticKind::InvertedStereo:
    {
        std::vector<float> left (static_cast<std::size_t> (numSamples));
        std::vector<float> right (static_cast<std::size_t> (numSamples));
        for (int i = 0; i < numSamples; ++i)
        {
            const double t = static_cast<double> (i) * timeStep;
            auto value = 0.5 * std::sin (2.0 * std::numbers::pi * 1000.0 * t);
            left[static_cast<std::size_t> (i)] = static_cast<float> (value);
            right[static_cast<std::size_t> (i)] = static_cast<float> (-value);
        }
        return Channels { left, right };
    }

    case SyntheticKind::PhaseShift:
    {
        std::vector<float> left (static_cast<std::size_t> (numSamples));
        std::vector<float> right (static_cast<std::size_t> (numSamples));
        const double phase = 0.5 * std::numbers::pi; // a quarter period of a 1 kHz tone
        for (int i = 0; i < numSamples; ++i)
        {
            const double t = static_cast<double> (i) * timeStep;
            left[static_cast<std::size_t> (i)] = static_cast<float> (0.5 * std::sin (2.0 * std::numbers::pi * 1000.0 * t));
            right[static_cast<std::size_t> (i)] = static_cast<float> (0.5 * std::sin (2.0 * std::numbers::pi * 1000.0 * t + phase));
        }
        return Channels { left, right };
    }

    case SyntheticKind::SilenceThenRestart:
    {
        const int silenceLength = std::min (numSamples / 2, static_cast<int> (0.5 * sampleRate));
        OnePole low { OnePole::lowPass (2000.0, sampleRate) };
        for (int i = 0; i < numSamples; ++i)
        {
            if (i < silenceLength)
            {
                mono[static_cast<std::size_t> (i)] = 0.0f;
                continue;
            }
            const double white = static_cast<double> (random() >> 8) / static_cast<double> (1 << 24) - 0.5;
            mono[static_cast<std::size_t> (i)] = static_cast<float> (low (white));
        }
        return Channels { mono };
    }
    }
    return Channels { mono };
}

} // namespace plugkit::test::bleed
