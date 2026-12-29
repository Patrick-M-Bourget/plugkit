#pragma once

// New in plugkit, for reverb1's tank; nothing in eq1, comp1 or delay1 reverberates. Built on DelayLine and on
// OnePole's filters.
//
// The reverb tank: an 8-line feedback delay network. Each sample, every line is read before it is written; each read
// loses what its RT60 asks for (a gain, with a low and a high shelf for Low Decay and High Decay), goes through a high
// cut (reverb1's Tone), and the eight are mixed through a Householder matrix, y = x - (2/8) sum (x), which is
// orthogonal: it moves energy between the lines and neither adds nor takes any. The input goes into the lines (Left
// into the even ones, Right into the odd ones, with signs) and the output is two sums of the reads, with signs from two
// rows of a Hadamard matrix, so the left and the right are decorrelated.
//
// - Lengths: eight lengths spread geometrically between a shortest and a longest (seconds), scaled by a Size, each
//   rounded to a prime number of samples, all different, so no two lines share a period. They glide to a new length or
//   Size as a delay time does (DelayTime.h's defaultDelayGlideSeconds), bending what is in the lines rather than
//   clicking.
// - Decay: each line's gain a pass is 10^(-3 L / (fs RT60)) for its length of L samples, so the tail falls 60 dB in
//   RT60 seconds whatever the line. Low Decay and High Decay multiply the RT60 below the low crossover and above the
//   high one (250 Hz and 4 kHz by default): the line's gain is its mid gain plus, in parallel, a one-pole low-pass
//   (low crossover) times the low gain's difference and a one-pole high-pass (high crossover) times the high gain's.
//   With High Decay at most 1, the gain at every frequency is at most the largest of the three, so every setting
//   decays. The rates (1 / RT60) glide with plugkit's Smoother, and the gains interpolate between successive run targets.
// - Lossless: for Freeze and an Infinite Decay, the loss and the damping glide away: the rates to 0, where each
//   gain is exactly 1, and the high cut to nothing, so each pass returns exactly what went round and the tail holds.
//   What goes in is the plugin's to fade.
// - Modulation: each line's read wobbles by a depth (ms) along a slow sine of its own, to break up ringing. Every read
//   goes through DelayLine's first-order allpass read, flat in level, so a fractional or wobbling length doesn't dull
//   the tail, and a whole number of samples reads exactly. An allpass whose fraction keeps moving loses a little
//   energy each pass, though (a lossless tail would fade by about 1.5 dB in 30 s at 2 ms), so while the modulation
//   runs each read is matched in energy to the whole-sample reads it moves between, over a quarter of a second.
// - A stage in the feedback (for Shimmer's pitch shifter): process() takes a callable that is handed, every sample,
//   the left and the right of what feeds back (the mixed lines read through the output's two sums) and changes them in
//   place. A share of it, 0 to 1, replaces that much of those two sums in the lines with what the stage made. At share
//   0 the tank is bit for bit as with no stage; the stage is called every sample whatever the share, so it is warm
//   when the share rises.
//
// Everything is allocated in prepare(); process() and every setter are safe on the audio thread. No JUCE.

#include "plugkit/AudioBlock.h"
#include "plugkit/DelayLine.h"
#include "plugkit/DelayTime.h"
#include "plugkit/OnePole.h"
#include "plugkit/RunGrid.h"
#include "plugkit/Smoother.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <concepts>
#include <limits>
#include <numbers>

namespace plugkit
{

inline constexpr int reverbTankLines = 8;

// The defaults: a hall-sized spread of lengths at Size 1, a 2 s Decay, crossovers at 250 Hz and 4 kHz, and a slow
// modulation's rate (each line a little faster than the one before, by tankRateSpread a line).
inline constexpr double defaultTankShortestSeconds = 0.029;
inline constexpr double defaultTankLongestSeconds = 0.083;
inline constexpr double defaultTankDecaySeconds = 2.0;
inline constexpr double defaultTankLowCrossoverHz = 250.0;
inline constexpr double defaultTankHighCrossoverHz = 4000.0;
inline constexpr double defaultTankModulationHz = 0.6;
inline constexpr double tankRateSpread = 0.11;
// The longest a line can be, at its Size, when prepare() is given none, and the deepest modulation.
inline constexpr double defaultMaxTankLineSeconds = 0.4;
inline constexpr double maxTankModulationMs = 4.0;
// The range of the Decay multipliers. High Decay stops at 1, which keeps every frequency's gain at most the largest
// band's.
inline constexpr double minTankLowMultiplier = 0.1, maxTankLowMultiplier = 4.0;
inline constexpr double minTankHighMultiplier = 0.05, maxTankHighMultiplier = 1.0;

// Whether n is prime, by trial division.
constexpr bool isPrime (long n)
{
    if (n < 2)
        return false;
    for (long d = 2; d * d <= n; ++d)
        if (n % d == 0)
            return false;
    return true;
}

// The first prime at or above n.
constexpr long primeAtOrAbove (long n)
{
    n = std::max (n, 2L);
    while (! isPrime (n))
        ++n;
    return n;
}

class ReverbTank
{
public:
    static constexpr int maxChannels = 2;

