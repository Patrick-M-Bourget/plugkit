# Drum-bleed validation harness

The reproducible fixtures, scoring and baseline for the drum-bleed suppression work (#500, under #499). This is the frozen baseline everything downstream is compared against: it proves the harness fails its deliberate controls, reproduces a seeded dry/Gate measurement from a clean checkout, and inventories real material. It is **not** the suppression algorithm — that is P9+ and is not in this milestone.

Related: [Drum bleed suppression](bleed-suppression.md) (design), [Drum bleed validation plan](bleed-validation.md) (metrics and thresholds), #499 (tracking), #500 (this milestone), #507 (real-material sign-off, stays open).

## What it is

- `test-support/include/plugkit/test/Bleed.h` — seeded deterministic fixtures: isolated snare/hat/kick stems (active-region RMS calibration), known-ratio/known-offset mixtures of a target and a spill stem, and the 14 synthetic-tier CI signals (impulses, filtered bursts, swept and decaying resonances, low kick bursts, pitched noise, cymbal-like sustained noise, DC, exact zeros, a −120 dBFS tail, clipped peaks, inverted stereo, phase shifts, silence then restart).
- `test-support/include/plugkit/test/BleedMatch.h` — one-to-one event matching (±10 ms, nearest-first, deterministic ties, ghosts never match targets).
- `test-support/include/plugkit/test/BleedScoring.h` — the metrics (spill reduction, target loss, attack peak change, waveform error, reconstruction error, sample lag, startup/final error) and the harness gates the deliberate-failure controls must fail.
- `test-support/include/plugkit/test/BleedManifest.h` — the reproducibility manifest (18 keys, strict parse), a portable SHA-256 and `manifestTemplate`.
- `test-support/bleed-render/BleedRender.cpp` — the offline render command (`bleed-render`): renders the seeded fixture into 32-bit float WAVs with a manifest, prints the metrics, and re-hashes and re-derives the numbers on `verify`.
- `tests/BleedHarnessTest.cpp` — the proof that the scorer fails its deliberate controls (17 tests).

Everything is plain C++20, no JUCE. Until it is promoted into a plugin's Engine, this stays in `test-support` and the harness never links JUCE.

## The frozen Gate baseline

Frozen before any tuning, the Gate at its defaults with `on = true` and the Detection EQ all bands off:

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
| `DetectionEq` | all bands off |
| `DetectionSource` | `Internal` |
| Measured latency | **0 samples** (lookahead off) |

That is the frozen baseline of #500. It is a hard gate at comp1's Gate defaults, nothing tuned, nothing added.

## The render command

The synthetic fixture is a mono snare target at 0 dB and a mono snare spill at −12 dB, 100 ms stems at 48 kHz, offset by 0.5 s (`kSpillOffset = 24000`), recorded with the generator's seeds 1 (target) and 2 (spill). The command:

```
scripts/check.sh build            # configure + build (needs nothing but a C++20 toolchain)
./build/test-support/bleed-render render <dir>
./build/test-support/bleed-render verify <dir> <dir>/manifest
```

Outputs in `<dir>`: `dry.wav`, `gate.wav` (the frozen-Gate render, in place), `removed.wav` (dry − wet) and `manifest`. `verify` re-hashes `dry.wav` against the manifest's `checksum`, re-parses and re-validates the manifest, re-derives every metric from the files on disk, and exits non-zero on any mismatch — so the numbers it prints are the ones the files give, not the ones the writer once printed. The render is deterministic: two runs produce byte-identical WAVs and the same manifest.

Observed on this branch (macOS, arm64, release build, `scripts/check.sh build`):

```
dry.wav:     sha256:69704ad392a86b09a28bdce0c406000af7826ae32fccf3b18f7c7f205f28bc9f
gate.wav:    sha256:cdc2dc148429a59b2002ec300ef3b9682c72ba0002f0a6ba653258171421de7a
removed.wav: sha256:eec0d04ac26b58d281728d4e9a00d129dc1dff3408e169d3c65d94dae5826c6d

spill reduction 0.17 dB · target loss 0.00 dB · reconstruction error 3.725e-09 · lag 0 · startup 0.000e+00 · final 0.000e+00
```

Honest reading of those numbers: the frozen Gate does not remove bleed — a −12 dB spill on a −40 dB threshold is not gated, and the Gate is transparent above threshold. The 0.17 dB is the hysteresis/hold doing something in the first samples of the spill stem. This is the baseline everything later P9+ work must beat. The values are recorded so a clean checkout can confirm them; any change is a regression to investigate, not to bake in.

## The manifest

A manifest is a line-based `key: value` list with optional `#` comments, one field per line, any order. 18 keys, all required: `version`, `source`, `permission`, `authorized-by`, `authorized-at`, `session-id`, `mic-position`, `sample-rate`, `channel-roles`, `duration-seconds`, `split`, `velocity-class`, `offsets`, `annotations`, `checksum`, `fixture-id`, `seeds`, `generator`. `offsets` and `annotations` may be `none`. The parser rejects unknown keys, duplicate keys, missing keys and unparseable values; `validateManifest` rejects a bad checksum (not `sha256:<64 hex>`), out-of-range annotations (a sample beyond the duration), a `synthetic` split with a non-`synthetic` source, a permission/split that can't redistribute, and a missing authorization even on synthetic material.

Authorization is required even for synthetic fixtures, so a private-pending fixture is never mistake-read as redistributable. The render writes a manifest for its own synthetic fixture with `permission: redistributable` and the harness's own `authorized-by`; that line is the harness's own statement, not a human sign-off of real audio. A real-session manifest must be written by its author after human review, and private audio never goes in Git regardless of its label.

`manifestTemplate` produces the skeleton a contributor fills in. It always parses and never validates clean, on purpose: a template with empty authorization fields is not a valid manifest.

## The scoring

- **Spill reduction** — 20 log10(RMS(baseline region) / RMS(processed region)). Positive = less spill. Measured between hits and during the target independently.
- **Target loss** — the same ratio for the target region. Positive = attenuated.
- **Attack peak change** — signed 20 log10(peak(wet) / peak(dry)) over the first 12 ms.
- **Waveform error** — RMS(dry − wet) / RMS(dry).
- **Reconstruction error** — max |dry − (wet + removed)|. The zero-latency render needs 0; a latency-bearing render calls `alignAfterFlush` first.
- **Sample lag** — cross-correlation over ±256 samples; 0 when the correlation is weak.
- **Startup / final error** — max absolute difference of dry vs wet over the first/last samples of the region.
- Harness gates (deliberate-failure controls, not production thresholds): |lag| ≤ 0, startup/final ≤ 1e−3, spill reduction ≥ 3 dB, target loss ≤ 1 dB, attack peak change ≤ 2 dB, reconstruction ≤ 1e−5.

`tests/BleedHarnessTest.cpp` proves the scorer fails each deliberate control: mute (target loss + attack peak), unity pass-through (spill reduction only), one-sample offset (lag, startup, final, reconstruction) and duplicate event (FP at precision 0.5, p95 = 1.0), ghost never matching a target, and tie determinism.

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
          scripts/check.sh focus 'Bleed' style filters for the harness tests
          ./build/test-support/bleed-render render <dir>
          ./build/test-support/bleed-render verify <dir> <dir>/manifest
Build  : release, universal arm64;x86_64 where applicable, scripts/check.sh build
Host   : macOS (arm64), this branch's machine
Seeds  : recordedSyntheticSeed = 20261217 (synthetic tier); 1,2 for the render's target/spill
Manifest digest: sha256 of this file's checksum line (dry.wav) — see the render output above
Split  : synthetic (this branch). Real material: unavailable, pending under #499, nothing held out
Settings: frozen Gate settings (above); DetectionEq all bands off; latency 0 samples
Metric : see the render output. Gate render: spill reduction 0.17 dB, target loss 0.00 dB,
         reconstruction 3.725e-09, lag 0, startup 0.000e+00, final 0.000e+00
Status : harness complete; Gate baseline recorded; real-material acceptance pending (#507 open)
Follow-up: P9 (recognition), P10 (learn), P11 (identify), P12a/b (suppression) — not this milestone
```

## Limitations

- The Gate render's spill reduction (0.17 dB) is expected to be ~0 on this fixture. It is recorded as the baseline to beat and as a regression sentinel for the harness, not as a target to hit.
- The synthetic tier proves the harness, not acoustic behavior. No acoustic validation is claimed.
- The render uses a mono target/spill at 48 kHz, 100 ms stems, 0.5 s offset — a deliberately simple fixture, not a multi-hit groove. The Gate render does not exercise overlapping hits the way the real corpus would.
- The render command writes to whatever directory its caller gives; it never writes outside the given directory and never commits artifacts.
- The manifest's authorization fields for the render's own synthetic fixture are the harness's own. Real-session manifests require human-signed authorization and per-session checksums.
