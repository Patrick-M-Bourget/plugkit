#pragma once

// New in plugkit: the spectral denoise, P5 of docs/noise-reduction.md. Where the de-hum stages (P2/P3/P4)
// remove a tonal hum from a small set of slots, this stage removes the broadband hiss underneath it: the
// audio is cut into overlapping Hann windows, one window is denoised per hop, and the denoised windows are
// overlapped back in place. It is a real-time stage — one FFT pair per channel per hop, in float — and it
// does NOT try to reproduce a proprietary spectral-denoise mode: the gain computer is a simple, honest
// choice between Wiener and spectral subtraction, with the artefacts this produces documented instead of
// hidden.
//
// What it does:
// - The STFT. A power-of-two window of real audio (windowSize_, default 4096 — 10.7 Hz/bin at 44.1 kHz,
//   or 1024 for monitoring at 43 Hz/bin) with a Hann window and a hop of half the window, so each
//   position is covered by exactly two windows and their weights sum to exactly 1. The window is the
//   same Hann convention as plugkit::SpectralAnalyzer, so the stage's unchanged-signal reconstruction
//   is bounded, not exact — the tests verify the bound, never equality.
// - The profile. A per-bin dBFS level, one value per bin from DC to Nyquist, set by settings: a quiet
//   section's noise floor. dBFS here means the stage's normalized convention: the FFT is raw (unnormalized),
//   so a bin-centred sine of amplitude 1 reads a raw magnitude of W/4; the stage converts the profile
//   to its internal raw power by multiplying by (W/4)^2, so a bin-centred full-scale sine reads exactly
//   0 dB. The stage removes up to the profile, then floors (see floorDb_). An empty
//   profile removes nothing — the settings carry the honesty that the stage never invents a noise floor
//   out of the audio it is processing (snapshotting is a UI concern, not the stage's).
// - The gain computer. Two selectable algorithms, both applied per bin to the positive-frequency
//   half of the spectrum — the positive bins are scaled by a real gain factor (phase preserved), and the
//   negative-frequency bins are then restored as the exact conjugates of the scaled positive bins, so
//   the spectrum stays Hermitian and the inverse FFT gives a real, phase-preserving output.
//   - Wiener (spectral MMSE): gain = max(1 - profile_power / |X|^2, 0). A bin at or under the floor is
//     silenced; a bin far above it passes nearly untouched.
//   - Spectral subtraction (Boll): clean_magnitude = sqrt(max(|X|^2 - subtraction_factor * profile_power,
//     0)). Subtracts a fixed multiple of the floor from the observed power before the clamp, keeping phase.
//   Both then clamp the output magnitude so the stage never removes more than floorDb_ below the profile
//   floor — the roadmap's "raising the floor at audio depth" mitigation — which keeps the artefact small
//   at the cost of leaving a little noise behind. The clamped magnitude is also never above the input
//   magnitude: a bin already below (or within) the floor passes through, never amplified.
// - The streaming. The audio lags the detector by exactly one window: the stage writes the block into an
//   internal ring and, after each completed window, reads the block back one window later. The reported
//   latency is that window (4096 samples at 44.1 kHz is 93 ms, 1024 is 23 ms) — never the hop. A block
//   larger than the window is processed in slices, so the stage's block-size contract is honest for any
//   host.
// - Legacy setSettings bypass. Disabled settings (or an enabled stage with an empty profile) skip the stage entirely:
//   the audio is passed through bit for bit, with no delay reported. No FFT runs, nothing is read.
//
// - prepareUpdates opts into fixed latency. Empty profiles and zero Amount use the
//   aligned dry input. Changes blend gains on the same spectrum over two hops.
//
// With legacy settings, it does not track anything (the profile is static for the life of the stage's
// settings — re-sampling it is a UI concern, not the stage's), it does not clamp signal in the time
// domain, and it does not claim a null check it cannot meet: the unchanged-signal path is verified by an
// RMS error bound against the input (never by equality).
//
// The musical-noise artefact is the one to know up front: harsh attenuation of a broadband signal produces
// watery smears and bubbling, and this stage keeps the artefact small but does not remove it (the roadmap
// recommends light stacked passes at the plugin level, not at the stage level).