    // Before the first block, and whenever the sample rate or the channel count changes: allocates lines of up to
    // maxLineSeconds (each line's length at its Size, plus the deepest modulation), fills them with silence, and puts
    // every setting where it is at once.
    void prepare (double newSampleRate, int newNumChannels, double maxLineSeconds = defaultMaxTankLineSeconds)
    {
        assert (newSampleRate > 0.0 && newNumChannels >= 1 && newNumChannels <= maxChannels && maxLineSeconds > 0.0);
        sampleRate = newSampleRate;
        numChannels = std::clamp (newNumChannels, 1, maxChannels);
        const double modulationSamples = maxTankModulationMs * sampleRate / 1000.0;
        lines.prepare (reverbTankLines, delaySamplesFor (maxLineSeconds, sampleRate) + static_cast<int> (std::ceil (modulationSamples)) + 2);
        longestLength = static_cast<double> (lines.getLength()) - modulationSamples - 2.0;

        for (auto* glide : { &midRate, &lowRate, &highRate, &highCutShare, &share })
            glide->configure (glideTimeConstantSeconds * sampleRate, 1.0e-12);
        highCutHzLog.configure (glideTimeConstantSeconds * sampleRate, 1.0e-9);
        depth.configure (defaultDelayGlideSeconds * sampleRate, 1.0e-9);
        for (auto& length : lengths)
            length.configure (defaultDelayGlideSeconds * sampleRate, 1.0e-6);
        lowCoefficients = onePole (lowCrossoverHz, sampleRate);
        highCoefficients = onePole (highCrossoverHz, sampleRate);
        energyCoefficient = 1.0 - std::exp (-1.0 / (energyMatchSeconds * sampleRate));
        updateRates();
        updateLengthTargets();
        snap();
        reset();
    }

    // Silences the lines and the filters and restarts the modulation, keeping the settings.
    void reset()
    {
        lines.clear();
        for (int i = 0; i < reverbTankLines; ++i)
        {
            const auto line = static_cast<std::size_t> (i);
            allpassStates[line].reset();
            wholeEnergy[line] = readEnergy[line] = 0.0;
            energyMatch[line] = 1.0;
            lowStates[line].reset();
            highStates[line].reset();
            highCutStates[line].reset();
            const double phase = 2.0 * std::numbers::pi * i / reverbTankLines;
            sines[line] = std::sin (phase);
            cosines[line] = std::cos (phase);
        }
        untilRun = 0;
    }

    // --- Decay -------------------------------------------------------------------------------------------------------

    // The RT60 in seconds, in the mid band: how long the tail takes to fall 60 dB. An infinite one loses nothing but
    // still damps (the shelves and the high cut); for a tail that holds, use setLossless().
    void setDecay (double rt60Seconds)
    {
        assert (rt60Seconds > 0.0);
        decaySeconds = std::max (rt60Seconds, 1.0e-3);
        updateRateTargets();
    }

    // Low Decay and High Decay: what the RT60 is multiplied by below the low crossover and above the high one. Low from
    // 0.1 to 4 (above 1 the bass rings longer), High from 0.05 to 1.
    void setDecayMultipliers (double low, double high)
    {
        lowMultiplier = std::clamp (low, minTankLowMultiplier, maxTankLowMultiplier);
        highMultiplier = std::clamp (high, minTankHighMultiplier, maxTankHighMultiplier);
        updateRateTargets();
    }

