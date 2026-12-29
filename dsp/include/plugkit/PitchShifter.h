#pragma once

// New in plugkit: a pitch shifter for a wet signal, from -24 to +24 semitones, safe inside a feedback loop (a reverb
// tank's Shimmer, a delay's pitched repeats).
//
// Two read heads sweep a Delay Line at once. Each head's delay moves by 1 - ratio samples a sample, ratio being
// 2^(semitones / 12), so what it reads plays at ratio times its pitch; when a head reaches the end of its sweep (the
// window: 0.06 s by default) it wraps to the other end. The two heads sit half a window apart, and each is heard
// through a gain that is 0 where it wraps: 1 for most of its sweep, crossfading with the other head over a raised
// cosine (sin^2 against cos^2) for crossfadeShare of the window either side. The two gains always sum to 1, and a read
// between samples is linear, so every output sample is a weighted average of the input's samples: the shifter's gain
// never rises above 1, and a loop through it at 100% feedback never grows.
//
// Two heads crossfading read the input half a window apart, so on a steady tone they add with a phase between them
// that depends on the tone's frequency; out of phase, they cancel at the crossfade's middle. Crossfading over a short
// share of the window keeps a tone's level, over whole sweeps, within 1 dB of the input's at any frequency; a full
// raised-cosine window (a crossfade over the whole sweep) would let it fall by 3 dB.
//
// Semitones and the window glide to new values with plugkit's Smoother, so a change bends the pitch smoothly instead
// of jumping. Every channel shares the heads, so a stereo image stays put. The heads read 1 sample to a window behind
// the input: the shifter is for a wet path, whose dry signal goes around it; it adds no latency to a dry path, and a
// caller mixing it in at a share of 0 leaves the dry signal bit for bit.
//
// One sample of every channel at a time (processFrame), for a loop that runs a sample at a time, or a block at once
// (process). It allocates only in prepare().

#include "plugkit/AudioBlock.h"
#include "plugkit/DelayLine.h"
#include "plugkit/Smoother.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numbers>

namespace plugkit
{

class PitchShifter
{
public:
    static constexpr double lowestSemitones = -24.0, highestSemitones = 24.0;
    // The window: how far each head sweeps before it wraps, in seconds.
    static constexpr double shortestWindowSeconds = 0.02, longestWindowSeconds = 0.1, defaultWindowSeconds = 0.06;
    // The share of the window over which a head fades in, and again out: the two heads crossfade for twice this share
    // of each sweep, and one plays alone the rest.
    static constexpr double crossfadeShare = 0.15;

    // Allocates the line for numChannels channels and windows up to longestWindowSeconds at sampleRate, and clears it.
    // Semitones and the window jump to their settings.
    void prepare (double newSampleRate, int numChannels)
    {
        assert (newSampleRate > 0.0 && numChannels >= 1);
        sampleRate = newSampleRate;
        // The longest head delay, the window plus the 1 sample a read before writing takes, and a sample to spare.
        line.prepare (numChannels, delaySamplesFor (longestWindowSeconds, sampleRate) + 2);
        const double timeConstant = glideTimeConstantSeconds * sampleRate;
        ratio.configure (timeConstant, arrivalTolerance);
        window.configure (timeConstant, arrivalTolerance);
        snap();
        reset();
    }

    // From -24 to +24 semitones, gliding there.
    void setSemitones (double semitones)
    {
        targetRatio = std::exp2 (std::clamp (semitones, lowestSemitones, highestSemitones) / 12.0);
        ratio.setTarget (targetRatio);
    }

    // The window, from 0.02 to 0.1 seconds, gliding there. A longer window smears a sound's attacks more; a shorter
    // one roughens a low tone, whose cycles span more of it.
    void setWindowSeconds (double seconds)
    {
        windowSeconds = std::clamp (seconds, shortestWindowSeconds, longestWindowSeconds);
        window.setTarget (windowSeconds * sampleRate);
    }

    // Semitones and the window at their settings at once.
    void snap()
    {
        ratio.reset (targetRatio);
        window.reset (windowSeconds * sampleRate);
    }

