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
- **Per-notch energy detector.** Each slot has a narrow-band energy read at its centre frequency — a Goertzel filter over a fixed window (e.g. 256 samples) with a one-pole smoother on top, so one detector per slot costs ~10–20 flops per sample per slot. The notch bank and the detector both run in the same pass over the audio.
- **The gating logic.** When the detector reads louder than the noise profile predicts (profile is a per-slot dB level from a quiet section, set by settings), the notch *stops* — the notch's depth fades toward 0 dB (closed), the audio passes. When the detector reads at or below the profile, the notch *engages* (the notch's depth is at its default). This is the same gating envelope as the Gate's (attack/release/hysteresis-ish), but on each slot.
- **The profile.** In the implemented stage, the profile is a **shared** `floorDb` (one level in dBFS for every slot, set by the settings, by the user once) and a shared `hysteresisDb` — the roadmap's per-slot `{ frequencyHz, depthDb, floorDb }` struct is a UI-level refinement; the shared profile is the honest base design. The user sets the profile once (a UI control in the plugin: snapshot a quiet section); auto-record is NOT implemented.
- **The readout.** `engagedCount()` and `slotReadout(slot)` report the slot's frequency, its one-pole read in dBFS, the depth it is now playing and whether it is engaged — the confidence meter is P4's job.
- **Engagement state.** A slot starts engaged (the hum is the default) and holds its engaged state inside the hold band — the band is `[floor - hysteresis, floor + hysteresis]` — so a flickery read does not chatter the notch.
- **The failure mode (honest).** A wanted tone weaker than the quiet-section noise at the slot is indistinguishable from the noise: the read lands in the hold band, the slot stays engaged, and the wanted tone is attenuated by the notch — this is NOT a fault, it is the static-profile limit. A strong wanted tone (above `floor + hysteresis`) opens that slot's notch. A drifting hum is never tracked — the centre is fixed; the readout says what is engaged and where.
- **Latency: zero.** The detector only computes a level ahead of the notch, and the notch runs in place, no delay.
- **Null check:** at full bypass (every slot at 0 dB, or the stage off), the stage leaves the audio alone bit for bit — it must skip the notch bank entirely, not filter it with unity gains, because a unity-gain notch is not a no-op numerically.

**Reuses:** P2's notch bank, `DetectionStage` / `Detector` / `LevelHold` patterns (the detection pattern generalised to a notch), `Smoother.h`.

**Test:** (a) a 60 Hz buzz plus a 4 kHz tone, gated at the hum's frequency — 4 kHz passes, 60 Hz attenuated (measured in the last second of a 4 s run); (b) a strong wanted tone at the 4th hum harmonic (240 Hz, -5 dBFS, profile at -20 dBFS) — that slot closes and the tone passes, while the 60 Hz slot stays engaged and the buzz is still attenuated (the same two assertions, in one pass); (c) a steady 60 Hz buzz with no wanted audio — full reduction, and the readout reports the 60 Hz slot engaged with a read near the tone's level; (d) a drifting 30 → 50 Hz hum — the notch centre is fixed, so the notch does NOT track: the tone is not attenuated to the 60 Hz level, and the readout reports the 60 Hz slot engaged at 60 Hz (that tracking is P4's job, not this stage's — do not pretend it here). (Plus: zero depth and the off state leave the audio bit for bit, both channels are filtered identically, no allocations in process(), slots at or above 90 % of Nyquist are skipped, no latency.)

**Risks.** CPU: a 32-slot detector at 48 kHz is ~1–2 Mflops/s, fine. Tuning the attack/release for each notch without the gate \*open the moment the tone is there\* — an important effect of the gating vs the static approach.

---

### P4 — Adaptive de-hum (ULTIMATE GOAL)

**Goal.** Continuous tracking of drifting hum frequency/amplitude (±2%), at ~2,000 ms latency, for archival material. This is the capstone; the research cites it from iZotope's RX 10 and the blocked patent (403 — see below).

**New capability.** `AdaptiveDeHumStage` in `dsp/include/plugkit/AdaptiveDeHumStage.h` (new header, `namespace plugkit::dynamics`).

**Implementation:**