    // The low and the high crossovers, in Hz: where Low Decay and High Decay take over. They change at once, so set
    // them with the space, not while it plays.
    void setCrossovers (double lowHz, double highHz)
    {
        assert (lowHz > 0.0 && highHz > lowHz);
        lowCrossoverHz = lowHz;
        highCrossoverHz = highHz;
        lowCoefficients = onePole (lowCrossoverHz, sampleRate);
        highCoefficients = onePole (highCrossoverHz, sampleRate);
    }

    // reverb1's Tone: a one-pole low-pass at hz in every line, so each pass is darker than the last; 0 switches it off
    // (the default). Its corner glides on a log scale.
    void setHighCut (double hz)
    {
        highCutHz = std::max (hz, 0.0);
        updateHighCutTargets();
    }

    // Lossless: no loss and no damping, so the tail holds at its level (Freeze, or an Infinite Decay). Glides in and
    // out over plugkit's glide time.
    void setLossless (bool on)
    {
        lossless = on;
        updateRateTargets();
        updateHighCutTargets();
    }

    // --- Lengths and modulation --------------------------------------------------------------------------------------

    // The shortest and the longest line at Size 1, in seconds; the other six are spread geometrically between them.
    void setLengths (double shortestSeconds, double longestSeconds)
    {
        assert (shortestSeconds > 0.0 && longestSeconds >= shortestSeconds);
        shortest = std::max (shortestSeconds, 1.0e-3);
        longest = std::max (longestSeconds, shortest);
        updateLengthTargets();
    }

    // What every line's length is scaled by: 1 by default. A Size that would take the longest line past what
    // prepare() allocated stops there.
    void setSize (double newSize)
    {
        assert (newSize > 0.0);
        size = std::max (newSize, 0.01);
        updateLengthTargets();
    }

    // How far each line's read wobbles either way, in ms, up to maxTankModulationMs (0, the default, is off), and the
    // first line's rate in Hz; each later line runs tankRateSpread faster than the one before.
    void setModulation (double depthMs, double rateHz = defaultTankModulationHz)
    {
        depthMsTarget = std::clamp (depthMs, 0.0, maxTankModulationMs);
        depth.setTarget (depthMsTarget * sampleRate / 1000.0);
        modulationHz = std::max (rateHz, 0.0);
        updateRates();
    }

    // How much of what feeds back the stage passed to process() replaces, 0 to 1; glides.
    void setFeedbackShare (double newShare)
    {
        shareTarget = std::clamp (newShare, 0.0, 1.0);
        share.setTarget (shareTarget);
    }

    // While settled at zero the stage still receives every frame to maintain its history,
    // but its output is unused until the next share change.
    bool feedbackStageSilent() const { return share.isSettled() && share.value() == 0.0; }

    // Every setting where it was last set, at once: no glide. prepare() does this itself.
    void snap()
    {
        snapGains = true;
        gainsCurrent = false;
        midRate.reset (midRateTarget());
        lowRate.reset (midRateTarget() / lowMultiplier);
        highRate.reset (midRateTarget() / highMultiplier);
        highCutShare.reset (highCutShareTarget());
        highCutHzLog.reset (std::log (highCutCorner()));
        depth.reset (depthMsTarget * sampleRate / 1000.0);
        share.reset (shareTarget);
        for (std::size_t i = 0; i < reverbTankLines; ++i)
            lengths[i].reset (lengthTargets[i]);
        untilRun = 0;
    }

    // --- Readings, for a plugin's Tail and a visualizer ----------------------------------------------------------------

    double getDecay() const { return decaySeconds; }
    double lowDecaySeconds() const { return decaySeconds * lowMultiplier; }
    double highDecaySeconds() const { return decaySeconds * highMultiplier; }
    bool isLossless() const { return lossless; }
    double getSize() const { return size; }
    int getNumChannels() const { return numChannels; }
    // Line line's length at its target, in samples: a prime, different from every other line's.
    double lineSamples (int line) const { return lengthTargets[static_cast<std::size_t> (line)]; }

    // How long the tail rings after the input stops, in seconds: 1.2 times the longest band's RT60, plus the longest
    // line. Infinite while lossless.
    double tailSeconds() const
    {
        if (lossless)
            return std::numeric_limits<double>::infinity();
        return 1.2 * decaySeconds * std::max (1.0, lowMultiplier) + lengthTargets.back() / sampleRate;
    }

    // --- Processing --------------------------------------------------------------------------------------------------

