#pragma once

// New in plugkit, lifted from comp1's engine/src/DelayLine.h (comp1 at 754016a), on plugkit's AudioBlock, with
// fractional reads added: a fixed delay between whole samples, and a delay that moves a sample at a time, for a
// chorus, a flanger or a delay whose time glides; a delay of its own on each channel; and reads before a sample is
// written, any number a sample, for a loop that feeds its output back in.
//
// A delay line of a length fixed at prepare(), on every channel at once. It allocates only in prepare(), so
// process(), read(), write() and advance() are safe on the audio thread. A read at a whole number of samples is the
// sample written that many samples earlier, bit for bit; one between two samples is interpolated: linearly, by
// third-order Lagrange or cubic Hermite, or through a first-order allpass.
//
// Two ways to use it:
// - Write, then read (process()): each sample goes in and the one delay samples earlier comes out, so a delay of 0
//   passes the input through. A plain delay, a chorus, a lookahead.
// - Read, then write (read(), write (channel, sample), advance()): a sample at a time, read the line before writing,
//   any number of times (multi-tap), work out what goes in (the input plus what was read, filtered), write it on each
//   channel, then advance. A delay of N reads the sample written N samples earlier, so a loop of N samples puts its
//   echoes exactly N samples apart. A feedback delay, a comb, a flanger with feedback.

#include "plugkit/AudioBlock.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <vector>

namespace plugkit
{

// How a read between two samples is worked out.
// - linear: from the two around it.
// - lagrange: a cubic through the four around it, one later and two earlier, so its error falls far faster with
//   frequency.
// - hermite: a cubic Hermite (Catmull-Rom) spline through the same four: smoother than Lagrange between samples (its
//   slope is continuous from one pair of samples to the next), though less exact at high frequencies.
// - allpass: a first-order allpass (Thiran) after a whole-sample read, its fraction kept between 0.5 and 1.5 samples:
//   flat in level at every frequency, so a loop through it neither dulls nor rings, but it keeps state, so it suits a
//   delay that is fixed or moves slowly (a comb tuned to a pitch), not a chorus's sweep. Each read of it keeps an
//   AllpassState.
// The shortest delay each takes, written then read (process()): linear 0, lagrange and hermite 1 (the sample after
// the one wanted has to have arrived), allpass 0.5. Read before writing (read()), each takes one sample more.
enum class Interpolation
{
    linear,
    lagrange,
    hermite,
    allpass
};

// What an allpass read keeps from one sample to the next: its last output. One for each channel of each read.
struct AllpassState
{
    double output = 0.0;

    void reset() { output = 0.0; }
};

// The shortest delay a read takes, in samples, written then read; one more read before writing.
constexpr double shortestDelay (Interpolation interpolation)
{
    switch (interpolation)
    {
        case Interpolation::linear: return 0.0;
        case Interpolation::lagrange:
        case Interpolation::hermite: return 1.0;
        case Interpolation::allpass: return 0.5;
    }
    return 0.0;
}

// The whole samples a delay line needs for seconds at sampleRate: seconds * sampleRate, rounded up, so a delay of
// seconds fits. A product a rounding error over a whole number (0.1 s at 48 kHz) counts as that number.
inline int delaySamplesFor (double seconds, double sampleRate)
{
    const double samples = std::max (seconds * sampleRate, 0.0);
    return static_cast<int> (std::ceil (samples - 1.0e-9 * std::max (samples, 1.0)));
}

class DelayLine
{
public:
    // Allocates for numChannels channels delaying by up to length samples, and fills them with silence.
    void prepare (int numChannels, int newLength)
    {
        length = std::max (newLength, 0);
        // Slots enough for a sample written to be read back length samples later, and for a read between samples at
        // the length to reach the two before it.
        size = length + historySlots;
        buffers.assign (static_cast<std::size_t> (std::max (numChannels, 0)), std::vector<float> (static_cast<std::size_t> (size)));
        allpassStates.assign (buffers.size(), {});
        position = 0;
    }

    // As above, for delays of up to maxDelaySeconds at sampleRate (delaySamplesFor). A plugin calls it from its own
    // prepare(), with the host's rate, so the line holds the longest delay at every rate.
    void prepare (int numChannels, double maxDelaySeconds, double sampleRate)
    {
        prepare (numChannels, delaySamplesFor (maxDelaySeconds, sampleRate));
    }

    // Fills the line with silence again, keeping its length: safe on the audio thread, as it allocates nothing.
    void clear()
    {
        for (auto& buffer : buffers)
            std::fill (buffer.begin(), buffer.end(), 0.0f);
        for (auto& state : allpassStates)
            state.reset();
        position = 0;
    }

    int getNumChannels() const { return static_cast<int> (buffers.size()); }

    int getLength() const { return length; }

    // Delays block in place by the full length.
    void process (AudioBlock block) { process ({ block.channels, block.numChannels, block.numSamples }, block, length); }