- **Frequency tracking.** A sliding-window tracker over a tunable window (e.g. 100 ms) that estimates hum frequency (the peak bin of a Goertzel pass, or a zero-crossing-based phase-locked loop). The tracked frequency is the mean; ±2% of it is the tracking budget (the ±2% in the research is the budget of drift the tracker is required to follow, not a setting).
- **Amplitude tracking.** A one-pole on the Goertzel bin energy — the estimate of the hum's level, smoothed over the window.
- **The notches track.** The notch bank (P2's, renamed or wrapped) is re-designed at the tracked frequency each run (or a run, or two — every 32–64 samples; re-designing 32 biquads every run is cheap and safe, plugkit's Bands do the same). Depth is re-applied each run.
- **The latency strategy.** At 2,000 ms, the Lookahead machinery (a 10 ms budget, `LookaheadStage`) cannot work. Instead:
  - The Engine includes a `DelayLine` of 2,000 ms, so the audio is delayed by the full latency and the detector hears the window ahead of it — the same wiring as `LookaheadStage`, with a hundred times the budget. The delay is an integer (`delaySamplesFor (2.0, sampleRate)`), so the detector reads whole samples, exactly like the Lookahead pattern.
  - The latency is reported to the host via the Engine's `latencySamples()`, which the processor posts to the host through the `LatencyReporter` — `reportNow()` at prepareToPlay(), `post()` per block. The Plugin Shell does not otherwise change.
  - Global Bypass: audio still flows through the delay line (the host still expects the latency it was told), so a bypassed stage is bit-for-bit content, delayed by the same 2,000 ms it was always reported. The Engine can bypass the notch processing while keeping the delay; what it must not do is report a smaller latency than the audio really waits.
- **The confidence meter.** A per-slot or overall confidence readout: how certain the tracker is in its frequency (a fraction between "definitely drifting hum" and "unknown"). New UI piece for plugkit-ui (see the UI section).
- **Null check:** at Global Bypass, the audio plays bit for bit, delayed 2,000 ms as it is reported.

**Reuses:** P2's notch bank, `DelayLine.h` for the 2 s delay, the Auto Gate's `LevelHold` / window patterns for the sliding window. The Engine reports `latencySamples()` through the processor's `LatencyReporter` — the reporter is UI-side, not a stage reuse.

**Research needed — do this before implementation:**
- The patent (US Patent 11,488,619 — cited but blocked, 403). Search the patents or iZotope's RX 10 docs for "adaptive de-hum" or "tracking notch".
- The latency budget: what is 2,000 ms given to the user? 2 s is unhearable for live use; for archival it is fine but must be reported as the latency.
- The ±2% budget: in the research this is a budget of drift to follow, not a setting. Confirm the actual figure in the patent.
- The confidence meter: the research gives no specifics; CEDAR's meter is named but not specified. The plugkit design should define the confidence as the bin-peak's prominence over the neighbourhood (the decision between "hum" and "broadband noise"), and present it as a 0–1 fraction.

**Test:** (a) a 60 Hz buzz with a slow sine FM drift (60 Hz → 62 Hz, drifting over 2 seconds) — the notch tracks and the 60 Hz leaks at most a dB below the start; (b) a pitch sweep (30–300 Hz) — the notch either tracks cleanly or the confidence reads low; (c) Global Bypass — bit for bit.

**Risks.** Highest of any capability. 2,000 ms latency is unusual; global latency reporting to the host has to make sure the host doesn't produce two tracks that are out of sync. Archival mode UX. The patent is blocked; the specific ±2% and latency numbers are vendor-documented, not peer-reviewed.

---

### P5 — Broadband spectral denoise

