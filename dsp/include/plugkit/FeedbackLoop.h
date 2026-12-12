#pragma once

// New in plugkit: the feedback path of a delay, and of the effects built on one (a flanger with feedback, a tape echo,
// pitch feedback later).
//
// - LoopStage: what one channel's echo goes through on its way back into the line: a low cut and a high cut (one-pole,
//   OnePole.h), plugkit's soft-clip saturation with ADAA on its residual (Saturation.h), a DC blocker, and a soft
//   limit that keeps a loop with feedback above 100% bounded. Every part can be switched off, and with all of them off
//   the stage passes its input bit for bit.
// - FeedbackMatrix: how each channel's echo feeds back, to itself and to the other channel, for Straight, Cross-feed
//   and Ping-pong routing.
// - FeedbackLoop: a DelayLine read before it is written, a LoopStage on each channel, the matrix, and the input routed
//   in, on Left and Right or on Mid and Side (Placement.h's encoding).
//
// The saturation runs at 1x inside the loop: OversampledSection's fixed delay would lengthen the shortest delay the
// loop can make. Nothing here allocates once prepared.

#include "plugkit/DelayLine.h"
#include "plugkit/OnePole.h"
#include "plugkit/Placement.h"
#include "plugkit/Saturation.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>

namespace plugkit
{

// One channel's stage in the loop, applied to each echo as it is read, before the feedback gain: the low cut, the
// high cut, saturation, the DC blocker and the soft limit, in that order.
class LoopStage
{
public:
    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        setLowCut (lowCutHz);
        setHighCut (highCutHz);
        dcCoefficients = onePole (DcBlocker::defaultCorner, sampleRate);
        reset();
    }

    void reset()
    {
        lowCutState.reset();
        highCutState.reset();
        dcState.reset();
        antiAliased = {};
    }

    // A one-pole high-pass at hz, so each echo loses more low end than the last; 0 switches it off (the default).
    void setLowCut (double hz)
    {
        lowCutHz = hz;
        if (hz > 0.0 && sampleRate > 0.0)
            lowCut = onePole (hz, sampleRate);
    }

    // A one-pole low-pass at hz, so each echo is darker than the last; 0 switches it off (the default).
    void setHighCut (double hz)
    {
        highCutHz = hz;
        if (hz > 0.0 && sampleRate > 0.0)
            highCut = onePole (hz, sampleRate);
    }

    // The drive into the soft clip, as a gain: the echo is driven, clipped and scaled back by 1 / drive, so a quiet
    // echo (under 1 / drive) passes unchanged and a loud one is rounded off. 0 switches saturation off (the default).
    void setDrive (double gain)
    {
        assert (gain >= 0.0);
        drive = gain;
    }

    // The DC blocker (a one-pole high-pass at 10 Hz), on by default: with saturation or feedback above 100%, a loop
    // could otherwise build up an offset.
    void setDcBlocker (bool on) { dcBlockerOn = on; }

    // The soft limit's ceiling, as a gain: an echo up to the ceiling passes unchanged, one above it is soft-clipped
    // toward twice the ceiling and never past it. 0 switches it off; 1 (0 dBFS) by default.
    void setCeiling (double gain)
    {
        assert (gain >= 0.0);
        ceiling = gain;
    }

    double getLowCut() const { return lowCutHz; }
    double getHighCut() const { return highCutHz; }
    double getDrive() const { return drive; }
    bool hasDcBlocker() const { return dcBlockerOn; }
    double getCeiling() const { return ceiling; }

    // The most the stage puts out, in magnitude, with the soft limit on: twice the ceiling.
    double outputBound() const { return 2.0 * ceiling; }

