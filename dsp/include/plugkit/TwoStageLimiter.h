#pragma once

// New in plugkit, for limiter1: a mastering limiter in two stages, built on plugkit's Oversampler, Inflate,
// Clipper, AutoRelease, the Limiter (as the true-peak catch) and the K-weighting of Loudness.h. In plugkit::dynamics.
//
// The chain, per block:
//
//   Gain → [oversampled: Inflate → Clip → two-stage gain over the Lookahead] → Output section → catch → Unity, Delta
//
// - Gain lifts the input (0 to +24 dB), gliding.
// - The audio goes up to the Oversampling's rate (Off plays at the host's), runs Inflate and Clip there, and is
//   limited there by two stages working in dB on each channel's level over the Ceiling:
//   - the release stage follows the level with Attack (0 to 10 ms) and Release (1 to 1000 ms, longer after sustained
//     limiting with Auto release), so it holds the slower level, linked across channels by Release link;
//   - the transient stage takes what the release stage leaves over the Ceiling, holds it over the Lookahead, falls with
//     the Style's own short release and is averaged over the Lookahead, linked by Transient link, so the gain is fully
//     down when a peak reaches the audio, which is delayed by the Lookahead. With Lookahead 0 it acts at the sample.
//   Their sum, in dB, is the gain: never less than the level's own over, so no oversampled sample passes the Ceiling
//   (oversampled, they aim oversampledMarginDb under it, for the down filters' ringing).
// - Only what the stages and Inflate and Clip change goes back down, as a residual added to the input delayed by the
//   same amount, so with nothing over the Ceiling and Inflate and Clip off the output is the input, delayed, bit for
//   bit, at every Oversampling.
// - The plugin's Output section (OutputStage: Output Gain, Output Pan, Phase Invert), set with setOutput(), plays
//   before the catch rather than after the limiter, so the Ceiling is the last word even with Output Gain over 0 dB.
//   At its identity, where it starts, it does nothing.
// - The catch is plugkit's Limiter at the host's rate: with True Peak on, its High Quality path aims truePeakHeadroomDb
//   below the Ceiling over its 1 ms reserve (the main stages hold the oversampled samples; the catch holds what passes
//   between them and the filters' ringing); off, its Zero Latency path holds the sample peak with no delay.
// - Unity lowers what is heard by the loudness the limiter adds: a K-weighted power average of the input and of the
//   output over 3 s, their difference applied as a gain. Delta plays what the limiter takes away instead: the input,
//   after Gain, delayed and through the same Output section, less the output. Both crossfade on and off.
//
// Latency = Lookahead (whole host samples) + the Oversampler's pair delay + the catch's reserve with True Peak on.
// With Lookahead 0, Oversampling Off and True Peak off it is 0. With Oversampling Off and True Peak on, the catch alone
// holds the true peak, taking off up to about 1 dB on loud material where Oversampling would leave it about 0.2. A change of Lookahead, Oversampling or True Peak
// changes the latency: the limiter starts afresh at the next block, and the plugin reports the new latency.
//
// Styles set the release stage's Attack and Release (a plugin shows them, and the user may move them after) and the
// transient stage's release (the Style's own).
//
// Allocates only in prepare(): every Oversampling's stages are prepared there.

