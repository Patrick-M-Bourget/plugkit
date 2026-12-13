#pragma once

// New in plugkit, for limiter1 (#214): a mastering limiter in two stages, built on plugkit's Oversampler, Inflate,
// Clipper, AutoRelease, the Limiter (as the true-peak catch) and the K-weighting of Loudness.h. In plugkit::dynamics.
//
// The chain, per block:
//
//   Gain → [oversampled: Inflate → Clip → two-stage gain over the Lookahead] → catch → Unity, Delta
//
// - Gain lifts the input (0 to +24 dB), gliding.
// - The audio goes up to the Oversampling's rate (Off plays at the host's), runs Inflate and Clip there, and is
//   limited there by two stages working in dB on each channel's level over the Ceiling:
//   - the release stage follows the level with Attack (0 to 10 ms) and Release (1 to 1000 ms, longer after sustained
//     limiting with Auto release), so it holds the slower level, linked across channels by Release link;
//   - the transient stage takes what the release stage leaves over the Ceiling, holds it over the Lookahead, falls with
//     the Style's own short release and is averaged over the Lookahead, linked by Transient link, so the gain is fully
//     down when a peak reaches the audio, which is delayed by the Lookahead. With Lookahead 0 it acts at the sample.
//   Their sum, in dB, is the gain: never less than the level's own over, so no oversampled sample passes the Ceiling.
// - Only what the stages and Inflate and Clip change goes back down, as a residual added to the input delayed by the
//   same amount, so with nothing over the Ceiling and Inflate and Clip off the output is the input, delayed, bit for
//   bit, at every Oversampling.
// - The catch is plugkit's Limiter at the host's rate: with True Peak on, its High Quality path aims the true peak at
//   the Ceiling over its 1 ms reserve (the main stages hold the oversampled samples; the catch holds what passes
//   between them and the filters' ringing); off, its Zero Latency path holds the sample peak with no delay.
// - Unity lowers what is heard by the loudness the limiter adds: a K-weighted power average of the input and of the
//   output over 3 s, their difference applied as a gain. Delta plays what the limiter takes away instead: the input,
//   after Gain and delayed, less the output. Both crossfade on and off.
//
// Latency = Lookahead (whole host samples) + the Oversampler's pair delay + the catch's reserve with True Peak on.
// With Lookahead 0, Oversampling Off and True Peak off it is 0. A change of Lookahead, Oversampling or True Peak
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
};

class TwoStageLimiter
{
public:
    static constexpr double mostLookaheadMs = 5.0;
    static constexpr double mostGainDb = 24.0;
    static constexpr double unitySeconds = 3.0;
    // Under this much Gain Reduction a stage counts as resting: exactly none.
    static constexpr double settledDb = Limiter::settledDb;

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
        inputDelay.assign (channels, {});
        deltaDelay.assign (channels, {});
        for (std::size_t ch = 0; ch < channels; ++ch)
        {
            inputDelay[ch].prepare (mostLatency);
            deltaDelay[ch].prepare (mostLatency);
        }
        releaseLevel.assign (channels, 0.0);
        transientLevel.assign (channels, 0.0);
        overs.assign (channels, 0.0);
        gains.assign (static_cast<std::size_t> (maxBlock), 1.0);
        hostChannels.assign (channels, nullptr);
        inputWeighting.assign (channels, {});
        outputWeighting.assign (channels, {});
        weighting = loudness::KWeighting (sampleRate);
        catchStage.prepare (sampleRate, numChannels);
        catchStage.setOn (true, true);

