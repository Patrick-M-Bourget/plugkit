#pragma once

// New in plugkit: the gated de-hum, P3 of docs/noise-reduction.md. The static P2 bank removes a hum by
// design, without watching anything; this stage watches each slot's energy in a fixed window and stops the
// notch — the depth glides toward 0 dB — when the energy reads louder than the noise profile. That is the
// first time the notch and the audio interact, and the reason a gate-style de-hum can keep a wanted tone
// that sits on top of the hum while still removing the hum in a quiet part of the track.
//
// The detector is a Goertzel at the slot's frequency, over one fundamental cycle (minimum 256 samples), with a one-pole on the read,
// and a small hysteresis band. The gate is per slot: a 60 Hz notch opens for a wanted 60-Hz tone while the
// 120 Hz and 240 Hz notches stay shut for the noise around them.
//
// What it does NOT do: track the hum's frequency (P4's adaptive notch) — the slot's centre is fixed at the
// fundamental's multiples, so a drifting hum is attenuated only if it stays near a slot; and it does not
// gate broadband noise (P5's spectral denoise). The stage is bit-for-bit silent while off.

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
#include <numbers>
#include <vector>

namespace plugkit::dynamics
{

// The most slots a gated bank holds. A real profile is the hum's fundamental plus a handful of harmonics;
// 32 leaves room for a high-frequency hum's series without making the bank a compile-time question.
inline constexpr int maxGatedDeHumSlots = 32;

// Minimum detector length. Mains uses one rounded fundamental period.
inline constexpr int goertzelWindowSamples = 256;

// One-pole on the read, applied once per window: 0.5 keeps a read that flickers across the floor damped over
// about two windows.
inline constexpr double readSmoothAlpha = 0.5;

// What a gated de-hum plays: whether it is on, where the hum sits and how deep each notch reaches, together with
// the noise profile (the level the slot is expected to read in a quiet section) and the hysteresis band around
// it. `depthDb` and `q` are shared by every slot; `floorDb` and `hysteresisDb` are the bank's.
struct GatedDeHumSettings
{
    bool enabled = false;
    // The hum's fundamental frequency in Hz. Slots are laid at round-number multiples of it.
    double fundamentalHz = 60.0;
    // How many harmonics to gate: one to `harmonicCount`, skipping any at or above 90 % of Nyquist.
    int harmonicCount = 8;
    // Depth of every notch in dB (30 = 30 dB down at the slot and unity at DC and Nyquist).
    double depthDb = 30.0;
    // Half-power width of every notch, as Q (higher = narrower).
    double q = 12.0;
    // The noise profile, in dBFS at the slot: the level a quiet section's slot reads. The notch closes only
    // when the read rises above this (plus `hysteresisDb`) — the reading is measured against the slot's own
    // frequency, so two slots at different frequencies share one profile by design (a UI refinement can
    // split it per slot later).
    double floorDb = -60.0;
    // The band around the floor within which the gate holds its previous state, so a flickery read does not
    // chatter the notch.
    double hysteresisDb = 3.0;

#if defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wfloat-equal"
#endif
    bool operator== (const GatedDeHumSettings&) const = default;
#if defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif
};

class GatedDeHumStage
{
public:
    void prepare (double sampleRate, int numChannels)
    {
        sampleRate_ = sampleRate;
        numChannels_ = std::max (numChannels, 0);
        state_.assign (static_cast<std::size_t> (numChannels_) * maxGatedDeHumSlots, BiquadState{});
        for (auto& smoother : depthSmoothers_)
        {
            smoother.configure (glideTimeConstantSeconds * sampleRate, 1.0e-4);
            smoother.reset (0.0);
        }
        goertzelRc_.fill (0.0);
        for (auto& pair : goertzels_)
        {
            pair[0] = 0.0;
            pair[1] = 0.0;
        }
        for (auto& state : slotStates_)
        {
            state.envelope = 0.0;
            state.engaged = true; // the hum is the default: the notch is at full depth from the start
            state.hasRead = false;
        }
        coefficients_.fill (BiquadCoefficients{});
        settings_ = GatedDeHumSettings{};
        slotCount_ = 0;
        engagedCount_ = 0;
        hopCount_ = 0;
        prepared_ = true;
    }

