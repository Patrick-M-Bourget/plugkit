#pragma once

// New in plugkit: a first-order filter that can be moved every sample. Low-pass, high-pass and first-order allpass
// from one step, in the topology-preserving (zero-delay feedback) form: the analogue one-pole's integrator, discretised
// by the trapezoidal rule with its corner prewarped. Its response is the analogue prototype's with frequency warped by
// tan (pi f / fs), so it matches the prototype exactly at the corner, and its state is the integrator's own, which keeps
// it stable however fast the corner moves (a Biquad's state is not, so a Biquad swept every sample can blow up). And a
// DC blocker built on it.

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numbers>

namespace plugkit
{

// The highest corner, as a fraction of the sample rate: tan (pi f / fs) grows without bound at Nyquist, so a corner
// asked for above this sits here.
inline constexpr double highestCornerRatio = 0.4999;

// The prewarped integrator gain of a corner at frequency (Hz): tan (pi f / fs), with f clamped to [0, 0.4999 fs]. 0
// holds the filter where it is.
inline double prewarpedGain (double frequency, double sampleRate)
{
    assert (sampleRate > 0.0);
    const double ratio = std::clamp (frequency / sampleRate, 0.0, highestCornerRatio);
    return std::tan (std::numbers::pi * ratio);
}

// A one-pole's coefficient for one corner: the integrator gain g and the step's G = g / (1 + g), worked out once so a
// step needs no division. Worked out again every sample to sweep the corner.
struct OnePoleCoefficients
{
    double g = 0.0;
    double G = 0.0;
};

inline OnePoleCoefficients onePole (double frequency, double sampleRate)
{
    const double g = prewarpedGain (frequency, sampleRate);
    return { g, g / (1.0 + g) };
}

// The three outputs of one step. Prototypes, with p = s / wc: low-pass 1 / (1 + p), high-pass p / (1 + p), allpass
// (1 - p) / (1 + p) (unity gain, phase 0 at DC falling to -180 degrees, -90 at the corner).
struct OnePoleOutputs
{
    double lowPass = 0.0;
    double highPass = 0.0;
    double allPass = 0.0;
};

// One channel of a one-pole: the integrator's state.
struct OnePoleState
{
    double s = 0.0;

    void reset() { s = 0.0; }

    OnePoleOutputs step (const OnePoleCoefficients& c, double x)
    {
        const double v = c.G * (x - s);
        const double lowPass = v + s;
        s = lowPass + v;
        return { lowPass, x - lowPass, 2.0 * lowPass - x };
    }

    double lowPass (const OnePoleCoefficients& c, double x) { return step (c, x).lowPass; }
    double highPass (const OnePoleCoefficients& c, double x) { return step (c, x).highPass; }
    double allPass (const OnePoleCoefficients& c, double x) { return step (c, x).allPass; }
};

// Removes a DC offset and passes audio above its corner: a one-pole high-pass at 10 Hz by default. A step of DC falls
// by a factor of e every 1 / (2 pi corner) seconds (16 ms at 10 Hz), so it is under -120 dB in 0.25 s; 40 Hz loses
// 0.26 dB and 1 kHz under 0.001 dB.
class DcBlocker
{
public:
    static constexpr double defaultCorner = 10.0;

    void prepare (int numChannels, double sampleRate, double corner = defaultCorner)
    {
        assert (numChannels >= 0 && numChannels <= maxChannels);
        channels = numChannels;
        coefficients = onePole (corner, sampleRate);
        reset();
    }

    void reset()
    {
        for (auto& state : states)
            state.reset();
    }

    int getNumChannels() const { return channels; }

    float process (int channel, float sample)
    {
        assert (channel >= 0 && channel < channels);
        return static_cast<float> (states[static_cast<size_t> (channel)].highPass (coefficients, static_cast<double> (sample)));
    }

    // In place, numSamples of each channel.
    void process (float* const* audio, int numSamples)
    {
        for (int channel = 0; channel < channels; ++channel)
            for (int i = 0; i < numSamples; ++i)
                audio[channel][i] = process (channel, audio[channel][i]);
    }

    static constexpr int maxChannels = 8;

private:
    int channels = 0;
    OnePoleCoefficients coefficients;
    OnePoleState states[maxChannels];
};

} // namespace plugkit