        const double glide = glideTimeConstantSeconds * sampleRate;
        gain.configure (glide, arrivalTolerance);
        unityShare.configure (glide, arrivalTolerance);
        deltaShare.configure (glide, arrivalTolerance);
        unityDb.configure (glide * 4.0, arrivalTolerance);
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
        glideTo (unityShare, settings.unity ? 1.0 : 0.0, snap);
        glideTo (deltaShare, settings.delta ? 1.0 : 0.0, snap);
        ceilingGain = decibelsToGain (std::min (settings.ceilingDb, 0.0));
        catchStage.setCeiling (std::min (settings.ceilingDb, 0.0) + (settings.truePeak ? Limiter::truePeakHeadroomDb : 0.0), snap);
        for (auto& inflate : inflates)
            inflate.set (settings.inflateEffect, settings.inflateCurve, snap);
        for (auto& clipper : clippers)
            clipper.set (settings.clipDb, std::min (settings.ceilingDb, 0.0), snap);
        configureRelease();
    }

    const TwoStageSettings& getSettings() const { return settings; }

    // The latency in force now (after the next block, if the layout just changed).
    int latencySamples() const { return latencySamples (sampleRate, settings.oversampling, settings.lookaheadMs, settings.truePeak); }

    // The most Gain Reduction of each stage, in dB, since the last take: the transient and release stages and the
    // catch.
    struct Reduction
    {
        double transientDb = 0.0, releaseDb = 0.0, catchDb = 0.0;
    };
    Reduction takeReduction()
    {
        const auto r = reduction;
        reduction = {};
        return r;
    }

    // What Unity takes off now, in dB (0 or less), whether or not Unity is on.
    double unityOffsetDb() const { return unityDb.value(); }

    // Limits block in place. Never allocates.
    void process (AudioBlock block)
    {
        if (! (layout == currentLayout()))
            startLayout();
        const int count = std::min (block.numChannels, numChannels);
        for (int start = 0; start < block.numSamples; start += maxBlock)
        {
            const int n = std::min (maxBlock, block.numSamples - start);
            for (int ch = 0; ch < count; ++ch)
                hostChannels[static_cast<std::size_t> (ch)] = block.channels[ch] + start;
            processChunk (hostChannels.data(), count, n);
        }
    }