    // What process() runs when it is given no stage: nothing.
    struct NoStage
    {
        void operator() (float&, float&) const {}
    };

    // Runs in through the tank into out, the same channels and samples (up to the prepared channels; in and out may
    // be the same block). A mono in feeds every line; a mono out is the left sum.
    void process (ConstAudioBlock in, AudioBlock out) { process (in, out, NoStage {}); }

    // As above with stage in the feedback: stage (left, right), every sample, changing the two in place.
    template <typename Stage>
        requires std::invocable<Stage&, float&, float&>
    void process (ConstAudioBlock in, AudioBlock out, Stage&& stage)
    {
        assert (in.numChannels >= 1 && in.numChannels <= numChannels && out.numChannels >= 1 && out.numChannels <= numChannels);
        assert (in.numSamples == out.numSamples);
        for (int n = 0; n < in.numSamples; ++n)
        {
            if (untilRun == 0)
                startRun();
            --untilRun;
            if (rampingGains)
            {
                if (untilRun == 0)
                {
                    gains = gainTargets; // Land exactly, including at unity for lossless feedback.
                    rampingGains = false;
                }
                else
                    for (std::size_t i = 0; i < reverbTankLines; ++i)
                    {
                        gains[i].mid += gainSteps[i].mid;
                        gains[i].low += gainSteps[i].low;
                        gains[i].high += gainSteps[i].high;
                    }
            }
            const double left = in.channels[0][n];
            const double right = in.numChannels > 1 ? in.channels[1][n] : left;
            double outLeft = 0.0, outRight = 0.0;
            step (left, right, outLeft, outRight, stage);
            out.channels[0][n] = static_cast<float> (outLeft);
            if (out.numChannels > 1)
                out.channels[1][n] = static_cast<float> (outRight);
        }
    }

private:
    // The signs of the output's two sums, rows of an 8x8 Hadamard matrix, and of the input into each line.
    static constexpr std::array<double, reverbTankLines> leftSigns { 1, -1, 1, -1, 1, -1, 1, -1 };
    static constexpr std::array<double, reverbTankLines> rightSigns { 1, 1, -1, -1, 1, 1, -1, -1 };
    static constexpr std::array<double, reverbTankLines> inputSigns { 1, 1, -1, 1, 1, -1, -1, -1 };
    // Each channel goes into four lines, each output sums eight: scaled so both keep the energy they carry.
    static constexpr double inputGain = 0.5;
    static constexpr double outputGain = 0.35355339059327373; // 1 / sqrt (8)

    template <typename Stage>
    void step (double left, double right, double& outLeft, double& outRight, Stage& stage)
    {
        const double wobble = depth.next();
        // Rotate the independent oscillators together before the delay reads.
        for (std::size_t i = 0; i < reverbTankLines; ++i)
        {
            // The line's sine, turned on by one sample's angle and pulled back onto the unit circle.
            const double sine = sines[i] * rotateCos[i] + cosines[i] * rotateSin[i];
            const double cosine = cosines[i] * rotateCos[i] - sines[i] * rotateSin[i];
            const double norm = 1.5 - 0.5 * (sine * sine + cosine * cosine);
            sines[i] = sine * norm;
            cosines[i] = cosine * norm;
        }

        std::array<double, reverbTankLines> x {};
        for (std::size_t i = 0; i < reverbTankLines; ++i)
        {
            const double length = gainsCurrent ? lengthTargets[i] : lengths[i].next();
            const double delay = std::clamp (length + wobble * sines[i], shortestRead, static_cast<double> (lines.getLength()));
            const double read = readBetween (i, delay);
            outLeft += leftSigns[i] * read;
            outRight += rightSigns[i] * read;

            // The loss: the mid gain, and in parallel the low and the high bands' differences from it.
            const double low = lowStates[i].lowPass (lowCoefficients, read);
            const double high = highStates[i].highPass (highCoefficients, read);
            double lost = gains[i].mid * read + (gains[i].low - gains[i].mid) * low + (gains[i].high - gains[i].mid) * high;
            if (highCutMix > 0.0)
                lost += highCutMix * (highCutStates[i].lowPass (highCutCoefficients, lost) - lost);
            x[i] = lost;
        }
        outLeft *= outputGain;
        outRight *= outputGain;

        double sum = 0.0;
        for (const double v : x)
            sum += v;
        const double householder = 2.0 / reverbTankLines * sum;
        for (auto& v : x)
            v -= householder;

        // What feeds back, through the output's two sums, for the stage.
        double backLeft = 0.0, backRight = 0.0;
        for (std::size_t i = 0; i < reverbTankLines; ++i)
        {
            backLeft += leftSigns[i] * x[i];
            backRight += rightSigns[i] * x[i];
        }
        backLeft *= outputGain;
        backRight *= outputGain;
        float stageLeft = static_cast<float> (backLeft), stageRight = static_cast<float> (backRight);
        stage (stageLeft, stageRight);
        const double s = share.next();
        if (s != 0.0)
        {
            const double moveLeft = s * (stageLeft - backLeft) * outputGain;
            const double moveRight = s * (stageRight - backRight) * outputGain;
            for (std::size_t i = 0; i < reverbTankLines; ++i)
                x[i] += leftSigns[i] * moveLeft + rightSigns[i] * moveRight;
        }

        for (std::size_t i = 0; i < reverbTankLines; ++i)
        {
            const double in = (i % 2 == 0 ? left : right) * inputGain * inputSigns[i];
            lines.write (static_cast<int> (i), static_cast<float> (x[i] + in));
        }
        lines.advance();
    }

