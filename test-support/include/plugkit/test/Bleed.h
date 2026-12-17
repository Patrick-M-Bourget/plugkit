#pragma once

// New in plugkit, for the drum-bleed validation harness (issue #500): the deterministic fixtures the bleed scorer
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

// A mixture of a target stem and a spill stem, at a known ratio and a known offset: the target (s) sits at offset 0,
// the spill (b) at `bleedOffsetSamples`, each calibrated so its active region (the first 40 ms) reads exactly
// `targetLevelDb` and `targetLevelDb + ratioDb` respectively, before any offset. The mixture is mono, zero-padded
// on either side of the spill, so it reads exactly the same for the same inputs. The part of the spill that starts
// before the fixture is cut off and counted in the returned entry (never silently re-ordered).
struct Mixture
{
    Channels audio;             // mono, length = max(target, bleedOnset + bleed)
    int targetOnsetSamples = 0;
    int bleedOnsetSamples = 0;
    double targetLevelDb = 0.0;
    double bleedLevelDb = 0.0;
    double ratioDb = 0.0;
    int durationSamples = 0;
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

    const int targetOnset = 0;
    const int bleedOnset = bleedOffsetSamples;
    const auto duration = std::max<int> ((int) targetChannel.size(), bleedOnset + (int) bleedChannel.size());

    Channels out (1, std::vector<float> (static_cast<std::size_t> (duration)));
    for (std::size_t i = 0; i < targetChannel.size(); ++i)
        out.front()[i] = static_cast<float> (targetChannel[i] * targetGain);
    for (std::size_t i = 0; i < bleedChannel.size(); ++i)
    {
        const int target = bleedOnset + static_cast<int> (i);
        if (target < 0)
            continue; // the spill starts before the fixture: the early part is cut off
        out.front()[static_cast<std::size_t> (target)] += static_cast<float> (bleedChannel[i] * bleedGain);
    }

    return { .audio = out,
             .targetOnsetSamples = targetOnset,
             .bleedOnsetSamples = bleedOnset,
             .targetLevelDb = targetLevelDb,
             .bleedLevelDb = targetLevelDb + ratioDb,
             .ratioDb = ratioDb,
             .durationSamples = duration };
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