#include "plugkit/AudioBlock.h"
#include "plugkit/NoiseProfileExchange.h"
#include "plugkit/SpectralAnalyzer.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace plugkit::dynamics
{

// The largest window the stage will allocate: 8192 samples. The settings must use a power of two at or
// under this; anything larger is rejected at setSettings time.
inline constexpr int maxSpectralDenoiseWindow = 8192;

enum class SpectralDenoiseMode : std::uint8_t
{
    wiener = 0,
    subtraction = 1
};

// What a spectral denoise plays. The profile is per bin from DC to Nyquist, in dBFS, at windowSize_/2 + 1
// values — the quiet-section floor. `floorDb` is the mitigation: how far below the profile the stage may
// remove the noise, in dB (0 = full removal; 12 = the roadmap's "raise the floor at audio depth").
// `hopSize` must be exactly `windowSize / 2` — 50 % overlap is the only configuration with exact
// reconstruction (the Hann weights of the two covering windows sum to exactly 1 only at that hop).
struct SpectralDenoiseSettings
{
    bool enabled = false;
    int windowSize = 4096;
    int hopSize = 2048;
    SpectralDenoiseMode mode = SpectralDenoiseMode::wiener;
    std::vector<double> profileDb;
    double subtractionFactor = 1.0;
    double floorDb = 12.0;

#if defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wfloat-equal"
#endif
    bool operator== (const SpectralDenoiseSettings&) const = default;
#if defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif
};

struct SpectralDenoiseControls
{
    float amount = 1.0f;
    float sensitivityDb = 0.0f;
    float floorDb = 12.0f;
    SpectralDenoiseMode mode = SpectralDenoiseMode::wiener;
    bool operator== (const SpectralDenoiseControls&) const = default;
};

class SpectralDenoiseStage
{
public:
    explicit SpectralDenoiseStage () : analyzer_ (4096) {}

    // Allocates the rings and scratch at the max window for the channels given. Called once with the
    // host's channel count; the rings outlive the settings' windowSize, which the stage uses as a subset.
    void prepare (double sampleRate, int numChannels)
    {
        exchange_ = nullptr;
        sampleRate_ = sampleRate;
        numChannels_ = std::max (numChannels, 0);
        // Three windows of slots, not two: the window covering a reused position would otherwise
        // be able to complete in the same chunk that emits the previous tenant of its slot (at
        // the exact equality case), corrupting the output. Three windows makes that completion
        // require totalIn_ >= position + slots, which the emission chunk never reaches.
        const std::size_t slots = static_cast<std::size_t> (maxSpectralDenoiseWindow * 3);
        inRing_.assign (static_cast<std::size_t> (numChannels_), std::vector<float> (slots, 0.0f));
        outRing_.assign (static_cast<std::size_t> (numChannels_), std::vector<float> (slots, 0.0f));
        spectrum_.assign (static_cast<std::size_t> (maxSpectralDenoiseWindow), { 0.0f, 0.0f });
        windowed_.assign (static_cast<std::size_t> (maxSpectralDenoiseWindow), 0.0f);
        denoised_.assign (static_cast<std::size_t> (maxSpectralDenoiseWindow), 0.0f);
        resetState ();
        prepared_ = true;
    }

    // Takes the settings, validates them and rebuilds the stage for the new window. Between blocks;
    // allocates for the new window. `snap` is accepted for interface parity with the gliding stages —
    // there is nothing to glide, so it has no effect.
    void setSettings (const SpectralDenoiseSettings& settings, bool snap = false)
    {
        if (settings.windowSize < 2 || (settings.windowSize & (settings.windowSize - 1)) != 0
            || settings.windowSize > maxSpectralDenoiseWindow)
            throw std::invalid_argument ("SpectralDenoiseStage: windowSize must be a power of two at or under maxSpectralDenoiseWindow");
        if (settings.hopSize < 1 || settings.hopSize != settings.windowSize / 2)
            throw std::invalid_argument ("SpectralDenoiseStage: hopSize must be exactly windowSize / 2 (50 % overlap) — the only configuration with exact reconstruction");
        const std::size_t numBins = static_cast<std::size_t> (settings.windowSize / 2 + 1);
        if (! settings.profileDb.empty() && settings.profileDb.size() != numBins)
            throw std::invalid_argument ("SpectralDenoiseStage: profileDb must hold windowSize/2 + 1 values");
        for (const auto db : settings.profileDb)
            if (db > 0.0)
                throw std::invalid_argument ("SpectralDenoiseStage: profileDb above 0 dBFS is not a noise floor");
        if (settings.floorDb < 0.0)
            throw std::invalid_argument ("SpectralDenoiseStage: floorDb must not be negative");

        exchange_ = nullptr;
        settings_ = settings;
        windowSize_ = settings.windowSize;
        hopSize_ = settings.hopSize;
        analyzer_ = SpectralAnalyzer<float> (windowSize_);
        // The dBFS profile is normalized (4/W scale); the internal FFT is raw, so the profile must be
        // converted to raw power before use: a normalized power of 1.0 is a raw power of (W/4)^2.
        const float normalization = static_cast<float> (windowSize_) / 4.0f;
        const float rawFactor = normalization * normalization;
        profilePower_.assign (numBins, 0.0f);
        for (std::size_t k = 0; k < numBins; ++k)
            if (! settings.profileDb.empty())
                profilePower_[k] = static_cast<float> (std::pow (10.0, settings.profileDb[k] / 10.0)) * rawFactor;
        resetState ();
    }

    // Off thread. Supply a fresh exchange that outlives this stream. No subsequent
    // setSettings or prepare until the stream stops. One FFT plan serves every update.
    void prepareUpdates (NoiseProfileExchange& exchange)
    {
        prepare (exchange.sampleRate, exchange.numChannels);
        SpectralDenoiseSettings settings;
        settings.windowSize = exchange.windowSize;
        settings.hopSize = exchange.windowSize / 2;
        setSettings (settings);
        exchange_ = &exchange;
        nextPower_.assign (profilePower_.size(), 0.0f);
        requested_ = {};
        current_ = next_ = {};
        halfway_ = false;
    }

    // Audio thread. Coalesce scalar changes until the next available hop.
    bool setControls (SpectralDenoiseControls controls) noexcept
    {
        if (! exchange_ || ! std::isfinite (controls.amount) || ! std::isfinite (controls.sensitivityDb)
            || ! std::isfinite (controls.floorDb) || (controls.mode != SpectralDenoiseMode::wiener
                && controls.mode != SpectralDenoiseMode::subtraction))
            return false;
        controls.amount = std::clamp (controls.amount, 0.0f, 1.0f);
        controls.sensitivityDb = std::clamp (controls.sensitivityDb, -12.0f, 12.0f);
        controls.floorDb = std::clamp (controls.floorDb, 0.0f, 30.0f);
        requested_ = controls;
        return true;
    }

    void startRun() {}

    // The opt-in path always advances its delay, even without a profile.
    bool active() const { return exchange_ || (settings_.enabled && ! settings_.profileDb.empty()); }
    int latencySamples() const { return active() ? windowSize_ : 0; }
    double latencySeconds() const { return static_cast<double> (latencySamples()) / (sampleRate_ > 0.0 ? sampleRate_ : 1.0); }

    // Processes block in place for every channel. No allocation. Blocks larger than the window are
    // processed in slices, so any host block size is honest.
    void process (AudioBlock block)
    {
        if (! prepared_ || numChannels_ == 0 || ! active())
            return;
        const int channels = std::min (block.numChannels, numChannels_);
        const int W = windowSize_;
        const int B = block.numSamples;
        const int slots = static_cast<int> (inRing_[0].size());

        for (int chunkStart = 0; chunkStart < B; chunkStart += W)
        {
            const int chunkLength = std::min (W, B - chunkStart);
            const long long b = totalIn_;

            // Write the chunk's samples into the rings. The ring's index is the position modulo the
            // slot count: a sample's slot is its address.
            for (int i = 0; i < chunkLength; ++i)
            {
                const auto index = static_cast<std::size_t> ((b + i) % static_cast<long long> (slots));
                for (int ch = 0; ch < channels; ++ch)
                    inRing_[static_cast<std::size_t> (ch)][index] = block.channels[ch][chunkStart + i];
            }
            totalIn_ = b + chunkLength;

            // Complete every window whose final sample has been written.
            while (windowsCompleted_ * hopSize_ + windowSize_ <= totalIn_)
            {
                completeWindow (windowsCompleted_, channels);
                ++windowsCompleted_;
            }

            // Emit this chunk's output: the block's positions, one window behind. Each position's
            // slot is zeroed after its read — the slot is reused by a future position (the ring is
            // finite), and only a fully-accumulated sum is a valid output.
            for (int i = 0; i < chunkLength; ++i)
            {
                const long long p = b - W + i;
                if (p >= 0)
                {
                    const int slot = static_cast<int> (p % static_cast<long long> (slots));
                    for (int ch = 0; ch < channels; ++ch)
                    {
                        // The first window covers the virtual zeros [0, hopSize_) — those positions are not
                        // real audio, and the window's reconstruction spreads the spectral processing
                        // beyond the window's true extent. They are suppressed at emission (and still
                        // cleared from the ring) so the startup ramp is honestly silent, never nonzero
                        // samples ahead of the first input.
                        auto& wet = outRing_[ch][slot];
                        // The update path overlap-adds only the correction to aligned dry.
                        // A zero correction preserves even the sign bit of a dry zero.
                        float result = wet;
                        if (exchange_)
                        {
                            const float dry = inRing_[ch][slot];
                            result = wet == 0.0f ? dry : dry + wet;
                        }
                        block.channels[ch][chunkStart + i] = p < hopSize_ ? 0.0f : result;
                        wet = 0.0f;
                    }
                }
                else
                {
                    for (int ch = 0; ch < channels; ++ch)
                        block.channels[ch][chunkStart + i] = 0.0f;
                }
            }
        }
    }

private:
    void resetState()
    {
        // The first window covers a zero-padded preceding half-window: the ring is primed so the first
        // half of the window holding position 0 is zeros, not the audio itself. Without this, the first
        // window's positions are covered by the window only at the ramp of the Hann weight (sin^2(0) == 0),
        // and every impulse in the first half of the window reconstructs at a fraction of its amplitude.
        // The priming shifts the position model by one hop: audio position j sits at ring position
        // j + hopSize_, so window 0 covers [0, windowSize_) = the virtual zeros + the first half window of
        // audio, and the output keeps the same one-window latency (the first half of the output is the
        // first window's positions, one window behind the input).
        totalIn_ = hopSize_;
        windowsCompleted_ = 0;
        for (auto& ring : inRing_)
            std::fill (ring.begin(), ring.end(), 0.0f);
        for (auto& ring : outRing_)
            std::fill (ring.begin(), ring.end(), 0.0f);
    }

    struct GainState
    {
        SpectralDenoiseControls controls;
        bool enabled = false;
        float sensitivity = 1, floor = 0;
    };

    // First hop uses equal weights. The following hop commits the target before
    // looking for more work. Rapid A/B/C changes cannot truncate an in-flight fade.
    void advanceUpdate() noexcept
    {
        if (halfway_)
        {
            current_ = next_;
            profilePower_.swap (nextPower_);
            halfway_ = false;
            return;
        }
        const auto* update = exchange_->consume();
        if (! update && requested_ == current_.controls)
            return;
        next_.controls = requested_;
        next_.enabled = update ? update->state.active : current_.enabled;
        next_.sensitivity = std::pow (10.0f, requested_.sensitivityDb / 10.0f);
        next_.floor = std::pow (10.0f, -requested_.floorDb / 20.0f);
        if (update)
            std::copy_n (update->power.begin(), nextPower_.size(), nextPower_.begin());
        else
            std::copy (profilePower_.begin(), profilePower_.end(), nextPower_.begin());
        halfway_ = true;
    }

    static float gain (float power, float inputMag, float profile, SpectralDenoiseMode mode,
                       float subtraction, float floor) noexcept
    {
        const float magnitude = mode == SpectralDenoiseMode::wiener
            ? inputMag * std::max (1.0f - profile / std::max (power, 1.0e-12f), 0.0f)
            : std::sqrt (std::max (power - subtraction * profile, 0.0f));
        const float minimum = std::min (std::sqrt (profile) * floor, inputMag);
        return std::max (magnitude, minimum) / std::max (inputMag, 1.0e-12f);
    }

    float correction (const GainState& state, float normalized, float power, float inputMag) const noexcept
    {
        if (! state.enabled || state.controls.amount == 0)
            return 0;
        const float reference = windowSize_ / 4.0f;
        const float profile = std::min (normalized * state.sensitivity, 1.0f) * reference * reference;
        return state.controls.amount * (gain (power, inputMag, profile, state.controls.mode, 1, state.floor) - 1);
    }

    void completeWindow (long long k, int channels)
    {
        const int W = windowSize_;
        const long long base = static_cast<long long> (k) * hopSize_;
        // The input and output rings have equal capacity, at least one full window.
        // Split at the wrap so both window operations can use contiguous samples.
        const int slots = static_cast<int> (inRing_[0].size());
        const int start = static_cast<int> (base % slots);
        const int first = std::min (W, slots - start);
        const int numBins = W / 2 + 1;
        if (exchange_)
        {
            advanceUpdate();
            // The input ring continues to advance. An absent correction contributes
            // zero to overlap-add, leaving the preceding frame's tail intact.
            if (! halfway_ && (! current_.enabled || current_.controls.amount == 0))
                return;
        }
        const float floor = exchange_ ? 0.0f : std::pow (10.0f, static_cast<float> (-settings_.floorDb / 20.0));

        for (int ch = 0; ch < channels; ++ch)
        {
            auto& inRing = inRing_[static_cast<std::size_t> (ch)];
            auto& outRing = outRing_[static_cast<std::size_t> (ch)];

            // The window, windowed.
            for (int i = 0; i < first; ++i)
                windowed_[static_cast<std::size_t> (i)] = inRing[static_cast<std::size_t> (start + i)] * analyzer_.windowWeight (i);
            for (int i = first; i < W; ++i)
                windowed_[static_cast<std::size_t> (i)] = inRing[static_cast<std::size_t> (i - first)] * analyzer_.windowWeight (i);

            analyzer_.forward (windowed_.data(), spectrum_.data());

            // The gain computer, per bin.
            for (int bin = 0; bin < numBins; ++bin)
            {
                const auto& mag = spectrum_[static_cast<std::size_t> (bin)];
                const float power = static_cast<float> (mag.real() * mag.real() + mag.imag() * mag.imag());
                const float inputMag = std::sqrt (power);
                float scale;
                if (exchange_)
                {
                    scale = correction (current_, profilePower_[bin], power, inputMag);
                    if (halfway_)
                        scale = 0.5f * (scale + correction (next_, nextPower_[bin], power, inputMag));
                }
                else
                    scale = gain (power, inputMag, profilePower_[bin], settings_.mode,
                                  static_cast<float> (settings_.subtractionFactor), floor);
                spectrum_[static_cast<std::size_t> (bin)] = { mag.real() * scale, mag.imag() * scale };
            }

            // Restore conjugate symmetry: a real input's spectrum is Hermitian, and the mirroring above
            // covered only the positive-frequency bins — without this, the inverse FFT would mix the
            // original (unmodified) negative-frequency bins back in, so the denoised output would carry a
            // corrupt real/imaginary mix instead of a real, phase-preserving signal.
            spectrum_[0] = { spectrum_[0].real(), 0.0f };
            spectrum_[static_cast<std::size_t> (numBins - 1)] = { spectrum_[static_cast<std::size_t> (numBins - 1)].real(), 0.0f };
            for (int bin = numBins; bin < W; ++bin)
                spectrum_[static_cast<std::size_t> (bin)] = std::conj (spectrum_[static_cast<std::size_t> (W - bin)]);

            analyzer_.inverse (spectrum_.data(), denoised_.data());

            // The overlap-add: the IFFT of the windowed signal carries the window's weight ONCE
            // (it is applied on encode only), and the two covering windows' weights sum to exactly
            // 1 — so the unmodified path reconstructs the input up to the float FFT error. Re-applying
            // the window here would square it and halve the amplitude at some positions.
            for (int i = 0; i < first; ++i)
                outRing[static_cast<std::size_t> (start + i)] += denoised_[static_cast<std::size_t> (i)];
            for (int i = first; i < W; ++i)
                outRing[static_cast<std::size_t> (i - first)] += denoised_[static_cast<std::size_t> (i)];
        }
    }

    // The exchange is owned by the caller. Only the render thread reads the gain states.
    NoiseProfileExchange* exchange_ = nullptr;
    SpectralDenoiseControls requested_;
    GainState current_, next_;
    bool halfway_ = false;
    std::vector<float> nextPower_;
    SpectralDenoiseSettings settings_;

    double sampleRate_ = 44100.0;
    int numChannels_ = 0;

    int windowSize_ = 4096;
    int hopSize_ = 2048;

    // The rings. The index is the position modulo the slots, so a position's slot is its address.
    std::vector<std::vector<float>> inRing_;
    std::vector<std::vector<float>> outRing_;

    // Scratch, reused every window — never allocated in process.
    std::vector<std::complex<float>> spectrum_;
    std::vector<float> windowed_;
    std::vector<float> denoised_;

    SpectralAnalyzer<float> analyzer_;

    std::vector<float> profilePower_; // raw FFT power for legacy settings, normalized power for updates

    // Streaming state, monotonic since the last resetState.
    long long totalIn_ = 0;
    long long windowsCompleted_ = 0;

    bool prepared_ = false;
};

} // namespace plugkit::dynamics
