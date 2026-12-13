#pragma once

// New in plugkit, for limiter1's Clip (#216): a soft clipper ahead of a limiter, on Saturation's shape with its ADAA. In
// plugkit::saturation.
//
// Clip, in dB, sets the clip point that far under the Ceiling: the signal passes as it is up to the clip point and is
// soft-clipped above it, on Saturation's shape scaled to it (1 + tanh of the overshoot, toward twice the clip point),
// so the sharpest peaks are rounded off before the limiter has to catch them. Each sample y = x + T r(x / T), T the
// clip point and r Saturation's anti-aliased residual, so a signal under the clip point passes bit for bit. Clip 0
// is off: the stage fades out over the glide and then passes every sample through bit for bit. The clip point
// glides in dB as Clip or the Ceiling moves.
//
// Run it oversampled with the limiter: the ADAA keeps what aliasing is left far under the oversampling's own.

#include "plugkit/Glide.h"
#include "plugkit/Saturation.h"
#include "plugkit/Smoother.h"
#include "plugkit/Units.h"

#include <algorithm>
#include <vector>

namespace plugkit::saturation
{

class Clipper
{
public:
    static constexpr double mostClipDb = 6.0;

    // Prepares numChannels channels at sampleRate, the rate it runs at (oversampled, if it is), with the current
    // settings in force at once. Allocates.
    void prepare (double sampleRate, int numChannels)
    {
        const double timeConstant = glideTimeConstantSeconds * sampleRate;
        pointDb.configure (timeConstant, dynamics::arrivalTolerance);
        amount.configure (timeConstant, dynamics::arrivalTolerance);
        pointDb.reset (pointTarget);
        amount.reset (amountTarget);
        shapers.assign (static_cast<std::size_t> (std::max (numChannels, 0)), {});
    }

    // Clears each channel's ADAA history.
    void reset()
    {
        for (auto& s : shapers)
            s = {};
    }

    // Clip, 0 (off) to mostClipDb, under ceilingDb, gliding there, or at once with snap.
    void set (double clipDb, double ceilingDb, bool snap)
    {
        const double clip = std::clamp (clipDb, 0.0, mostClipDb);
        amountTarget = clip > 0.0 ? 1.0 : 0.0;
        // Off keeps the last clip point, so fading out doesn't also move it.
        if (clip > 0.0 || snap)
            pointTarget = ceilingDb - clip;
        dynamics::glideTo (pointDb, pointTarget, snap);
        dynamics::glideTo (amount, amountTarget, snap);
    }

    // The clip point as it stands, linear.
    double clipPoint() const { return decibelsToGain (pointDb.value()); }

    // Whether it passes every sample through as it stands: off and faded out.
    bool isPassingThrough() const { return amount.isSettled() && amount.value() == 0.0; }

    // Clips numSamples of numChannels channels in place. Never allocates.
    void process (double* const* channels, int numChannels, int numSamples)
    {
        const int count = std::min (numChannels, static_cast<int> (shapers.size()));
        if (isPassingThrough())
        {
            // Keep each ADAA's last sample, so coming back on starts from the audio as it is.
            if (numSamples > 0)
                for (int ch = 0; ch < count; ++ch)
                    shapers[static_cast<std::size_t> (ch)].follow (channels[ch][numSamples - 1] / clipPoint());
            return;
        }
        for (int i = 0; i < numSamples; ++i)
        {
            const double point = decibelsToGain (pointDb.next());
            const double mix = amount.next();
            for (int ch = 0; ch < count; ++ch)
            {
                const double x = channels[ch][i];
                channels[ch][i] = x + mix * point * shapers[static_cast<std::size_t> (ch)].process (x / point);
            }
        }
    }

private:
    Smoother pointDb, amount;
    double pointTarget = 0.0, amountTarget = 0.0;
    std::vector<AntiAliased> shapers;
};

} // namespace plugkit::saturation