    // Feeds in's samples in, and writes to out the samples delay earlier, delay from 0 to the length; 0 passes in
    // through as it is. in and out may be the same block, and hold the same channels and samples, at most the
    // prepared channels.
    void process (ConstAudioBlock in, AudioBlock out, int delay)
    {
        assertFits (in, out);
        assert (delay >= 0 && delay <= length);
        for (int ch = 0; ch < in.numChannels; ++ch)
        {
            float* buffer = buffers[static_cast<std::size_t> (ch)].data();
            int write = position;
            int read = wrap (write - delay);
            for (int i = 0; i < in.numSamples; ++i)
            {
                buffer[write] = in.channels[ch][i];
                out.channels[ch][i] = buffer[read];
                write = write + 1 == size ? 0 : write + 1;
                read = read + 1 == size ? 0 : read + 1;
            }
        }
        advance (in.numSamples);
    }

    // As above, delay samples earlier with delay between whole samples, from shortestDelay (interpolation) to the
    // length. At a whole number of samples linear, lagrange and hermite are the whole-sample read, bit for bit, and
    // allpass is too for finite audio.
    void process (ConstAudioBlock in, AudioBlock out, double delay, Interpolation interpolation)
    {
        process (in, out, [delay] (int) { return delay; }, interpolation);
    }

    // As above, with each sample's own delay: delayAt (i) for the piece's sample i, called once a sample in order,
    // the same on every channel, within the range the interpolation takes. An allpass read keeps one AllpassState a
    // channel in the line, which prepare() resets.
    template <typename DelayAt>
        requires std::invocable<DelayAt&, int>
    void process (ConstAudioBlock in, AudioBlock out, DelayAt&& delayAt, Interpolation interpolation)
    {
        assertFits (in, out);
        int write = position;
        for (int i = 0; i < in.numSamples; ++i)
        {
            const double delay = static_cast<double> (delayAt (i));
            for (int ch = 0; ch < in.numChannels; ++ch)
                out.channels[ch][i] = writeThenRead (ch, write, in.channels[ch][i], delay, interpolation);
            write = write + 1 == size ? 0 : write + 1;
        }
        advance (in.numSamples);
    }

    // As above, with a delay of its own on each channel: delayAt (channel, i) for the piece's sample i, called once a
    // channel a sample, in order, so the left and the right of a stereo delay can differ.
    template <typename DelayAt>
        requires std::invocable<DelayAt&, int, int>
    void process (ConstAudioBlock in, AudioBlock out, DelayAt&& delayAt, Interpolation interpolation)
    {
        assertFits (in, out);
        int write = position;
        for (int i = 0; i < in.numSamples; ++i)
        {
            for (int ch = 0; ch < in.numChannels; ++ch)
                out.channels[ch][i] = writeThenRead (ch, write, in.channels[ch][i], static_cast<double> (delayAt (ch, i)), interpolation);
            write = write + 1 == size ? 0 : write + 1;
        }
        advance (in.numSamples);
    }

    // Reads channel before this sample is written: the sample written delay samples earlier, delay from
    // shortestDelay (interpolation) + 1 to the length; 1 is the sample written last. Any number of reads a sample, at
    // any delays; not allpass, which keeps state (the overload below).
    float read (int channel, double delay, Interpolation interpolation) const
    {
        assert (interpolation != Interpolation::allpass);
        assert (channel >= 0 && channel < getNumChannels());
        assert (delay >= shortestDelay (interpolation) + 1.0 && delay <= static_cast<double> (length));
        const double sinceNewest = delay - 1.0;
        const double whole = std::floor (sinceNewest);
        return interpolate (buffers[static_cast<std::size_t> (channel)].data(), newest(), static_cast<int> (whole), sinceNewest - whole, interpolation);
    }

    // Whole-sample tap, read before writing. Delay 1 is the most recent sample.
    float readWhole (int channel, int delay) const
    {
        assert (channel >= 0 && channel < getNumChannels());
        assert (delay >= 1 && delay <= length);
        return buffers[static_cast<std::size_t> (channel)][static_cast<std::size_t> (wrap (position - delay))];
    }

    // Through a first-order allpass, delay from 1.5 to the length, with state its own: one AllpassState for
    // each channel of each read, read every sample.
    float read (int channel, double delay, AllpassState& state) const
    {
        return readAllpass (channel, delay, state).output;
    }

    // A modulated reverb line uses the nearer whole sample to track energy.
    // Return it alongside the output to avoid looking up the same tap twice.
    struct AllpassRead
    {
        float output;
        float nearer;
    };

    AllpassRead readAllpass (int channel, double delay, AllpassState& state) const
    {
        assert (channel >= 0 && channel < getNumChannels());
        assert (delay >= shortestDelay (Interpolation::allpass) + 1.0 && delay <= static_cast<double> (length));
        return interpolateAllpass (buffers[static_cast<std::size_t> (channel)].data(), newest(), delay - 1.0, state);
    }