    // Empties the line and puts the heads back at the start of their sweeps. Safe on the audio thread.
    void reset()
    {
        line.clear();
        phase = 0.0;
    }

    // The pitch ratio as it stands: 2 is an octave up.
    double currentRatio() const { return ratio.value(); }

    int getNumChannels() const { return line.getNumChannels(); }

    // Shifts one sample of each prepared channel, in place: frame holds getNumChannels() samples.
    void processFrame (float* frame)
    {
        const Heads heads = advanceHeads();
        for (int ch = 0; ch < line.getNumChannels(); ++ch)
        {
            const double first = line.read (ch, heads.delay[0], Interpolation::linear);
            const double second = line.read (ch, heads.delay[1], Interpolation::linear);
            line.write (ch, frame[ch]);
            frame[ch] = static_cast<float> (heads.gain * first + (1.0 - heads.gain) * second);
        }
        line.advance();
    }

    // Keeps the delay history and both head positions current while no shifted
    // output is needed. The next processFrame reads exactly as if it ran throughout.
    void pushFrame (const float* frame)
    {
        advancePhase();
        for (int ch = 0; ch < line.getNumChannels(); ++ch)
            line.write (ch, frame[ch]);
        line.advance();
    }

    // The most channels process() takes.
    static constexpr int maxFrameChannels = 8;

    // Shifts block in place, a sample at a time as processFrame does; it holds every prepared channel, at most
    // maxFrameChannels.
    void process (AudioBlock block)
    {
        assert (block.numChannels == line.getNumChannels() && block.numChannels <= maxFrameChannels);
        float frame[maxFrameChannels];
        for (int i = 0; i < block.numSamples; ++i)
        {
            for (int ch = 0; ch < block.numChannels; ++ch)
                frame[ch] = block.channels[ch][i];
            processFrame (frame);
            for (int ch = 0; ch < block.numChannels; ++ch)
                block.channels[ch][i] = frame[ch];
        }
    }

    // The gain of a head at position (0 to 1) along its sweep: 0 where it wraps, at 0 and 1; rising over a raised
    // cosine for crossfadeShare, 1 for half the sweep less that, falling over a raised cosine for crossfadeShare.
    // headGain (position) + headGain (position + 0.5, wrapped) is 1.
    static double headGain (double position)
    {
        // From the start of the rise, which sits so that the silence is centred on the wrap.
        double q = position - (0.25 - 0.5 * crossfadeShare);
        if (q < 0.0)
            q += 1.0;
        constexpr double quarterTurn = 0.5 * std::numbers::pi / crossfadeShare;
        if (q < crossfadeShare)
        {
            const double s = std::sin (quarterTurn * q);
            return s * s;
        }
        if (q < 0.5)
            return 1.0;
        if (q < 0.5 + crossfadeShare)
        {
            const double c = std::cos (quarterTurn * (q - 0.5));
            return c * c;
        }
        return 0.0;
    }

private:
    static constexpr double arrivalTolerance = 1.0e-9;

    struct Heads
    {
        double delay[2];
        double gain; // the first head's; the second's is 1 - gain
    };

    // Move the glides and the common sweep phase on a sample, returning the window in samples.
    double advancePhase()
    {
        const double r = ratio.next();
        const double w = window.next();
        phase += (1.0 - r) / w;
        phase -= std::floor (phase);
        return w;
    }

    Heads advanceHeads()
    {
        const double w = advancePhase();
        double other = phase + 0.5;
        if (other >= 1.0)
            other -= 1.0;
        // A read before writing reaches back 1 sample at the least.
        return { { 1.0 + phase * w, 1.0 + other * w }, headGain (phase) };
    }

    double sampleRate = 48000.0;
    double targetRatio = 1.0, windowSeconds = defaultWindowSeconds;
    Smoother ratio, window; // the pitch ratio, and the window in samples
    double phase = 0.0;     // the first head's position along its sweep, 0 to 1
    DelayLine line;
};

} // namespace plugkit
