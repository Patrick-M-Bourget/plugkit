#pragma once

// New in plugkit: the adaptive de-hum, P4 of docs/noise-reduction.md — the dynamic profile, the tracking, the
// confidence meter and the configurable delay the research shows RX 10's Adaptive mode requires. Where
// the gated de-hum (P3) watches a fixed set of slots and gates them against a static profile, this stage
// removes the need to learn a profile: the profile is learned from the audio itself, the notches re-centre
// as they follow the hum's drift, and the whole bank runs behind a delay line so the host's latency
// report is honest either way. The detector and the notches always work on that same delayed audio —
// the track, the gate and the coefficients describe exactly the samples the output contains, never audio
// that has not arrived yet. The delay is configurable (0 s by default — the honest default for a stage
// whose detector and notches both run on the same audio) — a consumer that explicitly needs a
// multi-second fixed processing delay passes it at construction. The delay does not give the
// detector any future knowledge — it is a fixed delay, not a predictive lookahead, and a consumer
// that needs the vendor-documented archival result pays that delay on every sample.
//
// What it does is a deliberately honest, bounded heuristic, not a re-statement of RX 10's proprietary
// algorithm:
// - The profile is the per-slot median read over the recent window (~2 s): the level the hum reads in its
//   ordinary, sustained sections, re-learned as the window slides. A raw minimum over the window would track
//   the deepest oscillation dip instead of the signal's level, so the median is used — a sustained loud
//   section drags the learned floor up while a genuine quiet section drops it. The gate is the P3 gate —
//   engage when the read is at or under the learned profile, hold in the hysteresis band, close when it
//   rises above it — with the learned floor in place of the static one. The first few hops after a
//   settings change are the detector's zero-init ramp and are excluded from the learned profile, and a
//   read that is effectively silence is skipped entirely: the gate holds its previous state, so an empty
//   delay-line fill or genuinely quiet material never teaches the profile silence or disengages the notches.
// - The frequency track is a band scan over a long window: every 85 ms the stage accumulates one Goertzel
//   per 1 Hz bin across a fixed band (the starting fundamental's neighbourhood, by default [30, 120] Hz),
//   keeps the peak, and re-centres the notches at its sub-bin position (parabolic interpolation). A 256-sample
//   window cannot separate 1 Hz bins (5.3 ms at 48 kHz is a 187 Hz Rayleigh resolution), so the scan runs
//   on a window fixed by duration (~85 ms, ~12 Hz resolution at 48 kHz) with 1 Hz spacing — over-dense bins whose peak
//   location the parabola corrects. The track updates at most once per scan window, moves only after a run
//   of consecutive confident windows (never on a single ambiguous scan), disengages the track below the
//   confidence floor and is independent of the engagement gates.
// - The confidence meter — a 0..1 fraction, the peak's prominence above the broadband median of the
//   non-winning bins — is the honesty check: high means a clean isolated tone in the band, low means the
//   scan is ambiguous and the notches may be stale. The stage reports it, so the UI can say "do not trust
//   the tracking right now" without guessing.
// - The audio is delayed by the configured latency (0 s by default — the delay is a configurable
//   attribute, not the default), kept through bypass, so the host's latency report is honest either
//   way; the notches are applied to the delayed audio with the depth driven by the detector reading
//   that same audio.
//
// What it does not do: it does not track the hum with a phase-locked loop, does not carve a spectrogram,
// does not learn per-slot levels from a fixed quiet-section recording (that mode is the P3 stage), and it
// is not a 1,024-notch sweep filter (P5's spectral denoise, not this stage). A sustained loud section
// raises the learned profile over the window — the gate is re-engaged then, and the notches come back on —
// which is the same failure mode RX 10's adaptive mode has with its fixed processing delay; it is documented in the
// roadmap, not hidden.
//
// At Global Bypass (enabled == false): the delay line still runs bit-for-bit, the detectors do not, and
// latencySamples() still reports the full latency.

#include "plugkit/AudioBlock.h"
#include "plugkit/Biquad.h"
#include "plugkit/DelayLine.h"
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

// The most slots a notch-bank holds; same ceiling as the static and gated banks.
inline constexpr int maxAdaptiveDeHumSlots = 32;

// Minimum detector length. Mains uses one rounded fundamental period.
inline constexpr int adaptiveDeHumWindowSamples = 256;

// The scan window: fixed by DURATION, not by a sample count, so the frequency resolution (fs/N, Rayleigh)
// is identical at every sample rate — ~85 ms. A fixed sample count would halve the resolution at 96 kHz and quarter it at 192 kHz, smearing
// the tone across more bins, collapsing the confidence and leaving the tracker stuck on its starting
// centre. A 256-sample window cannot separate 1 Hz bins (187 Hz resolution), so the scan does not use one.
inline constexpr double adaptiveDeHumScanWindowSeconds = 0.085;

