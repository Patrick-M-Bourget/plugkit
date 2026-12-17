# Changelog

Changes from this development line onward are recorded here. Earlier history remains in the git log and tags; it is not backfilled.

## Unreleased

### Added

- `plugkit::dynamics::DeHumStage.h`: the static notch bank (static de-hum): one finite-depth matched notch per harmonic of a fundamental, applied to every channel the same way, the depth gliding on the run grid, bypass bit for bit ([#477](https://github.com/Patrick-M-Bourget/plugkit/issues/477))
- `plugkit::dynamics::GatedDeHumStage.h`: the gated de-hum (dynamic de-hum): the same notch bank, with a Goertzel detector per slot (256-sample window, one-pole read, hysteresis) that closes a slot's notch — the depth glides to 0 — when the read rises above the noise profile, and re-engages when it falls back below it; shared bank profile, zero latency, bit-for-bit silent at the off state ([#478](https://github.com/Patrick-M-Bourget/plugkit/issues/478))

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
