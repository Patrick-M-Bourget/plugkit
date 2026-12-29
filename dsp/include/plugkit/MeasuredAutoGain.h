#pragma once

// New in plugkit, for the plugins whose change in level can't be read off a curve, as eq1's Auto Gain estimate is
// (eq1's engine/src/AutoGain.h, eq1 at 9f171ae): a reverb, a delay, a compressor. It measures instead, on plugkit's
// loudness K-weighting (Loudness.h), and the plugin hands its correction to the Output stage (OutputStage.h) as its
// extra gain, as eq1 hands its estimate.
//
// Auto Gain by measurement: how much louder or quieter the plugin's processing leaves the audio, from the loudness of
// its input and of its output, and the correction in dB that brings the output back to the input's loudness.
//
// - What is compared: the input before the plugin changes it (measureInput) with the same piece after its processing
//   but before its Output stage (measureOutput), so Output Gain stays a trim on top of the correction, as in eq1. Each
//   is K-weighted (BS.1770's two stages) and its mean square taken over its channels, so a mono input and the same
//   signal on both channels of a stereo output compare equal.
// - Steps: the two are compared every 100 ms (loudness::stepSeconds), a step's input mean square against the same
//   step's output mean square.
// - Gates: a step whose input is under -70 LUFS (BS.1770's absolute gate) is silence, and changes nothing, so the last
//   correction holds while the input is silent and while a tail rings on after it. A step more than 20 LU under the
//   input's recent loudness (a one-pole of the steps' loudness in LUFS with a 3 s time constant, which keeps following
//   the input under this gate) is the end of a fade, and isn't counted either, so a tail outlasting its source doesn't
//   pull the correction down; a lasting drop of more than 20 LU is counted again once that recent loudness follows it
//   down, after about 0.7 s for a 25 LU drop.
// - The window and the time constant: the correction aims at 10 log10 of the input's mean square over the output's,
//   each summed over the last 30 counted steps (windowSeconds, 3 s of counted audio: the EBU short-term window), and
//   glides there in dB with a one-pole of a 1 s time constant (glideSeconds), a step at a time. So after a change in
//   level it moves smoothly, without overshoot, and the same way up or down: within 1 dB of a 12 dB change about 5 s
//   later. Each step moves it about a tenth of the way to its aim (under 1 dB a step after a 12 dB change), which the
//   Output stage glides again.
// - The limit: the correction stays within +/-24 dB (limitDb), however much the processing takes away or adds.
//
// Before the first counted step the correction is what reset() set (0 dB at prepare()), and it glides away from there
// rather than jumping. Nothing allocates after prepare(): measureInput and measureOutput are realtime-safe.