    // Reuse a prepared, inaudible bank before crossfading it in. Drop the
    // previous filter history without reallocating channel or detector storage.
    void retune (const GatedDeHumSettings& settings)
    {
        std::fill (state_.begin(), state_.end(), BiquadState{});
        setSettings (settings, true);
    }

    // Keep the current tuning, partial detector windows and gate decisions.
    // The caller smooths Q. Depth follows the existing per-slot glides.
    void updateControls (const GatedDeHumSettings& settings)
    {
        settings_.depthDb = settings.depthDb;
        settings_.q = settings.q;
        settings_.floorDb = settings.floorDb;
        settings_.hysteresisDb = settings.hysteresisDb;
        for (int slot = 0; slot < slotCount_; ++slot)
            depthSmoothers_[slot].setTarget (slotStates_[slot].engaged ? settings_.depthDb : 0.0);
        dirty_ = true;
    }

    // The settings glide toward the new values over the glide time constant; with snap they take effect at once.
    // The engagement state is reset and the hop is flushed so the gate reads fresh. Audio thread, between blocks.
    void setSettings (const GatedDeHumSettings& settings, bool snap = false)
    {
        settings_ = settings;
        dirty_ = true;
        detectorSamples_ = period (settings.fundamentalHz);
        for (int slot = 0; slot < maxGatedDeHumSlots; ++slot)
        {
            slotStates_[slot].envelope = 0.0;
            slotStates_[slot].hasRead = false;
            slotStates_[slot].engaged = true;
            goertzels_[slot][0] = 0.0;
            goertzels_[slot][1] = 0.0;
            if (snap)
                depthSmoothers_[slot].reset (settings.enabled ? settings.depthDb : 0.0);
            else
                depthSmoothers_[slot].setTarget (settings.enabled ? settings.depthDb : 0.0);
        }
        hopCount_ = 0;
        recomputeSlots ();
    }

    // Advance the depth glides and re-derive the coefficients at this run's start. Reuse settled designs
    // until the next change of settings, target depth or tracked centre.
    void startRun()
    {
        for (int slot = 0; slot < slotCount_; ++slot)
            if (! depthSmoothers_[slot].isSettled())
                depthSmoothers_[slot].skip (runSamples);
        recomputeSlots ();
    }

    void process (AudioBlock main)
    {
        if (! prepared_ || ! settings_.enabled || slotCount_ == 0)
            return;
        const int channels = std::min (main.numChannels, numChannels_);

        for (int i = 0; i < main.numSamples; ++i)
        {
            // The detector listens to the mix of every channel, one read per sample. The hum is mono; a
            // per-channel detector is a later refinement.
            double mix = 0.0;
            for (int channel = 0; channel < channels; ++channel)
                mix += static_cast<double> (main.channels[channel][i]);
            mix /= channels;

            for (int slot = 0; slot < slotCount_; ++slot)
            {
                double& s1 = goertzels_[slot][0];
                double& s2 = goertzels_[slot][1];
                const double next = mix + goertzelRc_[slot] * s1 - s2;
                s2 = s1;
                s1 = next;
            }

            ++hopCount_;
            if (hopCount_ >= detectorSamples_)
            {
                hopCount_ = 0;
                for (int slot = 0; slot < slotCount_; ++slot)
                    closeHop (slot);
            }

            for (int channel = 0; channel < channels; ++channel)
            {
                auto* chs = &state_[static_cast<std::size_t> (channel) * maxGatedDeHumSlots];
                auto* samples = main.channels[channel];
                for (int slot = 0; slot < slotCount_; ++slot)
                {
                    const auto& coeff = coefficients_[slot];
                    if (coeff.b0 <= 0.0)
                        continue;
                    auto& state = chs[static_cast<std::size_t> (slot)];
                    samples[i] = isIdentity (coeff) ? state.processCancelled (coeff, samples[i])
                                                    : state.process (coeff, samples[i]);
                }
            }
        }
    }

