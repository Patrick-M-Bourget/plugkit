#pragma once

// New in plugkit, lifted from eq1's engine/src/Output.h (eq1 at 9f171ae): its Output, as OutputStage, reading its own
// OutputSettings (Output Gain, Output Pan, Pan Mode and Phase Invert) where eq1's reads eq1::Settings, on plugkit's
// AudioBlock; eq1's PanMode, and its Output Gain and Output Pan ranges (eq1's parameterRanges), come with it. The
// extra gain is whatever Auto Gain the plugin has: eq1's estimate from its curve, or MeasuredAutoGain's measurement.
// Listed in eq1#231.
//
// The Output section's last stage, after everything else a plugin does: Output Gain (plus the plugin's Auto Gain),
// Output Pan in its Pan Mode and Phase Invert, folded into one 2x2 mix of the two channels, with the gain alone
// beside it for a piece of one channel. Each of the mix's four amounts, and the gain, glides with plugkit's Smoother, so any change is click-free, and once they have settled the rest of a block
// is mixed with them as constants, sample for sample the same. Settled at the identity (0 dB, centred, not inverted)
// the stage leaves the audio untouched, bit for bit, with no work. On mono, or a piece of fewer than two channels,
// only the gain and its polarity apply: Output Pan and Pan Mode have no effect.