// The narrow-band guard: a scan band from which the extension of the winning peak's main lobe leaves fewer
// than this many bins cannot establish a reliable background. The defined behaviour for such a band is to
// hold the track and report zero confidence — the track must not jump onto a stale peak on a scan with no
// honest background behind it.
inline constexpr int adaptiveDeHumMinBackgroundBins = 6;

// The main lobe of the winning peak spans well past its own bin — a 50 Hz tone's peak measured against a
// band of 1 Hz bins at 85 ms resolution covers roughly ±12 Hz (at the 2 % level) — so the background is
// taken from bins whose frequency is outside the winner's main lobe, not from bins whose energy is low.
// Energy-based exclusion backfires: a strong peak also excludes the clean band's moderate bins, leaving
// only the near-zero tail — a false hundreds-x prominence. The lobe is a frequency-domain fact (the
// window's Rayleigh resolution and multiples of it), so the exclusion is frequency-based too. Two
// resolutions (not 1.5) so the excluded region is comfortably past the 2 % level — bins at 1.5
// resolutions still carry 3-5 % of the winner, which the median would faithfully report as floor.
inline constexpr double adaptiveDeHumMainLobeResolutions = 2.0;

// The scan-side silence hold: the same effectively-silent level the gate holds on (-80 dBFS), measured on
// the scan window's mean square instead of the per-slot readout. A silent scan must not report a confident
// peak — the prominence model is ratio-based, so a pure sine at -120 dBFS reads the same prominence as a
// full-scale one. A genuinely silent scan is ambiguous: confidence zero, the track holds.
inline constexpr double adaptiveDeHumScanSilentDb = -80.0;

// The scan's bin spacing, in Hz. The notch centres re-centre on the tracked fundamental, so the scan needs
// sub-bin accuracy: parabolic interpolation on the three-bin peak gives it, bounded to within a fraction
// of a bin. The window resolves ~12 Hz, so the bins are over-dense — fine for peak location, which the
// parabola corrects.
inline constexpr double adaptiveDeHumScanStepHz = 1.0;

// The most scan bins held ([trackMinHz, trackMaxHz] at 1 Hz spacing, plus a margin).
inline constexpr int maxAdaptiveDeHumScanBins = 256;

// Confidence below which the track holds the previous centre: the scan says "ambiguous" and the notches
// must not jump onto a stale peak.
inline constexpr double adaptiveDeHumConfidenceFloor = 0.5;

// The confidence model: zero at adaptiveDeHumConfidenceLowProminence times the broadband median of the
// non-winning bins, one at adaptiveDeHumConfidenceFullProminence times or more. A clean isolated tone
// lifts the winning bin far above the rest of the band (~90x the median, measured); broadband noise
// spreads its energy so the winner sits only a few times above the median (~5x, never more than ~11x in
// the 2 seeds x 40 windows calibration). Calibrated against deterministic white noise (fraction of
// windows above the 0.5 floor well under one in ten) and clean tones (confident every window).
inline constexpr double adaptiveDeHumConfidenceLowProminence = 15.0;
inline constexpr double adaptiveDeHumConfidenceFullProminence = 50.0;

// The minimum number of consecutive confident windows before the track is allowed to move: a single
// ambiguous scan must not fling the notches onto a stale peak.
inline constexpr int adaptiveDeHumMinConsecutiveWindows = 3;

// A read at or below this is effectively silence: no honest read to learn from or gate on — the gate holds
// its previous state and the profile ring is not written. Covers the delay line's fill (the detector sees
// the delayed audio) and genuinely quiet material.
inline constexpr double adaptiveDeHumSilentReadDb = -80.0;

// The one-pole on the tracked fundamental: this arrives per scan window, so it damps a peak that jumps a bin
// between windows over about four windows (~0.34 s).
inline constexpr double adaptiveDeHumTrackAlpha = 0.25;

// One-pole on each slot's read, once per window — the same damping as the gated bank.
inline constexpr double adaptiveDeHumReadAlpha = 0.5;

// The first few hops after a settings change are the detector's zero-init ramp, not the signal. The
// profile is learned from post-warm-up reads only.
inline constexpr int adaptiveDeHumWarmupHops = 8;

