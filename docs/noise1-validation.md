# noise1 V1 validation plan

[Specification](noise1.md) · [Tracker #523](https://github.com/Patrick-M-Bourget/plugkit/issues/523)

This is a protocol, with no claimed measurements. Freeze proposed product thresholds, reference machine, operating points and fixture digest before held-out listening. Record any change with its rationale, preserve the old score and rerun the comparisons. Report pass, fail or pending for each row. Missing evidence stays pending. Do not ship a mode whose safety, timing or quality checks failed.

## Reproduction and evidence

Use shared Catch2 helpers for deterministic checks and a consumer-only offline renderer for scored material. Require a fresh checkout at the reviewed SHA and record plugkit.conf, actual dependency SHA, OS, compiler, flags, CPU, plugin format and seed. Run scripts/check.sh build, test and docs at the Plugkit root for N1–N2. In noise1 run the pinned harness from the consumer root, for example ../plugkit/scripts/check.sh build, then test, docs, design, validate and cpu origin/main as available. Document the exact renderer invocation once implemented. CI must cover macOS and Windows. Record DSP, UI and overall test counts separately.

Each offline run saves a bounded manifest with schema version, recording authorization, session, split, channel roles, rate, start offsets, capture interval, W/H, latency, profile digest, parameters, calibration gain, seeds and every output hash. Use float WAV. Reject inconsistent lengths, channel counts, headers, trailing garbage in numeric fields and nonfinite samples. Compare re-derived audio and metrics with independent references. Checksums alone cannot establish DSP correctness. Never commit private audio or unapproved profiles. Include negative controls for unity, mute, swapped channels, a one-sample slip, stale profile, truncated flush and matching hashes on incorrect audio.

## Fixtures and measurements

- CI uses deterministic generators with seeds 20261217, 20261218 and 20261219. Include exact silence, 60 s of silence then recovery, subnormal tails, DC, Nyquist, impulses, offset and bin-centred tones, white and pink noise, steady 50/60 Hz plus harmonics, ±1 Hz drift over 10 s, a 55–100 Hz sweep, wanted notes on and beside harmonics, clipped input and nonfinite capture. Include identical, uncorrelated, one-sided and opposite-polarity stereo.
- Use independent learn and evaluation segments. Capture three seconds of noise only. Test held-out noise from the same source plus a changed floor and a different source. Construct mixtures x=s+b with active-region SNR 0, +10 and +20 dB. Keep the original stems and scale both together to peak ≤−3 dBFS. Include loud-to-soft playing, decaying chords, bends, sibilants, plosives, unvoiced speech and pauses. Label regions before scoring.
- Real-material suite requires documented permission, rate, mic or DI chain and recording IDs. Use development takes and at least two separate held-out sessions each for guitar DI/amp, dialogue and steady fan or tape-like hiss. Include genuine noisy takes and constructed mixtures with clean stems. Keep takes from the same session on one side of the split. No held-out preset tuning. Capture an independent noise-only interval per setup. A real noisy take without isolated stems supports listening and pause measurements only.
- Compare latency-aligned dry, Hum only, Denoise only, Expand only and combined, at fixed unity trim and full wet. Disable Expand when crediting broadband suppression. Compare Wiener and subtraction at identical profile, sensitivity and floor. Save removed audio. Offset by exactly L after complete flush. Never search for a better alignment to hide timing errors.
- Report reduction = 20 log10(RMS(b)/RMS(b′)) and target loss = 20 log10(RMS(s)/RMS(s′)). Use the exact gains from the mixture for test-only linear replay on separate stems. For adaptive notches replay the same coefficient timeline and identical initial state. Verify RMS(y−s′−b′) ≤1e−5 FS before attributing energy. Otherwise mark attribution unavailable. Measure actual output residual versus clean reference as well. Handle empty, zero and silent regions explicitly. No infinity counts as a passing score. Measure hum by projection onto the known phase trajectory on steady regions at least 1 s long. Exclude acquisition only from settled scores and report acquisition separately.

## Milestone gates

### N1 · Calibration

Compute the reference with a direct double-precision DFT on selected bins independent of the production FFT. Use a periodic Hann and linear mean power across frames/channels. Include bins 0, 1, W/8, W/2−1 and W/2. Above −120 dB in profile units require ≤0.05 dB error. Check finite floor at −160 dB. Include alternating loud/quiet frames to catch averaging dB. At 48 kHz exactly 144000 captured samples yield 280 Monitor frames or 69 Studio frames. Inject spikes immediately outside the capture. Verify they have no effect. Test start mid-block, cancel at last sample, repeat, superseded request and failure preserving last good data.

### N2 · Updates and compatibility

Round-trip every stored field and bin exactly at its serialized precision. Test missing checksum, wrong schema, invalid or huge dimensions, NaN, trailing bytes and incompatible rate/layout/W. Stress 1000 alternating replacement, clear and cancellation commands while rendering and reading snapshots. Check generation ordering and serialize during capture. No stale resurrection, torn bins, leaks or callback allocation. Compare a constant-amplitude tone during identical-profile swaps to a no-swap render within 2e−5 peak FS. Check the first and last samples. Legacy P5 tests must stay green.

### N3–N5 · Engine and routing

Run 44.1/48/88.2/96/176.4/192 kHz, mono and stereo. Compare identical streams at host blocks 1, 15, 16, 17, 63, 64, 127, 256, 511, 1024, 8193 and seeded irregular sizes. Include zero-length calls, seeks and repeated prepare. Feed settings at identical sample times. Require equal event positions and peak difference ≤2e−5 FS across partitions. Check no JUCE in Engine and no allocations in warmed processing, including profile adoption.

| Check | Expected outcome |
|---|---|
| Default and bypass | Bit-exact aligned input after any fade, including inactive stages. Live L=0. Monitor L=1024. Studio L=4096. No change when a profile appears or disappears. |
| Latency and startup | Neutral impulses at 0, H−1, H, W−1 and final position arrive exactly L samples later. First L output samples exactly zero even with active spectral removal. Flush retains the final impulse. |
| Unity transform | Isolated neutral STFT RMS error ≤5e−5 FS, peak ≤2e−4 FS including edges. Amount zero selects exact aligned stage input. |
| Mix and audition | At m=0, 0.5 and 1 check the specified linear combination. At unity trim, aligned dry minus wet minus removed ≤1e−6 peak FS. Settled bypass overrides output gain and audition. |
| Capture point | Compare profile against offline post-hum reference. Changing Expand, Mix or output trim must not change learned bins. Changing hum configuration cancels an in-flight capture. |
| Robustness | No nonfinite output on finite inputs. Follow template sanitization for malformed input. No stale state after transport reset or failed session restore. Audio never disappears for W samples during a live update. |

### N6–N7 · UI and state

Compare editor harness screenshots with both [approved N6 references](noise1.md#n6-editor-design). At 48 kHz in Monitor, capture the ready state with an accepted profile and the learning state after 86,400 of 144,000 samples. Verify 21.3 ms prepared latency, 60% progress, the Profile/Capture legend change, stable layout and readable controls. Check harmonic markers and confidence with and without detector data. Use deterministic inputs and report any differences in traces or readings. Check the smallest and largest supported scales for clipping and overlap. Attach the renders and test results to the consumer PR linked from #529.

Test keyboard-only Learn/Cancel/Clear, disabled Live capture explanation, prior-profile recovery, no-profile status, mismatched profile, pending quality, meter labels, accessible names, scale factors, editor recreation while capturing and session restore with no editor. Save and reload A/B slots and user presets in a new process. Compare restored settled render to the same prepared state. Factory selection cannot start capture or audition. Verify host parameter IDs, automation bounds, smoothing and migration against checked-in state examples. Repeat with playback running and offline export.

### N8 · Quality and cost

Proposed initial acceptance points for review. Record actual numbers per rate, signal, mode, SNR and session, including worst examples. Use three seeds and publish median and range. For broadband tests use full Amount, sensitivity 0 dB, floor 12 dB and subtraction factor 1. Evaluate the gentler default separately. Do not average failed modes away.

| Scenario | Proposed target |
|---|---|
| Static mains | 30 dB depth, Q 12, four harmonics. At least 20 dB settled reduction at 50 and 60 Hz. ≤1 dB loss on a separate 997 Hz probe. |
| Adaptive hum | Start 10 Hz off a steady 50/60 Hz tone. Acquire within 1 s and 2 Hz. ≥15 dB settled reduction. For the 55–100 Hz sweep report whole and tail attenuation, target ≥4 dB tail over final 1.5 s. Confidence zero after a full silent scan, reacquire after three consecutive qualifying windows. |
| Gated hum | Verify hysteresis and actual attenuation below the configured threshold. Measure wanted notes at harmonics, including phase and level sweeps. Require ≤2 dB sustained wanted-note loss after opening. Obtain real-instrument evidence or omit gated mode from the release candidate. |
| Broadband | For unseen stationary white/pink noise require ≥3 dB median reduction in pauses for each algorithm and quality. At +10 and +20 dB SNR require ≤1 dB median absolute target level change and ≤2 dB p95 attack peak change over first 12 ms. Report 0 dB as stress. No quiet-noise amplification above 0.1 dB RMS on below-floor stationary probes. |
| Expansion and chain | Compare steady expansion to Gate curve within 0.25 dB. No missing labelled attacks. Median absolute tail level change ≤2 dB on wanted decays with the proposed gentle preset. Report chain and isolated module scores. |

Blind listening uses at least two independent reviewers and 12 randomized held-out excerpts per listener, balanced across the three families. Include the dry reference, solo modules, combined and removed paths. Match listening copies within 0.5 dB on wanted regions. Keep raw renders for measurements. Record preferences, ties, timestamps of pumping, metallic tones, consonant damage, tuning errors and stereo image movement. Proposed pass requires ≥75% candidate preference against dry across all judgments, ties count toward the denominator, and no confirmed missing attack or severe repeated artefact.

Profile Release builds with editor closed and open. Record 10 s warm-up then three 60 s runs. Report median, p95, p99, max, missed deadlines, prepared bytes, FFT bursts, swaps and memory growth. Proposed targets on the named reference machine at 48 kHz/128 samples are aggregate p99 below 70% of 2.667 ms and no observed misses for eight mono Live or four stereo spectral instances with synchronized hops. Single-instance sweep covers all rates and 64/128/512 blocks. Aim for ≤8 MiB prepared DSP memory per stereo instance excluding UI and shared libraries. Include worst-case adaptive tracking and repeated Learn. No CPU claims from FFT counts alone.

### N9 · Host sign-off

Run each supported format in the agreed macOS and Windows matrix. Include a real host per OS, latency-compensated parallel null, bypass playback, stopped quality changes, automation, session reopening, offline export, deliberately incompatible state, validator logs, scan and clean install/uninstall. Verify version, bundle ID, supported architectures, dependency pin and artifact hashes. Internal candidates only. Record blockers, exclusions and rollback. Release requires a separate decision.

## Review record

```text
Issue / PR / build SHA / Plugkit pin / OS / reviewer
Commands / seed / fixture IDs and rights / manifest digest / settings
Mode / sample rate / block size / measured and declared latency
Metric | eligible count | excluded count | dry | candidate | threshold | pass/fail/pending
Worst cases / permitted render paths / listening votes and timestamps
Memory / callback percentiles / misses / validator and host results
Independent reproduction / unresolved risks / decision / follow-ups
```
