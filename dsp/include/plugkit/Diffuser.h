#pragma once

// Input diffusion in reverb1 and the feedback loop in delay1.
//
// The Diffuser: a chain of Schroeder allpass stages, each on a DelayLine read before it is written. A stage of delay M
// and coefficient g takes x to y = -g x + d, where d is what was written M samples earlier, and writes x + g y, so its
// response is (z^-M - g) / (1 - g z^-M): flat in level at every frequency, with each echo spread into a train that
// decays by g every M samples. A few stages of unrelated lengths in a row turn one echo into a dense wash, and leave
// the spectrum as it was.
//
// - Stereo (or mono): each channel's stages have lengths of their own, so the left and the right wash differently and
//   come out decorrelated.
// - Diffusion, 0 to 1, sets every stage's coefficient, g = 0.75 Diffusion, gliding with plugkit's Smoother. At 0 the
//   Diffuser passes its input through bit for bit; between 0 and any other Diffusion it crossfades (Crossfade.h)
//   between the input and the chain, which runs throughout so the crossfade starts from its current state.
// - The stages' lengths are a base length a stage on each channel, in ms, scaled by a Size, and glide to a new
//   length or Size as a delay time does (DelayTime.h's defaultDelayGlideSeconds), so a change bends rather than clicks.
// - Each stage's length can wobble with a slow sine of its own (a modulation depth in ms and a rate in Hz), to blur
//   the ringing of a fixed allpass. Off by default.
//
// Each read between samples goes through DelayLine's first-order allpass, which is flat in level, so neither a
// fractional length nor the modulation dulls the chain. Everything is allocated in prepare(); process() and every
// setter are safe on the audio thread.

#include "plugkit/AudioBlock.h"
#include "plugkit/Crossfade.h"
#include "plugkit/DelayLine.h"
#include "plugkit/DelayTime.h"
#include "plugkit/Smoother.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <numbers>

namespace plugkit
{

// The most stages a Diffuser runs, and how many when none is set.
inline constexpr int maxDiffuserStages = 8;
inline constexpr int defaultDiffuserStages = 4;
// The coefficient at Diffusion 1: past about 0.75 each stage rings audibly at its own length.
inline constexpr double maxDiffusionCoefficient = 0.75;
// The longest base length a stage takes, in ms, and the deepest modulation.
inline constexpr double maxDiffuserStageMs = 50.0;
inline constexpr double maxDiffuserModulationMs = 2.0;
// The largest Size a Diffuser allocates for when none is set (reverb1's Size runs from 0.5 to 2), and the smallest it
// takes.
inline constexpr double defaultMaxDiffuserSize = 2.0;
inline constexpr double minDiffuserSize = 0.1;
// The modulation's rate when none is set, in Hz: each stage runs a little faster than the one before (by
// diffuserRateSpread a stage), so their wobbles never line up.
inline constexpr double defaultDiffuserModulationHz = 0.5;
inline constexpr double diffuserRateSpread = 0.13;

// Each stage's base length on the left and the right, in ms, at Size 1. The first four are the input diffusers of
// Dattorro's plate (142, 107, 379 and 277 samples at 29.761 kHz); the rest, and the right channel's, are spread
// around them so no two share a common period.
inline constexpr std::array<double, maxDiffuserStages> defaultDiffuserLeftMs { 4.771, 3.595, 12.735, 9.307, 6.191, 2.833, 8.111, 5.373 };
inline constexpr std::array<double, maxDiffuserStages> defaultDiffuserRightMs { 5.209, 3.967, 11.927, 10.069, 5.711, 3.137, 7.489, 5.827 };

class Diffuser
{
public:
    static constexpr int maxChannels = 2;

    // Before the first block, and whenever the sample rate or the channel count changes: allocates the stages' lines
    // for Sizes up to maxSize, fills them with silence, and puts every setting where it is at once (no glide).
    void prepare (double newSampleRate, int newNumChannels, int newNumStages = defaultDiffuserStages, double newMaxSize = defaultMaxDiffuserSize)
    {
        assert (newSampleRate > 0.0 && newNumChannels >= 1 && newNumChannels <= maxChannels);
        assert (newNumStages >= 1 && newNumStages <= maxDiffuserStages && newMaxSize >= minDiffuserSize);
        sampleRate = newSampleRate;
        numChannels = std::clamp (newNumChannels, 1, maxChannels);
        numStages = std::clamp (newNumStages, 1, maxDiffuserStages);
        maxSize = std::max (newMaxSize, minDiffuserSize);
        size = std::clamp (size, minDiffuserSize, maxSize);

        const int lineLength = delaySamplesFor ((maxDiffuserStageMs * maxSize + maxDiffuserModulationMs) / 1000.0, sampleRate) + 2;
        for (int s = 0; s < numStages; ++s)
            lines[static_cast<std::size_t> (s)].prepare (numChannels, lineLength);

        coefficient.configure (glideTimeConstantSeconds * sampleRate, 1.0e-9);
        share.configure (glideTimeConstantSeconds * sampleRate, 1.0e-9);
        depth.configure (defaultDelayGlideSeconds * sampleRate, 1.0e-9);
        for (auto& stage : lengths)
            for (auto& length : stage)
                length.configure (defaultDelayGlideSeconds * sampleRate, 1.0e-6);
        updateRates();
        snap();
        reset();
    }

