# noise1 V1 engineering specification

[Tracker #523](https://github.com/Patrick-M-Bourget/plugkit/issues/523) · [Validation plan](noise1-validation.md) · [Existing DSP and P8](noise-reduction.md#p8--the-plugin-composition)

## Product boundary

Build one mono/stereo insert for electrical hum and relatively stationary hiss. A guitarist can monitor hum suppression with zero added samples. An editor can learn hiss from a quiet interval, adjust reduction and hear what was removed. Preserve wanted attacks and sustain. No drum bleed, de-click, speech isolation, de-reverb, automatic source classification, adaptive broadband learning, offline destructive editing or separate hum plugin.

This proposal extends the consumer scope of P8. Plugkit still owns reusable capabilities. Its earlier roadmap did not commission a plugin. Record the consumer decision and confirm permanent identity in N3. The planning branch creates no product repository. Until the consumer exists, #523 holds the work queue in Plugkit. Link consumer PRs back here using qualified issue references. Keep #499 and #483 independent. Treat #478 as a separate source of gated-hum evidence. #482 supplies shared UI. Never use uncommitted UI files as build inputs.

## Signal flow and timing

```text
input ─┬─ selected hum stage ─┬─ spectral path ─ expander ─ wet ─┐
       │                      └─ Learn tap                       │
       └─ delay L ─────────────────────────────────────── dry ───┴─ monitor selector ─ trim
```

Capture and meters never modify samples. The selected hum detector reads the input. Learn sees post-hum, pre-denoise audio even when the existing profile is active. The expander keys from its own input. Keep the 16-sample Plugkit run grid continuous across host callbacks, with commands tagged by absolute sample position. No synthetic lookahead. AdaptiveDeHumStage uses zero fixed delay and Gate lookahead stays off.

| Quality | W / hop | L in samples | At 48 kHz | Contract |
|---|---|---:|---:|---|
| Live (initial) | none | 0 | 0 ms | Hum and Expand only. Preserve saved profiles. Disable Learn with a reason. |
| Monitor | 1024 / 512 | 1024 | 21.33 ms | Lower latency spectral processing |
| Studio | 4096 / 2048 | 4096 | 85.33 ms | Finer frequency spacing |

L belongs to the plugin mode. Legacy P5 skips an empty profile with zero latency. In spectral modes maintain an aligned post-hum delay or continuously primed unity path even when P5 is skipped. Feed Expand the aligned post-hum signal when spectral amount is zero, disabled or missing. Avoid double delay. Prime both routes before switching. Suppress the virtual half-window in P5. Emit silence for the first L samples after reset. Feed at least L zeros after the last input and account for any measured filter ring-out separately in tail reporting.

Let d be original input delayed L, w the fully processed result before trim and m the linear Mix fraction. Normal output = trim × ((1−m)d + mw). Removed = trim × (d−w), independent of Mix. Compare the difference before trim. Include hum filter phase changes in the residual and label the audition “Listen Removed”. Global bypass wins over trim, mix and audition. Route exact d after the bypass fade. Keep the dry delay running. Clear audition on bypass, state load and editor close. Respect the suite bypass and tail conventions. Test processBlockBypassed and normal processing.

Quality is a non-automatable configuration. Queue changes during playback. Apply only at a host-safe stopped reconfiguration or next prepare, showing pending state until then. No midstream change in L. Use plugkit::ui::LatencyReporter from the shell, publish the prepared value at prepareToPlay and keep host callbacks off the audio thread. If reconfiguration is unavailable retain current quality and report pending. Reset on seek/discontinuity, clear stale history and preserve valid profile data.

## N1 · Capture and calibration

Proposed plain C++20 API in dsp/include/plugkit/NoiseProfileLearner.h, namespace plugkit::dynamics. Follow AudioBlock/ConstAudioBlock conventions. prepare(rate, channels, W) reserves buffers off thread. begin(generation), consume(block), cancel(), reset() and readout() are bounded. Readout includes capture state, received and required samples, completed frames, error and generation. Publish completed bins to a preallocated slot. Keep raw audio only in the analysis ring. No playback interruption, automatic capture at load or captured audio in state.

- Capture exactly S = round(3 × sampleRate) post-hum samples from the accepted start. Include only full frames starting at jH with jH+W ≤ S. Expected frames = 1 + floor((S−W)/H), H=W/2. No pre-command samples, tail padding or samples beyond S. Progress uses consumed samples. Final partial host blocks must split correctly.
- Use SpectralAnalyzer with the same periodic Hann, raw forward transform and W/4 normalization as P5. For each bin k from 0 through W/2 inclusive, compute mean of |X[k]|² over complete frames and channels in double precision. Divide by (W/4)², then convert via 10 log10(max(power, 1e−16)). Keep the P5 convention even at DC and Nyquist. Never average dB or sum waveforms before measuring. One linked profile feeds both channels. P5 may still derive different instantaneous gains per channel.
- Reject unsupported dimensions, missing samples, nonfinite input, any absolute sample ≥1, combined RMS ≤−100 dBFS or a bin above 0 dB in this convention. Treat these as initial capture rules for evaluation. Exact silence is invalid. A loud wanted signal may still pass validation, so instruct users to capture noise only. No speech or music rejection claim.
- States are Empty, Ready, Capturing, Pending activation and Failed with reason. Keep active and candidate separate. Cancel, failed capture, prepare change, source configuration change or discontinuity invalidate only the candidate. A new Learn supersedes an earlier request. Clear invalidates outstanding generations and removes the active profile. Global bypass cancels capture. A hum configuration change marks prior data as potentially stale and prompts relearning. Never silently replace a profile.

## N2 · Profile lifecycle and real-time updates

V1 schema stores version, sample rate, W, hop, channel layout, linked-power policy, normalization ID, bin count, frame count, capture length, hum configuration fingerprint and W/2+1 float dB bins in [−160,0]. Use explicit fixed-width encoding, defined byte order, bounded lengths and integrity check. Limit encoded data to 64 KiB per profile. Version or normalization mismatch, wrong rate/layout/window, impossible counts, bad checksum, NaN or trailing data fail closed. Preserve incompatible saved data as inactive for returning to compatible settings. New invalid session data must never reuse a different session’s active profile. An unsuccessful Learn in the current session leaves its earlier valid profile intact. One saved profile per session slot in V1. No interpolation across FFT sizes or sample rates.

Existing SpectralDenoiseStage::setSettings rebuilds the FFT, copies vectors and clears rings. Restrict it to preparation. Add an opt-in prepared path that retains P5 public behavior for existing clients. Prepare FFT, power buffers and smoothing state once. Use at least three fixed storage slots with explicit single-writer ownership, generation numbers and acknowledgement before recycling. Queue bounded commands to the audio thread. A producer retains the newest pending request if full. No waits, heap reclamation, mutexes, I/O or host calls on the audio path. Copy completed profile data into a separate bounded snapshot for persistence. UI and state saving must never read a buffer being modified. State restore may run away from the UI thread. Keep decoding and expensive work off the callback. Include a synchronous prepared path for deterministic offline renders.

Apply profile changes at hop boundaries. Smooth old and new gains over at least two hops using the same input spectrum. Clear fades to unity. A replacement never clears overlap history. Derive sensitivity by multiplying learned power by 10^(sensitivityDb/10). Clamp effective power to the existing P5 limit. Preserve P5 floor semantics as residual depth below the profile. Implement Amount as interpolation from 1 to the computed gain, bounded to [0,1]. Amount zero uses the exact aligned dry route for that stage. Keep the subtraction coefficient at 1 for V1. Separate module Amount from whole-plugin Mix.

## N3–N7 · Consumer design

Bootstrap with scripts/new-plugin.sh in a separate checkout. Confirm unique four-character code, manufacturer and bundle IDs before running. Use the template Engine, Settings, PluginProcessor, session, editor, tests and CI. Pin a released tag or full main SHA per ADR 0002. Bump pins through reviewed consumer PRs for N2 and #482. The shell handles parameters, host latency, persistence, presets and meters. Engine remains JUCE-free. Preallocate mono/stereo buffers for supported rates, slice oversized blocks and handle zero-length calls. Support 44.1, 48, 88.2, 96, 176.4 and 192 kHz. Reject unsupported layouts explicitly.

Proposed stable IDs below use the module prefix plus the field name. Adopt template IDs for existing bypass and output controls. Freeze actual IDs, normalized mappings and migration fixtures before shipping. Defaults start transparent. All ranges are proposals to verify at N8.

| Group | Fields and initial values |
|---|---|
| hum | mode Off/Static/Gated/Adaptive (Off), frequencyHz 40–100 (60, shortcuts 50/60), harmonics 1–32 (8), depthDb 0–48 (24), q 2–60 (12) |
| hum detection | gateFloorDb −100…−20 (−60), hysteresisDb 0–12 (3). Gated uses a shared threshold. Adaptive uses its own learned median and 30–120 Hz scan. Show confidence only when available. |
| denoise | enabled false, algorithm Wiener/Subtraction (Wiener), amount 0–100% (50), sensitivityDb −12…+12 (0), floorDb 0–30 (12) |
| expand | enabled false, thresholdDb −90…−10 (−55), rangeDb 0–60 (12), ratio 1–10 (2), attackMs 0.1–50 (2), holdMs 0–250 (40), releaseMs 10–1000 (180), hysteresisDb 0–12 (3) |
| master | mix 0–100% (100), output gain 0 dB at reset using template bounds, global bypass off, quality Live |

Map ratio to Gate inverseRatio = 1/ratio. Keep internal detection, no automatic Gate or lookahead. Ramp continuous levels over about 10 ms. Crossfade mode changes with latency-matched paths. Avoid repeated detector resets on unchanged controls. Audit P4 setters for profile-ring resizing and state reset. Prepare structural changes off thread or defer until safe. Mark structural controls non-automatable if the implementation cannot meet this contract. Never execute a rebuilding setter for every automation sample.

The editor exposes independent Hum, Denoise and Expand controls, quality, Learn/Cancel/Clear, progress, profile status, Listen Removed, input/output meters and profile overlay. Distinguish level units from gain reduction. Use the reviewed NoiseView API and label only available data. No spectrogram dependency. Keep meter updates bounded and editor-independent. Store quality, stable parameters and compatible profile in session and user presets. A/B slots retain their own profiles. A full session load replaces prior state. Factory programs change settings only, preserve the user's compatible profile, and prompt Learn if absent. Capture, progress and audition are transient commands. Setup and restore never start a recording.

## Implementation checklist

Start from the first ready item in #523. Follow docs/HANDOFF.md, one issue and PR per implementation branch, tests first. Review each milestone against the companion plan. Register public headers, tests and release notes in the owning repository. N8 and N9 are release decisions. No automated publishing.

| Ticket | Deliverable | Owner | Needs |
|---|---|---|---|
| [#524](https://github.com/Patrick-M-Bourget/plugkit/issues/524) | N1 · Learn a noise profile from a noise-only capture | Plugkit | Ready |
| [#525](https://github.com/Patrick-M-Bourget/plugkit/issues/525) | N2 · Publish profiles and change spectral settings without resetting audio | Plugkit | #524 |
| [#526](https://github.com/Patrick-M-Bourget/plugkit/issues/526) | N3 · Bootstrap the noise1 plugin from the Plugkit template | noise1 | Ready |
| [#527](https://github.com/Patrick-M-Bourget/plugkit/issues/527) | N4 · Compose Hum, Learn, Denoise and Expand in the engine | noise1 | #525, #526 |
| [#528](https://github.com/Patrick-M-Bourget/plugkit/issues/528) | N5 · Align bypass, mix and removed-noise audition with host latency | noise1 | #527 |
| [#529](https://github.com/Patrick-M-Bourget/plugkit/issues/529) | N6 · Build the noise1 editor and profile workflow around NoiseView | noise1 | #528, #482 |
| [#530](https://github.com/Patrick-M-Bourget/plugkit/issues/530) | N7 · Freeze parameter IDs, automation and factory presets | noise1 | #529 |
| [#531](https://github.com/Patrick-M-Bourget/plugkit/issues/531) | N8 · Measure noise reduction, signal preservation and runtime cost | noise1 | #530 |
| [#532](https://github.com/Patrick-M-Bourget/plugkit/issues/532) | N9 · Validate hosts and prepare internal noise1 release candidates | noise1 | #531 |

N3 starts with identity and repository planning. N6 also needs the shared NoiseView in #482. Each ticket carries its own acceptance criteria.
