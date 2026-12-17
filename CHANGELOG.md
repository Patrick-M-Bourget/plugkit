# Changelog

Changes from this development line onward are recorded here. Earlier history remains in the git log and tags; it is not backfilled.

## Unreleased

### Added

- `plugkit::dynamics::DeHumStage.h`: the static notch bank (static de-hum): one finite-depth matched notch per harmonic of a fundamental, applied to every channel the same way, the depth gliding on the run grid, bypass bit for bit ([#477](https://github.com/Patrick-M-Bourget/plugkit/issues/477))
- `plugkit::dynamics::GatedDeHumStage.h`: the gated de-hum (dynamic de-hum): the same notch bank, with a Goertzel detector per slot (256-sample window, one-pole read, hysteresis) that closes a slot's notch — the depth glides to 0 — when the read rises above the noise profile, and re-engages when it falls back below it; shared bank profile, zero latency, bit-for-bit silent at the off state ([#478](https://github.com/Patrick-M-Bourget/plugkit/issues/478))
- `plugkit::dynamics::AdaptiveDeHumStage.h`: the adaptive de-hum (P4): the same notch bank behind a 2 s lookahead delay (the detector hears the hum ahead of the output, bit-for-bit delayed at bypass), the notch centres tracking a drifting fundamental by a band scan (1 Hz bins over a 4,096-sample window, parabolic sub-bin interpolation, confidence-gated), and a learned per-slot profile (median of the smoothed read over a ~2 s window, hysteresis gate). The track is never moved below the confidence floor, and the confidence meter reports how certain the scan is. Global Bypass keeps the delay and reports the full latency ([#480](https://github.com/Patrick-M-Bourget/plugkit/issues/480))
- `plugkit::dynamics::SpectralDenoiseStage.h`: the broadband spectral denoise (P5), real-time: the audio cut into overlapping Hann windows, each window denoised in float against a per-bin quiet-section profile (selectable Wiener or spectral-subtraction gain computer, phase-preserving, never removing more than `floorDb` below the profile), overlapped back in place one window behind the detector, one FFT pair per hop per channel, in place and allocation-free. `plugkit::SpectralAnalyzer` (`dsp/include/plugkit/SpectralAnalyzer.h`) is the radix-2 FFT copied from the test file, templated over the scalar so the stage runs float and the tests keep double. The startup ramp is honest (positions below the window are zero-filled), the reported latency is the window (never the hop), and the bypass passes the audio bit for bit with zero latency ([#481](https://github.com/Patrick-M-Bourget/plugkit/issues/481))

### Changed

### Fixed

<!-- Release entry template:
## [vMAJOR.MINOR.PATCH] - YYYY-MM-DD

### Added
- User-visible addition ([#PR](https://github.com/Patrick-M-Bourget/plugkit/pull/PR))

### Changed
- User-visible change ([#PR](https://github.com/Patrick-M-Bourget/plugkit/pull/PR))

### Fixed
- User-visible fix ([#PR](https://github.com/Patrick-M-Bourget/plugkit/pull/PR))
-->