private:
    // A delay of a fixed most length, read at a length that may be shorter.
    class Ring
    {
    public:
        void prepare (int mostLength)
        {
            data.assign (static_cast<std::size_t> (std::max (mostLength, 0) + 1), 0.0);
            clear (0);
        }
        void clear (int newLength)
        {
            std::fill (data.begin(), data.end(), 0.0);
            length = std::min (newLength, static_cast<int> (data.size()) - 1);
            position = 0;
        }
        // Writes x and returns what was written length samples ago (x itself at length 0).
        double push (double x)
        {
            if (length == 0)
                return x;
            const double out = data[static_cast<std::size_t> (position)];
            data[static_cast<std::size_t> (position)] = x;
            position = position + 1 == length ? 0 : position + 1;
            return out;
        }

    private:
        std::vector<double> data;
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

    // Starts the limiter afresh at the current layout.
    void startLayout()
    {
        layout = currentLayout();
        factor = factorOf (layout.oversampling);
        window = layout.lookahead * factor;
        osRate = sampleRate * factor;
        const int direct = layout.lookahead + oversampling::pairDelaySamples (layout.oversampling);
        const int total = direct + (layout.truePeak ? Limiter::reserveSamples (sampleRate) : 0);
        for (std::size_t ch = 0; ch < oversamplers.size(); ++ch)
        {
            oversamplers[ch].setOversampling (layout.oversampling);
            upDelay[ch].clear (window);
            shapedDelay[ch].clear (window);
            releaseDelay[ch].clear (window);
            held[ch].clear (window + 1);
            averaged[ch].clear (window + 1);
            inputDelay[ch].clear (direct);
            deltaDelay[ch].clear (total);
            releaseLevel[ch] = transientLevel[ch] = 0.0;
        }
        auto& clipper = clippers[static_cast<std::size_t> (layout.oversampling)];
        clipper.reset();
        set (settings, true); // the new rate's stages, in force at once
        autoRelease.prepare (osRate);
        runPosition = 0;
        configureRelease();
        catchStage.prepare (sampleRate, numChannels);
        catchStage.setOn (true, true);
        catchStage.setCeiling (std::min (settings.ceilingDb, 0.0) + (settings.truePeak ? Limiter::truePeakHeadroomDb : 0.0), true);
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

    void processChunk (float* const* audio, int count, int n)
    {
        // Gain, at the host's rate.
        for (int i = 0; i < n; ++i)
            gains[static_cast<std::size_t> (i)] = gain.isSettled() ? gain.value() : gain.next();
        auto& inflate = inflates[static_cast<std::size_t> (layout.oversampling)];
        auto& clipper = clippers[static_cast<std::size_t> (layout.oversampling)];
        const int osCount = n * factor;
        for (int ch = 0; ch < count; ++ch)
        {
            const auto c = static_cast<std::size_t> (ch);
            float* samples = audio[ch];
            auto& in = host[c];
            for (int i = 0; i < n; ++i)
            {
                const double x = static_cast<double> (samples[i]);
                inputPower += 0.0; // (summed below, over the channels)
                in[static_cast<std::size_t> (i)] = x * gains[static_cast<std::size_t> (i)];
                const double k = inputWeighting[c].process (weighting, x);
                inputSquares[static_cast<std::size_t> (i)] = (ch == 0 ? 0.0 : inputSquares[static_cast<std::size_t> (i)]) + k * k;
            }
            oversamplers[c].up (in.data(), n, up[c].data());
            std::copy (up[c].begin(), up[c].begin() + osCount, shaped[c].begin());
        }
        std::vector<double*>& shapedPointers = shapedChannels;
        for (int ch = 0; ch < count; ++ch)
            shapedPointers[static_cast<std::size_t> (ch)] = shaped[static_cast<std::size_t> (ch)].data();
        inflate.process (shapedPointers.data(), count, osCount);
        clipper.process (shapedPointers.data(), count, osCount);

        // The two stages, at the oversampled rate: each sample's residual written back into up.
        for (int i = 0; i < osCount; ++i)
        {
            if (runPosition == 0)
                autoRelease.startRun (std::clamp (settings.releaseMs, 1.0, 1000.0), settings.autoRelease);
            runPosition = runPosition + 1 == runSamples ? 0 : runPosition + 1;
            double loudest = 0.0;
            for (int ch = 0; ch < count; ++ch)
            {
                const double level = std::abs (shaped[static_cast<std::size_t> (ch)][static_cast<std::size_t> (i)]);
                const double over = level > ceilingGain ? gainToDecibels (level / ceilingGain) : 0.0;
                overs[static_cast<std::size_t> (ch)] = over;
                loudest = std::max (loudest, over);
            }
            autoRelease.hear (loudest > 0.0);
            const double release = autoRelease.release (releasePole);
            for (int ch = 0; ch < count; ++ch)
            {
                const auto c = static_cast<std::size_t> (ch);
                // The release stage.
                const double aim2 = settings.releaseLink * loudest + (1.0 - settings.releaseLink) * overs[c];
                double& level2 = releaseLevel[c];
                level2 = aim2 + (aim2 > level2 ? attackPole : release) * (level2 - aim2);
                if (level2 < settledDb)
                    level2 = 0.0;
                // The transient stage: what the release stage leaves over the Ceiling.
                const double aim1 = settings.transientLink * loudest + (1.0 - settings.transientLink) * overs[c];
                const double need = std::max (aim1 - level2, 0.0);
                const double peak = held[c].push (need);
                double& level1 = transientLevel[c];
                level1 = peak >= level1 ? peak : peak + transientPole * (level1 - peak);
                if (level1 < settledDb)
                    level1 = 0.0;
                const double transientDb = averaged[c].push (level1);
                const double releaseDb = releaseDelay[c].push (level2);
                const double totalDb = transientDb + releaseDb;
                reduction.transientDb = std::max (reduction.transientDb, transientDb);
                reduction.releaseDb = std::max (reduction.releaseDb, releaseDb);
                const double s = shapedDelay[c].push (shaped[c][static_cast<std::size_t> (i)]);
                const double u = upDelay[c].push (up[c][static_cast<std::size_t> (i)]);
                const double y = totalDb > 0.0 ? s * decibelsToGain (-totalDb) : s;
                up[c][static_cast<std::size_t> (i)] = y - u;
            }
        }

        // Back down: the residual onto the input, delayed the same.
        for (int ch = 0; ch < count; ++ch)
        {
            const auto c = static_cast<std::size_t> (ch);
            oversamplers[c].down (up[c].data(), n, host[c].data() == nullptr ? nullptr : residual.data());
            float* samples = audio[ch];
            for (int i = 0; i < n; ++i)
            {
                const double x = static_cast<double> (samples[i]) * gains[static_cast<std::size_t> (i)];
                const double direct = inputDelay[c].push (x);
                const double r = residual[static_cast<std::size_t> (i)];
                samples[i] = static_cast<float> (r == 0.0 ? direct : direct + r);
                deltaInput[c][static_cast<std::size_t> (i)] = deltaDelay[c].push (x);
            }
        }

        // The catch.
        double lowest = 1.0;
        catchStage.process ({ audio, count, n }, layout.truePeak ? Limiter::Path::highQuality : Limiter::Path::zeroLatency,
                            [&lowest] (double g) { lowest = std::min (lowest, g); });
        reduction.catchDb = std::max (reduction.catchDb, lowest < 1.0 ? -gainToDecibels (lowest) : 0.0);

        // Unity and Delta.
        for (int i = 0; i < n; ++i)
        {
            double outSquares = 0.0;
            for (int ch = 0; ch < count; ++ch)
            {
                const double k = outputWeighting[static_cast<std::size_t> (ch)].process (weighting, static_cast<double> (audio[ch][i]));
                outSquares += k * k;
            }
            inputPower = inputSquares[static_cast<std::size_t> (i)] + powerPole * (inputPower - inputSquares[static_cast<std::size_t> (i)]);
            outputPower = outSquares + powerPole * (outputPower - outSquares);
            const double offset = inputPower > 1.0e-12 && outputPower > 1.0e-12 ? std::min (0.0, powerToDecibels (inputPower / outputPower)) : 0.0;
            unityDb.setTarget (offset);
            const double offsetNow = unityDb.next();
            const double u = unityShare.isSettled() ? unityShare.value() : unityShare.next();
            const double d = deltaShare.isSettled() ? deltaShare.value() : deltaShare.next();
            if (u == 0.0 && d == 0.0)
                continue;
            const double monitor = u == 0.0 ? 1.0 : decibelsToGain (u * offsetNow);
            for (int ch = 0; ch < count; ++ch)
            {
                const double y = static_cast<double> (audio[ch][i]);
                const double removed = deltaInput[static_cast<std::size_t> (ch)][static_cast<std::size_t> (i)] - y;
                audio[ch][i] = static_cast<float> ((y + d * (removed - y)) * monitor);
            }
        }
    }

    double sampleRate = 48000.0, osRate = 0.0;
    int numChannels = 0, maxBlock = 1, factor = 1, window = 0, runPosition = 0;
    Oversampling largest = Oversampling::x1;
    Layout layout;
    TwoStageSettings settings;
    double ceilingGain = 1.0;
    double attackPole = 0.0, releasePole = 0.0, transientPole = 0.0;

    std::vector<oversampling::Oversampler> oversamplers;
    std::array<saturation::Inflate, 4> inflates;
    std::array<saturation::Clipper, 4> clippers;
    std::vector<std::vector<double>> up, shaped, host;
    std::vector<double*> shapedChannels;
    std::vector<double> residual, inputSquares;
    std::vector<std::vector<double>> deltaInput;
    std::vector<Ring> upDelay, shapedDelay, releaseDelay, inputDelay, deltaDelay;
    std::vector<SlidingMax> held;
    std::vector<BoxAverage> averaged;
    std::vector<double> releaseLevel, transientLevel, overs;
    std::vector<double> gains;
    std::vector<float*> hostChannels;
    AutoRelease autoRelease;
    Limiter catchStage;
    Reduction reduction;

    Smoother gain, unityShare, deltaShare, unityDb;
    loudness::KWeighting weighting { 48000.0 };
    std::vector<loudness::KWeightingState> inputWeighting, outputWeighting;
    double inputPower = 0.0, outputPower = 0.0, powerPole = 0.0;
};

} // namespace plugkit::dynamics
