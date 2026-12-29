# Changelog

Changes from this development line onward are recorded here. Earlier history remains in the git log and tags; it is not backfilled.

## Unreleased

- Spectral analysis prepares the radix-2 complex roots at construction and processes consecutive butterfly pairs together. This removes trigonometric calls from the audio callback.

- Gated and adaptive hum detectors now integrate a full mains cycle at high sample rates. This reduces phase-dependent false opening and closing. The detector response at 50/60 Hz now takes 20/16.7 ms per read. Both banks reuse settled notch designs.

### Added
- Drum-bleed validation harness: deterministic seeded fixtures, an authorization manifest, event matching and scoring, and the offline `bleed-render` command (#514).

- GateStage supports opt-in response styles and EnvelopeInset can draw a custom rise. Existing consumers keep the Classic response.

- Added optional PresetData callbacks for non-parameter settings in user presets, A/B comparisons, undo, redo and host sessions.
- Added NoiseView with live spectrum, independent saved and capture overlays, harmonic markers, optional confidence and a Gallery specimen.

- `SpectralDenoiseStage::prepareUpdates` keeps latency fixed during profile changes. `NoiseProfileExchange` hands off learned measurements and immutable snapshots. `NoiseProfileCodec` validates portable V1 profiles.

- `plugkit::dynamics::NoiseProfileLearner` measures a three-second noise-only interval for the spectral denoiser. A rejected or cancelled measurement leaves the accepted profile intact.

- `plugkit::dynamics::DeHumStage.h`: the static notch bank (static de-hum): one finite-depth matched notch per harmonic of a fundamental, applied to every channel the same way, the depth gliding on the run grid, bypass bit for bit ([#477](https://github.com/Patrick-M-Bourget/plugkit/issues/477))
- `plugkit::dynamics::GatedDeHumStage.h`: the gated de-hum (dynamic de-hum): the same notch bank, with a Goertzel detector per slot (256-sample window, one-pole read, hysteresis) that closes a slot's notch — the depth glides to 0 — when the read rises above the noise profile, and re-engages when it falls back below it; shared bank profile, zero latency, bit-for-bit silent at the off state ([#478](https://github.com/Patrick-M-Bourget/plugkit/issues/478))
- `plugkit::dynamics::AdaptiveDeHumStage.h`: the adaptive de-hum (P4): the same notch bank behind a configurable delay line — zero latency by default, a multi-second fixed processing delay on request (the detector, the track and the notches all run on that delayed audio, bit-for-bit delayed at bypass), the notch centres tracking a drifting fundamental by a band scan (1 Hz bins over a window fixed by duration, ~85 ms, parabolic sub-bin interpolation, lobe-free background median, confidence-gated, moves only after three consecutive confident windows), and a learned per-slot profile (median of the smoothed read over a ~2 s window, hysteresis gate, skipped for effectively-silent reads). The track is never moved below the confidence floor, and the confidence meter reports how certain the scan is. Global Bypass keeps the delay and reports the full latency ([#480](https://github.com/Patrick-M-Bourget/plugkit/issues/480))
- `plugkit::dynamics::SpectralDenoiseStage.h`: the broadband spectral denoise (P5), real-time: the audio cut into overlapping Hann windows (50 % overlap — the only hop-to-window ratio with exact reconstruction, enforced at settings time), each window denoised in float against a per-bin quiet-section profile (selectable Wiener or spectral-subtraction gain computer, phase-preserving with the negative-frequency bins restored as exact conjugates, never removing more than `floorDb` below the profile and never amplifying a bin above the input), overlapped back in place one window behind the detector, one FFT pair per hop per channel, in place and allocation-free. `plugkit::SpectralAnalyzer` (`dsp/include/plugkit/SpectralAnalyzer.h`) is the radix-2 FFT copied from the test file, templated over the scalar so the stage runs float and the tests keep double. The startup ramp is honest (positions below the window are zero-filled), the reported latency is the window (never the hop), and the bypass passes the audio bit for bit with zero latency ([#481](https://github.com/Patrick-M-Bourget/plugkit/issues/481))

### Changed

- Noise1 redraws less of its spectrum, and Reverb1 and shared control panels skip invisible detail ([#668](https://github.com/Patrick-M-Bourget/plugkit/pull/668)).

### Fixed

- Reverb Decay moves smoothly between feedback gain updates, reducing extra tones during automation ([#666](https://github.com/Patrick-M-Bourget/plugkit/pull/666)).
- Arc sliders now accept clicks across the twelve o’clock position, including the ends of the arc. ([#651](https://github.com/Patrick-M-Bourget/plugkit/pull/651))
- `plugkit::dynamics::AdaptiveDeHumStage.h` (P4): the winner-less scan return now resets the confidence state — the meter reported a stale 1.0 through exact digital silence and the three-consecutive-window requirement survived the gap, so when a new tone returned the track moved straight toward it on the first window; the return now sets confidence to 0, resets the consecutive-window counter and the accumulated power, and the track re-earns its move after the silence ([#480](https://github.com/Patrick-M-Bourget/plugkit/issues/480))
- `plugkit::dynamics::AdaptiveDeHumStage.h` (P4): the latency default is now zero — the detector, the track and the notches all run on the same (in-place) audio, so a stage that adds no delay by default reports zero latency; the delay line is still configurable at construction (a consumer needing the vendor-documented archival fixed processing delay — ~2,000 ms — passes it explicitly), kept through bypass, and `latencySamples()` still reports the configured latency either way ([#480](https://github.com/Patrick-M-Bourget/plugkit/issues/480))
- `plugkit::dynamics::SpectralDenoiseStage.h` (P5): the virtual positions [0, hopSize) are now suppressed at emission — the first window's reconstruction spreads the spectral processing beyond its true extent, so audio before the declared latency carried a −32.2 dBFS smear (active profile, 1 kHz sine, 48 kHz) instead of silence; the pre-latency output is now exactly zero with an active profile, while the ring slots are still cleared and the impulse tests still reconstruct at full amplitude ([#481](https://github.com/Patrick-M-Bourget/plugkit/issues/481))
- `plugkit::dynamics::AdaptiveDeHumStage.h` (P4): the background is now estimated beyond the band's edges (a full lobe width past each edge, so the bins just outside the band are never inside the winner's lobe) with peak selection still inside the band — a narrow band near the centre of a typical 45–75 Hz band (a 58 or 62 Hz tone) previously scored zero confidence and the notches never tracked (a 2-Hz band or less still reports zero confidence and holds the track); the background-bin exclusion is now 2.0 resolutions (~23.5 Hz) of the winner, past the 2 % lobe level — 1.5 resolutions left sidelobe-contaminated bins in the floor ([#480](https://github.com/Patrick-M-Bourget/plugkit/issues/480))
- `plugkit::dynamics::AdaptiveDeHumStage.h` (P4): the scan window is now fixed by duration, not sample count — ~85 ms (`adaptiveDeHumScanWindowSeconds`) — so the ~11.7 Hz Rayleigh resolution is the same at every sample rate (44.1/48/96/192 kHz) instead of 85/43/21/10.6 ms (the 4,096-sample window the review flagged as lost tracking at 96/192 kHz); the confidence background is now the median of the **lobe-free** bins — every bin within 2.0 resolutions of the winning peak is excluded from the background, not counted against it (an energy-ratio exclusion backfired — it excluded the clean band's moderate bins and left only the near-zero floor bins, a false hundreds-x prominence); a narrow band that cannot establish an honest background (fewer than `adaptiveDeHumMinBackgroundBins`, 6, after the lobe exclusion) now reports zero confidence and holds the track — the defined behaviour for too-narrow a band, not a stale peak; and an effectively silent scan window (mean-square RMS at or below −80 dBFS, `adaptiveDeHumScanSilentDb`) reports zero confidence and holds the track — the prominence model is ratio-based and cannot tell a full-scale tone from a −120 dBFS one, so the scan-side silence is gated on the absolute level, the same hold the gate applies downstream ([#480](https://github.com/Patrick-M-Bourget/plugkit/issues/480))
- `plugkit::dynamics::SpectralDenoiseStage.h` (P5): the first analysis window is now zero-padded to cover the preceding half-window — the ring is primed with `hopSize_` virtual zeros before the first sample, so window 0 covers the virtual zeros plus the first half window (audio position 0 sits at ring position `hopSize_`), and an impulse at the first sample reconstructs at full amplitude (0.000 before); the output keeps the same one-window latency ([#481](https://github.com/Patrick-M-Bourget/plugkit/issues/481))
- `plugkit::dynamics::SpectralDenoiseStage.h` (P5): the gain computer now restores the negative-frequency bins as exact conjugates of the scaled positive bins (DC and Nyquist real) instead of leaving the original unscaled negative half — the spectrum stays Hermitian and the inverse FFT gives a real, phase-preserving output, so a bin-centred tone is attenuated far past the ~6.02 dB the broken symmetry allowed; the floor magnitude is now clamped to the input magnitude, so a signal at or below the floor passes through untouched instead of being amplified to the floor (measured ~3.3× amplification before, ~1.00× after); any hop that is not exactly windowSize/2 is rejected at settings time (hop = window/4 and hop = window were both accepted) ([#481](https://github.com/Patrick-M-Bourget/plugkit/issues/481))
- `plugkit::dynamics::AdaptiveDeHumStage.h` (P4): the detector, track and notches now all run on the delayed audio (the detectors listened to the live input while the notches were applied to the delayed audio, so the track followed a frequency 2 s ahead of the audio being processed — a sweep was attenuated by only 0.11 dB; now the sweep is attenuated by ~7.9 dB in the tail); the confidence is now the peak's prominence over the broadband median of the other bins (zero at 15×, one at 50×) gated by three consecutive confident windows — white noise scores 0.0 % of windows at or above the 0.5 floor (76 % before); and reads that are effectively silence (under −80 dB) are skipped — no profile write, no gate update — so the delay line's fill never teaches the profile silence or disengages the notches ([#480](https://github.com/Patrick-M-Bourget/plugkit/issues/480))
- The EQ slope menu now keeps the selected value checked after a parameter round trip, including 30 dB/oct. ([#652](https://github.com/Patrick-M-Bourget/plugkit/pull/652))

<!-- Release entry template:
## [vMAJOR.MINOR.PATCH] - YYYY-MM-DD

### Added
- User-visible addition ([#PR](https://github.com/Patrick-M-Bourget/plugkit/pull/PR))

### Changed
- User-visible change ([#PR](https://github.com/Patrick-M-Bourget/plugkit/pull/PR))

### Fixed
- User-visible fix ([#PR](https://github.com/Patrick-M-Bourget/plugkit/pull/PR))
-->