#include "plugkit/AudioBlock.h"
#include "plugkit/Smoother.h"
#include "plugkit/Units.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace plugkit
{

// What Output Pan balances: Left against Right, or Mid against Side (left of centre keeps the Mid).
enum class PanMode
{
    LeftRight,
    MidSide,
};

// The Output section's ranges, in the units its host parameters show (OutputParameters.h). Output Gain's bottom is
// silence, -infinity in OutputSettings; Output Pan is -1 to 1 in OutputSettings.
namespace outputRanges
{
inline constexpr double gainLowDb = -80.0, gainHighDb = 36.0;
inline constexpr double panLowPercent = -100.0, panHighPercent = 100.0;
} // namespace outputRanges

// The Output stage's settings. Output Gain is in dB, -infinity (silence) to +36. Output Pan, -1 to 1, balances the two
// sides of its Pan Mode: the centre leaves both alone, and moving towards one side turns the other down, to silence at
// the end. Phase Invert flips the polarity of every channel.
struct OutputSettings
{
    double gainDb = 0.0;
    double pan = 0.0;
    PanMode panMode = PanMode::LeftRight;
    bool phaseInvert = false;

#if defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wfloat-equal" // exactly equal: settings that changed nothing are skipped
#endif
    bool operator== (const OutputSettings&) const = default;
#if defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif
};

class OutputStage
{
public:
    // For numChannels channels at sampleRate: one channel is mono, two or more stereo (the first two mixed). Allocates
    // nothing. The amounts start at the identity until the first setSettings().
    void prepare (double sampleRate, int numChannels)
    {
        channels = numChannels;
        for (auto& amount : amounts)
            amount.configure (glideTimeConstantSeconds * sampleRate, 1.0e-6);
        setSettings ({}, 0.0, true);
    }

    // extraGainDb is added to Output Gain: the plugin's Auto Gain, or 0 with it off. With snap, the new settings take
    // effect at once instead of gliding (at prepare(), or a restored session before any audio).
    void setSettings (const OutputSettings& settings, double extraGainDb, bool snap)
    {
        const auto mix = mixOf (settings, extraGainDb);
        const std::array<double, 5> target { mix[0], mix[1], mix[2], mix[3], signedGainOf (settings, extraGainDb) };
        for (std::size_t i = 0; i < amounts.size(); ++i)
        {
            if (snap)
                amounts[i].reset (target[i]);
            else
                amounts[i].setTarget (target[i]);
        }
    }

    // In place, on the first two channels for stereo; on mono, or a piece of fewer than two channels, every channel
    // takes the gain alone.
    void process (AudioBlock audio)
    {
        if (audio.numChannels < 2 || channels < 2)
        {
            processMono (audio);
            return;
        }
        if (! moving() && isIdentity())
            return;
        float* left = audio.channels[0];
        float* right = audio.channels[1];
        // Each amount glides while any moves; once all have settled, next() would return each one's goal exactly, so
        // the rest is mixed with those as constants, sample for sample the same.
        int i = 0;
        for (; i < audio.numSamples && ! settled(); ++i)
        {
            amounts[gainAlone].next();
            mixSample (left, right, i, { amounts[0].next(), amounts[1].next(), amounts[2].next(), amounts[3].next() });
        }
        const Mix settledMix { amounts[0].value(), amounts[1].value(), amounts[2].value(), amounts[3].value() };
        for (; i < audio.numSamples; ++i)
            mixSample (left, right, i, settledMix);
    }

    // Whether it leaves the audio untouched: every amount settled at the identity.
    bool isAtIdentity() const { return ! moving() && isIdentity(); }

private:
    // left = ll * left + lr * right, right = rl * left + rr * right. A piece of one channel takes the gain alone instead.
    using Mix = std::array<double, 4>;

    // Output Gain plus the extra gain, negative with Phase Invert: all a piece of one channel takes.
    static double signedGainOf (const OutputSettings& settings, double extraGainDb)
    {
        return decibelsToGain (settings.gainDb + extraGainDb) * (settings.phaseInvert ? -1.0 : 1.0);
    }

    Mix mixOf (const OutputSettings& settings, double extraGainDb) const
    {
        const double gain = signedGainOf (settings, extraGainDb);
        if (channels < 2)
            return { gain, 0.0, 0.0, 0.0 };
        const double pan = std::clamp (settings.pan, -1.0, 1.0);
        const double first = gain * std::min (1.0, 1.0 - pan), second = gain * std::min (1.0, 1.0 + pan);
        if (settings.panMode == PanMode::LeftRight)
            return { first, 0.0, 0.0, second };
        // Encode Mid and Side, scale them, decode: L = M + S, R = M - S.
        const double same = 0.5 * (first + second), cross = 0.5 * (first - second);
        return { same, cross, cross, same };
    }

    // The one body of the stereo mix, for a gliding or a settled sample alike.
    static void mixSample (float* left, float* right, int i, const Mix& mix)
    {
        const double l = left[i], r = right[i];
        left[i] = static_cast<float> (mix[0] * l + mix[1] * r);
        right[i] = static_cast<float> (mix[2] * l + mix[3] * r);
    }

    // The one body of the mono gain, for a gliding or a settled sample alike.
    static void gainSample (AudioBlock audio, int i, double gain)
    {
        for (int ch = 0; ch < audio.numChannels; ++ch)
            audio.channels[ch][i] = static_cast<float> (gain * audio.channels[ch][i]);
    }

    void processMono (AudioBlock audio)
    {
        if (! moving() && exactly (amounts[gainAlone].value(), 1.0))
            return;
        int i = 0;
        for (; i < audio.numSamples && ! settled(); ++i)
        {
            for (std::size_t a = 0; a < gainAlone; ++a)
                amounts[a].next();
            gainSample (audio, i, amounts[gainAlone].next());
        }
        const double settledGain = amounts[gainAlone].value();
        for (; i < audio.numSamples; ++i)
            gainSample (audio, i, settledGain);
    }

    bool moving() const
    {
        return std::any_of (amounts.begin(), amounts.end(), [] (const Smoother& amount) { return amount.isMoving(); });
    }

    // Every amount at rest on its goal, so stepping it would change nothing.
    bool settled() const
    {
        return std::all_of (amounts.begin(), amounts.end(), [] (const Smoother& amount) { return amount.isSettled(); });
    }

    bool isIdentity() const
    {
        if (channels < 2)
            return exactly (amounts[gainAlone].value(), 1.0);
        return exactly (amounts[0].value(), 1.0) && exactly (amounts[1].value(), 0.0) && exactly (amounts[2].value(), 0.0)
               && exactly (amounts[3].value(), 1.0);
    }

#if defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wfloat-equal" // exactly: only the identity leaves the audio alone
#endif
    static bool exactly (double a, double b) { return a == b; }
#if defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif

    int channels = 0;
    // The mix's four amounts, then the gain alone.
    static constexpr std::size_t gainAlone = 4;
    std::array<Smoother, 5> amounts;
};

} // namespace plugkit