// What an adaptive de-hum plays. Unlike the gated stage, the profile is not a setting — the slots learn
// their own floors from the audio — so the settings carry the starting fundamental, the scan band, the
// window and the latency.
struct AdaptiveDeHumSettings
{
    bool enabled = false;
    // The starting fundamental and the scan band, in Hz. The scan follows the tracked fundamental off the
    // band: this is the centre the notches are laid at before the tracker moves.
    double fundamentalHz = 60.0;
    double trackMinHz = 30.0;
    double trackMaxHz = 120.0;
    // How many harmonics to lay above the tracked fundamental, skipping any at or above 90 % of Nyquist.
    int harmonicCount = 8;
    // Depth of every notch in dB, shared by every slot.
    double depthDb = 30.0;
    // Half-power width of every notch, as Q.
    double q = 12.0;
    // The hysteresis band around the learned floor within which the gate holds its previous state.
    double hysteresisDb = 3.0;
    // The sliding window over which the profile is learned, in seconds. The profile is the per-slot median
    // of the smoothed read over the last window; it is re-learned as the window slides.
    double profileWindowSec = 2.0;

#if defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wfloat-equal"
#endif
    bool operator== (const AdaptiveDeHumSettings&) const = default;
#if defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif
};

class AdaptiveDeHumStage
{
public:
    // The latency is fixed at prepare() — the audio cannot be delayed by a different amount later, so a
    // change is a re-prepare. The default is zero — zero-latency adaptive processing, the honest default
    // for a stage whose detector and notches both run on the same audio. The optional fixed processing
    // delay (a consumer that explicitly needs the vendor-documented ~2,000 ms archival result) is passed
    // at construction. Note the delay is not a predictive lookahead: the detector and the notches both
    // run on the same delayed audio — the delay only adds latency, it does not buy future knowledge.
    explicit AdaptiveDeHumStage (double latencySec = 0.0)
        : latencySec_ (std::max (latencySec, 0.0))
    {}

    void prepare (double sampleRate, int numChannels)
    {
        sampleRate_ = sampleRate;
        numChannels_ = std::max (numChannels, 0);
        delaySamples_ = delaySamplesFor (latencySec_, sampleRate);
        delayLine_.prepare (numChannels_, delaySamples_);
        state_.assign (static_cast<std::size_t> (numChannels_) * maxAdaptiveDeHumSlots, BiquadState{});
        for (auto& smoother : depthSmoothers_)
        {
            smoother.configure (glideTimeConstantSeconds * sampleRate, 1.0e-4);
            smoother.reset (0.0);
        }
        for (auto& bin : scanRc_)
            bin = 0.0;
        scanFirst_.fill (0.0);
        scanSecond_.fill (0.0);
        for (auto& state : slotStates_)
        {
            state.envelope = 0.0;
            state.engaged = true; // the hum is the default: the notches are at full depth from the start
            state.hasRead = false;
            state.profile = -120.0;
            state.profileCount = 0;
            state.hopsSinceStart = 0;
        }
        for (auto& ring : profileRings_)
            ring.resize (scratch_.size()); // allocate the maximum window before playback
        hopsPerWindow_ = 0;
        hopCount_ = 0;
        head_.fill (0);
        trackedFundamental_ = 0.0;
        confidence_ = 0.0;
        consecutiveConfident_ = 0;
        coefficients_.fill (BiquadCoefficients{});
        goertzelRc_.fill (0.0);
        for (auto& pair : goertzels_)
        {
            pair[0] = 0.0;
            pair[1] = 0.0;
        }
        settings_ = AdaptiveDeHumSettings{};
        slotCount_ = 0;
        engagedCount_ = 0;
        scanWindowCount_ = 0;
        scanTotalPower_ = 0.0;
        prepared_ = true;
    }

    // Reuse a prepared, inaudible bank before crossfading it in. Drop the
    // previous filter history without reallocating channel or detector storage.
    // The optional fixed latency line keeps its contents.
    void retune (const AdaptiveDeHumSettings& settings)
    {
        std::fill (state_.begin(), state_.end(), BiquadState{});
        setSettings (settings, true);
    }

    // Keep the current tuning, partial detector windows and gate decisions.
    // The caller smooths Q. Depth follows the existing per-slot glides.
    void updateControls (const AdaptiveDeHumSettings& settings)
    {
        settings_.depthDb = settings.depthDb;
        settings_.q = settings.q;
        settings_.hysteresisDb = settings.hysteresisDb;
        for (int slot = 0; slot < slotCount_; ++slot)
            depthSmoothers_[slot].setTarget (slotStates_[slot].engaged ? settings_.depthDb : 0.0);
        dirty_ = true;
    }

