#pragma once

// New in plugkit, lifted from comp1's engine/src/DelayLine.h (comp1 at 754016a), on plugkit's AudioBlock, with
// fractional reads added: a fixed delay between whole samples, and a delay that moves a sample at a time, for a
// chorus, a flanger or a delay whose time glides.
//
// A delay line of a length fixed at prepare(), on every channel at once. It allocates only in prepare(), so
// process() and write() are safe on the audio thread. A read at a whole number of samples is the sample written that
// many samples earlier, bit for bit; one between two samples is interpolated, linearly or by third-order Lagrange.

#include "plugkit/AudioBlock.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <vector>

namespace plugkit
{

// How a read between two samples is worked out. linear: from the two around it, any delay from 0 to the length.
// lagrange: a cubic through the four around it, one later and two earlier, so its error falls far faster with
// frequency; it needs a delay of at least 1 sample, since the sample after the current one has not arrived.
enum class Interpolation
{
    linear,
    lagrange
};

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
        position = 0;
    }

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

    // As above, delay samples earlier with delay between whole samples: from 0 to the length for linear, from 1 for
    // lagrange. At a whole number of samples it is the same as the whole-sample read, bit for bit.
    void process (ConstAudioBlock in, AudioBlock out, double delay, Interpolation interpolation)
    {
        process (in, out, [delay] (int) { return delay; }, interpolation);
    }

    // As above, with each sample's own delay: delayAt (i) for the piece's sample i, called once a sample in order,
    // the same on every channel, within the range the interpolation takes.
    template <typename DelayAt>
        requires std::invocable<DelayAt&, int>
    void process (ConstAudioBlock in, AudioBlock out, DelayAt&& delayAt, Interpolation interpolation)
    {
        assertFits (in, out);
        int write = position;
        for (int i = 0; i < in.numSamples; ++i)
        {
            const double delay = static_cast<double> (delayAt (i));
            assert (delay >= (interpolation == Interpolation::lagrange ? 1.0 : 0.0) && delay <= static_cast<double> (length));
            const double whole = std::floor (delay);
            const int back = static_cast<int> (whole);
            const double fraction = delay - whole;
            for (int ch = 0; ch < in.numChannels; ++ch)
            {
                float* buffer = buffers[static_cast<std::size_t> (ch)].data();
                buffer[write] = in.channels[ch][i];
                out.channels[ch][i] = read (buffer, write, back, fraction, interpolation);
            }
            write = write + 1 == size ? 0 : write + 1;
        }
        advance (in.numSamples);
    }

    // Feeds block's samples in without reading any out, so the line holds the latest audio when it is read again.
    void write (ConstAudioBlock block)
    {
        assert (block.numChannels <= static_cast<int> (buffers.size()));
        for (int ch = 0; ch < block.numChannels; ++ch)
        {
            float* buffer = buffers[static_cast<std::size_t> (ch)].data();
            int write = position;
            for (int i = 0; i < block.numSamples; ++i)
            {
                buffer[write] = block.channels[ch][i];
                write = write + 1 == size ? 0 : write + 1;
            }
        }
        advance (block.numSamples);
    }

private:
    // The length's slot, and the two a read between samples at the length reaches before it.
    static constexpr int historySlots = 3;

    void assertFits ([[maybe_unused]] ConstAudioBlock in, [[maybe_unused]] AudioBlock out) const
    {
        assert (in.numChannels <= static_cast<int> (buffers.size()) && in.numChannels == out.numChannels && in.numSamples == out.numSamples);
    }

    int wrap (int index) const { return index < 0 ? index + size : index; }

    // The sample back + fraction samples before the one just written at newest.
    float read (const float* buffer, int newest, int back, double fraction, Interpolation interpolation) const
    {
        const float x0 = buffer[wrap (newest - back)];
        if (fraction == 0.0)
            return x0;
        const double x1 = buffer[wrap (newest - back - 1)];
        if (interpolation == Interpolation::linear)
            return static_cast<float> ((1.0 - fraction) * x0 + fraction * x1);
        // Lagrange through the samples at back - 1, back, back + 1 and back + 2, at fraction past back.
        const double xm1 = buffer[wrap (newest - back + 1)];
        const double x2 = buffer[wrap (newest - back - 2)];
        const double f = fraction;
        const double weightM1 = -f * (f - 1.0) * (f - 2.0) / 6.0;
        const double weight0 = (f + 1.0) * (f - 1.0) * (f - 2.0) / 2.0;
        const double weight1 = -(f + 1.0) * f * (f - 2.0) / 2.0;
        const double weight2 = (f + 1.0) * f * (f - 1.0) / 6.0;
        return static_cast<float> (weightM1 * xm1 + weight0 * x0 + weight1 * x1 + weight2 * x2);
    }

    void advance (int samples) { position = (position + samples) % size; }

    int length = 0;
    int size = historySlots;                 // slots in each channel's ring
    std::vector<std::vector<float>> buffers; // per channel, a ring of size samples
    int position = 0;                        // where the next sample is written, the same on every channel
};

} // namespace plugkit