#include "plugkit/AudioBlock.h"
#include "plugkit/AutoRelease.h"
#include "plugkit/Clipper.h"
#include "plugkit/Glide.h"
#include "plugkit/Inflate.h"
#include "plugkit/Limiter.h"
#include "plugkit/Loudness.h"
#include "plugkit/Oversampler.h"
#include "plugkit/Oversampling.h"
#include "plugkit/OutputStage.h"
#include "plugkit/RunGrid.h"
#include "plugkit/Smoother.h"
#include "plugkit/Units.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace plugkit::dynamics
{

// The limiter's Styles, in this order, which never changes, so a plugin can store it.
enum class LimiterStyle
{
    transparent,
    punchy,
    dynamic,
    loud,
    safe,
};

// What a Style sets: the release stage's Attack and Release, and the transient stage's own release.
struct LimiterStyleSettings
{
    double attackMs;
    double releaseMs;
    double transientReleaseMs;
};

inline constexpr std::array<LimiterStyleSettings, 5> limiterStyles { {
    { 2.0, 200.0, 15.0 }, // Transparent: gentle on both stages; Auto release follows the music
    { 5.0, 120.0, 5.0 },  // Punchy: a slower release-stage Attack leaves each hit's start to the fast transient stage
    { 3.0, 500.0, 30.0 }, // Dynamic: a slow release, so the level breathes with the music
    { 0.5, 50.0, 3.0 },   // Loud: fast on both stages, the most density, can pump
    { 0.0, 400.0, 60.0 }, // Safe: no Attack and slow releases, nothing moves fast
} };

inline const LimiterStyleSettings& settingsOf (LimiterStyle style) { return limiterStyles[static_cast<std::size_t> (style)]; }

// Every setting of the limiter.
struct TwoStageSettings
{
    double gainDb = 0.0;      // 0 to +24
    double ceilingDb = -1.0;  // -12 to 0, dBTP with True Peak on, dBFS off
    LimiterStyle style = LimiterStyle::transparent;
    double attackMs = 2.0;    // 0 to 10
    double releaseMs = 200.0; // 1 to 1000
    bool autoRelease = true;
    double transientLink = 1.0; // 0 to 1
    double releaseLink = 1.0;   // 0 to 1
    bool truePeak = true;
    Oversampling oversampling = Oversampling::x4;
    double lookaheadMs = 1.0; // 0 to 5
    double inflateEffect = 0.0; // 0 to 1
    double inflateCurve = 0.0;  // -1 to 1
    double clipDb = 0.0;        // 0 (off) to 6
    bool unity = false;
    bool delta = false;
    double mix = 1.0;
};

class TwoStageLimiter
{
public:
    static constexpr double mostLookaheadMs = 5.0;
    static constexpr double mostGainDb = 24.0;
    static constexpr double unitySeconds = 3.0;
    static constexpr double mostCeilingCutDb = -12.0;
    // Oversampled, the stages aim this far under the Ceiling: going back down, the filters ring a little over the
    // samples they were given (up to about 0.3 dB on loud pink noise with drums at 48 kHz, measured). This margin reduces
    // downsampling overshoot before the host-rate catch measures the reconstructed signal.
    static constexpr double oversampledMarginDb = 0.3;
    // Once nothing is over the Ceiling, a stage under this much Gain Reduction rests: exactly none, a step too small to
    // hear (a hundred-thousandth of the level), so audio under the Ceiling comes out as it went in, without waiting for
    // a release to reach nothing in dB.
    static constexpr double restDb = 1.0e-3;

    // The Lookahead in whole host samples.
    static int lookaheadSamples (double lookaheadMs, double sampleRate)
    {
        return static_cast<int> (std::lround (std::clamp (lookaheadMs, 0.0, mostLookaheadMs) * sampleRate / 1000.0));
    }

    // The latency, in host samples, of a layout at sampleRate.
    static int latencySamples (double sampleRate, Oversampling oversampling, double lookaheadMs, bool truePeak)
    {
        return lookaheadSamples (lookaheadMs, sampleRate) + oversampling::pairDelaySamples (oversamplingInForce (oversampling, sampleRate))
               + (truePeak ? Limiter::reserveSamples (sampleRate) : 0);
    }

    // Allocates for numChannels channels at sampleRate, up to maxBlock samples a call (longer calls are cut), and
    // starts with settings in force at once.
    void prepare (double newSampleRate, int newNumChannels, int newMaxBlock, const TwoStageSettings& initial)
    {
        sampleRate = newSampleRate;
        numChannels = std::max (newNumChannels, 0);
        maxBlock = std::max (newMaxBlock, 1);
        largest = maxOversampling (sampleRate);
        const auto channels = static_cast<std::size_t> (numChannels);
        const int mostFactor = factorOf (largest);
        const int mostLookahead = lookaheadSamples (mostLookaheadMs, sampleRate) * mostFactor;
        const int mostLatency = lookaheadSamples (mostLookaheadMs, sampleRate) + oversampling::pairDelaySamples (largest) + Limiter::reserveSamples (sampleRate);

        oversamplers.assign (channels, {});
        for (auto& o : oversamplers)
            o.prepare (largest, maxBlock);
        for (int f = 0; f <= static_cast<int> (largest); ++f)
        {
            const double rate = sampleRate * factorOf (static_cast<Oversampling> (f));
            inflates[static_cast<std::size_t> (f)].prepare (rate, numChannels);
            clippers[static_cast<std::size_t> (f)].prepare (rate, numChannels);
        }
        const auto oversampled = static_cast<std::size_t> (maxBlock * mostFactor);
        up.assign (channels, std::vector<double> (oversampled));
        shaped.assign (channels, std::vector<double> (oversampled));
        host.assign (channels, std::vector<double> (static_cast<std::size_t> (maxBlock)));
        upDelay.assign (channels, {});
        shapedDelay.assign (channels, {});
        releaseDelay.assign (channels, {});
        held.assign (channels, {});
        averaged.assign (channels, {});
        for (std::size_t ch = 0; ch < channels; ++ch)
        {
            upDelay[ch].prepare (mostLookahead);
            shapedDelay[ch].prepare (mostLookahead);
            releaseDelay[ch].prepare (mostLookahead);
            held[ch].prepare (mostLookahead + 1);
            averaged[ch].prepare (mostLookahead + 1);
        }
        dryDelay.assign (channels, {});
        inputDelay.assign (channels, {});
        deltaDelay.assign (channels, {});
        for (std::size_t ch = 0; ch < channels; ++ch)
        {
            dryDelay[ch].prepare (mostLatency);
            inputDelay[ch].prepare (mostLatency);
            deltaDelay[ch].prepare (mostLatency);
        }
        releaseLevel.assign (channels, 0.0);
        transientLevel.assign (channels, 0.0);
        overs.assign (channels, 0.0);
        gains.assign (static_cast<std::size_t> (maxBlock), 1.0);
        ceilingGains.assign (static_cast<std::size_t> (maxBlock), 1.0);
        inputSquares.assign (static_cast<std::size_t> (maxBlock), 0.0);
        residual.assign (static_cast<std::size_t> (maxBlock), 0.0);
        deltaInput.assign (channels, std::vector<double> (static_cast<std::size_t> (maxBlock)));
        shapedChannels.assign (channels, nullptr);
        hostChannels.assign (channels, nullptr);
        inputWeighting.assign (channels, {});
        outputWeighting.assign (channels, {});
        weighting = loudness::KWeighting (sampleRate);
        inputPower = outputPower = 0.0;
        outputStage.prepare (sampleRate, numChannels);
        deltaOutputStage.prepare (sampleRate, numChannels);
        deltaOutput.assign (channels, std::vector<float> (static_cast<std::size_t> (maxBlock)));
        deltaOutputChannels.assign (channels, nullptr);
        catchStage.prepare (sampleRate, numChannels);
        catchStage.setOn (true, true);
        reduction = {};
        stagePeaks.assign (static_cast<std::size_t> (maxBlock), 0.0);
        meter.prepare (meterDelaySamples (largest, true));

        const double glide = glideTimeConstantSeconds * sampleRate;
        mix.configure (glide, arrivalTolerance);
        gain.configure (glide, arrivalTolerance);
        ceilingDb.configure (glide, arrivalTolerance);
        unityShare.configure (glide, arrivalTolerance);
        deltaShare.configure (glide, arrivalTolerance);
        unityDb.configure (glide * 4.0, arrivalTolerance);
        unityDb.reset (0.0);
        powerPole = std::exp (-1.0 / (unitySeconds * sampleRate));

        settings = initial;
        layout = {};
        set (initial, true);
        startLayout();
    }

    // Takes settings: they glide, or with snap are in force at once. A change of Lookahead, Oversampling or True Peak
    // takes effect at the next block, starting the limiter afresh.
    void set (const TwoStageSettings& newSettings, bool snap)
    {
        settings = newSettings;
        glideTo (gain, decibelsToGain (std::clamp (settings.gainDb, 0.0, mostGainDb)), snap);
        glideTo (mix, std::clamp (settings.mix, 0.0, 1.0), snap);
        glideTo (unityShare, settings.unity ? 1.0 : 0.0, snap);
        glideTo (deltaShare, settings.delta ? 1.0 : 0.0, snap);
        const double ceiling = std::clamp (settings.ceilingDb, mostCeilingCutDb, 0.0);
        glideTo (ceilingDb, ceiling, snap);
        // High Quality needs its own headroom for peaks between detector phases, including after Output Gain.
        catchStage.setCeiling (ceiling, snap);
        for (auto& inflate : inflates)
            inflate.set (settings.inflateEffect, settings.inflateCurve, snap);
        for (auto& clipper : clippers)
            clipper.set (settings.clipDb, ceiling, snap);
        configureRelease();
    }

    const TwoStageSettings& getSettings() const { return settings; }

    // The latency in force now (after the next block, if the layout just changed).
    int latencySamples() const { return latencySamples (sampleRate, settings.oversampling, settings.lookaheadMs, settings.truePeak); }

    // Peak attenuation on the output timeline since the last take. The stage maxima are
    // diagnostics only. totalDb combines gains applied together on one channel.
    struct Reduction
    {
        double transientDb = 0.0, releaseDb = 0.0, catchDb = 0.0, totalDb = 0.0;
    };
    Reduction takeReduction()
    {
        const auto r = reduction;
        reduction = {};
        return r;
    }

    // The suite's Output section (OutputStage.h), carried just before the catch, so the Ceiling is the last word:
    // Output Gain, Output Pan and Phase Invert shape the limited audio, then the catch holds it under the Ceiling, so
    // not even +36 dB of Output Gain passes it. A plugin built on this limiter runs its Output section here, not after
    // process(). Delta goes through the same Output section, so Delta and the output still add up; Unity compares the
    // output with the input, so it takes back an Output Gain boost too (never a cut). Glides as OutputStage does; at
    // the identity, its start, it leaves the audio untouched, bit for bit.
    void setOutput (const OutputSettings& output, double extraGainDb, bool snap)
    {
        outputStage.setSettings (output, extraGainDb, snap);
        deltaOutputStage.setSettings (output, extraGainDb, snap);
    }

    // What Unity takes off now, in dB (0 or less), whether or not Unity is on.
    double unityOffsetDb() const { return unityDb.value(); }

    // Include the glide back to the programme so metering can exclude the whole transition.
    bool monitoring() const { return settings.unity || settings.delta || ! unityShare.isSettled() || ! deltaShare.isSettled(); }

    // Limits block in place. Never allocates.
    // Optional dry source before preprocessing (same dimensions as block).
    // Offline hosts can omit audition from the output without changing live
    // monitoring, its glides or the programme meter's hold state.
    void process (AudioBlock block, const float* const* dry = nullptr, bool allowMonitoring = true)
    {
        if (! (layout == currentLayout()))
            startLayout();
        const int count = std::min (block.numChannels, numChannels);
        for (int start = 0; start < block.numSamples; start += maxBlock)
        {
            const int n = std::min (maxBlock, block.numSamples - start);
            for (int ch = 0; ch < count; ++ch)
                hostChannels[static_cast<std::size_t> (ch)] = block.channels[ch] + start;
            processChunk (hostChannels.data(), count, n, dry, start, allowMonitoring);
        }
    }

private:
    // A delay of a fixed most length, read at a length that may be shorter.
    template <typename Value>
    class Ring
    {
    public:
        void prepare (int mostLength)
        {
            data.assign (static_cast<std::size_t> (std::max (mostLength, 0) + 1), Value {});
            clear (0);
        }
        void clear (int newLength)
        {
            std::fill (data.begin(), data.end(), Value {});
            length = std::min (newLength, static_cast<int> (data.size()) - 1);
            position = 0;
        }
        // Writes x and returns what was written length samples ago (x itself at length 0).
        Value push (Value x)
        {
            if (length == 0)
                return x;
            const Value out = data[static_cast<std::size_t> (position)];
            data[static_cast<std::size_t> (position)] = x;
            position = position + 1 == length ? 0 : position + 1;
            return out;
        }

    private:
        std::vector<Value> data;
        int length = 0, position = 0;
    };

    // The largest of the last window values, by a monotonic queue.
    class SlidingMax
    {
    public:
        void prepare (int mostWindow)
        {
            values.assign (static_cast<std::size_t> (std::max (mostWindow, 1)), 0.0);
            stamps.assign (values.size(), 0);
            clear (1);
        }
        void clear (int newWindow)
        {
            window = std::clamp (newWindow, 1, static_cast<int> (values.size()));
            front = count = 0;
            now = 0;
        }
        double push (double x)
        {
            // A level or rising input replaces the queue's only candidate.
            if (count == 1 && values[static_cast<std::size_t> (front)] <= x)
            {
                values[static_cast<std::size_t> (front)] = x;
                stamps[static_cast<std::size_t> (front)] = now++;
                return x;
            }
            const int size = static_cast<int> (values.size());
            while (count > 0 && values[static_cast<std::size_t> (back())] <= x)
                --count;
            const int slot = (front + count) % size;
            values[static_cast<std::size_t> (slot)] = x;
            stamps[static_cast<std::size_t> (slot)] = now;
            ++count;
            while (stamps[static_cast<std::size_t> (front)] <= now - window)
            {
                front = (front + 1) % size;
                --count;
            }
            ++now;
            return values[static_cast<std::size_t> (front)];
        }

    private:
        int back() const { return (front + count - 1) % static_cast<int> (values.size()); }
        std::vector<double> values;
        std::vector<long long> stamps;
        int window = 1, front = 0, count = 0;
        long long now = 0;
    };

    // The mean of the last window values, exactly 0 when they all are.
    class BoxAverage
    {
    public:
        void prepare (int mostWindow)
        {
            values.assign (static_cast<std::size_t> (std::max (mostWindow, 1)), 0.0);
            clear (1);
        }
        void clear (int newWindow)
        {
            window = std::clamp (newWindow, 1, static_cast<int> (values.size()));
            std::fill (values.begin(), values.end(), 0.0);
            sum = 0.0;
            nonzero = 0;
            position = 0;
        }
        double push (double x)
        {
            auto& slot = values[static_cast<std::size_t> (position)];
            sum += x - slot;
            nonzero += (x != 0.0 ? 1 : 0) - (slot != 0.0 ? 1 : 0);
            slot = x;
            position = position + 1 == window ? 0 : position + 1;
            if (nonzero == 0)
                sum = 0.0;
            return std::max (sum / window, 0.0);
        }

    private:
        std::vector<double> values;
        double sum = 0.0;
        int nonzero = 0, window = 1, position = 0;
    };

    struct Layout
    {
        Oversampling oversampling = Oversampling::x1;
        int lookahead = -1; // host samples
        bool truePeak = false;
        bool operator== (const Layout&) const = default;
    };

    Layout currentLayout() const
    {
        return { oversamplingInForce (settings.oversampling, sampleRate), lookaheadSamples (settings.lookaheadMs, sampleRate), settings.truePeak };
    }

    // The gains already include lookahead and the up-filter delay. Match the remaining
    // down-filter group delay, padding and catch reserve before pooling at the host rate.
    int meterDelaySamples (Oversampling os, bool truePeak) const
    {
        return oversampling::filterDelayOversampled (os) / 2 + oversampling::internalPaddingSamples (os)
               + (truePeak ? Limiter::reserveSamples (sampleRate) * factorOf (os) : 0);
    }

    // Starts the limiter afresh at the current layout.
    void startLayout()
    {
        layout = currentLayout();
        factor = factorOf (layout.oversampling);
        window = layout.lookahead * factor;
        detectorTail = 0;
        osRate = sampleRate * factor;
        marginGain = factor > 1 ? decibelsToGain (-oversampledMarginDb) : 1.0;
        const int direct = layout.lookahead + oversampling::pairDelaySamples (layout.oversampling);
        const int total = direct + (layout.truePeak ? Limiter::reserveSamples (sampleRate) : 0);
        meter.clear (meterDelaySamples (layout.oversampling, layout.truePeak));
        for (std::size_t ch = 0; ch < oversamplers.size(); ++ch)
        {
            oversamplers[ch].setOversampling (layout.oversampling);
            upDelay[ch].clear (window);
            shapedDelay[ch].clear (window);
            releaseDelay[ch].clear (window);
            held[ch].clear (window + 1);
            averaged[ch].clear (window + 1);
            inputDelay[ch].clear (direct);
            dryDelay[ch].clear (direct);
            deltaDelay[ch].clear (total - direct);
            releaseLevel[ch] = transientLevel[ch] = 0.0;
        }
        auto& clipper = clippers[static_cast<std::size_t> (layout.oversampling)];
        clipper.reset();
        autoRelease.prepare (osRate);
        set (settings, true); // the new rate's stages, in force at once
        runPosition = 0;
        configureRelease();
    }

    void configureRelease()
    {
        if (osRate <= 0.0)
            return;
        const auto pole = [this] (double ms) { return ms <= 0.0 ? 0.0 : std::exp (-1000.0 / (ms * osRate)); };
        attackPole = pole (std::clamp (settings.attackMs, 0.0, 10.0));
        releasePole = pole (std::clamp (settings.releaseMs, 1.0, 1000.0));
        transientPole = pole (settingsOf (settings.style).transientReleaseMs);
    }

    void processChunk (float* const* audio, int count, int n, const float* const* dry, int start, bool allowMonitoring)
    {
        auto& inflate = inflates[static_cast<std::size_t> (layout.oversampling)];
        auto& clipper = clippers[static_cast<std::size_t> (layout.oversampling)];
        const int osCount = n * factor;

        // Gain, at the host's rate, and the input's K-weighted power for Unity.
        for (int i = 0; i < n; ++i)
        {
            const auto at = static_cast<std::size_t> (i);
            gains[at] = gain.isSettled() ? gain.value() : gain.next();
            ceilingGains[at] = ceilingDb.isSettled() && i > 0 ? ceilingGains[at - 1] : decibelsToGain (ceilingDb.isSettled() ? ceilingDb.value() : ceilingDb.next());
            double squares = 0.0;
            for (int ch = 0; ch < count; ++ch)
            {
                const double k = inputWeighting[static_cast<std::size_t> (ch)].process (weighting, static_cast<double> (audio[ch][i]));
                squares += k * k;
            }
            inputSquares[at] = squares;
        }

        // Up, then Inflate and Clip on a copy.
        for (int ch = 0; ch < count; ++ch)
        {
            const auto c = static_cast<std::size_t> (ch);
            for (int i = 0; i < n; ++i)
                host[c][static_cast<std::size_t> (i)] = static_cast<double> (audio[ch][i]) * gains[static_cast<std::size_t> (i)];
            oversamplers[c].up (host[c].data(), n, up[c].data());
            std::copy (up[c].begin(), up[c].begin() + osCount, shaped[c].begin());
            shapedChannels[c] = shaped[c].data();
        }
        inflate.process (shapedChannels.data(), count, osCount);
        clipper.process (shapedChannels.data(), count, osCount);

        // The two stages, at the oversampled rate: each sample's residual, the limited sample less the one that went
        // in, both over the Lookahead, written back into up.
        const bool linkedStereo = count == 2 && settings.transientLink == 1.0 && settings.releaseLink == 1.0;
        std::fill_n (stagePeaks.begin(), n, 0.0);
        for (int i = 0; i < osCount; ++i)
        {
            const auto at = static_cast<std::size_t> (i);
            if (runPosition == 0)
                autoRelease.startRun (std::clamp (settings.releaseMs, 1.0, 1000.0), settings.autoRelease);
            runPosition = runPosition + 1 == runSamples ? 0 : runPosition + 1;
            const double ceilingGain = ceilingGains[static_cast<std::size_t> (i / factor)] * marginGain;
            double loudest = 0.0;
            if (linkedStereo)
            {
                // With both links at 100% only the louder channel sets the target.
                // Keep both histories advancing so later unlinking remains exact.
                const double level = std::max (std::abs (shaped[0][at]), std::abs (shaped[1][at]));
                loudest = level > ceilingGain ? gainToDecibels (level / ceilingGain) : 0.0;
                overs[0] = overs[1] = loudest;
            }
            else
            {
                for (int ch = 0; ch < count; ++ch)
                {
                    const double level = std::abs (shaped[static_cast<std::size_t> (ch)][at]);
                    const double over = level > ceilingGain ? gainToDecibels (level / ceilingGain) : 0.0;
                    overs[static_cast<std::size_t> (ch)] = over;
                    loudest = std::max (loudest, over);
                }
            }
            autoRelease.hear (loudest > 0.0);
            const double release = autoRelease.release (releasePole);
            double previousDb = 0.0, previousGain = 1.0;
            double fastPeak = 0.0, slowPeak = 0.0, bothPeak = 0.0;
            // Once both followers have rested for a full window every detector
            // history contains only zeros. Keep the audio and meters advancing.
            if (detectorTail == 0 && loudest == 0.0)
            {
                for (int ch = 0; ch < count; ++ch)
                {
                    const auto c = static_cast<std::size_t> (ch);
                    up[c][at] = shapedDelay[c].push (shaped[c][at]) - upDelay[c].push (up[c][at]);
                }
            }
            else
            {
                // A missing channel may still have reduction waiting in its delay.
                bool resting = count == numChannels && loudest == 0.0;
                for (int ch = 0; ch < count; ++ch)
                {
                    const auto c = static_cast<std::size_t> (ch);
                    // The release stage follows the level over the Ceiling.
                    const double aimRelease = settings.releaseLink * loudest + (1.0 - settings.releaseLink) * overs[c];
                    double& slow = releaseLevel[c];
                    slow = aimRelease + (aimRelease > slow ? attackPole : release) * (slow - aimRelease);
                    if (aimRelease == 0.0 && slow < restDb)
                        slow = 0.0;
                    // The transient stage takes what it leaves: held over the Lookahead, released, averaged over it.
                    const double aimTransient = settings.transientLink * loudest + (1.0 - settings.transientLink) * overs[c];
                    const double peak = held[c].push (std::max (aimTransient - slow, 0.0));
                    double& fast = transientLevel[c];
                    fast = peak >= fast ? peak : peak + transientPole * (fast - peak);
                    if (peak == 0.0 && fast < restDb)
                        fast = 0.0;
                    resting = resting && fast == 0.0 && slow == 0.0;
                    const double transientDb = averaged[c].push (fast);
                    const double releaseDb = releaseDelay[c].push (slow);
                    const double totalDb = transientDb + releaseDb;
                    fastPeak = std::max (fastPeak, transientDb);
                    slowPeak = std::max (slowPeak, releaseDb);
                    bothPeak = std::max (bothPeak, totalDb);
                    const double s = shapedDelay[c].push (shaped[c][at]);
                    const double u = upDelay[c].push (up[c][at]);
                    // Linked channels often have identical gain reduction. Keep each
                    // detector running for unlinking but reuse the exponential.
                    if (totalDb != previousDb)
                    {
                        previousGain = totalDb > 0.0 ? decibelsToGain (-totalDb) : 1.0;
                        previousDb = totalDb;
                    }
                    const double y = s * previousGain;
                    up[c][at] = y - u;
                }
                detectorTail = resting ? detectorTail - 1 : window + 1;
            }
            const auto delayed = meter.push ({ fastPeak, slowPeak, bothPeak });
            reduction.transientDb = std::max (reduction.transientDb, delayed.fast);
            reduction.releaseDb = std::max (reduction.releaseDb, delayed.slow);
            auto& peak = stagePeaks[static_cast<std::size_t> (i / factor)];
            peak = std::max (peak, delayed.both);
        }

        // Down: the residual onto the input after Gain, delayed the same, so with nothing to do it is the input.
        for (int ch = 0; ch < count; ++ch)
        {
            const auto c = static_cast<std::size_t> (ch);
            oversamplers[c].down (up[c].data(), n, residual.data());
            for (int i = 0; i < n; ++i)
            {
                const auto at = static_cast<std::size_t> (i);
                host[c][at] = inputDelay[c].push (host[c][at]);
                up[c][at] = residual[at];
            }
        }

        // Align dry with the main stages. Blend before Output and the final catch
        // so that even fully dry audio respects Ceiling. Delta compares against
        // the identical blend with no limiting, delayed by the catch alone.
        for (int i = 0; i < n; ++i)
        {
            const auto at = static_cast<std::size_t> (i);
            const double wet = mix.next();
            for (int ch = 0; ch < count; ++ch)
            {
                const auto c = static_cast<std::size_t> (ch);
                const double clean = dryDelay[c].push (dry ? dry[ch][start + i] : audio[ch][i]);
                const double base = (1.0 - wet) * clean;
                const double direct = host[c][at];
                deltaInput[c][at] = deltaDelay[c].push (base + wet * direct);
                audio[ch][i] = static_cast<float> (base + wet * (direct + up[c][at]));
            }
        }

        // The Output section, then the catch, so nothing passes the Ceiling. Delta's input takes the same Output
        // section, its own copy gliding in step, while either is away from the identity.
        if (! (outputStage.isAtIdentity() && deltaOutputStage.isAtIdentity()))
        {
            outputStage.process ({ audio, count, n });
            for (int ch = 0; ch < count; ++ch)
            {
                const auto c = static_cast<std::size_t> (ch);
                std::copy_n (deltaInput[c].begin(), n, deltaOutput[c].begin());
                deltaOutputChannels[c] = deltaOutput[c].data();
            }
            deltaOutputStage.process ({ deltaOutputChannels.data(), count, n });
            for (int ch = 0; ch < count; ++ch)
            {
                const auto c = static_cast<std::size_t> (ch);
                std::copy_n (deltaOutput[c].begin(), n, deltaInput[c].begin());
            }
        }

        // The catch applies one gain to all channels per host sample. Combine it
        // with that interval's two-stage peak before taking the maximum over time.
        std::size_t sample = 0;
        catchStage.process ({ audio, count, n }, layout.truePeak ? Limiter::Path::highQuality : Limiter::Path::zeroLatency,
                            [&] (double g) {
                                const double catchDb = g < 1.0 ? -gainToDecibels (g) : 0.0;
                                reduction.catchDb = std::max (reduction.catchDb, catchDb);
                                reduction.totalDb = std::max (reduction.totalDb, stagePeaks[sample++] + catchDb);
                            });

        // Unity and Delta.
        for (int i = 0; i < n; ++i)
        {
            const auto at = static_cast<std::size_t> (i);
            double outSquares = 0.0;
            for (int ch = 0; ch < count; ++ch)
            {
                const double k = outputWeighting[static_cast<std::size_t> (ch)].process (weighting, static_cast<double> (audio[ch][i]));
                outSquares += k * k;
            }
            inputPower = inputSquares[at] + powerPole * (inputPower - inputSquares[at]);
            outputPower = outSquares + powerPole * (outputPower - outSquares);
            constexpr double silent = 1.0e-12;
            // Unity only attenuates. The target is zero without a logarithm when the input is as loud or louder.
            unityDb.setTarget (inputPower > silent && inputPower < outputPower ? powerToDecibels (inputPower / outputPower) : 0.0);
            const double offset = unityDb.next();
            const double u = unityShare.isSettled() ? unityShare.value() : unityShare.next();
            const double d = deltaShare.isSettled() ? deltaShare.value() : deltaShare.next();
            if (! allowMonitoring || (u == 0.0 && d == 0.0))
                continue;
            const double monitor = u == 0.0 ? 1.0 : decibelsToGain (u * offset);
            for (int ch = 0; ch < count; ++ch)
            {
                const double y = static_cast<double> (audio[ch][i]);
                const double removed = deltaInput[static_cast<std::size_t> (ch)][at] - y;
                audio[ch][i] = static_cast<float> ((y + d * (removed - y)) * monitor);
            }
        }
    }

    double sampleRate = 48000.0, osRate = 0.0;
    int numChannels = 0, maxBlock = 1, factor = 1, window = 0, runPosition = 0;
    int detectorTail = 0;
    Oversampling largest = Oversampling::x1;
    Layout layout;
    TwoStageSettings settings;
    double marginGain = 1.0;
    double attackPole = 0.0, releasePole = 0.0, transientPole = 0.0;

    std::vector<oversampling::Oversampler> oversamplers;
    std::array<saturation::Inflate, 4> inflates;
    std::array<saturation::Clipper, 4> clippers;
    std::vector<std::vector<double>> up, shaped, host;
    std::vector<double*> shapedChannels;
    std::vector<double> residual, inputSquares;
    std::vector<std::vector<double>> deltaInput;
    std::vector<Ring<double>> upDelay, shapedDelay, releaseDelay, inputDelay, dryDelay, deltaDelay;
    std::vector<SlidingMax> held;
    std::vector<BoxAverage> averaged;
    std::vector<double> releaseLevel, transientLevel, overs;
    std::vector<double> gains, ceilingGains;
    std::vector<float*> hostChannels;
    AutoRelease autoRelease;
    OutputStage outputStage, deltaOutputStage;
    std::vector<std::vector<float>> deltaOutput;
    std::vector<float*> deltaOutputChannels;
    Limiter catchStage;
    Reduction reduction;
    // All three peaks refer to one oversampled instant and travel the same delay.
    struct Peaks
    {
        double fast, slow, both;
    };
    Ring<Peaks> meter;
    std::vector<double> stagePeaks;

    Smoother gain, mix, ceilingDb, unityShare, deltaShare, unityDb;
    loudness::KWeighting weighting { 48000.0 };
    std::vector<loudness::KWeightingState> inputWeighting, outputWeighting;
    double inputPower = 0.0, outputPower = 0.0, powerPole = 0.0;
};

} // namespace plugkit::dynamics
