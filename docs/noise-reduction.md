# Noise reduction — capabilities in plugkit

The roadmap for noise reduction as **capabilities in plugkit**, not a plugin: each capability is a DSP module (or a document of how to compose existing ones) that any plugin in the suite can use. Drum bleed, tonal hum, broadband hiss, drifting hum, and impulse repair are covered here as separate capabilities, because they have different processing shapes, different measures of success and different latency budgets.

This document is a design reference, not a tracking issue: it says how each capability is implemented, what the suite already has to offer, what is missing, and the honest research the capabilities need before implementation. The settled decisions (latency, plugin-vs-module) are recorded in "Decisions" at the end; they were settled with Pat on 2026-12-16.

## Where the capabilities live

Everything in this document is **`plugkit-dsp`** (`dsp/include/plugkit/`), `plugkit-ui` (`ui/plugkit/ui/`) for the displays, and the docs and tests every plugkit piece follows. No capability is plugin-specific: the suite's six plugins may all use them, and gate1 already does part of this today.

The suite already has the foundation this builds on. This document leans on it hard, and does not propose a new processing model.

## 1. How plugkit's DSP works (the foundation every capability sits on)

This section is the orientation every capability requires. Read it once; every capability cites these pieces.

### 1.1 The Engine lifecycle

A plugin's Engine (a plain-C++ object in `engine/include/<name>/Engine.h`, no JUCE) is prepared once per sample rate, then fed once per host block:

- `prepare (sampleRate, maxBlockSize, numChannels)`: allocates and resets everything. Everything that allocates happens here or never.
- `setSettings (settings)`: takes a plain-C++ settings struct by value, and applies just what changed, gliding the audio thread toward it.
- `process (AudioBlock main, const ConstAudioBlock* sidechain)`: the only method the host calls, on the audio thread. `AudioBlock` is `{ const float* const* channels; int numChannels, numSamples; }`; `ConstAudioBlock` is the const form. It returns nothing; it changes `main` in place.

Engines return the `latencySamples()` the audio is delayed by. The processor posts that number to the host through `LatencyReporter.h` (`reportNow()` at prepareToPlay(), `post()` per block, which calls the host's `setLatencySamples()`). A NaN or infinite sample is silenced first (`NonFinite.h`), before anything reads it.

### 1.2 The run grid

`RunGrid.h`: the audio is always cut into **runs of 16 samples** (`runSamples = 16`) whatever the host block size. A stage's envelope moves once a run, the settings glide by a run at a time, and a plugin's level taps record one `LevelRecord` per run. Every capability's stage divides the piece of audio it processes by a run, and glides its settings in run-steps.

### 1.3 Glides and Smoother

`Smoother.h`: every glide in the suite is a one-critically-damped-curve smoother with `timeConstantSeconds = 0.007` (`glideTimeConstantSeconds`), settling in about 7 time constants, or about 50 ms. Glides are configured with a tolerance and take a new target at `setTarget`, then are left to settle. A settings struct is always handed over as a whole; the stage decides what glides (frequency, gain, ratio) and what snaps (a threshold only when the gate opens).

### 1.4 The dynamics kit — read as the template for every capability

`plugkit::dynamics` (in `dsp/include/plugkit/`, namespace `plugkit::dynamics`) is the reference for "a targeted processor", and the closest thing the suite has to a noise reducer today:

1. **`TransferCurve.h` / `TransferCurve`** — the curve. `expansion (levelDb, curve)` is the dB of Gain Reduction asked for at a level: 0 at and above Threshold, with Ratio and Knee, capped at Range.
2. **`Detection.h` / `DetectionStage`** — what the detector hears. `Internal` or `External` (the Sidechain, or silence). Applies the Detection EQ (`DetectionEq.h`) before routing. Stereo Placement Mid and Side are encoded once, by `routeMidAndSide`, so every site encodes them the same way.
3. **`Detector.h` / `Detector`** — the smooth branching peak detector after Giannoulis & Reiss (2012). Feedforward; `Attack` rises, `Release` falls, `Hold` freezes the Gain Reduction while it would otherwise fall. `AutoRelease` comes from `AutoRelease.h` — a windowed maximum that the detector follows.
4. **`Gate.h` / `GateStage`** — the gain computer. It listens to its own Detection stage, fed the audio it gates, with the Detection Source and Detection EQ it is given. `LevelHold` is the sliding maximum over a window (a leaky bucket — it keeps every level louder than every level after it); `LevelHold` is how a low tone doesn't open and close the gate every cycle. The settings glide (Threshold, Range, 1/Ratio, Knee, Hold); `lookaheadMs` glides as `Lookahead` glides it. With `automatic` on (Auto Gate, Pro-R 2's), Gate Threshold follows the loudest key over the last `autoGateWindowMs` (300 ms), never under `autoGateFloorDb` (−60 dB), and the attack/release are shortened to keep a hit's front.
5. **`Lookahead.h` / `LookaheadStage`** — an optional budget. The audio is delayed by the whole budget (its `latencySamples()`), the detection signal by the budget less the Lookahead. A whole-sample read of the delayed detection signal, switched at whole-sample boundaries, so it runs ahead of the audio by an integer.

A Gate's gain is applied once per channel, from the louder channel's detection level. Settled off or open, with no Gate Lookahead on, it leaves the audio bit for bit.

### 1.5 Lookahead and latency

