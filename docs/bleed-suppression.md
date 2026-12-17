# Drum bleed suppression in Plugkit

Design proposal for [#499](https://github.com/Patrick-M-Bourget/plugkit/issues/499) · [Validation and acceptance](bleed-validation.md)

Start with the hi-hat leaking into a snare top microphone. Preserve ghost notes, the crack and the wire decay. Attenuate hats between hits and during the snare tail. A simultaneous hit can share the same time and frequency as the snare. Prefer audible spill to a missing attack when evidence is ambiguous. Treat perfect isolation as out of scope.

The existing Gate with Detection EQ (P1) is the comparison for between-hit reduction. P9–P11 supply target recognition. P12a/b and P13 add suppression during hits. P14 is optional and requires a second mic. P15 is a research decision only. The first release candidate uses a single close mic. Keep hum, stationary denoise, impulse repair, NoiseView, host routing and the noise1 editor separate. No new plugin, model download or change to Gate defaults.

## Handoff and sequence

Read the live dependency list in #499, docs/HANDOFF.md, CODING_STANDARDS.md and GLOSSARY.md. One issue per branch from origin/main. Use tests first. The planning files live on drum-bleed-plan until integrated. Follow issue links even if the files are absent on main. Register tests in tests/CMakeLists.txt and public headers in README.md. Update CLAUDE.md, CHANGELOG.md and the component index when applicable. Include before/after results and the validation record in each PR. Have a second reviewer reproduce boundary failures and one held-out render.

1. Freeze fixtures, metrics and the Gate baseline. Build P9, then P10 and P11. Evaluate recognition before using its decisions for gain.
2. P12a may proceed independently once the [P5 implementation](https://github.com/Patrick-M-Bourget/plugkit/issues/481) is on main. Check for both SpectralAnalyzer.h and SpectralDenoiseStage.h. The [reviewed branch](https://github.com/Patrick-M-Bourget/plugkit/blob/f5c679c/docs/noise-reduction.md) is a reference only. Never copy a competing FFT into main.
3. Combine P11 and P12a in P12b. Add P13, then validate the single-mic chain. Only pursue P14 with aligned references. Revisit P15 if measured failures warrant it.

## Interfaces and timing

Proposed headers under dsp/include/plugkit, namespace plugkit::dynamics. Keep the reusable transform independent of classification. Follow local naming and AudioBlock, ConstAudioBlock, RunGrid and AllocationGuard conventions. Core DSP is plain C++ without JUCE. Use float audio and double accumulators for power, statistics and timestamps converted from seconds. Keep sample indices as signed 64-bit integers.

| Component | Input → output | State and timing |
|---|---|---|
| TransientDetector | read-only audio → onset sample, decision sample, strength, band energies | One event per attack, causal |
| SourceProfile / builder | isolated labelled hits → immutable target or spill template | Finalize and serialize off thread |
| SourceDetector | onset features + profiles → score, target flag, validity, event time | Causal. No audio delay |
| SpectralProcessor | in-place audio + frame callback → reconstructed audio | Fixed W samples in active mode |
| SpectralMaskStage | mixture powers + profiles + decisions → linked real gains | Inside the same transform |
| DecayEnvelopeStage | per-band energy + accepted events → protection weights | Same frame clock |
| ReferenceBleedDetector | optional aligned mic + main → reliability and spill estimate | Causal reference, no extra buffering in v1 |

Prepare(sampleRate, channels, maxBlockSize) off thread, reset without reallocating, apply settings on the run grid, process successive pieces with continuous state and expose latencySamples(). Use an event sink with bounded preallocated storage. A full queue drops telemetry only. State for processing stays local. Publish snapshots with a proven nonblocking handoff. Build and validate profiles off thread, swap slots at run boundaries and reclaim retired storage off thread. Reset clears history, events, holds, FFT rings and confidence while retaining the selected profile. Reprepare on rate, channel or transform change. Reject invalid sizes, nonfinite settings and unsupported layouts before activation.

Use mono or linked stereo. Sum channel powers for detection so polarity reversal cannot cancel hits. Use identical masks on both channels. No allocations, destruction of heap objects, locks, blocking calls, sorting of unbounded data, logging or file I/O on the audio thread. Precompute coefficients and scratch bounds. Proposed budgets per stereo instance including all scratch are 2 MiB for recognition and 8 MiB for the spectral chain. Validate with the protocol in the companion plan.

Analysis taps the original close mic. A live path can key the existing Gate from P11 with zero added buffering when lookahead is off. Report decision lag separately. Protect leading samples with provisional onset opening and measure false openings. A causal decision cannot restore an attack already muted. The spectral path uses one analysis/synthesis pair for P12b–P14. Evaluate decisions against absolute frame timestamps. Use only observations received by frame completion. Never apply a later block's last decision to earlier frames. Keep a dry delay of W for active bypass, wet/dry and removed = delayed dry − wet. Hard bypass outside the configured path is bit-exact with zero latency. Change latency only on reprepare. Flush by feeding W zeros and trim to original length after alignment.

## Proposed algorithms

### P9 · Detect attacks

Start with four bands spanning 40–180, 180–800, 800–4000 and 4000–16000 Hz. Clamp edges below Nyquist. Compute fast and slow power envelopes with coefficients exp(−1/(fs·tau)), initially 1 and 25 ms. Score positive log-energy changes above a noise floor, with hysteresis and a starting 8 ms refractory interval. Track the first crossing and the sample at which evidence became available. A hat is a valid onset. Instrument rejection belongs to P11. Silence clears pending events. Test double hits around the refractory boundary.

### P10 · Learn the drum and optional bleed

Capture at least six clean hits per class across soft, medium and hard velocities, two of each. Mark attack 0–12 ms, body 12–80 ms and tail 80–300 ms, ending at the next hit. Require full windows for training. Reject clipped, overlapping, silent and incomplete examples with a reason. Preserve the previous profile if capture fails. Store normalized log-band powers, robust median and median absolute deviation per region, absolute level distribution and per-band decay slopes. Retain a finer log-frequency envelope for spectral masks, initially 32 bands over 40 Hz–16 kHz. Record schema, band edges, rate, channel policy, counts and units. Validate serialization round trips, bounds and compatibility. Reject mismatches or explicitly remap in Hz off thread. No continuous learning from the evaluation mix.

### P11 · Identify the target

Compare the available prefix of each event with matching training regions. Start with mean absolute deviation from the target median divided by max(1 dB, robust spread). With a spill template, use spill distance minus target distance as the margin. Without it use a calibrated maximum target distance. Map monotonically into [0,1]. Call this a score, not a calibrated probability. Tune hysteresis on development sessions only. Publish provisional and confirmed events separately. Never wait for tail features to make an attack decision. Missing target means invalid, unity gain and zero confidence. Handle quiet targets using shape plus a level floor. Report kick and hat confusions individually.

### P12a · Share the streaming transform

Extract the P5 overlap-add loop behind a unity or gain callback. Preserve existing P5 API, profile scaling, output and bypass contract. Use periodic Hann analysis, hop W/2, rectangular synthesis, initial virtual half-window zeros, suppressed virtual output and cleared consumed slots. Mirror conjugate pairs and keep DC and Nyquist real. Test W = 1024, 4096 and 8192. For bleed start at 1024 for 44.1/48 kHz, 2048 for 96 and 4096 for 192. Latency is W/fs seconds. Include a frame start timestamp, valid sample interval, bin frequency and preallocated per-channel spectra.

### P12b · Suppress overlap

Fit nonnegative scales for target and bleed power templates to linked mixture power per frame using a fixed iteration count. Condition the target estimate on the event score and region. With no bleed template, estimate spill only in confident target-absent frames and hold during hits. Stay neutral until initialized. Start with gain T/(T+B+epsilon) from scaled target and bleed powers, limited to [10^(−rangeDb/20),1]. Use unity for empty bins and blend toward unity on uncertain overlap. Smooth across neighboring bins and across frames with rate-correct time constants. Provide attack protection, range and sensitivity. Record final applied gains for validation. No bin boost. A single shared mask cannot separate perfectly coincident sources.

### P13 · Protect the tail

Use per-band decay slopes fitted on isolated target hits. At a confirmed attack reset the expected power from observed target energy. Decay it in elapsed seconds. Raise the minimum gain while target energy remains plausible. Bound protection duration, retrigger smoothly on rolls and clear after silence. Compare against P12b with the same settings. A long cymbal wash must not keep protection open indefinitely.

### P14 · Optional reference mic

Estimate lag with bounded normalized cross-correlation on bleed-only intervals. Define positive lag as reference arriving first. Accept only stable causal lags from 0–20 ms. Estimate a smoothed cross-spectrum and magnitude-squared coherence |Sxy|²/(Sxx·Syy+epsilon). Use coherent reference power as additional spill evidence. Freeze adaptation on target attacks and reject reference leakage, weak coherence, missing channels and impossible lags. Fade to the single-mic estimate. Do not subtract raw reference waveforms.

### P15 · Optional research

Use residual failures on simultaneous hits to decide whether a learned model merits a separate proposal. Require licensed training and distribution rights, split by session, a reproducible classical baseline, offline comparisons, model size, CPU, latency and fallback. No runtime dependency or production implementation in this issue.