    // Once a run: the rates and the high cut glide on a run, and each line's gains follow from them at its length.
    void startRun()
    {
        untilRun = runSamples;
        highCutShare.skip (runSamples);
        highCutHzLog.skip (runSamples);
        highCutMix = highCutShare.value();
        // The energy match runs while the reads move, and is exactly 1 once they stop.
        matching = depth.value() > 0.0 || ! depth.isSettled();
        for (std::size_t i = 0; i < reverbTankLines; ++i)
            energyMatch[i] = matching && readEnergy[i] > 0.0
                               ? std::clamp (std::sqrt (wholeEnergy[i] / readEnergy[i]), 1.0 - maxEnergyMatch, 1.0 + maxEnergyMatch)
                               : 1.0;
        if (highCutMix > 0.0)
            highCutCoefficients = onePole (std::exp (highCutHzLog.value()), sampleRate);

        // The 24 gains depend only on the gliding line lengths and decay rates.
        // Reuse them after all glides settle, until a new target or snap.
        if (gainsCurrent)
            return;
        midRate.skip (runSamples);
        lowRate.skip (runSamples);
        highRate.skip (runSamples);
        gainsCurrent = midRate.isSettled() && lowRate.isSettled() && highRate.isSettled()
                       && std::all_of (lengths.begin(), lengths.end(), [] (const auto& line) { return line.isSettled(); });
        for (std::size_t i = 0; i < reverbTankLines; ++i)
        {
            // -3 L / fs dB-decades a pass for each 1 / RT60: 10^(-3 L / (fs RT60)), exactly 1 at a rate of 0.
            const double perRate = -3.0 * lengths[i].value() / sampleRate;
            gainTargets[i] = { std::pow (10.0, perRate * midRate.value()), std::pow (10.0, perRate * lowRate.value()),
                               std::pow (10.0, perRate * highRate.value()) };
            // A gain held for a whole run adds sidebands at multiples of the update rate during a glide.
            // Keep the powers at run rate and spread the change over the samples that follow.
            gainSteps[i] = { (gainTargets[i].mid - gains[i].mid) / runSamples,
                             (gainTargets[i].low - gains[i].low) / runSamples,
                             (gainTargets[i].high - gains[i].high) / runSamples };
        }
        rampingGains = ! snapGains && gainTargets != gains;
        if (snapGains)
            gains = gainTargets;
        snapGains = false;
    }

    double midRateTarget() const { return lossless ? 0.0 : 1.0 / decaySeconds; }

    void updateRateTargets()
    {
        gainsCurrent = false;
        midRate.setTarget (midRateTarget());
        lowRate.setTarget (midRateTarget() / lowMultiplier);
        highRate.setTarget (midRateTarget() / highMultiplier);
    }

    double highCutShareTarget() const { return lossless || highCutHz <= 0.0 ? 0.0 : 1.0; }
    // The corner the high cut glides to: the one set, or, while it is off, the highest it takes, so it fades in from
    // there.
    double highCutCorner() const { return highCutHz > 0.0 ? highCutHz : highestCornerRatio * sampleRate; }

    void updateHighCutTargets()
    {
        highCutShare.setTarget (highCutShareTarget());
        highCutHzLog.setTarget (std::log (highCutCorner()));
    }