**Goal.** Wiener / spectral subtraction for broadband hiss, with separate tonal/broadband controls and stacked light passes rather than one harsh pass. **Real-time** (Pat's decision). This is the largest-scope capability and the one most in need of literature research.

**New capability.** `SpectralDenoiseStage` in `dsp/include/plugkit/SpectralDenoiseStage.h` (new header, `namespace plugkit::dynamics`).

**Implementation:**

- **The FFT.** plugkit has no audio-thread FFT. `test-support/include/plugkit/test/Spectrum.h` holds a radix-2 iterative FFT in double (~60 lines); it is a test tool, not a shared binary, so the stage **copies** it into plugkit-dsp as `plugkit::SpectralAnalyzer` in `dsp/include/plugkit/SpectralAnalyzer.h`. The copy stays in double for exact-numerics tests; the audio-thread stage should run it in float (the tests keep the double reference). It processes samples into an STFT: 50% overlap with a Hann window, hop 256–512 samples, window 1024–4096 samples (the choice sets resolution-vs-latency: 1024 gives 43 Hz/bin at 44.1 kHz, 4096 gives 10.7 Hz/bin; keep 4096 for archival, 1024 for monitoring). The UI's `AnalyzerSpectrum.h` uses JUCE's own `juce::dsp::FFT` on the display thread and is not the source of the audio path — nothing is shared between them.
- **The overlap-add path.** The FFT sees the window, then the denoised window is weighted by a raised-cosine/overlap-add. Latency: the audio lags the detector by a full window at most (1,024/44,100 ≈ 23 ms, or 4096/44,100 ≈ 93 ms), which is the honest number to report to the host; steady-state output advances by the hop, but the host's buffer must cover at least the window, and the reported latency must be that window, not the hop.
- **The profile.** A quiet-section profile: a per-bin dB level set by settings. Either (a) a snapshot from the UI during a quiet section, or (b) automatic — first N milliseconds of the track.
- **The gain computer.** A Wiener filter: gain = loudness / (loudness + attenuation). A simpler spectral subtraction: (x - profile) clamped at 0, attenuated toward 0 dB. **This must be a parameter choice** because the two have very different musical-noise artefacts — a Wiener filter keeps the wanted audio as a coherent tone, while subtraction produces a "pumping" effect. Use the split: **tonal** (P3's gated notch for the buzz/tone) **+ broadband** (subtraction for the hiss), independent controls — the research's own recommendation.
- **The artifacts.** Wiener/spectral subtraction with harsh attenuation produces musical noise ("watery" smears and bubbling); this is the one artefact to flag in the docs and tests. Mitigate by light, stacked passes (a global gain of -3 dB per pass, three passes — the research's "multiple lower-reduction passes"), and by raising the floor at audio depth (e.g. no boost down below the profile by more than 12 dB).
- **Null check:** when bypassed, the stage leaves the audio alone bit for bit (same wiring as the Gate). The unbypassed stage is **not** bit-for-bit: an FFT/OLA path is not an exact re-synthesis, so it is verified by an RMS error bound against the reference (e.g. < 1e-4 full scale with no noise present), never by exactness. Do not claim a null check that the algorithm cannot meet.
- **Latency:** a full window's delay (one window's worth of audio, ~23–93 ms), reported to the host via `latencySamples()` — the same wiring as any other delayed stage.

**Reuses:** the test FFT copied into plugkit-dsp (a small new piece, justified — it is a 60-line radix-2, no external dependencies), `Smoother.h`. The OLA path needs a small internal ring buffer of the window (the audio lags the detector by that window); a full-window `DelayLine` for the 2 s latency is the P4 pattern, not this one — the P5 ring buffer must not be a second `DelayLine`.

**Research needed — do this before implementation:**
- The literature on spectral subtraction (Berouti et al. 1979; Boll 1979) and Wiener filtering for denoising (e.g. Berkley/CDM 1998; the "OM-LS" — advanced spectral de-noise — is from recent patent literature, not peer reviewed — verify the reference or skip).
- The musical-noise artefact and its mitigations (Lippmann & Nelson 1998; Kamath & Martin 1997).
- Real-time constraints (overlap-add latency vs perceptual artefacts).
- The profile's correctness: the profile must be re-sampled when the track changes (start of song, BPM, etc.) and should be able to be snapshot-and-restore.

**CPU.** One FFT pair (forward + inverse) per hop, one per channel: at 4096-sample window, 50% overlap at 44.1 kHz, ≈ 21 hops/s per channel ≈ 42 4096-point FFTs/s — comfortably real-time in float, but it must be measured, not assumed; a footprint test through `plugkit::test_support` is the honest gate. **Risks.** Highest scope tension in this document — but real-time is Pat's stated decision. Mitigate with stacked light passes and the strong hypothesis that the SIMPLER decomposition (P2 static + P3 gated notch for tonal hum, then P5 only for broadband hiss) covers the suite's scope.

---

### P6 — Impulse removal (de-click / de-crackle)

**Goal.** Remove short clicks, pops and vinyl ticks. **Deferred from now.** The research lists it but gives no details; the industry standard answers are transient-detection + interpolation, and several papers and products exist. This capability is the least documented in the research and should not be implemented before P3 is tested on real material.

**Implementation sketch (for future work):**
- A transient detector (sample-to-sample or run-grid envelope, threshold set by the noise floor, de-click passes either attenuation or interpolation of the clicked sample).
- A confidence meter (of the sort P4 introduces).
- Tests: impulse added to a tone, assert the click is gone and the tone's shape is preserved.

---

### P7 — The spectrogram / noise view (UI capability)

**Goal.** A display the user can see the noise's actual signature before processing — the guitar-specific caveat the research makes ("don't blindly default to 60 Hz"). plugkit's `AnalyzerSpectrum.h` shows a single-window FFT (dB, smoothing, Peak Hold, Tilt) on the display thread — no scrolling time-frequency view, no profile overlay, no confidence readout.

**New pieces for plugkit-ui:**
- `ui/plugkit/ui/NoiseView.h` (new header) — a scrolling spectrum (or a dual-window: recent spectrum band + a long-time-averaged profile bar), per the same frame rate as the Analyzer.
- A "profile" overlay — the long-time-averaged spectrum, drawn beneath the live — a simple per-bin ring-buffer read (`TapRing<NoiseProfileRecord, runSamples>`).
- A confidence meter for gated notches (P3/P4).

**Reuses:** the Analyzer's FFT + smoothing (or a new, smaller FFT on the UI thread); `TapRing` for profile records.

**Design-system:** the view is new — it lands in `docs/COMPONENTS.md` and the Gallery, exactly as plugkit does for new UI pieces.

---

### P8 — The plugin composition

**Goal.** Decide which plugin(s) hold each capability, and which capabilities stay in plugkit.

**Decision (recorded with Pat): capabilities in plugkit, not a new plugin or gate1.** No new plugin will be created for these. Any suite plugin that needs noise reduction composes plugkit pieces; the "noise reduction" user experience — the spectrogram, the profile, the confidence — lives in plugkit-ui so any plugin can use it. This is consistent with gate1's existing pattern (an Engine owns plugkit's Gate) and eq1's pattern (a plugin owns plugkit's Band chain).

