# Drum-bleed validation harness

The reproducible fixtures, scoring and baseline for the drum-bleed suppression work (#500, under #499). This is the frozen baseline everything downstream is compared against: it proves the harness fails its deliberate controls, reproduces a seeded dry/Gate measurement from a clean checkout, and inventories real material. It is **not** the suppression algorithm — that is P9+ and is not in this milestone.

Related: [Drum bleed suppression](https://github.com/Patrick-M-Bourget/plugkit/blob/drum-bleed-plan/docs/bleed-suppression.md) (design), [Drum bleed validation plan](https://github.com/Patrick-M-Bourget/plugkit/blob/drum-bleed-plan/docs/bleed-validation.md) (metrics and thresholds), #499 (tracking), #500 (this milestone), #507 (real-material sign-off, stays open). The design and validation docs live on the `drum-bleed-plan` branch, not on main, so the links point at that branch.

## What it is

- `test-support/include/plugkit/test/Bleed.h` — seeded deterministic fixtures: isolated snare/hat/kick stems (active-region RMS calibration), known-ratio/known-offset mixtures of a target and a spill stem. The mixture applies one common headroom gain (peak normalized to −3.0 dBFS, recorded as `headroomGainDb`) and preserves both complete stems, including negative offsets, with the fixture origin shifted so both onsets fit. The six named overlapping fixtures below are built through the same `mixture()`. Plus the 14 synthetic-tier CI signals (impulses, filtered bursts, swept and decaying resonances, low kick bursts, pitched noise, cymbal-like sustained noise, DC, exact zeros, a −120 dBFS tail, clipped peaks, inverted stereo, phase shifts, silence then restart).
- `test-support/include/plugkit/test/BleedMatch.h` — one-to-one event matching (±10 ms, nearest-first, deterministic ties, ghosts never match targets) under three policies: `OnsetOnly` (timing only), `Target` (timing + the intended source) and `Articulation` (timing + source + articulation). Ghost recall is the share of the **ground-truth** ghost annotations that are matched — never the ghost flags a prediction asserts about itself.
- `test-support/include/plugkit/test/BleedScoring.h` — the metrics (spill reduction, target loss, attack peak change, waveform error, reconstruction error, sample lag, startup/final error) and the harness gates the deliberate-failure controls must fail. Regions outside the buffer produce NaN rather than a silent 0. `alignAfterFlush` returns the aligned dry/wet/removed triple or `nullopt` — a negative latency, a render shorter than the fixture, or an incomplete flush is a reject, not a best-effort trim.
- `test-support/include/plugkit/test/BleedManifest.h` — the reproducibility manifest (22 keys, strict parse), a portable SHA-256 and `manifestTemplate`.
- `test-support/include/plugkit/test/BleedWav.h` — 32-bit float WAV read and write. The reader validates the RIFF/WAVE structure, the format tag, the bits, the channel count, the sample rate, the block alignment, the declared data size against the file size, and the samples themselves (any non-finite sample is a reject) before any sample is read.
- `test-support/bleed-render/BleedRender.cpp` — the offline render command (`bleed-render`): renders the seeded fixture into 32-bit float WAVs with a manifest, prints the metrics, and re-hashes and re-derives the numbers on `verify`.
- `tests/BleedHarnessTest.cpp` — the proof that the scorer fails its deliberate controls, including a portable buffered-write/close failure (24 tests).
- `tests/BleedRenderTest.cpp` — 10 executable-level tests: the render command run as a subprocess, a fresh render exiting 0, and the verify rejecting every tampered WAV, inconsistent manifest, truncated or mis-sized WAV, non-finite sample, undecodable manifest, unity-output Gate with consistent checksums and trailing-garbage numeric / unsupported-version / inconsistent-fixture-identity manifests, and individual or combined permission/authorization tampering with a non-zero exit.

Everything is plain C++20, no JUCE. Until it is promoted into a plugin's Engine, this stays in `test-support` and the harness never links JUCE.

## The frozen Gate baseline

Frozen in code — `frozenGate()`, `frozenDetectionEq()` and `frozenGateSettingsString()` in `BleedRender.cpp` name every field explicitly, never relying on defaults — and recorded in the manifest as one `gate-settings` line, not a loose reference to a defaults struct:

| Setting | Value |
|---|---|
| `GateSettings.on` | `true` |
| `GateSettings.thresholdDb` | −40.0 |
| `GateSettings.rangeDb` | 20.0 |
| `GateSettings.inverseRatio` | 0.0 |
| `GateSettings.kneeDb` | 0.0 |
| `GateSettings.attackMs` | 1.0 |
| `GateSettings.releaseMs` | 100.0 |
| `GateSettings.holdMs` | 20.0 |
| `GateSettings.levelHoldMs` | 10.0 |
| `GateSettings.hysteresisDb` | 6.0 |
| `GateSettings.lookaheadOn` | `false` |
| `GateSettings.style` | `Classic` |
| `DetectionEq` | all bands off |
| `DetectionSource` | `Internal` |
| Measured latency | **0 samples** (lookahead off) |

That is the **Frozen default Gate** — this milestone's baseline. A second baseline exists by definition: a Tuned Gate, a deliberate later milestone. Neither is smuggled into the other; both are named and recorded, and only the frozen one is validated by this harness.

## The render command

The synthetic fixture is a mono snare target at 0 dB and a mono snare spill at −12 dB, 100 ms stems (4800 samples) at 48 kHz, offset by 0.5 s (`kSpillOffset = 24000`) — duration 0.6 s — recorded with the generator's seeds 1 (target) and 2 (spill). Both stems are placed at their exact onsets and normalized with one common headroom gain (peak → −3.0 dBFS, recorded as `headroom-gain-db: −10.2448`) so the mixture never clips. The command:

```
scripts/check.sh build            # configure + build (needs nothing but a C++20 toolchain)
./build/test-support/bleed-render render <dir>
./build/test-support/bleed-render verify <dir> <dir>/manifest
```

Outputs in `<dir>`: `dry.wav`, `gate.wav` (the frozen-Gate render, in place), `removed.wav` (dry − wet) and `manifest`. The render checks stream status after explicit close, reads all three persisted WAVs back against their rendered samples and rate, and reads the persisted manifest back against the intended text before parsing and validating it. Late buffered write failures are rejected before success is reported. `verify` is the gate: it validates the manifest's structure and checksums, re-hashes all three WAVs and requires the manifest's `checksum`, `gate-checksum` and `removed-checksum` to match them, re-derives every metric from the files on disk, cross-checks the manifest's fixture metadata (fixture-id, seeds, generator, gate-settings, offsets, annotations, duration-seconds, sample-rate, headroom-gain-db, source, channel-roles, session-id, split — string-exact) against the re-derived fixture, checks the WAVs are mono at the fixture's sample rate with the fixture's sample count, runs `alignAfterFlush`, rejects non-finite metrics, regenerates the fixture and the frozen Gate output in-process and compares every on-disk sample against them (absolute tolerance 1.0e-4, orders of magnitude below any semantic difference — this catches a bypass whose output is internally consistent yet wrong, e.g. a unity Gate with a correctly re-hashed manifest), enforces the validity gates and exits non-zero on any mismatch — so the numbers it prints are the ones the files give, not the ones the writer once printed. The spill-reduction gate (≥ 3.0 dB) is deliberately **not** enforced on this baseline: the frozen Gate is un-tuned by definition, so the verify reports the gate result as informational only and never rejects on it. The render is deterministic: two runs produce byte-identical WAVs and the same manifest.

Observed on this branch (macOS, arm64, release build, `scripts/check.sh build`):

```
dry.wav:     sha256:be0fb0561ea096f36b3ed072d51e9b5a7522516668958b36153bfbf3b187d856
gate.wav:    sha256:d4b423d0e3a29d78d50f022b7e4cac994c41d1f94be5960109b8fc967dff81d1
removed.wav: sha256:d9517de76b768841b7b9971e7f8385715da9cc0ec6e34417e41602682acfb55f

spill reduction 0.18 dB · target loss 0.00 dB · reconstruction error 1.863e-09 · lag 0 · startup 0.000e+00 · final 0.000e+00 · attack peak 0.00 dB
headroom: peak −3.0 dBFS · common gain −10.2448 dB
```

Honest reading of those numbers: the frozen Gate does not remove bleed — a −12 dB spill on a −40 dB threshold is not gated, and the Gate is transparent above threshold. The 0.18 dB is the hysteresis/hold doing something in the first samples of the spill stem. This is the baseline everything later P9+ work must beat. The values are recorded so a clean checkout can confirm them; any change is a regression to investigate, not to bake in.

Note on the hashes: this branch's first commit recorded no headroom normalization — the two stems summed to a peak of +7.24 dBFS and the baseline was dry `69704ad3…`, gate `cdc2dc14…`, removed `eec0d04a…` (spill 0.17 dB, reconstruction 3.725e-09). The corrective pass normalized the mixture to −3.0 dBFS with one common gain for both stems, so every hash and the headroom gain changed (spill 0.18 dB, reconstruction 1.863e-09). That is a recorded change, not a silent one: the baseline moved because the fixture did, and the verify re-derives every number from the files on disk, so the numbers above are what a clean checkout confirms.

## The manifest

A manifest is a line-based `key: value` list with optional `#` comments, one field per line, any order. **22 keys, all required:** `version`, `source`, `permission`, `authorized-by`, `authorized-at`, `session-id`, `mic-position`, `sample-rate`, `channel-roles`, `duration-seconds`, `split`, `velocity-class`, `offsets`, `annotations`, `checksum`, `gate-checksum`, `removed-checksum`, `gate-settings`, `headroom-gain-db`, `fixture-id`, `seeds`, `generator`. `offsets` and `annotations` may be `none`. The parser rejects unknown keys, duplicate keys, missing keys and unparseable values; numeric fields (`version`, `sample-rate`, `duration-seconds`, `headroom-gain-db`, annotation samples) are parsed with full-consumption parsing, so a trailing-garbage value like `48000abc` or `0.6oops` is rejected rather than silently truncated. `validateManifest` rejects a bad checksum (not `sha256:<64 lowercase hex>`), a `version` other than 1, a `source` other than `synthetic` or a `session:<reference>`, a `channel-roles` other than `mono` | `linked-stereo` | `dual-mono`, an unparseable `sample-rate`, a `duration-seconds` that is not a positive number, an empty or unparseable `gate-settings`, a non-numeric or non-finite `headroom-gain-db`, out-of-range annotations (a sample beyond the duration), a `synthetic` split with a non-`synthetic` source, a permission/split that can't redistribute, and a missing authorization even on synthetic material. The verify additionally cross-checks `source`, `channel-roles`, `session-id` and `split` against the synthetic fixture the harness produces (the harness is synthetic-only this milestone), so a manifest claiming a different fixture is rejected even if every number is internally consistent.

Authorization is required even for synthetic fixtures, so a private-pending fixture is never mistake-read as redistributable. The render writes a manifest for its own synthetic fixture with `permission: redistributable`, `authorized-by: plugkit team` and `authorized-at: 2026-12-17`. Verify requires those exact frozen fields, including authorization date and identity; a synthetically scoped but unavailable or differently authorized manifest is rejected. These fields are the harness's own statement, not a human sign-off of real audio. A real-session manifest must be written by its author after human review, and private audio never goes in Git regardless of its label.

`manifestTemplate` produces the skeleton a contributor fills in. It always parses and never validates clean, on purpose: a template with empty authorization fields is not a valid manifest.

## Matching, ghosts and recall

The harness matches predictions to ground-truth annotations under three policies, nearest-first with deterministic ties and a ±10 ms tolerance:

- **Onset only** — the prediction is within the tolerance. Used for timing-only evaluation.
- **Target** — the prediction is within the tolerance **and** its label agrees with the annotation's intended source. This is the default.
- **Articulation** — within the tolerance, source agrees, **and** the articulation agrees.

Ghost notes are ground-truth annotations with a ghost flag. Ghost recall is the share of the ground-truth ghost annotations that are matched — never the ghost flags a prediction asserts about itself. Ghost predictions never count toward a target's match, and the deliberate control drops ghost-note predictions entirely, proving the recall gate fires.

## The named fixtures

Six deterministic overlapping fixtures (4800-sample stems, 48 kHz, 0.25 s decay, one recorded id each, seeds 1/3 for snare/hat and 1/4 for snare/kick), built through the same `mixture()` the synthetic tier uses:

- **isolatedHiHatFixture** — snare + isolated hi-hat, 0.5 s apart (the isolated-spill reference; distinct from simultaneous onset)
- **simultaneousHiHatFixture** — snare + simultaneous hi-hat, both onsets at 0
- **leadingHiHatFixture** — hi-hat 20 ms before the snare (leading bleed): both complete stems preserved — hat onset 0, snare at 960 samples — with the fixture origin shifted left so both fit
- **trailingHiHatFixture** — hi-hat 50 ms after the snare
- **ghostSnareLouderHatFixture** — ghost snare (−18 dB, flagged ghost) + louder hi-hat (+6 dB): the ghost control
- **kickSpillFixture** — snare target + kick spill, 0.5 s apart

Every named fixture records the common headroom gain and both isolated stems (calibrated pre-mixture), so a future frozen-gain attribution can add each stem back exactly. The simple snare/snare 0.5 s-offset fixture above stays the deterministic smoke test and the frozen baseline.

## The scoring

- **Spill reduction** — 20 log10(RMS(baseline region) / RMS(processed region)). Positive = less spill. Measured between hits and during the target independently.
- **Target loss** — the same ratio for the target region. Positive = attenuated.
- **Attack peak change** — signed 20 log10(peak(wet) / peak(dry)) over the first 12 ms.
- **Waveform error** — RMS(dry − wet) / RMS(dry).
- **Reconstruction error** — max |dry − (wet + removed)|. The zero-latency frozen render needs 0; a latency-bearing render calls `alignAfterFlush` first.
- **Sample lag** — cross-correlation over ±256 samples; 0 when the correlation is weak.
- **Startup / final error** — max absolute difference of dry vs wet over the first/last samples of the region.

Harness gates (deliberate-failure controls, not production thresholds): |lag| ≤ 0, startup/final ≤ 1e−3, target loss ≤ 1 dB, attack peak change ≤ 2 dB, reconstruction ≤ 1e−5 — enforced by `verify`. The spill-reduction ≥ 3 dB gate is reported as informational only for the frozen baseline (deliberately un-tuned); a Tuned Gate must clear it.

`tests/BleedHarnessTest.cpp` (23 tests) and `tests/BleedRenderTest.cpp` (7 tests) prove the harness fails each deliberate control: mute (target loss + attack peak), unity pass-through (spill reduction only), one-sample offset (lag, startup, final, reconstruction) and duplicate event (FP at precision 0.5, p95 = 1.0), ghost never matching a target, the ghost-dropping recall control, tie determinism, negative-offset fixtures with complete preserved stems, WAV validation (truncated, mis-sized, non-finite, unstructured), and the manifest's new key validation. `tests/BleedRenderTest.cpp` proves the render command itself — fresh render green, tampered WAV rejected, inconsistent manifest rejected, undecodable manifest rejected, non-finite sample rejected, truncated WAV rejected.

## Real-session inventory

None. No recorded drum-bleed session exists in the repository or on this branch. Per the validation plan, real material needs at least three independent kit/session groups (one or more for development, two or more held out), 100+ labelled target hits per held-out kit, 25 ghosts, 50 hats and 50 kicks as distractors, isolated tails, flams, rolls and a continuous multi-mic groove of at least 30 s, human-reviewed sample-coordinate onset labels with uncertain labels marked, and the rights/labels documented. **None of that exists here.** All real-material claims are pending under #499; #507 stays open. The synthetic fixtures above are redistributable and are not a substitute for signed-off real material. Private sessions are never committed to Git.

Manifest stubs for the inventory, to be filled in as recordings arrive:

- Session group: _TBD_ · Rights: _TBD_ · Labels: _TBD_ · Split: _dev pending_ · Calibration take: _pending (held out)_ · Held out: _pending_

## Evidence record (required by the plan)

```text
Issue  : #500 (drum-bleed validation harness), tracking #499
Commit : bleed-baseline branch (this branch)
Baseline: the frozen Gate above (no tuning)
Reviewer: pending (second reviewer to reproduce boundary failures + one held-out render)
Command : scripts/check.sh build && scripts/check.sh test && scripts/check.sh docs
          ./build/test-support/bleed-render render <dir>
          ./build/test-support/bleed-render verify <dir> <dir>/manifest
Build  : release, universal arm64;x86_64 where applicable, scripts/check.sh build
Host   : macOS (arm64), this branch's machine
Seeds  : recordedSyntheticSeed = 20261217 (synthetic tier); 1,2 for the render's target/spill
Manifest digest: sha256:be0fb0561ea096f36b3ed072d51e9b5a7522516668958b36153bfbf3b187d856 (dry.wav)
Split  : synthetic (this branch). Real material: unavailable, pending under #499, nothing held out
Settings: frozen Gate settings (above); DetectionEq all bands off; latency 0 samples
Metric : see the render output above. Gate render: spill reduction 0.18 dB, target loss 0.00 dB,
         reconstruction 1.863e-09, lag 0, startup 0.000e+00, final 0.000e+00, attack peak 0.00 dB
Headroom: peak −3.0 dBFS, common gain −10.2448 dB
Status : harness complete; Gate baseline recorded; real-material acceptance pending (#507 open)
Follow-up: P9 (recognition), P10 (learn), P11 (identify), P12a/b (suppression) — not this milestone
```

## Limitations

- The Gate render's spill reduction (0.18 dB) is expected to be ~0 on this fixture. It is recorded as the baseline to beat and as a regression sentinel for the harness, not as a target to hit.
- The synthetic tier proves the harness, not acoustic behavior. No acoustic validation is claimed.
- The render uses a mono target/spill at 48 kHz, 100 ms stems, 0.5 s offset — a deliberately simple fixture, not a multi-hit groove. The Gate render does not exercise overlapping hits; the named fixtures above cover the overlap set.
- The render command writes to whatever directory its caller gives; it never writes outside the given directory and never commits artifacts.
- The manifest's authorization fields for the render's own synthetic fixture are the harness's own. Real-session manifests require human-signed authorization and per-session checksums.
- The headroom normalization recorded in the fixture moved the hashes from the original baseline (see the note in the render-command section). The original values are kept for the honest record; a clean checkout of this branch confirms the new ones.
