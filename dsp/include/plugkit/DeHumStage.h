#pragma once

// New in plugkit: the static notch bank. One notch per harmonic of a fixed hum (60 Hz plus its harmonics, the
// classic, simplest de-hum), designed when needed at the current glided depth, applied to every channel the same way.
// It watches nothing and moves nothing: a drifting hum (P4) and signal present in the audio (P3) are both out of
// scope for it, and the bank is not on the audio path at all while it is off — bypass is bit for bit, not a unity-gain
// filter passed through.

#include "plugkit/AudioBlock.h"
#include "plugkit/Biquad.h"
#include "plugkit/MatchedDesign.h"
#include "plugkit/RunGrid.h"
#include "plugkit/Smoother.h"
#include "plugkit/Units.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace plugkit::dynamics
{

// The most slots one DeHum bank holds. A real profile is 60 Hz plus a handful of harmonics; 32 leaves room for a
// high-frequency hum's series without making the bank a compile-time question.
inline constexpr int maxDeHumSlots = 32;

// What a DeHum bank plays: whether it is on, where the hum sits and how deep each notch reaches. The `depthDb` is the
// same for every harmonic — the research's static proposal — and the `q` is the half-power width of every notch.
struct DeHumSettings
{
    bool enabled = false;
    // The hum's fundamental frequency in Hz. Harmonics are laid at round-number multiples of it.
    double fundamentalHz = 60.0;
    // How many harmonics to notch: one to `harmonicCount`, skipping any at or above 90 % of Nyquist.
    int harmonicCount = 8;
    // Depth of every notch in dB (30 = 30 dB down at the slot and at DC and Nyquist unity).
    double depthDb = 30.0;
    // Half-power width of every notch, as Q (higher = narrower).
    double q = 12.0;

#if defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wfloat-equal" // exactly equal: settings that changed nothing are skipped
#endif
    bool operator== (const DeHumSettings&) const = default;
#if defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif
};

class DeHumStage
{
public:
    // Prepares the stage: the glide smoother (at glideTimeConstantSeconds, the Engine's glide) and the per-slot biquad
    // states, one per channel. Called with the Channels' number; the bank's own storage is at most maxDeHumSlots slots.
    void prepare (double sampleRate, int numChannels)
    {
        sampleRate_ = sampleRate;
        numChannels_ = std::max (numChannels, 0);
        state_.assign (static_cast<std::size_t> (numChannels_) * maxDeHumSlots, BiquadState{});
        depthSmoother_.configure (glideTimeConstantSeconds * sampleRate, 1.0e-4);
        depthSmoother_.reset (0.0);
        coefficients_.fill (BiquadCoefficients{});
        settings_ = DeHumSettings{};
        slotCount_ = 0;
        prepared_ = true;
        dirty_ = false;
    }

    // Reuse a prepared, inaudible bank before crossfading it in. Drop the
    // previous filter history without reallocating channel or detector storage.
    void retune (const DeHumSettings& settings)
    {
        std::fill (state_.begin(), state_.end(), BiquadState{});
        setSettings (settings, true);
    }

    // The settings glide to the new values over about the glide time constant; with snap they take effect at once.
    // Audio thread, between blocks.
    void setSettings (const DeHumSettings& settings, bool snap = false)
    {
        settings_ = settings;
        dirty_ = true;
        if (snap)
            depthSmoother_.reset (settings.enabled ? settings.depthDb : 0.0);
        else
            depthSmoother_.setTarget (settings.enabled ? settings.depthDb : 0.0);
    }

    // Advance the depth glide each run. Once settled the coefficients remain valid until the next settings change.
    void startRun()
    {
        const bool moving = ! depthSmoother_.isSettled();
        if (! dirty_ && ! moving)
            return;
        dirty_ = false;
        if (moving)
            depthSmoother_.skip (plugkit::runSamples);
        const double depth = depthSmoother_.value();
        // At zero depth process() skips the filters. Retire their history once
        // so a later depth increase cannot replay an old tail.
        if (slotCount_ > 0 && depth <= 0.0)
            std::fill (state_.begin(), state_.end(), BiquadState{});
        slotCount_ = 0;
        if (! prepared_ || ! settings_.enabled || depth <= 0.0 || settings_.harmonicCount < 1)
            return;
        const double nyquist = sampleRate_ * 0.5;
        for (int harmonic = 1; harmonic <= settings_.harmonicCount && slotCount_ < maxDeHumSlots; ++harmonic)
        {
            const double frequency = settings_.fundamentalHz * harmonic;
            if (frequency <= 0.0 || frequency >= nyquist * 0.9)
                continue;
            coefficients_[static_cast<std::size_t> (slotCount_)] = designSlot (frequency, depth, settings_.q);
            ++slotCount_;
        }
    }

    // Processes main in place through the bank, or returns at once (nothing filtered) when the bank is off or
    // gliding to no depth — so the off state and the all-zero-depth state are both bit for bit.
    void process (AudioBlock main)
    {
        if (slotCount_ == 0)
            return;
        for (int channel = 0; channel < main.numChannels && channel < numChannels_; ++channel)
        {
            auto* chs = &state_[static_cast<std::size_t> (channel) * maxDeHumSlots];
            float* samples = main.channels[channel];
            for (int slot = 0; slot < slotCount_; ++slot)
            {
                const auto& coeff = coefficients_[static_cast<std::size_t> (slot)];
                auto& state = chs[static_cast<std::size_t> (slot)];
                for (int i = 0; i < main.numSamples; ++i)
                {
                    const auto x = static_cast<double> (samples[i]);
                    samples[i] = static_cast<float> (biquadStep (coeff.b0, coeff.b1, coeff.b2, coeff.a1, coeff.a2, x, state.s1, state.s2));
                }
            }
        }
    }

    // The bank's current state for a display: how many slots the run designed, and the glided depth applied (0 = off).
    int slotCount() const { return slotCount_; }
    double depthNowDb() const { return depthSmoother_.value(); }

    // The bank is never on the audio path with latency — it is in place, on the run grid. Kept as a no-op so a call
    // site that asks for latency reads a real 0 rather than the engine mis-assuming one.
    int latencySamples() const { return 0; }

private:
    // One slot: the analog section (s^2 + 1) / (s^2 + s/Q + 1), its poles matched to the digital frequency, its
    // numerator fit so the squared magnitude equals the target at DC, at the slot and at Nyquist.
    BiquadCoefficients designSlot (double frequency, double depthDb, double q) const
    {
        const AnalogSection analog { 1.0, 0.0, 1.0, 1.0, 1.0 / q, 1.0 };
        const double squaredAtMatch = std::pow (10.0, -std::max (depthDb, 0.0) / 10.0);
        return matchMagnitudes (analog, frequency, sampleRate_, frequency, 1.0, squaredAtMatch, 1.0);
    }

    double sampleRate_ = 0.0;
    int numChannels_ = 0;
    std::vector<BiquadState> state_;
    std::array<BiquadCoefficients, maxDeHumSlots> coefficients_ {};
    Smoother depthSmoother_;
    DeHumSettings settings_ {};
    int slotCount_ = 0;
    bool prepared_ = false;
    bool dirty_ = false;
};

} // namespace plugkit::dynamics