**What this means for the suite:**
- gate1 (the gate) continues to own a Gate; the expanded capabilities are available to it if the bleed use case needs them — which is already covered.
- New plugins doing noise reduction are **not** created by this roadmap.

## 3. Sequencing

| Step | Capability | New plugkit-dsp | New plugkit-ui | Research needed | Risk |
|---|---|---|---|---|---|
| 1 | P1 — Drum-bleed gate / expander | none | none | low | none |
| 2 | P2 — Static notch de-hum | `DeHumStage` + notch engine | — | medium | medium |
| 2a | P2 — Static notch de-hum | **implemented** (branch `noise-reduction/capabilities`) | — | — | — |
| 3 | P3 — Dynamic/gated de-hum | `GatedDeHumStage` + profiles | NoiseView (profile overlay), confidence meter | medium | medium |
| 3a | P3 — Dynamic/gated de-hum | **implemented** (branch `noise-reduction/capabilities`) | confidence meter still pending (P4) | — | — |
| 4 | P4 — Adaptive de-hum (ULTIMATE) | `AdaptiveDeHumStage` + latency path | confidence meter (extend) | high (patent blocked) | high |
| 5 | P5 — Broadband spectral denoise | `SpectralDenoiseStage` + audio-thread FFT | NoiseView (profile overlay) | high (literature + footprint) | high |
| 6 | P6 — Impulse removal | deferred | — | high | high |
| 7 | P8 — Plugin composition | — | — | low | medium |

**Suggested order: 1 → 2 → 3 → 4, with 5 as a parallel branch once 2 and 3 prove the notch engine (its own latency and artifacts need separate design), 6 deferred, 7 at the end.**

**A key cap-stone decision for P5:** Pat wants real-time. The efficient path is the SIMPLER decomposition — **tonal hum via P2/P3 + broadband hiss via P5 = the most complete coverage**. Verify with real material. If P5's complexity does not justify the time relative to P2/P3, the suite may choose to skip P5 entirely.

## 4. Decisions (settled with Pat, 2026-12-16)

| # | Question | Decision |
|---|---|---|
| 1 | Where do the capabilities live? | **plugkit** (not a new plugin, not inside gate1) |
| 2 | Plugin or module? | **Capabilities in plugkit-dsp/-ui**, composed by plugins |
| 3 | Adaptive latency (P4) | **2,000 ms acceptable** (archival use) |
| 4 | Spectral denoise (P5) | **Real-time** |

## 5. Open questions and honest boundaries

- **The patent is blocked (403).** Do not cite the ±2% drift budget or the 1,024–4,096 notch count as specs; cite them as vendor documentation. Re-search before implementation.
- **The sources are vendor/blog articles.** iZotope, CEDAR, Neva and RX docs are not peer-reviewed. The 1,024–4,096 notch count, the ±2% drift budget and the 2,000 ms latency are all vendor claims; cite them as such. P5 and P6 especially need peer-reviewed literature (Berouti et al. 1979, Boll 1979, Lippmann & Nelson 1998, Kamath & Martin 1997 are the starting points) before implementation.
- **P6 (impulse removal) is undocumented.** Do not start it until P1–P3 are tested on real material.
- **The profile extraction path** is not in the suite today: a UI snapshot of a quiet section (P3) and of the first N milliseconds (P5) is unspecified, and its UX is the open item. The profile is also a settings struct a user saves — the storage format is unspecified and must not depend on `Settings` binary layout.
- **A full-window FFT for real-time denoise (P5)** — the latency budget of a 1,024–4,096 sample window at 44.1 kHz is 23–93 ms; that is modest and must be verified against a real OLA implementation, not assumed. The design must run the null check (bypassed bit-for-bit) and a footprint test; it is not yet verified.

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