    float process (float echo)
    {
        double x = static_cast<double> (echo);
        if (lowCutHz > 0.0)
            x = lowCutState.highPass (lowCut, x);
        if (highCutHz > 0.0)
            x = highCutState.lowPass (highCut, x);
        if (drive > 0.0)
        {
            const double driven = drive * x;
            x = (driven + antiAliased.process (driven)) / drive;
        }
        if (dcBlockerOn)
            x = dcState.highPass (dcCoefficients, x);
        if (ceiling > 0.0)
            x = ceiling * saturation::shape (x / ceiling);
        return static_cast<float> (x);
    }

private:
    double sampleRate = 0.0;
    double lowCutHz = 0.0;
    double highCutHz = 0.0;
    double drive = 0.0;
    bool dcBlockerOn = true;
    double ceiling = 1.0;
    OnePoleCoefficients lowCut {};
    OnePoleCoefficients highCut {};
    OnePoleCoefficients dcCoefficients {};
    OnePoleState lowCutState;
    OnePoleState highCutState;
    OnePoleState dcState;
    saturation::AntiAliased antiAliased;
};

// How the echoes of a stereo loop feed back.
// - straight: each channel's echo back into the same channel.
// - crossFeed: each channel's echo into the other, so echoes alternate sides; the input goes in on its own channel.
// - pingPong: as crossFeed, with the input summed to mono, (Left + Right) / 2, and fed into Left alone, so the first
//   echo is on the left and each one after it on the other side.
enum class FeedbackRouting
{
    straight,
    crossFeed,
    pingPong,
};

// A 2x2 feedback matrix, symmetric: each channel's echo times same into its own channel, plus the other channel's
// echo times other.
struct FeedbackMatrix
{
    double same = 0.0;
    double other = 0.0;

    void apply (double left, double right, double& toLeft, double& toRight) const
    {
        toLeft = same * left + other * right;
        toRight = same * right + other * left;
    }
};

// The matrix for routing at feedback (1 is 100%: each echo as loud as the last).
inline FeedbackMatrix feedbackMatrix (FeedbackRouting routing, double feedback)
{
    if (routing == FeedbackRouting::straight)
        return { feedback, 0.0 };
    return { 0.0, feedback };
}

// Which two channels the loop runs on: Left and Right, or Mid and Side (Placement.h's encodeMid and encodeSide on the
// way in, decodeLeft and decodeRight on the way out), so the Mid and the Side can each take a delay and a stage of
// their own.
enum class LoopChannels
{
    leftRight,
    midSide,
};

// A feedback delay on one or two channels: each sample, every channel is read at its own delay, the read goes through
// its LoopStage and the feedback matrix, and the input plus the fed-back echo is written. The read is the wet output,
// echoes only (its first echo a delay after the input); the caller mixes it with the dry signal (DryWet.h).
//
// The delay is read before it is written, so a delay of N samples puts the echoes exactly N samples apart; it runs
// from shortestDelay (interpolation) + 1 to the line's length (DelayLine::read()).
class FeedbackLoop
{
public:
    static constexpr int maxChannels = 2;

    // Allocates the line: call off the audio thread.
    void prepare (int numChannels, double maxDelaySeconds, double sampleRate)
    {
        assert (numChannels >= 1 && numChannels <= maxChannels);
        channels = numChannels;
        line.prepare (numChannels, maxDelaySeconds, sampleRate);
        for (auto& stage : stages)
            stage.prepare (sampleRate);
        reset();
    }

    // Clears the line and the stages' filters. Allocates nothing.
    void reset()
    {
        line.clear();
        for (auto& stage : stages)
            stage.reset();
    }

    int getNumChannels() const { return channels; }
    int getLength() const { return line.getLength(); }

    // The feedback, as a gain: 1 is 100%. Above 1, each echo is louder than the last until the soft limit holds it.
    void setFeedback (double gain) { feedback = gain; }
    double getFeedback() const { return feedback; }

    void setRouting (FeedbackRouting newRouting) { routing = newRouting; }
    FeedbackRouting getRouting() const { return routing; }

    // Mid and Side on a stereo loop; on mono the one channel is the whole signal either way. Ping-pong always bounces
    // between Left and Right. Change it between notes, or with the line cleared: what is in the line stays encoded as
    // it was written.
    void setChannels (LoopChannels newChannels) { loopChannels = newChannels; }
    LoopChannels getChannels() const { return loopChannels; }