    // One slot's readout for a display: the frequency it gates, the current read in dBFS, the depth it is now
    // playing, and whether it is engaged.
    struct SlotReadout
    {
        double frequencyHz = 0.0;
        double readDb = 0.0;
        double depthNowDb = 0.0;
        bool engaged = true;
    };
    int slotCount() const { return slotCount_; }
    int engagedCount() const { return engagedCount_; }
    SlotReadout slotReadout (int slot) const
    {
        SlotReadout readout;
        if (slot < 0 || slot >= slotCount_)
            return readout;
        readout.frequencyHz = settings_.fundamentalHz * (static_cast<double> (slot + 1));
        readout.readDb = slotStates_[slot].envelope;
        readout.depthNowDb = depthSmoothers_[slot].value();
        readout.engaged = slotStates_[slot].engaged;
        return readout;
    }

    // Zero latency: the slots run in place, nothing is delayed.
    int latencySamples() const { return 0; }

private:
    // Close this window's Goertzel for one slot: turn the energy into a dBFS amplitude, smooth it, then decide
    // whether the slot's notch engages or closes — and glide the depth toward that decision.
    void closeHop (int slot)
    {
        const double s1 = goertzels_[slot][0];
        const double s2 = goertzels_[slot][1];
        const double energy = s1 * s1 + s2 * s2 - goertzelRc_[slot] * s1 * s2;
        // The read is normalized so that a sine at the slot's frequency with amplitude A reads 20*log10(A), the
        // tone's own dBFS level — the same scale the floor is set in.
        const double amplitude = 2.0 * std::sqrt (std::max (energy, 1.0e-30)) / static_cast<double> (detectorSamples_);
        const double read = 20.0 * std::log10 (std::max (amplitude, 1.0e-30));
        goertzels_[slot][0] = 0.0;
        goertzels_[slot][1] = 0.0;

        auto& state = slotStates_[slot];
        if (! state.hasRead)
        {
            state.envelope = read;
            state.hasRead = true;
        }
        else
        {
            state.envelope = readSmoothAlpha * state.envelope + (1.0 - readSmoothAlpha) * read;
        }

        const double floor = settings_.floorDb;
        const double hysteresis = std::max (settings_.hysteresisDb, 0.0);
        if (state.envelope > floor + hysteresis)
            state.engaged = false; // the read rose above the profile — something wanted is at the slot
        else if (state.envelope < floor - hysteresis)
            state.engaged = true; // the read fell below the profile — the slot is the noise
        // Otherwise: hold the previous state — no chatter.

        depthSmoothers_[slot].setTarget (state.engaged ? settings_.depthDb : 0.0);
        dirty_ |= ! depthSmoothers_[slot].isSettled();
    }

    // Re-derive the slots from the current settings and gliding depths. Called at startRun and at prepare and
    // at setSettings; the out-of-range slots are reset so a shrinking profile leaves no stale notches.
    // Slots no longer processed cannot drain. Retire only their histories;
    // active slots at zero depth still drain through the cancelled poles.
    void retireSlots (int count)
    {
        if (count >= slotCount_)
            return;
        for (int channel = 0; channel < numChannels_; ++channel)
        {
            auto* states = state_.data() + static_cast<std::size_t> (channel) * maxGatedDeHumSlots;
            std::fill (states + count, states + slotCount_, BiquadState{});
        }
    }

