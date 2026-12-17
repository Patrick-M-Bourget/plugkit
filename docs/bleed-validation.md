# Drum bleed validation plan

[Engineering specification](bleed-suppression.md) · [Tracking issue #499](https://github.com/Patrick-M-Bourget/plugkit/issues/499)

These are proposed engineering targets. No recordings, benchmark results or listening approvals are implied. Freeze thresholds and data splits in the baseline PR before tuning. Record any later revision with rationale and rerun the baseline. A missing corpus, skipped test or unperformed listening pass is pending. Report synthetic, constructed mixture and live-session evidence separately.

## 1. Establish a reproducible baseline

- Add shared generators and scoring helpers under test-support/include/plugkit/test and Catch2 tests under tests. Include a deterministic offline render command for local WAV fixtures. Keep licensed audio outside Git unless redistribution is explicitly allowed. Store a manifest with source, permission, checksum, recording/session ID, mic position, sample rate, channel roles, duration, split, target annotations, velocity class and offsets. Never upload private sessions as PR attachments.
- Synthetic tier in CI: impulses at startup and hop boundaries, seeded filtered bursts, swept and decaying resonances, low kick bursts, pitched noise, cymbal-like sustained noise, DC, exact zeros, −120 dBFS tails, clipped peaks, inverted stereo, phase shifts, silence then restart. Record seeds. Include deliberately bad controls (mute all, pass all, delayed by one, duplicate event, reject every ghost). Prove the scorer fails each appropriate check.
- Real material: at least three independent kit/session groups. One or more for development, two or more held out. Keep alternate mics, takes, resampling and augmentations of a hit together. For each held-out kit reserve a separate isolated calibration take for Learn. No scored hit in training. Include at least 100 labelled target hits per held-out kit with 25 ghosts, 50 hats and 50 kicks as distractors, isolated tails, flams, rolls and a continuous multi-mic groove of at least 30 s. Use human-reviewed onset labels in sample coordinates. Mark uncertain labels before scoring. Document rights and gaps. If unavailable, ship the harness and keep acoustic sign-off open.
- Construct x = s + b from clean isolated snare and spill stems with known gains. Set target-to-bleed ratios −6, 0, +6 and +12 dB using active-region RMS before offsetting. Apply common headroom to avoid clipping. Offset hats by −20, 0, +10, +50 and +150 ms from each target. Include hat-only sections and kick spill. Separate concurrent hits from tail overlaps. Real close mics contain leakage already. Use them for event labels and listening, never as perfect isolated ground truth.
- Compare aligned dry, existing Gate with Detection EQ, recognition-keyed expansion when available, spectral mask, mask plus decay and optional reference. Tune Gate on development material for the same preservation limits. Freeze its parameters, latency and version. Export dry, wet and removed audio with identical trim. Keep raw gain for metrics and separate level-matched copies for listening.

## 2. Score the actual output

Use a fixed operating point per mode. Calibrate only on development data. Report counts, median, worst case and per-kit results for each ratio, offset, velocity and rate. Report 95% bootstrap intervals by performance or take, with sample counts and seed. Do not treat remixes of one hit as independent. Require each held-out kit to clear core thresholds at 0, +6 and +12 dB. The −6 dB cases and spacings below 20 ms are diagnostic stress tests. Flag regressions and disclose limits.

| Measurement | Definition |
|---|---|
| Timing and recognition | Match predictions and labelled onsets one-to-one within ±10 ms, nearest first with deterministic ties. Count unmatched predictions as FP and misses as FN. Precision = TP/(TP+FP), recall = TP/(TP+FN). Report ghost recall separately and decision sample minus annotated onset. P9 scores all attacks, P11 only intended snares. |
| Spill reduction | For aligned spill b and processed contribution b′, 20 log10(RMS(b)/RMS(b′)). Measure between hits and during the target independently. Positive means less bleed. |
| Target loss | Same ratio for s and s′, plus signed peak change in the first 12 ms, waveform error and body/tail RMS over 12–80 and 80–300 ms. Truncate at the next target. Report insufficient or silent regions as unavailable and count them. |
| Decay | Fit dB envelope slope from −5 to −25 dB relative to peak on uninterrupted isolated tails. Compare time to decay 20 dB. Reject truncated/noise-floor-limited regions from this metric and report exclusions. |
| Reconstruction | Trim exactly the declared latency after flushing. Compare output against aligned input for unity. Check startup and final samples separately. Confirm dry = wet + removed with the same delay. |

For simultaneous mixtures, record the exact final per-frame gains produced by x. Replay that frozen mask through the identical linear analysis/synthesis on s and b independently. For a time-domain gate replay its sample gains. Verify RMS(y − s′ − b′) ≤ 1e−5 full scale on normalized floats. Do not rerun adaptive decisions separately on stems. For nonlinear paths that fail additivity mark attribution invalid. Always also measure actual wet output versus clean target and listen for lost attacks, tonal smearing, pumping and watery tails. Avoid divisions by zero. Report exact silent output explicitly.

## 3. Acceptance by issue

| Work | Minimum evidence to pass |
|---|---|
| Baseline | Reproducible manifest, impulse and deliberate-failure tests, dry/Gate renders, frozen settings and scoring command. Record corpus readiness separately. |
| P9 | On isolated labelled attacks and separable events ≥20 ms apart, precision and recall ≥95%, ghost recall ≥90%, p95 absolute timing error ≤5 ms and p95 decision lag ≤10 ms. Zero events in 60 s digital silence. |
| P10 | Valid soft/medium/hard capture round trip. Invalid capture cannot overwrite a valid profile. Repeat extraction within 1e−5 per normalized feature. Test mismatched rate, corrupt version, clipping, truncation and silence. |
| P11 | Target precision ≥95%, recall ≥95%, ghost recall ≥90%, ≤5% false acceptance per distractor class on isolated negatives. Score concurrent target recall separately with ≥90% required. Report early and confirmed decisions. |
| P12a | Zero active startup for the first W samples. Unity RMS error ≤5e−5 FS and peak error ≤2e−4 FS including edges. Impulses at 0, hop−1, hop, W−1 and final sample. P5 bypass exact. Existing Wiener and subtraction renders agree within the same error bounds. |
| P12b | Median spill reduction ≥12 dB between hits and ≥6 dB during overlaps. At least 3 dB more overlap reduction than tuned Gate at matched preservation. Median target body loss ≤1 dB, p95 absolute attack peak change ≤2 dB. Report ghost loss and verify frozen-mask additivity. |
| P13 | Retain P12b thresholds. Median absolute tail level change ≤2 dB, median decay-time error ≤15%, p95 ghost peak loss ≤3 dB. No missing hit on labelled two-hit synthetic fixtures ≥20 ms apart. Compare protection on and off. |
| Single-mic review | All applicable checks above, runtime budgets and listening pass. Record unpassed cases with issue links. No product-quality claim from synthetic evidence alone. |
| P14 | On coherent delayed fixtures recover lag within 1 ms. Improve median overlap rejection ≥3 dB over P13 with ≤0.5 dB additional median body loss. Preserve prior attack limits. Missing, silent, reversed, target-contaminated and unrelated references must safely fall back or demonstrate equivalent preservation. |
| P15 | Written go/no-go against P13/P14. Require ≥3 dB incremental median overlap reduction at the same preservation limits, documented licensing and agreed compute budget before proposing production integration. A documented no-go is valid. |

## 4. Boundary, runtime and listening checks

Run deterministic DSP cases at 44.1, 48, 96 and 192 kHz, mono, linked stereo, dual mono and inverted polarity. Split identical streams into blocks of 1, 15, 16, 17, 63, 64, 127, 256, 511, 1024, 8193 and seeded irregular sizes, respecting prepare limits. Maintain the 16-sample run grid across callbacks. Require event timestamps to match and audio peak differences ≤2e−5 FS across partitions. Exercise settings swaps, reset mid-tail, long silence, onset after silence, flush, bypass transitions and reprepare. Check finite output, no stale events and no allocations with AllocationGuard. Keep expensive corpus renders in an explicit offline target.

Use Release builds. Record CPU, OS, compiler, flags, commit, instance count, block size and rate. Warm up 10 s, measure three 60 s runs. Measure complete callback time including FFT bursts and report median, p95, p99, maximum and missed deadlines. Proposed target at 48 kHz/128 samples on a named reference machine is eight mono instances with aggregate p99 below 70% of the 2.667 ms callback and zero observed deadline misses. Measure one stereo instance at all rates, 64/128/512 samples. Report prepared bytes, peak scratch and memory growth. Include eight simultaneous aligned FFT hops. Do not extrapolate one average CPU number to host safety.

Blind listening uses randomized, loudness-matched renders within 0.5 dB on target-active regions. Two listeners independently review at least 12 held-out excerpts each, in solo and kit context, including simultaneous hats, ghost notes, flams, long tails, rolls and silence. Compare Gate and candidate against dry, then inspect removed audio. Log preference, damaged target, residual spill and artefacts with timestamps. Proposed pass requires at least 75% candidate preference across judgements, ties counted separately against the denominator, and no reproducible missing hit or severe artefact. Investigate disagreements and record reviewer sign-off. A missing listener means pending.

## 5. Evidence in each PR

Run scripts/check.sh build, scripts/check.sh test and scripts/check.sh docs on supported hosts. Include focused Catch2 results and platform CI status. Document the exact offline invocation and reproduction inputs. Keep an evidence record with these fields.

```text
Issue / commit / baseline / reviewer
Command / build / host / seeds / manifest digest / split
Settings / calibration IDs / sample rates / blocks / measured latency
Metric | stratum | eligible count | excluded count | baseline | candidate | threshold | status
Worst examples and permitted artefact paths
Memory / p99 / maximum / misses
Listening votes / timestamps / unresolved failures
Decision / pending checks / follow-up issue
```

Keep an issue open if its required metrics lack evidence. Independent infrastructure work may land with explicitly pending acoustic validation tracked in the review issue. Do not mark real-material acceptance complete on a synthetic-only run.