    void updateLengthTargets()
    {
        gainsCurrent = false;
        long previous = 0;
        for (std::size_t i = 0; i < reverbTankLines; ++i)
        {
            const double seconds = shortest * std::pow (longest / shortest, static_cast<double> (i) / (reverbTankLines - 1));
            // Below the longest by room for eight primes past the cap (the gap between primes stays under 128 at
            // any length a line takes), so the lines stay different where Size runs into it.
            const double wanted = std::min (seconds * size * sampleRate, longestLength - reverbTankLines * 128.0);
            previous = primeAtOrAbove (std::max (std::lround (wanted), previous + 1));
            lengthTargets[i] = std::min (static_cast<double> (previous), longestLength);
            lengths[i].setTarget (lengthTargets[i]);
        }
    }

    void updateRates()
    {
        for (std::size_t i = 0; i < reverbTankLines; ++i)
        {
            const double hz = modulationHz * (1.0 + tankRateSpread * static_cast<double> (i));
            const double angle = 2.0 * std::numbers::pi * hz / sampleRate;
            rotateCos[i] = std::cos (angle);
            rotateSin[i] = std::sin (angle);
        }
    }

    // Line i read before writing at delay samples (DelayLine::read's count), through DelayLine's allpass read. While
    // the modulation moves the reads, each is scaled by energyMatch[i], worked out once a run: the square root of the
    // whole-sample reads' energy over the allpass reads' (each an average over energyMatchSeconds), so the read puts
    // out the energy that went in.
    double readBetween (std::size_t i, double delay)
    {
        const auto tap = lines.readAllpass (static_cast<int> (i), delay, allpassStates[i]);
        const double read = tap.output;
        if (! matching)
            return read;
        // The sample the allpass read starts from: the whole-sample read half a sample to a sample and a half nearer.
        const double whole = tap.nearer;
        wholeEnergy[i] += energyCoefficient * (whole * whole - wholeEnergy[i]);
        readEnergy[i] += energyCoefficient * (read * read - readEnergy[i]);
        return energyMatch[i] * read;
    }

    // The energy match's averaging time, and the most it moves a read's gain either way: far more than the moving
    // allpass loses a pass, far too little to be heard as a change of level from one pass to the next.
    static constexpr double energyMatchSeconds = 0.25;
    static constexpr double maxEnergyMatch = 0.002;

    // The shortest read before writing that DelayLine's allpass read takes, with room to spare.
    static constexpr double shortestRead = 2.0;

    struct Gains
    {
        double mid = 1.0, low = 1.0, high = 1.0;

        bool operator== (const Gains&) const = default;
    };

    double sampleRate = 48000.0;
    int numChannels = 2;
    double longestLength = 0.0;

    double decaySeconds = defaultTankDecaySeconds;
    double lowMultiplier = 1.0, highMultiplier = 1.0;
    double lowCrossoverHz = defaultTankLowCrossoverHz, highCrossoverHz = defaultTankHighCrossoverHz;
    double highCutHz = 0.0;
    bool lossless = false;
    double shortest = defaultTankShortestSeconds, longest = defaultTankLongestSeconds, size = 1.0;
    double depthMsTarget = 0.0, modulationHz = defaultTankModulationHz;
    double shareTarget = 0.0;

    Smoother midRate, lowRate, highRate, highCutShare, highCutHzLog, depth, share;
    std::array<Smoother, reverbTankLines> lengths {};
    std::array<double, reverbTankLines> lengthTargets {};
    int untilRun = 0;
    std::array<Gains, reverbTankLines> gains {}, gainTargets {}, gainSteps {};
    bool snapGains = true, rampingGains = false;
    double highCutMix = 0.0;

    DelayLine lines;
    std::array<AllpassState, reverbTankLines> allpassStates {};
    bool matching = false;
    bool gainsCurrent = false;
    double energyCoefficient = 0.0;
    std::array<double, reverbTankLines> wholeEnergy {}, readEnergy {}, energyMatch {};
    OnePoleCoefficients lowCoefficients {}, highCoefficients {}, highCutCoefficients {};
    std::array<OnePoleState, reverbTankLines> lowStates {}, highStates {}, highCutStates {};
    std::array<double, reverbTankLines> sines {}, cosines {}, rotateCos {}, rotateSin {};
};

} // namespace plugkit
