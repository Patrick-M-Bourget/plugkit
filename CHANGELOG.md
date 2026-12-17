# Changelog

Changes from this development line onward are recorded here. Earlier history remains in the git log and tags; it is not backfilled.

## Unreleased

### Added

- `plugkit::dynamics::DeHumStage.h`: the static notch bank (static de-hum): one finite-depth matched notch per harmonic of a fundamental, applied to every channel the same way, the depth gliding on the run grid, bypass bit for bit ([#477](https://github.com/Patrick-M-Bourget/plugkit/issues/477))
- `plugkit::dynamics::GatedDeHumStage.h`: the gated de-hum (dynamic de-hum): the same notch bank, with a Goertzel detector per slot (256-sample window, one-pole read, hysteresis) that closes a slot's notch — the depth glides to 0 — when the read rises above the noise profile, and re-engages when it falls back below it; shared bank profile, zero latency, bit-for-bit silent at the off state ([#478](https://github.com/Patrick-M-Bourget/plugkit/issues/478))
- `plugkit::dynamics::AdaptiveDeHumStage.h`: the adaptive de-hum (P4): the same notch bank behind a 2 s delay line (the detector, the track and the notches all run on that delayed audio, bit-for-bit delayed at bypass), the notch centres tracking a drifting fundamental by a band scan (1 Hz bins over a 4,096-sample window, parabolic sub-bin interpolation, confidence-gated, moves only after three consecutive confident windows), and a learned per-slot profile (median of the smoothed read over a ~2 s window, hysteresis gate, skipped for effectively-silent reads). The track is never moved below the confidence floor, and the confidence meter reports how certain the scan is. Global Bypass keeps the delay and reports the full latency ([#480](https://github.com/Patrick-M-Bourget/plugkit/issues/480))
- `plugkit::dynamics::SpectralDenoiseStage.h`: the broadband spectral denoise (P5), real-time: the audio cut into overlapping Hann windows (50 % overlap — the only hop-to-window ratio with exact reconstruction, enforced at settings time), each window denoised in float against a per-bin quiet-section profile (selectable Wiener or spectral-subtraction gain computer, phase-preserving with the negative-frequency bins restored as exact conjugates, never removing more than `floorDb` below the profile and never amplifying a bin above the input), overlapped back in place one window behind the detector, one FFT pair per hop per channel, in place and allocation-free. `plugkit::SpectralAnalyzer` (`dsp/include/plugkit/SpectralAnalyzer.h`) is the radix-2 FFT copied from the test file, templated over the scalar so the stage runs float and the tests keep double. The startup ramp is honest (positions below the window are zero-filled), the reported latency is the window (never the hop), and the bypass passes the audio bit for bit with zero latency ([#481](https://github.com/Patrick-M-Bourget/plugkit/issues/481))

### Changed

### Fixed
- `plugkit::dynamics::SpectralDenoiseStage.h` (P5): the gain computer now restores the negative-frequency bins as exact conjugates of the scaled positive bins (DC and Nyquist real) instead of leaving the original unscaled negative half — the spectrum stays Hermitian and the inverse FFT gives a real, phase-preserving output, so a bin-centred tone is attenuated far past the ~6.02 dB the broken symmetry allowed; the floor magnitude is now clamped to the input magnitude, so a signal at or below the floor passes through untouched instead of being amplified to the floor (measured ~3.3× amplification before, ~1.00× after); any hop that is not exactly windowSize/2 is rejected at settings time (hop = window/4 and hop = window were both accepted) ([#481](https://github.com/Patrick-M-Bourget/plugkit/issues/481))
- `plugkit::dynamics::AdaptiveDeHumStage.h` (P4): the detector, track and notches now all run on the delayed audio (the detectors listened to the live input while the notches were applied to the delayed audio, so the track followed a frequency 2 s ahead of the audio being processed — a sweep was attenuated by only 0.11 dB; now the sweep is attenuated by ~7.9 dB in the tail); the confidence is now the peak's prominence over the broadband median of the other bins (zero at 15×, one at 50×) gated by three consecutive confident windows — white noise scores 0.0 % of windows at or above the 0.5 floor (76 % before); and reads that are effectively silence (under −80 dB) are skipped — no profile write, no gate update — so the delay line's fill never teaches the profile silence or disengages the notches ([#480](https://github.com/Patrick-M-Bourget/plugkit/issues/480))

<!-- Release entry template:
## [vMAJOR.MINOR.PATCH] - YYYY-MM-DD

### Added
- User-visible addition ([#PR](https://github.com/Patrick-M-Bourget/plugkit/pull/PR))

### Changed
- User-visible change ([#PR](https://github.com/Patrick-M-Bourget/plugkit/pull/PR))

### Fixed
- User-visible fix ([#PR](https://github.com/Patrick-M-Bourget/plugkit/pull/PR))
-->