    // The settings glide toward the new values; with snap they take effect at once. The engagement, the track
    // and the hop are reset so the detectors read fresh; the delay line is left alone. Audio thread, between blocks.
    void setSettings (const AdaptiveDeHumSettings& settings, bool snap = false)
    {
        settings_ = settings;
        dirty_ = true;
        detectorSamples_ = period (settings.fundamentalHz);
        configureScanBand ();
        configureProfileWindow ();
        for (int slot = 0; slot < maxAdaptiveDeHumSlots; ++slot)
        {
            slotStates_[slot].envelope = 0.0;
            slotStates_[slot].hasRead = false;
            slotStates_[slot].engaged = true;
            slotStates_[slot].profile = -120.0;
            slotStates_[slot].profileCount = 0;
            slotStates_[slot].hopsSinceStart = 0;
            goertzels_[slot][0] = 0.0;
            goertzels_[slot][1] = 0.0;
            if (snap)
                depthSmoothers_[slot].reset (settings.enabled ? settings.depthDb : 0.0);
            else
                depthSmoothers_[slot].setTarget (settings.enabled ? settings.depthDb : 0.0);
        }
        for (int bin = 0; bin < maxAdaptiveDeHumScanBins; ++bin)
        {
            scanFirst_[bin] = 0.0;
            scanSecond_[bin] = 0.0;
        }
        trackedFundamental_ = settings.fundamentalHz;
        confidence_ = 0.0;
        consecutiveConfident_ = 0;
        head_.fill (0);
        hopCount_ = 0;
        scanWindowCount_ = 0;
        scanTotalPower_ = 0.0;
        recomputeSlots ();
    }

    // A moving depth or tracked centre requires a new design. Reuse settled coefficients otherwise.
    void startRun()
    {
        for (int slot = 0; slot < slotCount_; ++slot)
            if (! depthSmoothers_[slot].isSettled())
                depthSmoothers_[slot].skip (runSamples);
        recomputeSlots ();
    }

    // Feeds the audio, the detectors and the delayed output in one pass, in order: (1) the audio is

    // notches are applied to it. The detector and the notches always work on the same audio: the track,
    // the gate and the coefficients all describe the samples the output actually contains. A disabled
    // stage skips the detectors and the notches but keeps the delay — the latency is the stage's, bypassed
    // or not.
    void process (AudioBlock main)
    {
        if (! prepared_)
            return;
        const int channels = std::min (main.numChannels, numChannels_);

        // The audio through the delay line — bit for bit, delayed by the full latency, bypassed or not.
        if (delaySamples_ > 0)
            delayLine_.process (main);

        if (settings_.enabled && slotCount_ > 0)
        {
            // Batch independent scan bins over four samples so each coefficient and
            // state pair is loaded once. Never carry pending samples across a scan
            // boundary or out of process(). The slot detectors still run per sample.
            const auto scan = [this] (const auto& inputs) {
                for (int bin = 0; bin < scanBinCount_; ++bin)
                {
                    const auto k = static_cast<std::size_t> (bin);
                    double first = scanFirst_[k];
                    double second = scanSecond_[k];
                    for (const double input : inputs)
                    {
                        const double next = input + scanRc_[k] * first - second;
                        second = first;
                        first = next;
                    }
                    scanFirst_[k] = first;
                    scanSecond_[k] = second;
                }
            };
            std::array<double, 4> pending;
            std::size_t fill = 0;
            for (int i = 0; i < main.numSamples; ++i)
            {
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

                pending[fill++] = mix;
                if (fill == pending.size())
                {
                    scan (pending);
                    fill = 0;
                }
                else if (scanWindowCount_ + 1 >= scanWindowSamples_ || i + 1 == main.numSamples)
                {
                    for (std::size_t j = 0; j < fill; ++j)
                        scan (std::array { pending[j] });
                    fill = 0;
                }
                scanTotalPower_ += mix * mix;
                ++scanWindowCount_;

                ++hopCount_;
                if (hopCount_ >= detectorSamples_)
                {
                    hopCount_ = 0;
                    closeHop ();
                    detectorSamples_ = period (trackedFundamental_);
                }
                if (scanWindowCount_ >= scanWindowSamples_)
                {
                    const int windowSamples = scanWindowCount_;
                    scanWindowCount_ = 0;
                    closeScan (windowSamples);
                }
            }

            // Run both stereo channels through each notch together. Each has its
            // own history and rounds to float between sections as in the scalar path.
            for (int slot = 0; slot < slotCount_; ++slot)
            {
                const auto& coeff = coefficients_[slot];
                if (coeff.b0 <= 0.0)
                    continue;
                const bool cancelled = isIdentity (coeff);
                const auto k = static_cast<std::size_t> (slot);
                if (channels == 2)
                {
                    auto left = state_[k];
                    auto right = state_[maxAdaptiveDeHumSlots + k];
                    for (int i = 0; i < main.numSamples; ++i)
                    {
                        main.channels[0][i] = cancelled ? left.processCancelled (coeff, main.channels[0][i])
                                                       : left.process (coeff, main.channels[0][i]);
                        main.channels[1][i] = cancelled ? right.processCancelled (coeff, main.channels[1][i])
                                                       : right.process (coeff, main.channels[1][i]);
                    }
                    state_[k] = left;
                    state_[maxAdaptiveDeHumSlots + k] = right;
                }
                else
                {
                    for (int channel = 0; channel < channels; ++channel)
                    {
                        auto& state = state_[static_cast<std::size_t> (channel) * maxAdaptiveDeHumSlots + k];
                        auto* samples = main.channels[channel];
                        for (int i = 0; i < main.numSamples; ++i)
                            samples[i] = cancelled ? state.processCancelled (coeff, samples[i])
                                                   : state.process (coeff, samples[i]);
                    }
                }
            }
        }
    }