The Lookahead machinery exists for *short* latencies (a budget from `GateSettings`, in ms, up to 10 ms in gate1's parameter range). It solves the problem of a detector wanting to hear the attack early. It does **not** solve multi-millisecond latencies — adaptive de-hum's latency budget is seconds and needs its own delay strategy (see capability 4).

### 1.6 Settings, testing, and the docs contract

- **Settings.** Plain C++ struct (e.g. gate1's `Settings`, `plugkit::dynamics::GateSettings`), with `operator==` so unchanged settings are skipped. Defaults record the analog; `snap` vs glides are the stage's choice.
- **Tests.** Engine tests are plain C++ (no JUCE) through `plugkit::test` helpers: `Signals.h` (seeded noise, tones, impulses, steps, steady levels, delays), `Measure.h` (block cuts, impulse/step responses, magnitude and phase, clicks), `Spectrum.h` (an FFT, worst alias, THD), `Render.h` (renders stored and compared), `Modulation.h`, `Decay.h`. `EditorHarness.h` tests editors headless.
- **Null check.** A plugin change that should leave the audio bit for bit runs `check.sh null origin/main`, which must report **exact**. A plugkit change is never allowed to break a plugin's output bit for bit — the plugin pins plugkit at a tag, and null-checks its pin.
- **Docs contract.** A new piece lands in plugkit with: a header comment explaining what it is, a line in README.md's "Every header", a row in `docs/COMPONENTS.md` (for UI pieces) or an entry in this document (for DSP capabilities), a test, a Gallery specimen (UI pieces), a design-system entry (UI pieces), and a line in the CHANGELOG under Unreleased. `scripts/check.sh docs` fails on unknown tickets and on non-ASCII `TEST_CASE` titles.

### 1.7 How a new stage is wired into an Engine

Every capability's stage is composed in one place, the Engine's process. A minimal sketch (gate1 is the living example):

```cpp
// prepare: allocate everything for numChannels and maxBlockSize, reset state.
void Engine::prepare (double sampleRate, int maxBlockSize, int numChannels) { ... }

// setSettings: apply only what changed. Always hand the whole settings struct; let the stage decide what glides.
void Engine::setSettings (const Settings& settings) { current = settings; apply (false); }

// process: the only method the host calls, audio thread, in place.
void Engine::process (AudioBlock main)
{
    plugkit::silenceNonFinite (main);
    std::array<float*, 2> pointers {};
    for (int done = 0; done < main.numSamples;)
    {
        const int piece = std::min (main.numSamples - done, plugkit::runSamples - runPosition);
        // cut the audio into run-length pieces, processPiece (runs the stage) per piece,
        // then runPosition = (runPosition + piece) % plugkit::runSamples; done += piece;
    }
}
```

The run grid is why a glide is click-free at every block size: every stage glides its settings in 16-sample steps. The Engine reports `latencySamples()` to the processor, which posts it to the host via `LatencyReporter.h` (`reportNow()` at prepareToPlay(), `post()` per block). A stage that has no latency reports 0. A stage that needs a window ahead of the audio (adaptive de-hum, spectral denoise) reports its full delay and keeps its own delay line; the Plugin Shell does not know the difference, so the number must be the number the host must wait for.

## 2. The capabilities

Each capability below is written to be *implementable*. It is written so a plugin can build it from existing plugkit pieces, and the order of the numbers is the order the work should be attempted.

---

### P1 — Drum bleed gate / expander

**Goal.** A loud-confidence gate / expander for drum bleed, holding a kit's dynamics without chopping the tail. This is the one capability that is **already implemented** in plugkit — the Gate, with Gate Ratio and Gate Knee, and the Detection EQ, is the whole piece. The work is validation, not new DSP.

**What the drum-bleed research says, and how it maps onto the Gate:**

| Research instruction | plugkit piece |
|---|---|
| Hard gate for close mics | Gate (default: Ratio = ∞, Knee = 0) |
| Expander for overheads / rooms | Gate Ratio + Gate Knee (`rangeDb` = 20–40 dB, Ratio 2:1) |
| Threshold "amount" | `Threshold`: raise it just enough that spill between hits disappears |
| Release 100–250 ms | `Release` (`GateSettings`, `releaseMs`) |
| Range not full silence (20–40 dB) | `Range` (`GateSettings.rangeDb`) |
| Sidechain high-pass (close mics, opening on stick attack) | `DetectionEq` high-pass on the sidechain |
| Keyed gating off kick/snare | `DetectionSource::External` + a sidechain |
| Auto Gate (Pro-R 2's — not validated for drums) | `automatic` on, only after P1 tests |

**New work: none.** No plugkit change. If the suite wants a drum-specific profile, that is a settings table in the plugin (gate1) — not a new capability.

**Verify.** (a) The Gate does keep pad tails alive (its hysteresis and LevelHold swallow a sustained level; the Auto Gate follows the key); (b) the Detection EQ high-pass removes kick-thump detection in favour of the snare attack (`DetectionEq` high-pass on External detection); (c) Auto Gate on the close-mic arrangement opens on the attack and keeps the ring alive. A test in the Gate's Engine test suite uses a noise burst followed by a low tone at a delay and asserts the Gate stays open, and a quiet pad holds the gate open. This is a **test-writing project**, not a code project.

**Risks.** None in plugkit. Fatigue of the "gates bleed" framing: the gate is a *downward* effect; "expands" a gate. Drum bleed is often broadband spill BETWEEN attacks, not a tonal problem — the Research's own tone for this is "Gate for close mics, expander for overheads".

---

### P2 — Static notch de-hum

**Goal.** Remove a static hum/buzz (60 Hz + harmonics) with N notches — the classic approach the research shows is insufficient for tonal noise, but still useful as a starting point and a baseline. **Implemented** (branch `noise-reduction/capabilities`, `DeHumStage.h`, tests `tests/DeHumStageTest.cpp`).

**New capability.** A DSP module — call it `DeHumStage` — in `dsp/include/plugkit/DeHumStage.h` (new header, `namespace plugkit::dynamics`).

**Implementation:**

- The notch bank holds N slots (default cap 32; RX's cap of 16 is a good start).
- Each slot is one finite-depth matched notch (see below), at the harmonic's frequency, matched to the analog via `matchMagnitudes`.
- The profile is given in settings: the fundamental in Hz, the harmonic count, and one depth in dB and one Q shared by every slot — one knob per setting, not per harmonic; "some harmonics deeper than others" is a UI-level refinement for a later change, not the base design.
- Smoothing: the notch settings glide as plugkit's Time constant; the filter coefficients are re-designed each run as a Band does.
- **Latency: zero** (all settings are re-designed in place, no delay).
- **Stereo: the same filters on both channels** (the hum is mono; the audio is stereo). The depth glides once, on the run grid, then applies bit for bit on both channels.
- **Null check:** at zero depth (every slot at 0 dB, the bypass state), the stage leaves the audio alone bit for bit — it skips the notch bank entirely rather than filtering with unity gains, because a unity-gain notch is not a no-op numerically.
- **The design** (as implemented): each slot is one finite-depth matched notch — the analog section `(s^2 + 1) / (s^2 + s/Q + 1)`, its poles matched, its numerator fit by `matchMagnitudes` so the squared magnitude equals the target at DC, at the slot and at Nyquist. (`matchNotch` alone cannot give a finite depth — its zeros sit exactly on the unit circle and drive the notch to zero — so the three-point match is the right primitive.) The depth glides on the run grid, the coefficients are re-designed each run, and slots at or above 90% of Nyquist are skipped.
- **Test (in `tests/`):** a 60 Hz + harmonic series is passed through and attenuated per the profile — measured in the last second of a 4 s run, because a Q 12 notch at 60 Hz settles in about a second, and the startup transient is ignored rather than asserted on; a tone far above the profile (e.g. 4 kHz) passes essentially unattenuated; stereo channels attenuate identically; bit-for-bit bypass at zero depth and at the stage off; no allocations in `process()`.

**Reuses:** `MatchedDesign.h` (`matchMagnitudes`), `Biquad.h`, `Smoother.h`, `RunGrid.h`, `AudioBlock.h`. `Band.h` / `BandEq.h` are the closest precedent (re-designing biquads per run) but are an EQ, not a notch bank, so the new module is not an EQ; it is a focused notch bank.

**What it does not do:** the gate. **This is the static approach the research shows fails** (every notch is an EQ step; stacked notches cut wanted audio, ringing at high Q, no cap tuned to buzz). It is still valuable as a baseline, a fallback and a "bypass" that is never worse than the static EQ.

**Risks.** Ringing from stacked high-Q notches; damped by gliding and by the fact that a static hum is a static profile.

---

### P3 — Dynamic/gated de-hum

**Goal.** The modern approach the research shows works: up to 1,024–4,096 notches, each watching the energy of the signal at its frequency in real time, and stopping when the signal energy exceeds what the noise profile predicts. This is the differentiator and the first real "noise reduction is what a gate is for" step. **Implemented** (branch `noise-reduction/capabilities`, `GatedDeHumStage.h`, tests `tests/GatedDeHumStageTest.cpp`).

**New capability.** A DSP module — `GatedDeHumStage` in `dsp/include/plugkit/GatedDeHumStage.h` (new header, `namespace plugkit::dynamics`).

**Implementation:**

- **The notch bank** is the same as P2's bank.
- **Per-notch energy detector.** Each slot has a narrow-band energy read at its centre frequency — a Goertzel filter over one rounded fundamental period (minimum 256 samples) with a one-pole smoother on top, so one detector per slot costs ~10–20 flops per sample per slot. The notch bank and the detector both run in the same pass over the audio.
- **The gating logic.** When the detector reads louder than the noise profile predicts (profile is a per-slot dB level from a quiet section, set by settings), the notch *stops* — the notch's depth fades toward 0 dB (closed), the audio passes. When the detector reads at or below the profile, the notch *engages* (the notch's depth is at its default). This is the same gating envelope as the Gate's (attack/release/hysteresis-ish), but on each slot.
- **The profile.** In the implemented stage, the profile is a **shared** `floorDb` (one level in dBFS for every slot, set by the settings, by the user once) and a shared `hysteresisDb` — the roadmap's per-slot `{ frequencyHz, depthDb, floorDb }` struct is a UI-level refinement; the shared profile is the honest base design. The user sets the profile once (a UI control in the plugin: snapshot a quiet section); auto-record is NOT implemented.
- **The readout.** `engagedCount()` and `slotReadout(slot)` report the slot's frequency, its one-pole read in dBFS, the depth it is now playing and whether it is engaged — the confidence meter is P4's job.
- **Engagement state.** A slot starts engaged (the hum is the default) and holds its engaged state inside the hold band — the band is `[floor - hysteresis, floor + hysteresis]` — so a flickery read does not chatter the notch.
- **The failure mode (honest).** A wanted tone weaker than the quiet-section noise at the slot is indistinguishable from the noise: the read lands in the hold band, the slot stays engaged, and the wanted tone is attenuated by the notch — this is NOT a fault, it is the static-profile limit. A strong wanted tone (above `floor + hysteresis`) opens that slot's notch. A drifting hum is never tracked — the centre is fixed; the readout says what is engaged and where.
- **Latency: zero.** The detector only computes a level ahead of the notch, and the notch runs in place, no delay.
- **Null check:** the stage off, or every slot at 0 dB with clear filter history, passes bit for bit. When a moving slot arrives at zero depth, the numerator cancels the same matched poles; the previous ringing state decays through those poles instead of being discarded abruptly. The clear-state path passes the input unchanged. Slots retired by a bank disable or a smaller slot count no longer process, so their histories are discarded at retirement rather than replayed if designed again. The adaptive bank uses the same state-continuous zero-depth transition and inactive-slot retirement.

**Reuses:** P2's notch bank, `DetectionStage` / `Detector` / `LevelHold` patterns (the detection pattern generalised to a notch), `Smoother.h`.

**Test:** (a) a 60 Hz buzz plus a 4 kHz tone, gated at the hum's frequency — 4 kHz passes, 60 Hz attenuated (measured in the last second of a 4 s run); (b) a strong wanted tone at the 4th hum harmonic (240 Hz, -5 dBFS, profile at -20 dBFS) — that slot closes and the tone passes, while the 60 Hz slot stays engaged and the buzz is still attenuated (the same two assertions, in one pass); (c) a steady 60 Hz buzz with no wanted audio — full reduction, and the readout reports the 60 Hz slot engaged with a read near the tone's level; (d) a drifting 30 → 50 Hz hum — the notch centre is fixed, so the notch does NOT track: the tone is not attenuated to the 60 Hz level, and the readout reports the 60 Hz slot engaged at 60 Hz (that tracking is P4's job, not this stage's — do not pretend it here). (Plus: fresh zero depth and the off state leave the audio bit for bit, both channels are filtered identically, no allocations in process(), slots at or above 90 % of Nyquist are skipped, no latency. The shared HumIdentityTransitionTest checks smooth-tone zero-depth transitions, partition equivalence and retuning in gated and adaptive banks.)

**Risks.** CPU: a 32-slot detector at 48 kHz is ~1–2 Mflops/s, fine. Tuning the attack/release for each notch without the gate \*open the moment the tone is there\* — an important effect of the gating vs the static approach.

---

### P4 — Adaptive de-hum (ULTIMATE GOAL) — **implemented** (`dsp/include/plugkit/AdaptiveDeHumStage.h`, `tests/AdaptiveDeHumStageTest.cpp`, branch `noise-reduction/capabilities`; issue #480)

**Goal.** Continuous tracking of drifting hum frequency, for archival material. The patent behind the claim is blocked (403 — see below); the research cites iZotope's RX 10 (Auto mode) and the patent, and the figures below are vendor-documented, not peer-reviewed. **The delay is configurable and defaults to zero** — zero-latency adaptive processing, the honest default for a stage whose detector and notches both run on the same audio. The optional fixed processing delay (a consumer that explicitly needs the vendor-documented ~2,000 ms archival result) is passed at construction. It is **not** predictive lookahead: the detector and the notches both run on the same delayed audio, so the delay adds latency without predicting anything; a consumer that accepts that latency passes it explicitly. Predictive lookahead remains unimplemented. The tests exercise both the zero and the 2 s configurable delay.

**New capability.** An adaptive notch bank — `AdaptiveDeHumStage` in `dsp/include/plugkit/AdaptiveDeHumStage.h` (new header, `namespace plugkit::dynamics`).

**Implementation (as implemented, in plugkit-dsp):**

- **The profile is learned from the audio itself.** The detector updates its cycle length after each completed read using the tracked fundamental. Ring capacity uses the initial period, so the effective time span varies with drift. The per-slot profile is the *median* of the smoothed Goertzel read over a ~2 s sliding window — the level the hum reads in its ordinary, sustained sections — re-learned as the window slides. A raw minimum over the window was tried and rejected: it latches onto every oscillation dip and misjudges a steady buzz as a wanted signal. The first 8 hops after a settings change are the detector's zero-init ramp and are excluded from the learned profile. A read that is effectively silence (at or below −80 dB) is skipped entirely — no profile write, no gate update — so the gate holds its previous state: an empty delay-line fill or genuinely quiet material never teaches the profile silence or disengages the notches. (With a configured delay, the detector runs on that delayed audio, so the first few seconds of output are the fill, and the profile must not learn from it.) The gate is P3's gate — engage when the read is at or under the learned profile, hold inside the hysteresis band, close when it rises above it — with the learned floor in place of P3's static one.
- **The frequency track is a band scan.** Every ~85 ms the stage accumulates one Goertzel per 1 Hz bin across a fixed band (the starting fundamental's neighbourhood, `[30, 120]` Hz by default) over a window fixed by **duration, not sample count** — `adaptiveDeHumScanWindowSeconds` (0.085 s), so the window is 3,749 samples at 44.1 kHz, 4,080 at 48 kHz, 8,160 at 96 kHz and 16,320 at 192 kHz. The ~11.7 Hz Rayleigh resolution is the same at every rate, so the window that separates 1 Hz bins (a 256-sample window cannot) also excludes a 50 Hz tone's main lobe the same way everywhere. The peak's sub-bin position is taken by parabolic interpolation on the three bins around it, bounded to within a fraction of a bin, and the notches re-centre on it. The track updates at most once per scan window, the peak moves at most 0.75 per update (one-pole on the track — `adaptiveDeHumTrackAlpha` is 0.25), and it never moves below the confidence floor — the confidence is the peak's prominence over the broadband median of the **lobe-free** background bins: every bin within 2.0 resolutions of the winner (~23.5 Hz at the 85 ms window) is excluded from the background, not counted against it. A frequency-domain exclusion, not an energy-ratio one — energy exclusion backfires (a strong peak also excludes the clean band's moderate bins, leaving only the near-zero floor bins and a false hundreds-x prominence). Peak selection stays inside the band — the permitted tracking range — while the background is estimated beyond the band's edges (a full lobe width past each edge — less for bands near the bin cap, so the cap still holds — so the bins just outside the band are never inside the winner's lobe): a narrow band (a few hertz wide, near the center of a typical 45–75 Hz band) can still establish an honest floor. Below the minimum honest background (`adaptiveDeHumMinBackgroundBins`, 6) a band too narrow to supply even that floor — e.g. a two-hertz band — cannot establish a reliable background: the defined behaviour is to hold the track and report zero confidence, never claim a stale peak. The confidence itself is zero at 15× the median, one at 50× (calibrated against deterministic white noise — ~5× the median, never more than ~11× — and clean tones — ~90× the median) — ambiguous scans hold the previous centre. The track also moves only after three consecutive confident windows (`adaptiveDeHumMinConsecutiveWindows`), so one ambiguous scan cannot fling the notches onto a stale peak. An effectively silent scan window (mean-square RMS at or below −80 dBFS, `adaptiveDeHumScanSilentDb`) reports zero confidence and holds the track — the prominence model is ratio-based and cannot tell a full-scale tone from a −120 dBFS one, so the scan-side silence is gated on the absolute level, the same hold the gate applies downstream.
- **The notches track.** Every slot is a P2-style finite-depth matched notch (`{1.0, 0.0, 1.0, 1.0, 1.0/q, 1.0}` analog section, `matchMagnitudes` three-point fit), Q shared by all slots, depth set by the engagement gate, re-centered on the tracked fundamental each run (every `runSamples`), skipping slots at or above 90% of Nyquist. The harmonics track the drifting fundamental — notches at 1x, 2x, 3x, ... of the *tracked* fundamental, not the starting one.
- **The latency.** The audio is delayed by the configured latency through a `DelayLine` — zero by default (`delaySamplesFor(0.0, sampleRate)`), so the host sees no fake latency; a consumer that passes e.g. 2 s at construction gets the archival fixed processing delay, with the detectors, the track and the notches all running on that delayed audio — the delay is not a predictive lookahead; it only adds latency, it buys no future knowledge: `DelayLine.process(main)` mutates the block in place before the detector sees it, so the track, the gate and the coefficients describe exactly the samples the output contains. Global Bypass keeps the delay line (the detectors, track and notches skip) and `latencySamples()` still reports the full latency. With a configured delay the latency is real for the host either way — the first few seconds of output are the delay line's fill and are silence.
- **The readout.** `bankReadout()` reports the tracked fundamental, the confidence (0–1), the engaged/total slot count and the latency; `slotReadout(slot)` reports each slot's frequency, read, learned floor, depth now playing and engaged state.

**Null check:** at Global Bypass, the audio plays bit-for-bit, delayed by exactly `latencySamples()` (zero by default).

**Reuses:** P2's notch bank and `matchMagnitudes`, `Biquad.h`, `Smoother.h`, `RunGrid.h`, `DelayLine.h` (the configured-latency delay), `Units.h`. The detector is a fresh Goertzel per slot, not a reuse of the Gate's window.

**What it does not do:** it does not track the hum with a phase-locked loop, does not carve a spectrogram, does not learn a fixed quiet-section profile (that is P3), and it is not a 1,024-notch sweep filter (P5's spectral denoise, not this stage). It is a bounded, documented heuristic, not a re-statement of RX 10's proprietary algorithm.

**Honest failure modes** (measured, not hidden):
- A sustained loud section raises the learned profile over the window — the notches re-engage as the floor rises, which is the same failure mode the vendor documents for its adaptive mode.
- Scans in music/kick/snare contexts can pick the wrong peak: the band scan reads the dominant low-frequency peak, not the hum, and the confidence meter reports when the scan was ambiguous (low confidence + hold = the truthful answer). No UI decision should treat a high-confidence track of an unrelated musical peak as proof of hum.
- The notches are fixed-Q biquads; at drift frequencies above 90% of Nyquist the harmonic slots are skipped entirely.
- The scan band is fixed at set time; it does not follow a hum that drifts across the band edges (the track holds, the confidence meter reports).

**Research needed — do this before implementation claims:**
- iZotope's RX 10 documentation does not publicly document the exact adaptive-mode algorithm, its latency, or the "±2% tracking budget" — those figures come from the roadmap's vendor-documented claims, not the patent and not from peer-reviewed sources. Do not cite them as hard requirements.
- The patent (US 11,488,619) is blocked (403 — see below) and is only cited for the ~2,000 ms fixed-delay premise, which the vendor documents. The stage does not default to it — zero latency is the default, the configurable delay is a construction-time option; predictive lookahead is unimplemented.

**Test** (in `tests/AdaptiveDeHumStageTest.cpp`): (a) a [60→62 Hz drifting buzz over 4 s](https://github.com/Patrick-M-Bourget/plugkit/blob/3b33729f5a0f2a5b69ce41f557422ef0b0a110cc/tests/AdaptiveDeHumStageTest.cpp#L79-L105). The delay is 2 s on this 4 s sweep. The detector runs on the delayed audio. By the end of the input it sits on the delayed input's position. The delayed sweep at t = 2 s is 61 Hz. The tracked fundamental is strictly less than 2 Hz from 61 Hz. The bank confidence reads above 0.3. The RMS of the output tail is strictly under 0.35 times the RMS of the source tail. The output tail is the last second of the delayed output, the notched source seconds 1–2, and the source tail is the last second of the original source, source seconds 3–4. These assertions are not a 1 dB leakage guarantee; (b) a sweep within the scan band (55→100 Hz over 4 s) — the track sits within 3 Hz of the delayed sweep position (77.5 Hz at t = 2 s) and the tail is attenuated by at least 1.6× in RMS (fixed behavior measures ~2.5×); (c) a wanted 240 Hz tone at the 4th harmonic passes (gate at 240 Hz opens; buzz stays attenuated); (d) a scan band placed far away (300–500 Hz) — the track holds the start centre (within 0.5 Hz), confidence < 0.5, and the gate still attenuates the buzz; (e) Global Bypass — bit for bit, delayed and reported; (f) slots at or above 90% of Nyquist are skipped; (g) both channels filtered identically; (h) no allocations in `process()`; (i) the false-positive rate of the confidence — 8 s of deterministic white noise read once per scan window (the stage's own duration-based window, 4,080 samples at 48 kHz — not the 4,096-sample count the pre-fix test hard-coded), the fraction with confidence ≥ 0.5 is under 10 % (measured 0.0 %), while a clean 60 Hz tone clears 0.5 on every window; (j) the scan window tracks a 50 Hz tone at every sample rate — 44.1, 48, 96 and 192 kHz, both the wide [30, 120] Hz band and the narrow [45, 75] Hz band — the track converges within 3 Hz of the tone and confidence clears 0.5 at every rate (the fixed 4,096-sample window only proved itself at 48 kHz; the old test carried no 44.1/96/192 kHz sweep); (k) a too-narrow scan band ([50, 52] Hz, a 51 Hz tone, track deliberately started off the tone at 50 Hz) — fewer than the minimum honest background bins remain even after the background extends past the band edges, the track holds the start centre, confidence is 0;
(m) the narrow band tracks tones around its centre — a 45–75 Hz band, a 58 and 62 Hz tone each (the review's narrow-band blind spot: with the background estimated only inside the band, both scored zero confidence and the notches never tracked): the track converges within 3 Hz and confidence clears 0.5; (l) an effectively silent scan (a −120 dBFS sine over 4 s) — confidence is 0 and the track holds the start centre (the prominence model reads the same ratio on a −120 dBFS sine as on a full-scale tone; the scan-side silence gate is absolute-level, not ratio); (n) the confidence state resets through exact digital silence — a 50 Hz tone (6 windows) → exact zeros (5 windows) → a 70 Hz tone (4 windows): after the silence, the meter reports 0.0 and the track holds, the returning tone does not move the track on the first two windows (the three-consecutive-window requirement is re-earned from zero) and the track moves toward 70 Hz by the fourth.

**Evidence map.** (Tests pinned at e5146ff.)

- [AdaptiveDeHum: zero latency by default, configurable at construction](https://github.com/Patrick-M-Bourget/plugkit/blob/e5146fffa3c1bd0e2089d30bbf788f7ce3d5c17c/tests/AdaptiveDeHumStageTest.cpp#L308-L341). Zero latency is the default and reports 0. The optional delay is configurable at construction, with 2 s the only tested example, and it adds latency and no future knowledge. The test verifies both latency reports and confirms that the enabled zero-latency stage still attenuates the hum.
- [AdaptiveDeHum: disabled bypass passes the audio bit for bit, delayed and reported](https://github.com/Patrick-M-Bourget/plugkit/blob/e5146fffa3c1bd0e2089d30bbf788f7ce3d5c17c/tests/AdaptiveDeHumStageTest.cpp#L290-L306). The disabled stage skips detection and filtering and keeps the configured delay line. Its zero-delay path passes the current samples by inspection. The test checks the reported delay and then compares delayed channel 0 only, from sample 96,000 onward and bit for bit.
- [AdaptiveDeHum: the confidence state resets through digital silence, and the track re-earns its move](https://github.com/Patrick-M-Bourget/plugkit/blob/e5146fffa3c1bd0e2089d30bbf788f7ce3d5c17c/tests/AdaptiveDeHumStageTest.cpp#L570-L636). After exact digital silence, bank confidence reads 0.0 and the tracked value holds within 0.5 Hz of its pre-silence reading. A 70 Hz tone returns. At the end of two windows, bank confidence reads above 0.5 and the tracked value sits within 2.0 Hz of that same held value. At the end of four windows, bank confidence reads above 0.5 again and the tracked value has moved more than 1.0 Hz above it. The confidence is sampled at the two checkpoints, not measured continuously.
- Per-slot confidence, leakage at most 1 dB while tracking a slowly drifting 60 Hz tone, independent recordings and N8 sign-off stay unresolved.

Pending consumer evidence is [Noise1 #56](https://github.com/Patrick-M-Bourget/noise1/issues/56), and the patent and vendor sources remain unresolved.

**Risks.** Highest of any capability. The zero-latency default is the honest one for a stage whose detector and notches both run on the same audio — a consumer that sets a multi-second delay gets the vendor-documented archival fixed delay at the cost of that latency (the delay is not predictive lookahead; it buys no future knowledge); global latency reporting must be honest at both the host and processor levels. The patent is blocked; the figures in this section are vendor-documented.

---

### P5 — Broadband spectral denoise

[Source and acceptance review](https://github.com/Patrick-M-Bourget/plugkit/issues/481) · **Implemented. Standalone runtime acceptance remains open.**

[SpectralDenoiseStage](../dsp/include/plugkit/SpectralDenoiseStage.h) reduces broadband hiss. Use the notch stages for tonal hum. The active stage uses a periodic Hann window, a half-window hop and overlap-add. It primes the first frame with half a window of zeros so the first input sample reconstructs at full weight. [SpectralAnalyzer](../dsp/include/plugkit/SpectralAnalyzer.h) prepares the window, bit-reversal indices and complex roots at construction. Each processed frame uses one forward and one inverse radix-2 FFT per channel.

| Noise1 window (samples) | Required hop (samples) | Active delay at 44.1 kHz | Frames per second per channel at 44.1 kHz |
|---:|---:|---:|---:|
| 1,024 | 512 | 23.22 ms | 86.13 |
| 4,096 | 2,048 | 92.88 ms | 21.53 |

Delay is one window. Frame rate is sample rate divided by hop size. The stage rejects other hops even when they divide the window evenly.

**Which dry path applies?**

| Entry point | Behaviour |
|---|---|
| Legacy `setSettings` | Disabled settings or an empty profile pass the input bit for bit with zero reported delay and no FFT. An active profile stays fixed until settings change. |
| `prepareUpdates` | The stage keeps a full window of delay. A cleared profile or zero Amount returns aligned dry audio once the transition settles. Changes blend gain corrections over two hops on the same spectrum. |

These are stage contracts. Test plugin Global Bypass separately from the legacy settings path.

**Gain and limits.** The profile has one level per non-negative bin, including DC and Nyquist. A bin-centred unit sine away from the endpoints has raw Hann-windowed magnitude `windowSize / 4`. The stage accounts for that scale when comparing profile and input power. For input power P and profile power N, Wiener applies gain `max(1 − N/P, 0)` with a denominator guard. Subtraction targets magnitude `sqrt(max(P − factor × N, 0))`. Both preserve phase and mirror the positive-frequency bins. The lower magnitude bound is the profile magnitude reduced by Floor, capped at the input magnitude to avoid boosting quiet bins.

[Boll (1979)](https://doi.org/10.1109/TASSP.1979.1163209) describes estimating noise during pauses and subtracting its spectrum. [Berouti, Schwartz and Makhoul (1979)](https://doi.org/10.1109/ICASSP.1979.1170788) discuss over-subtraction and a spectral floor to control musical noise. [Cohen and Gannot](https://signalprocessingsociety.org/sites/default/files/tutorial_sipa_2011_part1.pdf) compare spectral subtraction and Wiener estimation. These methods motivate the two gain choices. Strong suppression can leave watery, bubbling residuals. The papers do not establish the sound of these settings on music.

**Regression evidence**

| Check | What the tests establish |
|---|---|
| [Stage and FFT](../tests/SpectralDenoiseStageTest.cpp) | Both modes reconstruct the unchanged steady-state signal with RMS error below 5 × 10⁻⁵ after delay alignment. The broadband fixture requires an input/output RMS ratio above 1.3. Separate cases cover legacy bypass, zero allocations during processing, invalid hops, oversize blocks, first-sample recovery, startup silence and FFT reference bins at both window sizes. |
| [Capture](../tests/NoiseProfileLearnerTest.cpp) | A direct DFT checks the profile. Tests cover capture length across block partitions, channel averaging and the incomplete final frame. |
| [Prepared updates](../tests/NoiseProfileUpdateTest.cpp) | Tests cover hop-boundary changes, continuous swaps, clearing to aligned dry, Amount interpolation and session restore. |

**Remaining evidence.** Allocation checks and average frame counts cannot bound the cost of a callback where both channels complete a window. Record the standalone build, machine, sample rate, block size, window, latency and worst aligned callback against its deadline. Track the separate optimization review in [PlugKit #635](https://github.com/Patrick-M-Bourget/plugkit/issues/635) and end-to-end timing in [Noise1 #57](https://github.com/Patrick-M-Bourget/noise1/issues/57). Listening and signal preservation remain with [Noise1 N8](https://github.com/Patrick-M-Bourget/plugkit/issues/531).

---

### Noise profile capture

`NoiseProfileLearner.h` measures a user-selected interval for P5. Ask for three seconds of noise alone. The learner cannot identify speech, music or other wanted sounds in a valid capture.

1. Call `prepare(rate, channels, W)` off the audio thread. Use mono or stereo, 44.1–192 kHz and W = 1024 or 4096. A false return disables capture until a successful prepare.
2. Split the input at the command sample. Call `begin(generation, humFingerprint)` with a fresh generation and feed post-hum, pre-denoise audio through `consume(ConstAudioBlock)`. A later begin supersedes the candidate. Progress is `receivedSamples / requiredSamples` from `readout()`. Empty blocks do nothing. The final call ignores samples beyond the requested interval.
3. A complete measurement enters `pending`. Inspect `pending()->bins()` and call `accept(generation)` to replace the active profile. Only a pending generation can be accepted. Use `finish()` at an early end of input to report an incomplete capture. Cancel on bypass, a source change or a transport discontinuity. Reset drops the candidate. Clear also removes the accepted profile.
4. The caller owns compatibility checks. Reprepare retains the last accepted measurement with its original metadata. Compare rate, channels, window, hop and hum fingerprint before reuse. A changed hum setup calls for a fresh measurement.

Version 1 stores float dB values from DC through Nyquist. For S = round(3 × rate), take 1 + floor((S − W)/(W/2)) full periodic Hann frames starting at zero. Average squared raw FFT magnitudes in double precision across frames and channels, divide by (W/4)² and convert to dB with a −160 dB floor. Opposite-polarity channels contribute power independently. The final partial frame contributes only to input validation. Reject missing channels, nonfinite input, absolute samples ≥1, combined RMS ≤−100 dBFS and normalized bins above 0 dB.

All learner access is single-threaded. Copy the valid `bins()` span before the next mutation or use the handoff below. For a static comparison, copy the span into `SpectralDenoiseSettings::profileDb` off the audio thread. Legacy `setSettings` allocates and resets history. Legacy empty and disabled settings still skip processing with zero delay.

### Prepared noise profile updates

1. Off the audio thread, create a fresh `NoiseProfileExchange(rate, channels, W)` for one stream. Call `SpectralDenoiseStage::prepareUpdates(exchange)` and keep the exchange alive until processing stops. This opts into fixed W-sample latency even without a profile. The stage already aligns dry, so avoid adding another W. Use the same channel layout throughout. Prepare a new pair for a format change.
2. Assign strictly increasing, nonzero generations in user intent order **before** starting asynchronous work. Use the same sequence for Learn, replace, cancel, clear and restore. Give the learner that generation at `begin`. When it first reaches pending, call `exchange.publishLearned(learner)` on its owning audio thread. One worker polls `submitLearned()` to convert the copied measurement into prepared powers. The exchange owns its copy. The learner's local `accept` is optional and only controls its own history.
3. Off the audio thread, use `replace(generation, profile)` for an already available measurement. On cancellation, stop the learner and send `cancel(newGeneration)` to supersede outstanding work. Cancel leaves an already accepted profile in place. `clear(newGeneration)` removes the saved profile and fades to unity. A pending Clear or session restore survives cancellation of a subsequent Learn.
4. The render thread calls `setControls({amount, sensitivityDb, floorDb, mode})` and `process(block)`. Amount is a fraction from 0 to 1. Sensitivity scales normalized power by 10^(dB/10), capped at unity before FFT scaling. The floor sets the residual depth below that profile. Subtraction uses a factor of 1. Changes start at the next free hop. The first frame averages the old and new gains on the same spectrum, the second uses the new gain. Between fades the newest pending command wins. No update rebuilds the FFT or resets overlap. Adding only the spectral correction to the delayed input gives exact dry after the fade and overlap tail settle.
5. For deterministic offline use, submit `replace` or `restore` synchronously between render calls before the desired hop. Split blocks at command boundaries and flush W zero samples at the end. No worker is necessary in this mode.
6. On the UI or saving thread, `snapshot()` copies the last audio acknowledgement. Its generation includes cancellation acknowledgements. Its optional `saved` profile changes at the start of a fade. An unconsumed request has no acknowledgement until audio advances. Retain pending session data separately while stopped. Compare the hum fingerprint to flag a stale measurement.

Each handoff (capture, prepared command, acknowledged snapshot) has three fixed slots. The writer owns one, the reader owns one and an atomic exchange transfers the middle slot, acknowledging release of the previous slot. A fast producer replaces only unread data. Producers of prepared commands and readers of snapshots serialize with separate control-side mutexes. Never call those control methods or the codec from the audio callback. The audio side uses only bounded copies and lock-free index exchanges.

#### Saved profile V1

`NoiseProfileCodec::encode` returns empty bytes for invalid input. `decode` returns an optional value and validates all fields before activation. The little-endian layout uses a 56-byte header followed by bins and a checksum. All fields are unsigned 32-bit integers unless indicated otherwise.

| Byte offset | Contents |
|---|---|
| 0, 4 | ASCII PKPF, version 1 |
| 8, 12, 16 | Channels (1 or 2), W (1024 or 4096), hop W/2 |
| 20, 24 | Linked mean power ID 1, periodic Hann W/4 normalization ID 1 |
| 28, 32, 36 | W/2+1 bins, complete frame count, three-second sample count |
| 40, 48 | IEEE binary64 sample rate, unsigned 64-bit hum fingerprint |
| 56 | IEEE binary32 dB bins from DC to Nyquist, finite and within [−160, 0] |
| Final 4 bytes | CRC-32/ISO-HDLC of all preceding bytes |

Reject trailing bytes and blobs above 64 KiB. Valid encodings are 2,112 or 8,256 bytes. For a **new session** use `restore(generation, bytes)`. Malformed data returns false and queues a clear unless superseded. A valid rate, layout or W mismatch is saved inactive. Re-encode and restore it after returning to a compatible format. There is no interpolation. A failed replacement within the current session leaves the accepted profile intact.

### P6 — Impulse removal (de-click / de-crackle)

**Goal.** Remove short clicks, pops and vinyl ticks. **Deferred from now.** The research lists it but gives no details; the industry standard answers are transient-detection + interpolation, and several papers and products exist. This capability is the least documented in the research and should not be implemented before P3 is tested on real material.

**Implementation sketch (for future work):**
- A transient detector (sample-to-sample or run-grid envelope, threshold set by the noise floor, de-click passes either attenuation or interpolation of the clicked sample).
- A confidence meter (of the sort P4 introduces).
- Tests: impulse added to a tone, assert the click is gone and the tone's shape is preserved.

---

### P7 — The spectrogram / noise view (UI capability)

**Goal.** A display the user can see the noise's actual signature before processing — the guitar-specific caveat the research makes ("don't blindly default to 60 Hz"). plugkit's `AnalyzerSpectrum.h` shows a single-window FFT (dB, smoothing, Peak Hold, Tilt) on the display thread — no scrolling time-frequency view, no profile overlay, no confidence readout.

**Implementation.** `ui/plugkit/ui/NoiseView.h` reads the latest input and optional post-hum capture from separate sample TapRings at the editor tick. AnalyzerSpectrum supplies the display FFT and smoothing. Consumers can request a two-second exponential power average or supply the accepted one-sided calibrated bins. Temporary capture preserves the accepted trace. The bank supplies the marker frequency and harmonic count. Only show confidence when the detector exposes it. See the Gallery Noise spectrum page.

---

### P8 — The plugin composition

PlugKit owns the reusable processing stages and displays. [Noise1](https://github.com/Patrick-M-Bourget/plugkit/issues/523) combines them in a single insert. This keeps the original separation between shared capabilities and plugin code. Gate1 remains a separate consumer of the Gate.

- The [Noise1 engine](https://github.com/Patrick-M-Bourget/noise1/blob/a752ac13141459827c6604a799980e74386ff431/engine/src/Engine.cpp) selects Static, Gated or Adaptive Hum, learns a profile for Denoise and uses the shared Gate for Expand. Expand does not imply drum-bleed separation.
- The [Noise1 editor](https://github.com/Patrick-M-Bourget/noise1/blob/a752ac13141459827c6604a799980e74386ff431/plugin/Body.h) hosts NoiseView. The display can show input, a captured profile and detector confidence when supplied. The plugin owns the workflow and saved state.

## 3. Sequencing

The four processing stages landed together in [PlugKit #497](https://github.com/Patrick-M-Bourget/plugkit/pull/497). [Profile capture](https://github.com/Patrick-M-Bourget/plugkit/pull/535) and [prepared profile updates](https://github.com/Patrick-M-Bourget/plugkit/pull/537) followed. The table separates implementation from the remaining evidence.

| Step | Capability | Implementation | Qualification or limit |
|---|---|---|---|
| 1 | P1 — Drum-bleed gate / expander | Existing Gate composition | [Drum-bleed validation](https://github.com/Patrick-M-Bourget/plugkit/issues/499) is separate from Noise1. |
| 2 | P2 — Static notch de-hum | Merged [DeHumStage](../dsp/include/plugkit/DeHumStage.h) | Fixed tuning for steady hum. |
| 3 | P3 — Dynamic/gated de-hum | Merged [GatedDeHumStage](../dsp/include/plugkit/GatedDeHumStage.h) | No P3 confidence source for NoiseView. |
| 4 | P4 — Adaptive de-hum | Merged [AdaptiveDeHumStage](../dsp/include/plugkit/AdaptiveDeHumStage.h) | [Acceptance review](https://github.com/Patrick-M-Bourget/plugkit/issues/480) remains open. |
| 5 | P5 — Broadband spectral denoise | Merged [SpectralDenoiseStage](../dsp/include/plugkit/SpectralDenoiseStage.h) | [Standalone runtime evidence](https://github.com/Patrick-M-Bourget/plugkit/issues/481) remains open. |
| 6 | P6 — Impulse removal | Deferred | Outside Noise1 V1. |
| 7 | P7 — Noise view | [NoiseView](../ui/plugkit/ui/NoiseView.h) merged in [PlugKit #541](https://github.com/Patrick-M-Bourget/plugkit/pull/541) | Display coverage establishes no acoustic result. |
| 8 | P8 — Plugin composition | Noise1 [engine](https://github.com/Patrick-M-Bourget/noise1/pull/2) and [editor](https://github.com/Patrick-M-Bourget/noise1/pull/4) merged | Qualification remains open under [Noise1 V1](https://github.com/Patrick-M-Bourget/plugkit/issues/523). |

**Remaining sequence.** Evaluate broadband hiss reduction separately from tonal hum removal, then test them together on real material. [N8](https://github.com/Patrick-M-Bourget/plugkit/issues/531) requires signal, runtime, recording and listening evidence. [N9](https://github.com/Patrick-M-Bourget/plugkit/issues/532) depends on N8 for host validation and the internal release decision. Neither milestone follows automatically from a merge.

## 4. Decisions (settled with Pat, 2026-12-16)

| # | Question | Decision |
|---|---|---|
| 1 | Where do the capabilities live? | **plugkit** (not a new plugin, not inside gate1) |
| 2 | Plugin or module? | **Capabilities in plugkit-dsp/-ui**, composed by plugins |
| 3 | Adaptive latency (P4) | **Zero by default** (2026-12-17); the 2,000 ms archival fixed processing delay is a configurable construction-time option for consumers that need it — predictive lookahead remains unimplemented |
| 4 | Spectral denoise (P5) | **Real-time** |

## 5. Open questions and honest boundaries

- **The patent is blocked (403).** Do not cite the ±2% drift budget or the 1,024–4,096 notch count as specs; cite them as vendor documentation. Re-search before implementation.
- **Vendor evidence.** The 1,024–4,096 notch count, ±2% drift budget and 2,000 ms latency are vendor claims. P5 links the spectral subtraction and Wiener literature above. P6 still needs a separate literature review before implementation.
- **P6 (impulse removal) is undocumented.** Do not start it until P1–P3 are tested on real material.
- **Profile integration.** P5 has capture, prepared updates and saved profiles. P3 capture and consumer session wiring remain separate work.
- **A full-window FFT for real-time denoise (P5)** — the latency budget of a 1,024–4,096 sample window at 44.1 kHz is 23–93 ms; it is implemented (real-time, one FFT pair per hop per channel, in place, no allocation) and the legacy settings bypass check (bit-for-bit) and the no-noise RMS bound are verified in `tests/SpectralDenoiseStageTest.cpp`. What is NOT verified: a footprint measurement on real material, and any acoustic (as opposed to synthetic-signal) claim about the musical-noise artefact.

## 6. What a new capability must meet

- **A new header, one file, one stage.** The stage is fed the pieces of each run in order, from the grid's start at prepare(). No stage holds state that does not reset at prepare().
- **A settings struct** with defaults that match the analog and with `operator==` so unchanged settings are skipped.
- **Testable in plain C++, no JUCE**, through `plugkit::test` helpers.
- **The null check** is bit for bit.
- **A line in README.md's "Every header"** and in this document.
- **A gallery specimen** (UI piece) or a test (DSP piece).
- **No allocation in process()** — every allocation happens at prepare().
- **Docs.** At the minimum: this document, README.md, and the Gallery (UI).

## 7. Glossary terms

- **Noise profile.** The per-bin or per-harmonic level of the noise the user wants to remove, measured from a quiet section of the track (or an explicit snapshot).
- **Gate/expander.** A downward expander: Range, Ratio, Knee and Threshold describe how the gain falls below the Threshold. In **Gate** mode, the gain falls below the Threshold; in **Duck** mode, it falls while the key is loud.
- **Notch.** A narrow band-stop filter, with zeros on the unit circle at its frequency and poles matched to the analog notch design.
- **Gated notch.** A notch whose depth follows the detector's confidence: engaged while the noise profile says the frequency is noise, closed otherwise.
- **Adaptive notch.** A gated notch whose centre frequency and amplitude track over a sliding window, so the hum is followed rather than fixed.
- **Confidence meter.** For gated notches: a readout of how certain the tracker is in the noise's frequency. A number between 0 (unknown) and 1 (certain).
- **Run grid.** 16 samples; see `RunGrid.h`.