    // Silences the stages and restarts the modulation, keeping the settings.
    void reset()
    {
        for (int s = 0; s < numStages; ++s)
        {
            lines[static_cast<std::size_t> (s)].clear();
            for (auto& state : allpassStates[static_cast<std::size_t> (s)])
                state.reset();
            // Each stage's sine starts a part of a cycle on from the one before, so their wobbles start apart.
            const double phase = 2.0 * std::numbers::pi * s / maxDiffuserStages;
            sines[static_cast<std::size_t> (s)] = std::sin (phase);
            cosines[static_cast<std::size_t> (s)] = std::cos (phase);
        }
    }

    // Diffusion, 0 to 1: the share of each stage's echo fed back, as g = 0.75 Diffusion. 0 passes the input through.
    void setDiffusion (double amount)
    {
        diffusion = std::clamp (amount, 0.0, 1.0);
        coefficient.setTarget (maxDiffusionCoefficient * diffusion);
        share.setTarget (diffusion > 0.0 ? 1.0 : 0.0);
    }

    // What every stage's base length is scaled by: 1 by default, from minDiffuserSize to the maxSize prepared for.
    void setSize (double newSize)
    {
        size = std::clamp (newSize, minDiffuserSize, maxSize);
        updateLengthTargets();
    }

    // Stage stage's base length on the left and on the right, in ms at Size 1, up to maxDiffuserStageMs. A mono
    // Diffuser uses the left's.
    void setStageLengths (int stage, double leftMs, double rightMs)
    {
        assert (stage >= 0 && stage < maxDiffuserStages);
        baseMs[static_cast<std::size_t> (stage)] = { std::clamp (leftMs, 0.0, maxDiffuserStageMs), std::clamp (rightMs, 0.0, maxDiffuserStageMs) };
        updateLengthTargets();
    }

    // How far each stage's length wobbles either way, in ms (up to maxDiffuserModulationMs; 0, the default, is off),
    // and the first stage's rate in Hz; each later stage runs diffuserRateSpread faster than the one before.
    void setModulation (double depthMs, double rateHz = defaultDiffuserModulationHz)
    {
        depthTarget = std::clamp (depthMs, 0.0, maxDiffuserModulationMs);
        depth.setTarget (depthTarget * sampleRate / 1000.0);
        modulationHz = std::max (rateHz, 0.0);
        updateRates();
    }

    // Every setting where it was last set, at once: no glide. prepare() does this itself.
    void snap()
    {
        coefficient.reset (maxDiffusionCoefficient * diffusion);
        share.reset (diffusion > 0.0 ? 1.0 : 0.0);
        depth.reset (depthTarget * sampleRate / 1000.0);
        for (std::size_t s = 0; s < maxDiffuserStages; ++s)
            for (std::size_t ch = 0; ch < maxChannels; ++ch)
                lengths[s][ch].reset (lengthTarget (s, ch));
    }

    double getDiffusion() const { return diffusion; }
    double getSize() const { return size; }
    int getNumStages() const { return numStages; }
    int getNumChannels() const { return numChannels; }

    // How long the chain rings after its input stops at the current settings, in seconds: each stage's length, plus
    // the time its echoes take to fall by 60 dB at g, summed over the stages. 0 while the input passes through.
    double tailSeconds() const
    {
        const double g = maxDiffusionCoefficient * diffusion;
        if (g <= 0.0)
            return 0.0;
        double samples = 0.0;
        for (int s = 0; s < numStages; ++s)
        {
            double longest = 0.0;
            for (int ch = 0; ch < numChannels; ++ch)
                longest = std::max (longest, baseMs[static_cast<std::size_t> (s)][static_cast<std::size_t> (ch)]);
            const double stageSamples = longest * size * sampleRate / 1000.0;
            samples += stageSamples * (1.0 + 3.0 / -std::log10 (g));
        }
        return samples / sampleRate;
    }

    // A single frame in a feedback loop. A settled chain can write its result in
    // place. For a glide or dry pass, process() keeps the chain and fade advancing.
    void processFrame (float* frame, int channels)
    {
        assert (channels <= numChannels);
        if (share.isSettled() && share.value() == 1.0)
        {
            diffuseFrame (frame, channels);
            return;
        }
        float* samples[maxChannels] {};
        for (int ch = 0; ch < channels; ++ch)
            samples[ch] = frame + ch;
        process ({ samples, channels, 1 });
    }