    // The bank's readout: what the tracker currently believes the hum is, how certain it is, and how many
    // slots are engaged.
    struct BankReadout
    {
        double trackedFundamentalHz = 0.0;
        double confidence = 0.0;
        int engagedCount = 0;
        int slotCount = 0;
        double latencySec = 0.0;
    };
    int slotCount() const { return slotCount_; }
    int engagedCount() const { return engagedCount_; }
    BankReadout bankReadout() const
    {
        return { trackedFundamental_, confidence_, engagedCount_, slotCount_, latencySec_ };
    }

    // One slot's readout: where it notches, its smoothed read, the learned floor it gates against, the depth
    // it is now playing, and whether it is engaged.
    struct SlotReadout
    {
        double frequencyHz = 0.0;
        double readDb = 0.0;
        double profileFloorDb = 0.0;
        double depthNowDb = 0.0;
        bool engaged = true;
    };
    SlotReadout slotReadout (int slot) const
    {
        SlotReadout readout;
        if (slot < 0 || slot >= slotCount_)
            return readout;
        readout.frequencyHz = trackedFundamental_ * (static_cast<double> (slot + 1));
        readout.readDb = slotStates_[slot].envelope;
        readout.profileFloorDb = slotStates_[slot].profile;
        readout.depthNowDb = depthSmoothers_[slot].value();
        readout.engaged = slotStates_[slot].engaged;
        return readout;
    }

    // The latency this stage reports — the audio is delayed by it, bypassed or not.
    int latencySamples() const { return delaySamples_; }

private:
    void configureScanBand ()
    {
        scanWindowSamples_ = std::max (256, static_cast<int> (std::round (adaptiveDeHumScanWindowSeconds * sampleRate_)));
        scanBinCount_ = 0;
        const double from = std::max (settings_.trackMinHz, 1.0);
        const double to = std::min (settings_.trackMaxHz, sampleRate_ * 0.45);
        scanBandFrom_ = from;
        scanBandTo_ = to;
        if (to <= from)
            return;
        // The peak is selected INSIDE the band — the permitted tracking range. The background, however,
        // may be estimated beyond it: the bins a full lobe width past each edge are guaranteed not to
        // sit inside the winner's main lobe, so a narrow band can still establish a reliable floor.
        // A band with no honest background even with the extension (a few hertz wide) leaves the guard
        // its defined behaviour — hold the track, report zero confidence. For a band near the bin
        // cap the extension shrinks to fit — a wide band keeps its own bins, just less extension.
        const double resolutionHz = sampleRate_ / std::max (scanWindowSamples_, 1);
        const double fullMarginHz = adaptiveDeHumMainLobeResolutions * resolutionHz;
        const int bandBins = std::max (1, static_cast<int> (std::round (to - from)) + 1);
        const double extensionBins = std::max (0, maxAdaptiveDeHumScanBins - bandBins) / 2.0;
        const double marginHz = std::min (fullMarginHz, extensionBins);
        const double backgroundFrom = std::max (from - marginHz, 1.0);
        const double backgroundTo = std::min (to + marginHz, sampleRate_ * 0.45);
        for (double frequency = backgroundFrom; frequency <= backgroundTo + 1.0e-9; frequency += adaptiveDeHumScanStepHz)
        {
            if (scanBinCount_ >= maxAdaptiveDeHumScanBins)
                break;
            scanRc_[static_cast<std::size_t> (scanBinCount_)] = 2.0 * std::cos (2.0 * std::numbers::pi * frequency / sampleRate_);
            scanBinHz_[static_cast<std::size_t> (scanBinCount_)] = frequency;
            ++scanBinCount_;
        }
    }