#include "plugkit/AudioBlock.h"
#include "plugkit/Loudness.h"
#include "plugkit/Units.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace plugkit
{

class MeasuredAutoGain
{
public:
    // The correction never goes beyond +/- this many dB.
    static constexpr double limitDb = 24.0;
    // The counted audio the correction compares, and the time constant it glides with (both in counted steps' time),
    // and the time constant of the input's recent loudness, which the relative gate is set against.
    static constexpr double windowSeconds = 3.0;
    static constexpr double glideSeconds = 1.0;
    static constexpr double recentSeconds = 3.0;
    // A step's input under this loudness is silence: the correction holds.
    static constexpr double silenceLufs = loudness::absoluteGateLufs;
    // A step's input this far under the input's recent loudness isn't counted.
    static constexpr double relativeGateLu = -20.0;

    // For inputChannels channels in and outputChannels out (a reverb: 1 in, 2 out on a mono-to-stereo track) at
    // sampleRate. Allocates; then reset (0 dB).
    void prepare (double sampleRate, int inputChannels, int outputChannels)
    {
        weighting = loudness::KWeighting (sampleRate);
        stepSamples = std::max (1, static_cast<int> (std::lround (loudness::stepSeconds * sampleRate)));
        glideCoefficient = 1.0 - std::exp (-loudness::stepSeconds / glideSeconds);
        recentCoefficient = 1.0 - std::exp (-loudness::stepSeconds / recentSeconds);
        input.states.assign (static_cast<std::size_t> (std::max (inputChannels, 0)), {});
        output.states.assign (static_cast<std::size_t> (std::max (outputChannels, 0)), {});
        reset (0.0);
    }

    // Forgets what it measured, holding correctionDb (clamped to the limit) until the next counted step.
    void reset (double correctionDb)
    {
        for (auto* side : { &input, &output })
        {
            std::fill (side->states.begin(), side->states.end(), loudness::KWeightingState {});
            side->sum = 0.0;
            side->count = 0;
            side->steps = 0;
        }
        pendingCount = 0;
        correction = std::clamp (correctionDb, -limitDb, limitDb);
        windowCount = windowPosition = 0;
        recentSet = false;
    }

    // The piece the plugin is about to process, before it changes it. Call measureOutput with the same piece once it
    // has: the two are matched step by step, so each measureInput is followed by one measureOutput of the same length.
    void measureInput (ConstAudioBlock audio)
    {
        accumulate (input, audio, [this] (double meanSquare) { pushInputStep (meanSquare); });
    }

    // The same piece after the plugin's processing, before its Output stage.
    void measureOutput (ConstAudioBlock audio)
    {
        accumulate (output, audio, [this] (double meanSquare) { countStep (meanSquare); });
    }

    // The correction in dB to hand the Output stage as its extra gain while Auto Gain is on: within +/-limitDb.
    double correctionDb() const { return correction; }

private:
    struct Side
    {
        std::vector<loudness::KWeightingState> states;
        double sum = 0.0;      // the current step's squares, summed over its samples and channels
        int count = 0;         // samples in the current step so far
        std::int64_t steps = 0; // steps ended since reset
    };

    // A step of the input's, waiting for the output's same step.
    struct PendingStep
    {
        std::int64_t index;
        double meanSquare;
    };

    template <typename EndStep>
    void accumulate (Side& side, ConstAudioBlock audio, EndStep&& endStep)
    {
        const int measured = std::min (audio.numChannels, static_cast<int> (side.states.size()));
        for (int i = 0; i < audio.numSamples;)
        {
            const int n = std::min (audio.numSamples - i, stepSamples - side.count);
            const int end = i + n;
            if (measured == 2)
            {
                // Keep both filter histories local for a stereo run. Accumulate
                // left then right for each frame, just as in the general path.
                auto left = side.states[0], right = side.states[1];
                for (; i < end; ++i)
                {
                    const double l = left.process (weighting, audio.channels[0][i]);
                    const double r = right.process (weighting, audio.channels[1][i]);
                    side.sum += l * l;
                    side.sum += r * r;
                }
                side.states[0] = left;
                side.states[1] = right;
            }
            else
                for (; i < end; ++i)
                    for (int ch = 0; ch < measured; ++ch)
                    {
                        const double y = side.states[static_cast<std::size_t> (ch)].process (weighting, audio.channels[ch][i]);
                        side.sum += y * y;
                    }
            side.count += n;
            if (side.count == stepSamples)
            {
                endStep (measured > 0 ? side.sum / (static_cast<double> (stepSamples) * measured) : 0.0);
                side.sum = 0.0;
                side.count = 0;
                ++side.steps;
            }
        }
    }

    void pushInputStep (double meanSquare)
    {
        // Full only if the output fell more than a long host block behind: the oldest step is dropped, and its output
        // step counts nothing.
        if (pendingCount == static_cast<int> (pending.size()))
        {
            std::move (pending.begin() + 1, pending.end(), pending.begin());
            --pendingCount;
        }
        pending[static_cast<std::size_t> (pendingCount++)] = { input.steps, meanSquare };
    }

    // The output's step, against the input's same step.
    void countStep (double outputMeanSquare)
    {
        const std::int64_t index = output.steps;
        int taken = 0;
        while (taken < pendingCount && pending[static_cast<std::size_t> (taken)].index < index)
            ++taken; // steps whose output never came
        const bool found = taken < pendingCount && pending[static_cast<std::size_t> (taken)].index == index;
        const double inputMeanSquare = found ? pending[static_cast<std::size_t> (taken)].meanSquare : 0.0;
        if (found)
            ++taken;
        std::move (pending.begin() + taken, pending.begin() + pendingCount, pending.begin());
        pendingCount -= taken;
        if (found)
            compare (inputMeanSquare, outputMeanSquare);
    }

    void compare (double inputMeanSquare, double outputMeanSquare)
    {
        const double inputLufs = loudness::lufsOf (inputMeanSquare);
        if (! (inputLufs >= silenceLufs))
            return;
        const bool faded = recentSet && inputLufs < recentLufs + relativeGateLu;
        recentLufs = recentSet ? recentLufs + recentCoefficient * (inputLufs - recentLufs) : inputLufs;
        recentSet = true;
        if (faded)
            return;
        window[static_cast<std::size_t> (windowPosition)] = { inputMeanSquare, outputMeanSquare };
        windowPosition = (windowPosition + 1) % windowSteps;
        windowCount = std::min (windowCount + 1, windowSteps);
        double inputSum = 0.0, outputSum = 0.0;
        for (int step = 0; step < windowCount; ++step)
        {
            inputSum += window[static_cast<std::size_t> (step)].input;
            outputSum += window[static_cast<std::size_t> (step)].output;
        }
        const double aim = outputSum > 0.0 ? std::clamp (powerToDecibels (inputSum / outputSum), -limitDb, limitDb) : limitDb;
        correction += glideCoefficient * (aim - correction);
    }

    // The counted steps in the window, oldest overwritten first.
    static constexpr int windowSteps = static_cast<int> (windowSeconds / loudness::stepSeconds + 0.5);
    struct CountedStep
    {
        double input, output;
    };

    loudness::KWeighting weighting { 48000.0 };
    int stepSamples = 4800;
    double glideCoefficient = 0.0, recentCoefficient = 0.0;
    Side input, output;
    std::array<PendingStep, 32> pending {};
    int pendingCount = 0;
    std::array<CountedStep, windowSteps> window {};
    int windowCount = 0, windowPosition = 0;
    double correction = 0.0;
    bool recentSet = false;
    double recentLufs = 0.0;
};

} // namespace plugkit