    // Diffuses block in place: up to the prepared channels.
    void process (AudioBlock block)
    {
        assert (block.numChannels <= numChannels);
        for (int start = 0; start < block.numSamples; start += chunkSamples)
        {
            const int count = std::min (chunkSamples, block.numSamples - start);
            float* piece[maxChannels] {};
            for (int ch = 0; ch < block.numChannels; ++ch)
                piece[ch] = block.channels[ch] + start;
            for (int i = 0; i < count; ++i)
            {
                float frame[maxChannels] {};
                for (int ch = 0; ch < block.numChannels; ++ch)
                    frame[ch] = piece[ch][i];
                diffuseFrame (frame, block.numChannels);
                for (int ch = 0; ch < block.numChannels; ++ch)
                    diffused[static_cast<std::size_t> (ch)][static_cast<std::size_t> (i)] = frame[ch];
            }
            crossfade (share, { piece, block.numChannels, count },
                       [this] (int ch, int i) { return diffused[static_cast<std::size_t> (ch)][static_cast<std::size_t> (i)]; });
        }
    }

private:
    // The chain runs this many samples at a time into its own buffer, which the crossfade then reads.
    static constexpr int chunkSamples = 64;

    // One sample of every channel through the chain, in place.
    void diffuseFrame (float* frame, int channels)
    {
        const double g = coefficient.next();
        const double wobble = depth.next();
        // Rotate the independent oscillators together before the serial delay stages.
        for (int s = 0; s < numStages; ++s)
        {
            const auto stage = static_cast<std::size_t> (s);
            // The stage's sine, turned on by one sample's angle and pulled back onto the unit circle.
            const double sine = sines[stage] * rotateCos[stage] + cosines[stage] * rotateSin[stage];
            const double cosine = cosines[stage] * rotateCos[stage] - sines[stage] * rotateSin[stage];
            const double norm = 1.5 - 0.5 * (sine * sine + cosine * cosine);
            sines[stage] = sine * norm;
            cosines[stage] = cosine * norm;
        }
        for (int s = 0; s < numStages; ++s)
        {
            const auto stage = static_cast<std::size_t> (s);
            DelayLine& line = lines[stage];
            for (int ch = 0; ch < channels; ++ch)
            {
                // The left wobbles with the sine, the right a quarter of a cycle on, with the cosine.
                const double swing = ch == 0 ? sines[stage] : cosines[stage];
                const double delay = std::clamp (lengths[stage][static_cast<std::size_t> (ch)].next() + wobble * swing, shortestRead,
                                                 static_cast<double> (line.getLength()));
                const double x = frame[ch];
                const double d = line.read (ch, delay, allpassStates[stage][static_cast<std::size_t> (ch)]);
                const double y = -g * x + d;
                line.write (ch, static_cast<float> (x + g * y));
                frame[ch] = static_cast<float> (y);
            }
            // A mono block on a stereo Diffuser keeps the right's line moving with silence.
            for (int ch = channels; ch < numChannels; ++ch)
                line.write (ch, 0.0f);
            line.advance();
        }
    }

    // Stage s's length on channel ch, in samples, at the current Size.
    double lengthTarget (std::size_t s, std::size_t ch) const { return std::max (baseMs[s][ch] * size * sampleRate / 1000.0, shortestRead); }

    void updateLengthTargets()
    {
        for (std::size_t s = 0; s < maxDiffuserStages; ++s)
            for (std::size_t ch = 0; ch < maxChannels; ++ch)
                lengths[s][ch].setTarget (lengthTarget (s, ch));
    }

    void updateRates()
    {
        for (std::size_t s = 0; s < maxDiffuserStages; ++s)
        {
            const double hz = modulationHz * (1.0 + diffuserRateSpread * static_cast<double> (s));
            const double angle = 2.0 * std::numbers::pi * hz / sampleRate;
            rotateCos[s] = std::cos (angle);
            rotateSin[s] = std::sin (angle);
        }
    }

    // The shortest read DelayLine's allpass read takes before writing, with room for the wobble's rounding.
    static constexpr double shortestRead = 2.0;

    double sampleRate = 48000.0;
    int numChannels = 2;
    int numStages = defaultDiffuserStages;
    double maxSize = defaultMaxDiffuserSize;

    double diffusion = 0.0;
    double size = 1.0;
    double depthTarget = 0.0;
    double modulationHz = defaultDiffuserModulationHz;
    std::array<std::array<double, maxChannels>, maxDiffuserStages> baseMs = []
    {
        std::array<std::array<double, maxChannels>, maxDiffuserStages> ms {};
        for (std::size_t s = 0; s < maxDiffuserStages; ++s)
            ms[s] = { defaultDiffuserLeftMs[s], defaultDiffuserRightMs[s] };
        return ms;
    }();

    Smoother coefficient, share, depth;
    std::array<std::array<Smoother, maxChannels>, maxDiffuserStages> lengths {};
    std::array<DelayLine, maxDiffuserStages> lines {};
    std::array<std::array<AllpassState, maxChannels>, maxDiffuserStages> allpassStates {};
    std::array<double, maxDiffuserStages> sines {}, cosines {}, rotateCos {}, rotateSin {};
    std::array<std::array<float, chunkSamples>, maxChannels> diffused {};
};

} // namespace plugkit