    void recomputeSlots ()
    {
        if (! prepared_ || ! settings_.enabled)
        {
            retireSlots (0);
            slotCount_ = 0;
            engagedCount_ = 0;
            return;
        }
        // Most runs have neither a new centre nor a moving depth.
        if (! dirty_) return;
        dirty_ = false;
        const double nyquist = sampleRate_ * 0.5;
        int count = 0;
        for (int harmonic = 1; harmonic <= settings_.harmonicCount && count < maxGatedDeHumSlots; ++harmonic)
        {
            const double frequency = settings_.fundamentalHz * harmonic;
            if (frequency <= 0.0 || frequency >= nyquist * 0.9)
                continue;
            goertzelRc_[count] = 2.0 * std::cos (2.0 * std::numbers::pi * frequency / sampleRate_);
            const double depth = depthSmoothers_[count].value();
            coefficients_[count] = designSlot (frequency, depth, settings_.q);
            dirty_ |= ! depthSmoothers_[count].isSettled();
            ++count;
        }
        for (int slot = count; slot < maxGatedDeHumSlots; ++slot)
        {
            depthSmoothers_[slot].reset (0.0);
            goertzelRc_[slot] = 0.0;
            goertzels_[slot][0] = 0.0;
            goertzels_[slot][1] = 0.0;
            coefficients_[slot] = BiquadCoefficients{};
            slotStates_[slot].hasRead = false;
            slotStates_[slot].engaged = true;
        }
        retireSlots (count);
        slotCount_ = count;
        int engaged = 0;
        for (int slot = 0; slot < slotCount_; ++slot)
            if (slotStates_[slot].engaged)
                ++engaged;
        engagedCount_ = engaged;
    }

    // One slot, one finite-depth matched notch: the analog section (s^2 + 1) / (s^2 + s/Q + 1), its poles
    // matched, its numerator fit by `matchMagnitudes` so the squared magnitude equals the target at DC, at the
    // slot and at Nyquist.
    BiquadCoefficients designSlot (double frequency, double depthDb, double q) const
    {
        const AnalogSection analog { 1.0, 0.0, 1.0, 1.0, 1.0 / q, 1.0 };
        const double squaredAtMatch = std::pow (10.0, -std::max (depthDb, 0.0) / 10.0);
        const auto designed = matchMagnitudes (analog, frequency, sampleRate_, frequency, 1.0, squaredAtMatch, 1.0);
        // At zero depth cancel the same poles, rather than replacing them with a
        // literal identity that would discard the live filter history in two samples.
        if (depthDb <= 0.0)
            return { 1.0, designed.a1, designed.a2, designed.a1, designed.a2 };
        return designed;
    }

    double sampleRate_ = 0.0;
    int numChannels_ = 0;
    std::vector<BiquadState> state_;
    std::array<BiquadCoefficients, maxGatedDeHumSlots> coefficients_ {};
    std::array<Smoother, maxGatedDeHumSlots> depthSmoothers_ {};
    std::array<double, maxGatedDeHumSlots> goertzelRc_ {};
    std::array<std::array<double, 2>, maxGatedDeHumSlots> goertzels_ {};
    struct SlotState
    {
        double envelope = 0.0;
        bool engaged = true;
        bool hasRead = false;
    };
    std::array<SlotState, maxGatedDeHumSlots> slotStates_ {};
    GatedDeHumSettings settings_ {};
    int slotCount_ = 0;
    int engagedCount_ = 0;
    // One cycle makes the detector insensitive to the sine's starting phase.
    // Retain the old minimum for high centres. Bound invalid setup values.
    int period (double hz) const
    {
        return std::max (goertzelWindowSamples, static_cast<int> (std::round (
            std::clamp (sampleRate_, 0.0, 384000.0) / std::max (1.0, hz))));
    }

    int detectorSamples_ = goertzelWindowSamples;
    bool dirty_ = true;
    int hopCount_ = 0;
    bool prepared_ = false;
};

} // namespace plugkit::dynamics