    LoopStage& stage (int channel)
    {
        assert (channel >= 0 && channel < channels);
        return stages[static_cast<std::size_t> (channel)];
    }

    // One sample: in[ch] for each channel in, out[ch] the echoes out, the loop's channel ch read at delays[ch]
    // (channel 0 is Left or Mid, 1 is Right or Side).
    void processSample (const float* in, float* out, const double* delays, Interpolation interpolation)
    {
        const bool midSide = channels == 2 && loopChannels == LoopChannels::midSide && routing != FeedbackRouting::pingPong;

        std::array<float, maxChannels> echoes {};
        std::array<double, maxChannels> staged {};
        for (int ch = 0; ch < channels; ++ch)
        {
            const auto i = static_cast<std::size_t> (ch);
            echoes[i] = line.read (ch, delays[i], interpolation);
            staged[i] = static_cast<double> (stages[i].process (echoes[i]));
        }

        if (channels == 1)
        {
            line.write (0, static_cast<float> (static_cast<double> (in[0]) + feedback * staged[0]));
            line.advance();
            out[0] = echoes[0];
            return;
        }

        double back0 = 0.0;
        double back1 = 0.0;
        feedbackMatrix (routing, feedback).apply (staged[0], staged[1], back0, back1);

        float in0 = in[0];
        float in1 = in[1];
        if (routing == FeedbackRouting::pingPong)
        {
            in0 = 0.5f * (in[0] + in[1]);
            in1 = 0.0f;
        }
        else if (midSide)
        {
            in0 = encodeMid (in[0], in[1]);
            in1 = encodeSide (in[0], in[1]);
        }

        line.write (0, static_cast<float> (static_cast<double> (in0) + back0));
        line.write (1, static_cast<float> (static_cast<double> (in1) + back1));
        line.advance();

        if (midSide)
        {
            out[0] = decodeLeft (echoes[0], echoes[1]);
            out[1] = decodeRight (echoes[0], echoes[1]);
        }
        else
        {
            out[0] = echoes[0];
            out[1] = echoes[1];
        }
    }

    // As above, with one delay for every channel.
    void processSample (const float* in, float* out, double delay, Interpolation interpolation)
    {
        const std::array<double, maxChannels> delays { delay, delay };
        processSample (in, out, delays.data(), interpolation);
    }

    // A block, in place, at one delay for every channel.
    void process (AudioBlock block, double delay, Interpolation interpolation)
    {
        assert (block.numChannels == channels);
        std::array<float, maxChannels> in {};
        std::array<float, maxChannels> out {};
        for (int n = 0; n < block.numSamples; ++n)
        {
            for (int ch = 0; ch < channels; ++ch)
                in[static_cast<std::size_t> (ch)] = block.channels[ch][n];
            processSample (in.data(), out.data(), delay, interpolation);
            for (int ch = 0; ch < channels; ++ch)
                block.channels[ch][n] = out[static_cast<std::size_t> (ch)];
        }
    }

    // The most an echo can be, in magnitude, with every stage's soft limit on, for input no louder than maxInput:
    // what is written is the input plus the fed-back stage outputs, each at most twice its ceiling. That holds for a
    // whole-sample, linear or allpass read; a Lagrange or Hermite read between samples can overshoot what is in the
    // line by up to a quarter.
    double outputBound (double maxInput) const
    {
        double stageBound = 0.0;
        for (int ch = 0; ch < channels; ++ch)
            stageBound = std::max (stageBound, stages[static_cast<std::size_t> (ch)].outputBound());
        const double echo = maxInput + std::abs (feedback) * stageBound;
        // Mid and Side decode to Mid + Side: up to twice an echo.
        return loopChannels == LoopChannels::midSide && channels == 2 ? 2.0 * echo : echo;
    }

private:
    int channels = 1;
    double feedback = 0.0;
    FeedbackRouting routing = FeedbackRouting::straight;
    LoopChannels loopChannels = LoopChannels::leftRight;
    DelayLine line;
    std::array<LoopStage, maxChannels> stages;
};

} // namespace plugkit