    void configureProfileWindow ()
    {
        const double hopsPerSec = sampleRate_ / static_cast<double> (detectorSamples_);
        hopsPerWindow_ = static_cast<int> (std::ceil (settings_.profileWindowSec * hopsPerSec));
        hopsPerWindow_ = std::max (hopsPerWindow_, 2);
        // setSettings resets the write positions and valid counts. Only new
        // samples enter the median, so a retune need not clear the ring storage.
        hopsPerWindow_ = std::min (hopsPerWindow_, static_cast<int> (scratch_.size()));
    }

    // Close this window's Goertzel for the slots: read, smooth, update the profile ring, decide the gate.
    void closeHop ()
    {
        for (int slot = 0; slot < slotCount_; ++slot)
        {
            const double s1 = goertzels_[slot][0];
            const double s2 = goertzels_[slot][1];
            const double energy = s1 * s1 + s2 * s2 - goertzelRc_[slot] * s1 * s2;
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
                state.envelope = adaptiveDeHumReadAlpha * state.envelope + (1.0 - adaptiveDeHumReadAlpha) * read;
            }

            // Effectively silence: no honest read to learn from or gate on. Hold the gate and the depth
            // target — this covers the delay line's fill, the detector's zero-init ramp, and genuinely
            // quiet material. A zero-init profile would learn silence as "the floor" and disengage the
            // notches the moment real audio arrived.
            if (state.envelope <= adaptiveDeHumSilentReadDb)
                continue;

            // The profile: the typical level the hum reads over the window — the median of the smoothed
            // reads. The first few hops are the detector's zero-init ramp and are not written. A raw minimum
            // over the window would track the deepest oscillation dip rather than the signal's level.
            ++state.hopsSinceStart;
            auto& ring = profileRings_[slot];
            if (state.hopsSinceStart > adaptiveDeHumWarmupHops)
            {
                ring[static_cast<std::size_t> (head_[slot])] = state.envelope;
                head_[slot] = (head_[slot] + 1) % hopsPerWindow_;
                if (state.profileCount < hopsPerWindow_)
                    ++state.profileCount;
            }
            // A fresh slot starts with its first read as the floor; otherwise the floor is the median of the
            // recent reads — the level the hum reads in its ordinary, sustained sections.
            double floor;
            if (state.profileCount <= 1)
            {
                floor = state.envelope;
            }
            else
            {
                // Select the median in fixed scratch space — no allocation in process().
                double* const scratch = scratch_.data();
                for (int i = 0; i < state.profileCount; ++i)
                    scratch[static_cast<std::size_t> (i)] = ring[static_cast<std::size_t> (i)];
                std::nth_element (scratch, scratch + state.profileCount / 2, scratch + state.profileCount);
                floor = scratch[static_cast<std::size_t> (state.profileCount / 2)];
            }
            state.profile = floor;

            const double hysteresis = std::max (settings_.hysteresisDb, 0.0);
            if (state.envelope > floor + hysteresis)
                state.engaged = false; // the read rose above the learned profile — something wanted is at the slot
            else if (state.envelope < floor - hysteresis)
                state.engaged = true;  // the read is at the profile — the slot is the noise
            // Otherwise: hold the previous state.

            depthSmoothers_[slot].setTarget (state.engaged ? settings_.depthDb : 0.0);
            dirty_ |= ! depthSmoothers_[slot].isSettled();
        }
    }

    // Close this scan window's band scan: find the peak, its prominence and sub-bin position, then move the
    // tracked fundamental — but only when the peak is confident. Below the floor the track holds the previous
    // centre.
    void closeScan (int windowSamples)
    {
        if (scanBinCount_ < 3)
            return;
        std::array<double, maxAdaptiveDeHumScanBins> energies {};
        int winner = -1;
        double winnerEnergy = 0.0;
        for (int bin = 0; bin < scanBinCount_; ++bin)
        {
            const double s1 = scanFirst_[bin];
            const double s2 = scanSecond_[bin];
            const double energy = s1 * s1 + s2 * s2 - scanRc_[bin] * s1 * s2;
            energies[static_cast<std::size_t> (bin)] = energy;
            scanFirst_[bin] = 0.0;
            scanSecond_[bin] = 0.0;
            // Peak selection stays inside the permitted tracking band; bins beyond the band exist only
            // to establish the background.
            const double binHz = scanBinHz_[static_cast<std::size_t> (bin)];
            if (binHz < scanBandFrom_ - 1.0e-9 || binHz > scanBandTo_ + 1.0e-9)
                continue;
            if (energy > winnerEnergy)
            {
                winnerEnergy = energy;
                winner = bin;
            }
        }
        if (winner < 0)
        {
            // No bin inside the band — a zero-confidence scan, the track holds. The confidence state
            // must reset like the other zero-confidence paths: the meter must not report a stale high
            // confidence through digital silence, and the three-consecutive-window requirement must not
            // survive a gap — the track must re-earn its move after audio returns.
            confidence_ = 0.0;
            consecutiveConfident_ = 0;
            scanTotalPower_ = 0.0;
            return;
        }
        const double totalPower = scanTotalPower_;
        scanTotalPower_ = 0.0;

        double confidence = 0.0;
        double peakHz = 0.0;

        // The scan-side silence hold: an effectively silent window reports zero confidence, not a
        // ratio-based 1.0 — the prominence model cannot tell a full-scale tone from a -120 dBFS one.
        const double meanPower = totalPower / std::max (windowSamples, 1);
        const double rmsDb = 10.0 * std::log10 (std::max (meanPower, 1.0e-30));
        const bool scanSilent = rmsDb <= adaptiveDeHumScanSilentDb;

        if (winnerEnergy > 0.0 && totalPower > 0.0 && ! scanSilent)
        {
            // The broadband noise floor: the median of the bins whose energy is NOT inside the winner's
            // main lobe (a 50 Hz tone's peak spans ~±12 Hz at the 2 % level), robust to the winner and to
            // its halo. The prominence is how far the peak rises above the lobe-free background — a clean
            // isolated tone dominates the band (hundreds of times), broadband noise spreads its energy (a
            // few times). Confidence is 0 at the low prominence and 1 at the full prominence.
            // Exclude the winner's main lobe: the winner and every bin within a few windows' Rayleigh
            // resolutions of the peak (~11.7 Hz at the ~85 ms scan window). The winner and its halo are
            // not background; everything outside the lobe is.
            const double winnerHz = scanBinHz_[static_cast<std::size_t> (winner)];
            const double resolutionHz = sampleRate_ / std::max (scanWindowSamples_, 1);
            const double lobeHalfWidthHz = adaptiveDeHumMainLobeResolutions * resolutionHz;
            std::size_t backgroundCount = 0;
            for (int bin = 0; bin < scanBinCount_; ++bin)
            {
                if (bin == winner)
                    continue;
                if (std::abs (scanBinHz_[static_cast<std::size_t> (bin)] - winnerHz) <= lobeHalfWidthHz)
                    continue;  // inside the winner's main lobe
                scratch_[backgroundCount++] = energies[static_cast<std::size_t> (bin)];
            }

            // The narrow-band guard: too few honest background bins cannot establish a reliable floor.
            // The defined behaviour is to hold the track and report zero confidence — no honest peak
            // position is claimed either.
            if (backgroundCount >= adaptiveDeHumMinBackgroundBins)
            {
                double medianBackground = 0.0;
                // The median over a fixed scratch buffer — no allocation in process().
                auto* others = scratch_.data();
                std::sort (others, others + backgroundCount);
                medianBackground = others[backgroundCount / 2];
                const double prominence = winnerEnergy / std::max (medianBackground, 1.0e-30);
                confidence = std::clamp (
                    (prominence - adaptiveDeHumConfidenceLowProminence)
                        / (adaptiveDeHumConfidenceFullProminence - adaptiveDeHumConfidenceLowProminence),
                    0.0, 1.0);

                // Sub-bin position: the parabola through the peak and its neighbours, bounded to half a bin.
                peakHz = scanBinHz_[static_cast<std::size_t> (winner)];
                if (winner > 0 && winner < scanBinCount_ - 1)
                {
                    const double left = energies[static_cast<std::size_t> (winner - 1)];
                    const double here = energies[static_cast<std::size_t> (winner)];
                    const double right = energies[static_cast<std::size_t> (winner + 1)];
                    const double denominator = left - 2.0 * here + right;
                    if (std::abs (denominator) > 1.0e-12)
                    {
                        const double delta = 0.5 * (left - right) / denominator;
                        if (std::abs (delta) <= 0.5)
                            peakHz += delta * adaptiveDeHumScanStepHz;
                    }
                }
            }
        }
        // A window of silence: confidence zero, the track holds what it had.

        confidence_ = confidence;

        // Temporal persistence: a single ambiguous scan must not fling the track onto a stale peak —
        // the track only moves after this window and its predecessors are all confident.
        if (confidence >= adaptiveDeHumConfidenceFloor)
            ++consecutiveConfident_;
        else
            consecutiveConfident_ = 0;

        if (confidence < adaptiveDeHumConfidenceFloor)
            return; // ambiguous: the track holds the previous centre
        if (consecutiveConfident_ < adaptiveDeHumMinConsecutiveWindows)
            return; // not established yet: the track holds the previous centre

        dirty_ = true;
        trackedFundamental_ = adaptiveDeHumTrackAlpha * trackedFundamental_ + (1.0 - adaptiveDeHumTrackAlpha) * peakHz;
    }

    // Slots no longer processed cannot drain. Retire only their histories;
    // active slots at zero depth still drain through the cancelled poles.
    void retireSlots (int count)
    {
        if (count >= slotCount_)
            return;
        for (int channel = 0; channel < numChannels_; ++channel)
        {
            auto* states = state_.data() + static_cast<std::size_t> (channel) * maxAdaptiveDeHumSlots;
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
        for (int harmonic = 1; harmonic <= settings_.harmonicCount && count < maxAdaptiveDeHumSlots; ++harmonic)
        {
            const double frequency = trackedFundamental_ * (static_cast<double> (harmonic));
            if (frequency <= 0.0 || frequency >= nyquist * 0.9)
                continue;
            goertzelRc_[count] = 2.0 * std::cos (2.0 * std::numbers::pi * frequency / sampleRate_);
            const double depth = depthSmoothers_[count].value();
            coefficients_[count] = designSlot (frequency, depth, settings_.q);
            dirty_ |= ! depthSmoothers_[count].isSettled();
            ++count;
        }
        for (int slot = count; slot < maxAdaptiveDeHumSlots; ++slot)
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

    struct SlotState
    {
        double envelope = 0.0;
        double profile = -120.0;
        bool engaged = true;
        bool hasRead = false;
        int profileCount = 0;
        int hopsSinceStart = 0;
    };

    double sampleRate_ = 0.0;
    int numChannels_ = 0;
    double latencySec_ = 0.0;
    int delaySamples_ = 0;
    DelayLine delayLine_;
    std::vector<BiquadState> state_;
    std::array<BiquadCoefficients, maxAdaptiveDeHumSlots> coefficients_ {};
    std::array<Smoother, maxAdaptiveDeHumSlots> depthSmoothers_ {};
    std::array<double, maxAdaptiveDeHumSlots> goertzelRc_ {};
    std::array<std::array<double, 2>, maxAdaptiveDeHumSlots> goertzels_ {};

    // The band scan: one Goertzel per bin, over the same window, updated every sample. The notch centres
    // follow the peak; the band is fixed at prepare/setSettings time and the bins hold absolute frequencies.
    std::array<double, maxAdaptiveDeHumScanBins> scanRc_ {};
    std::array<double, maxAdaptiveDeHumScanBins> scanBinHz_ {};
    // Independent contiguous lanes let the compiler vectorise the scan.
    std::array<double, maxAdaptiveDeHumScanBins> scanFirst_ {}, scanSecond_ {};
    int scanBinCount_ = 0;
    double scanBandFrom_ = 0.0;
    double scanBandTo_ = 0.0;

    // The sliding window of smoothed reads, per slot, capped at 512 hops.
    std::array<std::vector<double>, maxAdaptiveDeHumSlots> profileRings_ {};

    // Fixed-size scratch for the per-slot median — no allocation inside process().
    std::array<double, 512> scratch_ {};
    std::array<int, maxAdaptiveDeHumSlots> head_ {};

    std::array<SlotState, maxAdaptiveDeHumSlots> slotStates_ {};

    int hopsPerWindow_ = 0;
    int slotCount_ = 0;
    int engagedCount_ = 0;
    // One cycle makes the detector insensitive to the sine's starting phase.
    // Retain the old minimum for high centres. Bound invalid setup values.
    int period (double hz) const
    {
        return std::max (adaptiveDeHumWindowSamples, static_cast<int> (std::round (
            std::clamp (sampleRate_, 0.0, 384000.0) / std::max (1.0, hz))));
    }

    int detectorSamples_ = adaptiveDeHumWindowSamples;
    bool dirty_ = true;
    int hopCount_ = 0;
    int scanWindowSamples_ = 0;
    int scanWindowCount_ = 0;
    double scanTotalPower_ = 0.0;
    double trackedFundamental_ = 0.0;
    double confidence_ = 0.0;
    int consecutiveConfident_ = 0;
    bool prepared_ = false;
    AdaptiveDeHumSettings settings_ {};
};

} // namespace plugkit::dynamics