    // Writes channel's sample for this sample, after any reads. Every channel is written before advance().
    void write (int channel, float sample)
    {
        assert (channel >= 0 && channel < getNumChannels());
        buffers[static_cast<std::size_t> (channel)][static_cast<std::size_t> (position)] = sample;
    }

    // Moves on to the next sample, once every channel is written.
    void advance() { position = position + 1 == size ? 0 : position + 1; }

    // Feeds block's samples in without reading any out, so the line holds the latest audio when it is read again.
    void write (ConstAudioBlock block)
    {
        assert (block.numChannels <= static_cast<int> (buffers.size()));
        int offset = 0;
        while (offset < block.numSamples)
        {
            const int n = std::min (size - position, block.numSamples - offset);
            for (int ch = 0; ch < block.numChannels; ++ch)
                std::copy_n (block.channels[ch] + offset, n, buffers[static_cast<std::size_t> (ch)].data() + position);
            position += n;
            if (position == size)
                position = 0;
            offset += n;
        }
    }

private:
    // The length's slot, and the two a read between samples at the length reaches before it.
    static constexpr int historySlots = 3;

    void assertFits ([[maybe_unused]] ConstAudioBlock in, [[maybe_unused]] AudioBlock out) const
    {
        assert (in.numChannels <= static_cast<int> (buffers.size()) && in.numChannels == out.numChannels && in.numSamples == out.numSamples);
    }

    int wrap (int index) const { return index < 0 ? index + size : index; }

    // The slot of the sample written last.
    int newest() const { return wrap (position - 1); }

    // Writes sample at slot write on channel, and reads delay samples before it.
    float writeThenRead (int channel, int write, float sample, double delay, Interpolation interpolation)
    {
        assert (delay >= shortestDelay (interpolation) && delay <= static_cast<double> (length));
        float* buffer = buffers[static_cast<std::size_t> (channel)].data();
        buffer[write] = sample;
        if (interpolation == Interpolation::allpass)
            return interpolateAllpass (buffer, write, delay, allpassStates[static_cast<std::size_t> (channel)]).output;
        const double whole = std::floor (delay);
        return interpolate (buffer, write, static_cast<int> (whole), delay - whole, interpolation);
    }

    // The sample back + fraction samples before the one written at newestSlot.
    float interpolate (const float* buffer, int newestSlot, int back, double fraction, Interpolation interpolation) const
    {
        const float x0 = buffer[wrap (newestSlot - back)];
        if (fraction == 0.0)
            return x0;
        const double x1 = buffer[wrap (newestSlot - back - 1)];
        if (interpolation == Interpolation::linear)
            return static_cast<float> ((1.0 - fraction) * x0 + fraction * x1);
        // Through the samples at back - 1, back, back + 1 and back + 2, at fraction past back.
        const double xm1 = buffer[wrap (newestSlot - back + 1)];
        const double x2 = buffer[wrap (newestSlot - back - 2)];
        const double f = fraction;
        if (interpolation == Interpolation::hermite)
        {
            const double c1 = 0.5 * (x1 - xm1);
            const double c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
            const double c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
            return static_cast<float> (((c3 * f + c2) * f + c1) * f + x0);
        }
        const double weightM1 = -f * (f - 1.0) * (f - 2.0) / 6.0;
        const double weight0 = (f + 1.0) * (f - 1.0) * (f - 2.0) / 2.0;
        const double weight1 = -(f + 1.0) * f * (f - 2.0) / 2.0;
        const double weight2 = (f + 1.0) * f * (f - 1.0) / 6.0;
        return static_cast<float> (weightM1 * xm1 + weight0 * x0 + weight1 * x1 + weight2 * x2);
    }

    // The sample delay samples before the one written at newest, through a first-order allpass: a whole-sample read
    // at back, then the allpass's fraction of 0.5 to 1.5 samples, whose coefficient keeps its pole within 0.2 of 0.
    AllpassRead interpolateAllpass (const float* buffer, int newestSlot, double delay, AllpassState& state) const
    {
        const int back = static_cast<int> (std::floor (delay - 0.5));
        const double fraction = delay - back;
        const double coefficient = (1.0 - fraction) / (1.0 + fraction);
        const double nearer = buffer[wrap (newestSlot - back)];
        const double farther = buffer[wrap (newestSlot - back - 1)];
        // At a whole number of samples the coefficient is 0 and the read is the whole-sample one.
        state.output = coefficient == 0.0 ? farther : coefficient * (nearer - state.output) + farther;
        return { static_cast<float> (state.output), static_cast<float> (nearer) };
    }

    void advance (int samples) { position = (position + samples) % size; }

    int length = 0;
    int size = historySlots;                 // slots in each channel's ring
    std::vector<std::vector<float>> buffers; // per channel, a ring of size samples
    std::vector<AllpassState> allpassStates; // per channel, for process()'s allpass reads
    int position = 0;                        // where the next sample is written, the same on every channel
};

} // namespace plugkit
