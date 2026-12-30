# plugkit

[Plugin user manuals](docs/manuals/README.md) cover all seven products. Press **F1** on a Gallery product page to open its bundled guide. Run `python3 scripts/manuals.py` to check the guides. With Python-Markdown 3.9 installed, `python3 scripts/manuals.py --output build/manuals` creates an offline HTML edition. Open `README.html` there.

## Start here

**1. Build the starter.** From a clean, published PlugKit `main` checkout (macOS or Windows Git Bash):

```sh
kit="$PWD"
"$kit/scripts/new-plugin.sh" ../demo1 --name demo1 --plugin-code Dm01 --plugkit-tag "$(git -C "$kit" rev-parse HEAD)"
cd ../demo1
"$kit/scripts/check.sh" build && "$kit/scripts/check.sh" test
```

This makes a local repo (no GitHub publication), with a plain-C++ `engine/`, the JUCE `plugin/` shell and a blank editor, factory presets, tests and CI. `plugkit.conf` records the exact shared revision in `PLUGKIT_TAG`. See [Building a plugin](#building-a-plugin) and [the check harness](#the-check-harness).

**2. Add one knob.** In the generated `plugin/Parameters.h`, declare `inline constexpr const char* exampleId = "example_amount";` beside the other IDs. In `plugin/Parameters.cpp`'s `createLayout()`, before `return layout;`, add:

```cpp
layout.add (std::make_unique<juce::AudioParameterFloat> (
    juce::ParameterID { exampleId, 1 }, "Amount", juce::NormalisableRange<float> { 0.0f, 100.0f }, 50.0f));
```

In `plugin/PluginEditor.h`, include `plugkit/ui/staple/controls/LabelledKnob.h`. Add `void resized() override;` and, after `footerComponent`, the member `staple::LabelledKnob amount;`. Append this initializer to the editor constructor's list in `plugin/PluginEditor.cpp` (the control owns the parameter attachment):

```cpp
amount (*p.parameterState().getParameter (parameters::exampleId), "Amount",
        staple::tokens::knob::gain, {}, "Example amount (no DSP yet)")
```

Before `open (bodyComponent, footerComponent);` add `bodyComponent.addAndMakeVisible (amount);`. Define `PluginEditor::resized()` in the same `.cpp`: call `EditorShell::resized();`, then `amount.setBounds (bodyComponent.getLocalBounds().withSizeKeepingCentre (amount.knob().getIdealSize(), amount.idealHeight()));`. Re-run build and test. The knob is saved and automatable; connect it to `SettingsReader` and the Engine only when implementing the actual effect. See [Knobs](docs/COMPONENTS.md#knobs) and [first edits and host updates](docs/COMPONENTS.md#first-edits-and-host-updates).

**3. Add a view.** The same `bodyComponent` holds the editor's display. For example, own an `OutputMeter` (`plugkit/ui/OutputMeter.h`) in the editor, add it to the body and lay it out beside the knob in `resized()`. Implement `OutputLevelSource` in `plugin/PluginProcessor.h` using one prepared `OutputLevelTap` per output channel and `ClipLights`; feed each tap after processing, not from the editor. See [Meters, graphs, footer and shell](docs/COMPONENTS.md#meters-graphs-footer-and-shell) for these pieces, and preview the display in the [Gallery](docs/COMPONENTS.md#see-them-the-gallery).

PlugKit provides shared UI and DSP for seven audio plugins including [noise1](https://github.com/Patrick-M-Bourget/noise1) (noise reduction), [eq1](https://github.com/Patrick-M-Bourget/eq1) (the EQ), [comp1](https://github.com/Patrick-M-Bourget/comp1) (the compressor), [gate1](https://github.com/Patrick-M-Bourget/gate1) (the gate), [delay1](https://github.com/Patrick-M-Bourget/delay1) (the delay), [reverb1](https://github.com/Patrick-M-Bourget/reverb1) (the reverb) and [limiter1](https://github.com/Patrick-M-Bourget/limiter1) (the limiter). It has two modules, mirroring eq1's own split, and two test-only targets:

- **`plugkit-dsp`:** plain C++ with no JUCE. From eq1 it holds the Smoother and the 16-sample run grid, the matched filter designs, Placement, LatestValue (the lock-free hand-off of the newest settings from the UI thread to the audio thread), NoSubnormals (held by a plugin's audio callback for each `process()`, it flushes subnormal numbers to zero on x64 and arm64 and restores the thread's mode when it goes), and OutputLevel, a channel's peak and RMS in dBFS for the Output Meter, with OutputLevelTap, which measures it on the audio thread for one reader thread, and the output section's stage (OutputStage: Output Gain, Output Pan in its Pan Mode and Phase Invert, folded into one gliding 2x2 mix that passes the audio bit for bit at its identity), with MeasuredAutoGain, an Auto Gain any plugin can use, which compares the loudness of its input and its output. From comp1 it holds TapRing, a tap's single-producer single-consumer ring from the audio thread to one reader, holding at least 150 ms of samples or of records (the Analyzer's taps, a level history), Oversampling (the 2x, 4x and 8x half-band filters, and OversampledSection, which runs a nonlinear stage's residual oversampled at a fixed delay whatever the factor), the saturation module (a soft-clip shape with first-order ADAA on its residual), the one Crossfade a plugin's switches share, the DelayLine (whole-sample reads, and linear, Lagrange, Hermite or allpass reads between samples at a fixed or moving delay, a delay of its own on each channel, and reads before writing, several a sample, for a feedback loop), the feedback-path kit (a Loop Stage on each channel, a 2x2 feedback matrix and Mid/Side), DryWet, the delay-matched Dry/Wet sum, and the dynamics kit, in `plugkit::dynamics`: the Transfer Curve (Threshold, Ratio, Knee and Range), the branching detector with Attack, Release and Hold, Auto Release, the detection stage (Internal or External detection, with the Detection EQ and the Mid and Side for Stereo Placement), the sidechain delay, Lookahead, the Gate (a downward expander with Gate Ratio and Gate Knee, a hard gate by default, with Gate Hold, a level hold and hysteresis, the last two settable, Gate Lookahead, switched on and off with no latency while off, and a Duck Gate Mode), and the Limiter (the Ceiling held on the sample peak with no latency, or on an 8x true-peak estimate over a 1 ms reserve). For the time effects, delay1 and reverb1, it holds the host's tempo and Note Values (Transport, NoteValue), the LFO, the pitch shifter, the one-pole and state-variable filters, how a delay time changes (DelayTime), Freeze, the Diffuser, the Early Reflections and the Reverb tank, and in the dynamics kit Key Source and the Gate and Ducker on a wet signal.
- **`plugkit::test_support`:** for a plugin's test executables only, so `plugkit-dsp` stays free of it. It holds AllocationGuard (`plugkit/test/AllocationGuard.h`), which counts the heap allocations its thread makes while it is alive, and the bytes they hold, for realtime-safety and footprint tests. Under RealtimeSanitizer (`scripts/check.sh rtsan`), a realtime guard, the default, also fails its thread on any allocation (`malloc` and the rest, not only `operator new`), lock, condition-variable wait or blocking system call until its counts are first read; a footprint guard (`AllocationGuard::Purpose::footprint`) only counts. Linking it, `target_link_libraries(<name>_engine_tests PRIVATE plugkit::test_support)`, replaces operator new and delete in that executable.
  - **Measurement helpers**, which every plugin's DSP tests share, in namespace `plugkit::test`, header-only and with no JUCE, in six headers:
    - **`plugkit/test/Signals.h`:** seeded white and pink noise, the same for a seed on every platform (`Noise`, `noise`, `pinkNoise`, and `unitDraw` and `uniformDraw` for other seeded draws; `Noise` can also play the standard library's own sequence, for a null check that always has), tones, impulses, steps, steady levels, delays and noise bursts.
    - **`plugkit/test/Measure.h`:** block cuts and `processInBlocks`, impulse and step responses of any block (a callable that processes samples in place), magnitude and phase at a frequency, sample and true peaks, a step's timing (`crossings`), clicks (`discontinuity` against `clickLimit`) and the worst relative error between two outputs.
    - **`plugkit/test/Spectrum.h`:** an FFT and bin-centred tones, and from their spectra the worst alias (`worstAliasDb`), a harmonic's level and total harmonic distortion (`thdDb`).
    - **`plugkit/test/Modulation.h`:** for modulation and pitch effects: a tone's pitch over time (`pitchTrack`, by YIN), its amplitude envelope (`envelope`, `envelopeTrack`), and a modulation's rate and depth from either (`vibrato` in cents, `tremolo` as a fraction, `fitModulation` for any readings).
    - **`plugkit/test/Decay.h`:** for delays and reverbs: a tail's energy decay curve and RT60 (`energyDecayDb`, `rt60`, by Schroeder's backward integration), its echo density (`echoDensity`), where it falls silent (`silentFrom`, `silentAfter`), and a CPU scene with a tail in it (`tailScene`).
    - **`plugkit/test/Render.h`:** render checks: how a render, or readings kept in double, compare with stored ones (exact, or the worst deviation against the null check's -120 dBFS bar), how renders are stored, and `runRenderTool`, a render tool's `main`, which writes a plugin's list of renders or compares them with a reference build's.
- **`plugkit-ui`** (`plugkit::ui`): the JUCE layer. It holds Staple, eq1's UI kit (namespace `staple`: tokens, the Manrope font, icons, the LookAndFeel and the controls), and in namespace `plugkit::ui`:
  - KeyboardSlider, KeyboardControl (the editor-wide keys), `accessibility::spokenValue`, ValueText, `showMenu`, EditorTick, the editor's one tick, and GlobalBypassFade, how far a display shows Global Bypass, gliding as it switches (ADR 0003).
  - **The Analyzer:** AnalyzerSpectrum (FFT, smoothing, Peak Hold, Tilt), and in `plugkit::ui::display` the display geometry, the Frequency grid and its labels, any grid's lines (`paintGrid (g, lines, size)`), the edge fades and the Analyzer layer. Each display passes its own Frequency range, narrow width and fade distances.
  - **The Output Meter:** OutputMeter, ClipLights and the meter ballistics. The meter reads an `OutputLevelSource`, which the plugin's processor implements: `readOutputLevel` returns its Engine's OutputLevel through a `ClipLights` member's `note`, which lights a channel's Clip Light on a peak above 0 dBFS, and `isClipLit` and `clearClipLights` ask that member. The processor clears the Clip Lights when it restores a session.
  - **The gain reduction meters:** `LevelHistory`, which reads a processor's level records once per editor tick (the processor implements `LevelHistorySource`, usually over a TapRing) and hands them to its subscribers; `ShownLevel`, one reading of those records with the meter ballistics; and `GainReductionMeter`, a vertical bar of gain reduction on a 24 dB scale unless the plugin sets another (a gate's runs deeper), with labels spaced to suit it, with its `MeterLabel` and the shading (`gainReductionShadingAlpha`) a display draws over the curve where gain is reduced. A compressor and a gate each show one (from comp1). `LevelGraph` draws the same history as the Input Level, Output Level and Gain Reduction over the last 5 seconds, and `TransferCurveGraph` draws a `dynamics::Curve` with a dot at the detection level. `ThresholdLine` and `DepthLine`, laid over the graph, set a stage's Threshold and depth (a Gate Range) by dragging them on it (from gate1): the Threshold Line with a control handle, the Depth Line with the range handle, each showing its value only while hovered, dragged or tabbed to, and `CloseLine` sets a gate's Hysteresis as a dashed line where the gate closes, under the Threshold Line, with its own handle; the Threshold Line's handle moves both. `PeakHistoryGraph` draws a limiter's history the same way as its output peaks and what it removed, the left channel above the right, mirrored, with a Delta mode showing only what it removed, and `CeilingLine`, laid over it, sets the Ceiling (for limiter1).
  - **The session state:** `Session`, the Plugin Shell's undo history (EditHistory), A/B Compare, Preset Library and window size and UI Scale, with the rules for saving and restoring them, and the widgets that drive it (PresetBar and its PresetBrowser, CompareGroup's Undo, Redo, A/B Compare and Copy, and UiScaleMenu). See "Session state".
  - **The editor shell:** `EditorShell`, the base of a plugin's editor, and `HeaderBar`, the header it holds: the plugin's wordmark, PresetBar and CompareGroup. See "The editor shell".
  - **Footer controls** include the shared In and Out trays, product choices in `FooterSelector`, draggable values in `FooterReadout`, the compact view switch and UI scale. See [the footer guide](docs/COMPONENTS.md#shared-input-and-output).
  - **The time-effect views**, for delay1 and reverb1: `TimeEffectView`, the frame a delay or reverb draws its echoes or tail in, with its View Switch, State Light, Freeze tint and Handles; `TapLane`, a multi-tap delay's taps on the Trail; `FieldFloor`, `InputHistory`, `DuckBand` and `KeyMeter`.
  - **The host:** `HostTransport`, a `Transport` filled from JUCE's play head once a block, and `LatencyReporter`, which hands a latency the audio thread posts to the host's `setLatencySamples()`.
  - **Staple's parameter controls**, in namespace `staple`: `ChoiceChip`, a parameter or callback-driven choice with a menu and arrow keys; `DragHandle` and its look and readout card (`staple::handles`), a handle a display's value is dragged by, in three types: point, range and control handles; `RangeBar`, a Frequency range set on a display between two pill handles; `RangeRing`, a range set from a knob's value in its outer ring, from, below or centred on that value; `ParameterRing`, a second parameter set in a knob's outer ring (the multi-function knob: a percent filled from the sweep's start, a bipolar value from 12 o'clock, a band between it and the knob's value on a shared scale, or a choice as detents); `DisplayRangeChip`, the display's ±6, 12 or 30 dB chip; `LevelRing`, a level shown in a knob's ring on a parameter's scale; and the suite's control row, one version for every plugin: `LabelledKnob` (a small knob with its name under it, as eq1's; its value in its Knob Readout, its hint in the help strip), `HeroControl` (a main row's large knob, with icon toggles such as Sync, Tap or Auto above it and a `ParameterRing` on it), `Wheel` (a strip's centre knob, as Pro-R 2's Space wheel: its value always in its face, a satellite knob on its rim and `WheelDots`, a choice as dots round it; `setParameter` moves its knob to another parameter, as delay1's Time wheel does between Time and Note Value; `setCornerIcon` puts icon toggles at its four corners and `setNameComponent` a `TapLabel` or `SplitReadout` on its name line), `ArcSlider` (a slider drawn only as an arc hugging a knob, Timeless 3's Width), a `Knob`'s power toggle in its face (`setPowerToggle`, `attachPowerToggle`) and end labels (`setEndLabels`), `KnobSideButtons` (two small toggles at a knob's base), `TapLabel` (a name that turns into TAP and taps the tempo) and `SplitReadout` (a name with a left and right value chip), `PillButton`, `SegmentedSwitch` and `ControlSlab`, with `paintKnobName` for a knob attached its own way; and `SlideOutPanel`, eq1's dynamics section made general (a `ThresholdFader` over the level it is set against, two icons, a control and two small knobs, or one small knob in a column of its own with room for a `ParameterRing`), the panel a » slides open beside a main knob, with `ThresholdAttachment` for its Threshold and automatic step. `SectionIcons`, eq1's X, power and » over a dynamic Band's Gain for any knob that heads a section, fading in while it does something, its » opening the `SlideOutPanel` as a card over the knob (`SlideOutPanel::showAsCard`). `SectionTab`, the refined look's tab over a group of knobs (a toggle such as Sync, or a section such as Duck & Gate with power and »), and `ViewSelector`, its dropdown of the editor's own display views. `HeroRow` lays the main knobs out with their panels. The refined look, after FabFilter Pro-R 2's proportions, is opt-in: `Knob::setLook` (`LabelledKnob::setLook`, `Wheel::setLook`) with `Look::refined` draws a flat navy face with a thin rim, a thin inset arc, a glyph in the face, end dots and a hover glow, its name UPPERCASE and its Knob Readout the light chip; `ParameterRing::setStyle` with `Style::hairline` draws a ring as a 1 px track with a thin value arc and a dot; their sizes are `tokens::knob::refined`. Staple's design system describes them (its Buttons, Handles and Knob components).

  See "Linking plugkit-ui".
- **`plugkit::editor_harness`:** eq1's editor test harness (`plugkit/test/EditorHarness.h`, namespace `harness`), for a plugin's editor tests. See "Linking plugkit-ui".

The CI scripts and the check harness live here too.

"Every header", below, lists each header with what it offers, and `GLOSSARY.md` defines the terms plugkit shares with every plugin. A plugin made from the template (`scripts/new-plugin.sh`) points its agent at both.

## Noise reduction

`docs/noise-reduction.md` is the roadmap for noise reduction as plugkit capabilities: drum-bleed gating, static notch de-hum, dynamic/gated de-hum, adaptive de-hum (the capstone), broadband spectral denoise, impulse removal and the view, each with its own implementation, the plugkit pieces it reuses and the research it needs. It is a design reference, not a tracking issue.

## Every header

What plugkit offers, one line a header, so a plugin can find a piece before writing its own. GLOSSARY.md defines the terms. `scripts/header-index.test.sh`, which `check.sh hooks` runs, fails when a header is missing here or listed but gone.

### plugkit-dsp (`dsp/include/plugkit/`, namespace `plugkit`)

- **Audio and units:** `AudioBlock.h` (a piece of audio to change in place, and its const form), `Units.h` (dB to gain and back, each conversion defined once), `Smoothstep.h` (a cornerless path from 0 to 1), `NoSubnormals.h` (flush subnormals to zero for a `process()`), `NonFinite.h` (silence the NaN and infinite samples a host can hand an Engine, before anything reads them), `Double2.h` (two doubles in one SIMD register, for a stereo pair).
- **Glides and switches:** `Smoother.h` (the time constant of every glide and crossfade), `RunGrid.h` (the 16-sample run grid), `Glide.h` (how a gliding setting takes a new value, or snaps at `prepare()`), `Crossfade.h` (the one crossfade a plugin's switches share), `LatestValue.h` (the newest settings from the UI thread to the audio thread, lock-free).
- **Tempo and sync:** `Transport.h` (the host's tempo and play head for a block, with a 120 BPM fallback), `NoteValue.h` (note values from 1/64 to 4 bars, dotted and triplet, in seconds and samples at a tempo, and `noteValueAt`/`noteValueIndex` for a choice parameter listing the first N of them).
- **Modulation:** `Lfo.h` (the LFO: sine, triangle, saw up and down, square with smoothed edges, sample-and-hold and smooth random, at a rate in Hz or synced to a Note Value on the host's beat, with a stereo spread and retrigger on transport start).
- **Pitch:** `PitchShifter.h` (a wet signal shifted -24 to +24 semitones by two heads sweeping a Delay Line, its gain never above 1, so it is safe inside a feedback loop).
- **Filters:** `Biquad.h` (a biquad section), `MatchedDesign.h` (analog sections matched to the digital domain, including the [treble Bell design](docs/BELL-RESPONSE.md)), `ShapeDesign.h` (a Band's filter as a cascade of biquads), `BandShape.h` (the fields a filter design reads), `Band.h` (eq1's Band: a Shape at a Frequency, Gain and Q that glide on the run grid, crossfading a new Shape or Stereo Placement and fading in and out as it is used or Bypassed), `BandEq.h` (up to N Bands in series on the run grid, for a plugin that EQs with eq1's Bands), `BandResponse.h` (a Band's response in dB for drawing its curve, from the filter design it runs; hasGain, hasDynamics), `SquaredMagnitude.h` (a biquad's magnitude on the unit circle, for drawing a response), `Placement.h` (Stereo, Left, Right, Mid or Side), `OnePole.h` (a one-pole low-pass, high-pass and allpass, and the DC blocker, safe to move every sample), `Svf.h` (a state-variable filter with low, band, high, notch, peak, allpass, bell and shelf shapes, safe to move every sample), `Crossover.h` (Linkwitz-Riley 24 dB/oct band splits into 2 to 4 bands, on the SVF, that sum back flat, with the bands below a split phase-matched, each crossover gliding when moved).
- **Delays and mixing:** `DelayLine.h` (whole-sample, linear, Lagrange, Hermite or allpass reads at a fixed or moving delay, per channel, and reads before writing for a feedback loop, any number a sample), `TapSet.h` (up to 8 taps read from a Delay Line at a fraction of the main delay, each with a level and a pan that glide when changed, and the Even, Ramp and Random tap patterns), `DelayTime.h` (how a delay time changes: a Glide that bends the pitch, or a Crossfade with no bend, and a synced time that follows the tempo), `FeedbackLoop.h` (a feedback delay's loop: a Loop Stage of low cut, high cut, saturation at 1x, DC blocker and soft limit, a 2x2 feedback matrix for Straight, Cross-feed and Ping-pong, and Mid/Side), `Freeze.h` (Freeze's two shares, the input into a loop and the loop held as it is, fading with Freeze and Global Bypass), `DryWet.h` (the delay-matched Dry/Wet sum), `Diffuser.h` (a stereo chain of Schroeder allpass stages that smears echoes into a wash with the spectrum left flat: Diffusion, a Size, each stage's lengths and a slow modulation; Diffusion 0 passes through bit for bit).
- **Oversampling and saturation:** `Oversampling.h` (the 1x to 8x choices and each sample rate's cap), `Oversampler.h` (the half-band filters), `Bessel.h` (the Kaiser window's Bessel function), `OversampledSection.h` (a nonlinear stage's residual run oversampled at a fixed delay), `Saturation.h` (a soft clip with first-order ADAA, in `plugkit::saturation`), `Inflate.h` (Inflate: a waveshaper that lifts everything under full scale without passing it, Effect and Curve), `Clipper.h` (Clip: Saturation's soft clip set a number of dB under a limiter's Ceiling, off as a bit-exact pass-through).
- **Levels and taps:** `LearnLevels.h` (fixed-capacity mono capture, worker-side level and activity measurements, and peak detection within marked intervals), `LevelLearner.h` (a one-shot reference level from three seconds of active detector peaks), `OutputLevel.h` (a channel's peak and RMS in dBFS, and the silence floor), `OutputLevelTap.h` (measures it on the audio thread for one reader, the peak as a true peak with True Peak on), `TapRing.h` (a single-producer single-consumer ring from the audio thread to one reader: samples for an Analyzer, or records for a level history), `TruePeak.h` (the true-peak estimator the Limiter and the loudness meter share, 8 points a sample, and a true-peak meter), `Loudness.h` (the loudness meter after BS.1770 and EBU R128: K-weighting, Momentary, Short-term and Integrated loudness, Loudness Range and true peak, and its tap to one reader), `Dither.h` (the last stage before the output: TPDF dither at 16 or 24 bit, with Flat, Light or Strong noise shaping, seeded per channel).
- **The output section:** `InputStage.h` (Input Gain within ±24 dB and Input Pan as a Left/Right balance, gliding, bit for bit at 0 dB and centred: the first stage in the signal chain, controlled from In), `OutputStage.h` (Output Gain, Output Pan in L/R or M/S and Phase Invert, gliding, bit for bit at its identity, with an extra gain in dB for Auto Gain), `MeasuredAutoGain.h` (Auto Gain measured from the input's and output's loudness: a 3 s window and a 1 s glide, held while the input is silent, within ±24 dB).
- **Reverb:** `EarlyReflections.h` (a space's early reflections, a stereo pattern read from a Delay Line, Room, Chamber, Hall or None, at a Size and a Level, crossfading on a switch, an equal-power blend of two patterns for a stepless Space, and where each reflection lands, for a display), `ReverbTank.h` (the Reverb tank: an 8-line feedback delay network of prime lengths spread from a Size, a Householder matrix, line lengths gliding to each new setting (a swept Space or Size makes no click), Decay as an RT60 with Low Decay and High Decay shelves and a high cut in each line, Modulation of each read, Lossless for Freeze and Infinite, and a Feedback stage for Shimmer).
- Gate1 uses `GateSource.h` to convert legacy source curves to independent Attack, Hold and Release times when loading older settings.
- **Noise profile updates** (`plugkit::dynamics`) use `NoiseProfileCodec.h` for portable V1 profiles and `NoiseProfileExchange.h` for bounded handoff to and from the prepared spectral denoiser. See [prepared updates](docs/noise-reduction.md#prepared-noise-profile-updates).
- **Noise profile capture** (`plugkit::dynamics`) uses `NoiseProfileLearner.h` to measure three seconds of noise-only input and return a linked mono or stereo `NoiseProfile` in the spectral denoiser’s bin convention. See [capture and acceptance](docs/noise-reduction.md#noise-profile-capture).
- **Gate styles** — [Opening curves, detector memory and tests](docs/GATE-STYLES.md).
- **Dynamics** (namespace `plugkit::dynamics`): `TransferCurve.h` (Threshold, Ratio, Knee and Range to the Gain Reduction asked for), `Detector.h` (the branching detector with Attack, Release and Hold), `AutoRelease.h` (Release that follows the material), `Detection.h` (Internal or External detection, and the Mid and Side for Stereo Placement), `DetectionEq.h` (the Detection EQ's High-pass, Low-pass and free band), `SidechainDelay.h` (the sidechain delayed to match the audio), `Lookahead.h` (the Lookahead stage), `KeySource.h` (Key Source: what a stage on a wet signal listens to, the dry input or a sidechain), `KeyListen.h` (momentary monitoring of the selected key with smooth source changes), `WetGate.h` (the Gate on a wet signal, keyed by Key Source, closing to silence: delay1's Gate on the repeats), `Ducker.h` (lowers a wet signal while its key is loud, further the louder it is, for a delay's repeats), `Gate.h` (a downward expander, a hard gate by default, with Gate Ratio, Gate Knee, Gate Hold, a level hold, hysteresis, Gate Lookahead, a Duck Gate Mode and Auto Gate (Pro-R 2's: Gate Threshold 18 dB under the key's loudest of the last 300 ms, Gate Attack and Gate Release from Gate Hold), its expansion curve, `GateSettings`, and the detection signal it listened to, for Detection Audition), `Limiter.h` (the Ceiling held on the sample peak with no latency, or on the true peak over a 1 ms reserve), `TwoStageLimiter.h` (limiter1's limiter: Gain, Inflate and Clip, a Transient Stage and a Release Stage at the Oversampling's rate over the Lookahead, the plugin's Output section just before the Limiter as a catch, so the Ceiling is the last word, Limiter Styles, Unity and Delta), `DeHumStage.h` (a static notch bank for fixed hum/buzz: one finite-depth matched notch per harmonic of a fundamental, applied to every channel the same way, gliding the depth on the run grid, with bypass bit for bit), `GatedDeHumStage.h` (the gated de-hum: the same notch bank, but each slot watches its own slot's energy with a Goertzel over a 256-sample window, reads it at a noise profile with hysteresis, and closes — the depth glides to 0 — when the sound there is something wanted; bit-for-bit silent at the off state), `AdaptiveDeHumStage.h` (the adaptive de-hum: the notch bank behind a configurable delay line — zero latency by default, a multi-second archival fixed processing delay on request — with the detector, the track and the notches all running on that delayed audio, the notch centres tracking a drifting fundamental by a band scan (1 Hz bins over a window fixed by duration, ~85 ms, so the resolution is the same at every sample rate, sub-bin parabola, lobe-free background median over bins just outside the band's edges — peak selection stays inside the band — tracked only after three consecutive confident windows, holds the track on silent or too-narrow scans), the learned per-slot profile (median of the smoothed read over a ~2 s window) gating each slot, and an honest confidence meter reporting the peak's prominence over the lobe-free background median), `SpectralDenoiseStage.h` (the broadband spectral denoise, P5: the audio cut into overlapping Hann windows, each window denoised in float against a per-bin quiet-section profile with a selectable Wiener or spectral-subtraction gain computer, overlapped back in place one window behind the detector, one FFT pair per hop per channel, real time, bypass bit for bit) and `SpectralAnalyzer.h` (the audio-thread radix-2 FFT copied from the test file, templated over the scalar so the stage runs it in float and the tests keep the double reference, with the Hann window that makes the overlap-add reconstruct).

### plugkit::test_support (`test-support/include/plugkit/test/`)

- `AllocationGuard.h` (counts a thread's heap allocations, for realtime-safety tests), `Signals.h` (seeded noise, tones, impulses, steps, bursts), `Measure.h` (block cuts, impulse and step responses, magnitude and phase, peaks, clicks), `Spectrum.h` (an FFT, aliasing and THD), `Render.h` (render checks against stored renders), `Modulation.h` (pitch and amplitude over time, a modulation's rate and depth), `Decay.h` (energy decay and RT60, echo density, silence after a tail, a CPU scene with a tail), `OfflineAudition.h` (checks that switching to offline rendering immediately silences external key monitoring), `EditorHarness.h` (the editor test harness, namespace `harness`; see "Linking plugkit-ui"), `Bleed.h` (the drum-bleed harness fixtures: seeded isolated snare/hat/kick hits, known-ratio/known-offset mixtures with complete stems and common headroom normalization, and the six named overlapping fixtures), `BleedMatch.h` (one-to-one event matching: ±10 ms, nearest first, deterministic ties, ghosts never match targets, onset/target/articulation policies, ghost recall from ground-truth annotations), `BleedScoring.h` (the bleed harness metrics and gates: spill reduction, target loss, reconstruction, lag, startup/final, and the flush-aligned combination), `BleedWav.h` (32-bit float WAV read and write with structural and sample validation), `BleedManifest.h` (the reproducibility manifest: strict parse, authorization fields, portable SHA-256).

### plugkit-ui (`ui/plugkit/ui/`, namespace `plugkit::ui`)

- **The editor and its tick:** `EditorShell.h` (the base of a plugin's editor), `HeaderBypass.h` (the shared top-right power button), `HeaderBar.h` and `CompareGroup.h` (the header: wordmark, Presets, Undo, Redo, A/B Compare and Copy), `EditorTick.h` (the editor's one tick), `GlobalBypassFade.h` (how far a display shows Global Bypass), `AssumedSampleRate.h` (the rate the editor assumes before the host gives one).
- **Non-parameter preset data** in `Session.h` and `ABCompare.h` uses optional `Config::presetData` callbacks. Provide both a snapshot named `PresetData` and an apply function. See the [component index](docs/COMPONENTS.md#preset-data).
- **Session state:** `Session.h` (undo, A/B Compare, Presets and window state, and how they save and restore), `EditHistory.h` (undo and redo), `SetTogether.h` (set several parameters as one edit), `ParameterTable.h` (a plugin's host parameters declared once, one row each, with the travels its ranges move by, linear, log, stepped, skewed and square root, fixed-decimal text, a filter's Hz-or-Off text, the readers of a parameter's raw value for a SettingsReader, and a check that every parameter's text reads back as itself), `ABCompare.h`, `PresetSettings.h` (which parameters a Preset holds), `PresetLibrary.h` (Factory and User Presets on disk, and `bundledFactoryPresets`, a plugin's bundled Factory Presets from its BinaryData and its table of groups, names and hints), `PresetBar.h` and `PresetBrowser.h` (the Presets button and the browser), `UserSettings.h` (what the plugin keeps per user: the UI Scale and whether the help strip is open), `UiScale.h`, `UiScaleMenu.h` (the UI Scale menu, with the View section for a plugin with a Compact view) and `ViewSwitch.h` (the footer's view icon, beside the UI Scale menu).
- **The host's transport:** `HostTransport.h` (a `Transport` filled from JUCE's play head once a block).
- **Latency to the host:** `LatencyReporter.h` (a latency the audio thread posts, lock-free, handed to the host's `setLatencySamples()` from the message thread when it changes).
- **Keys, values and accessibility:** `KeyboardSlider.h`, `WheelInput.h` (routes scrolling and deliberate wheel edits in scrollable panels), `KeyboardControl.h` (the editor-wide keys), `ValueText.h` (values as the editor writes them, in eq1's style: frequency, dB, slope, percent, time, ratio, multiplier, plain number, note value), `Accessibility.h` (a value as a screen reader says it), `ShowMenu.h` (a popup menu placed for its owner).
- **Delay controls** use `DelayControls.h` to share Delay1’s curved strip, Time wheel, Feedback satellite, Style dots and stereo ring between the editor and Gallery.
- **Detector actions** use `DetectorActions.h` for latched key switches and hold-to-listen audition. Gate1 uses `GateControls.h` to bind two fixed cuts to `eq/EqDisplay.h`, with the same node editing as Delay1 and Reverb1. Comp1 uses `DetectionHandles.h` for its three-band Spectrum overlay.
- **Compressor controls** use `CompressorControls.h` to share the timing row, Comp readout and manual controls with Gallery.
- **Gate controls** include `GateControls.h` for the main knob row, linked graph guides and envelope timing.
- **Limiter targets** use `LoudnessTargets.h` for stable session IDs, names and LUFS values. `LoudnessTargetText.h` supplies menu and readout text to the editor and Gallery.
- **Limiter meters** use `LimiterMeterLayout.h` for the Full and Compact meter positions, channel labels, scales and held peak colours.
- **Meters:** `OutputMeter.h`, `OutputLevelSource.h` (what the processor implements for it), `ClipLights.h`, `LevelBallistics.h` (rise at once, fall at 20 dB/s), `LevelHistory.h` (a processor's level records read once a tick and handed to subscribers, and `ShownLevel`, one reading of them with the meter ballistics), `GainReductionMeter.h` (its scale is 24 dB unless the plugin sets another; a limiter shows its number above it instead, `showNumberAbove`, as `OutputMeter` can too), `MeterNumber.h` (a meter's reading as a number above its bar, one look for every meter), `LoudnessMeter.h` (Short-term loudness on a bar with Momentary over it and the Target marked, the whole reading in its tooltip, a click to restart) and `LoudnessSource.h` (what the processor implements for it, over a loudness Tap), `MeterLabel.h` and `GainReductionShading.h` (the alpha a display shades Gain Reduction at), `LevelGraph.h` (the Level and Gain Reduction Graph: Input and Output Level and Gain Reduction over the last 5 s), `ThresholdLine.h` (the Threshold Line, Depth Line and Close Line dragged on that graph), `PeakHistoryGraph.h` (the Peak History Graph: a limiter's output peaks and what it removed over the last 5 s, each channel in a mirrored half, or combined, Pro-L 2's look, with the input behind, what it removed hanging from the top with a tag on the deepest reduction each half second, and a short-term loudness line; with the Ceiling Line dragged on it), `PeakMeter.h` (level or Gain Reduction bars standing or lying flat, with a held tick and a held number a click resets), `LoudnessPanel.h` (Integrated, 30 seconds of loudness history, draggable reference, pause and restart) and `TimingResponseInset.h` (editable attack and release over sampled reduction curves), `TransferCurveGraph.h` (the Transfer Curve drawn with its detection level).
- **Time-effect controls** include `TimeEffectActions.h` for the seven-control strip, Freeze, Sync and time entry, and `WetGateBinding.h` for the Width/Duck pair, footer Key selector, wet Gate, Auto and synced Hold.
- **Time-effect views:** `DelayVisualizer.h` (beat-synced Trail and stereo Field with editable ping-pong echoes), `DecayResponse.h` (the Decay Response: how long a reverb rings at each Frequency, on a log time scale over a Loop-filter Response, with handles placed on it and dragged along time; `tankDecaySeconds` gives ReverbTank's), `LoopFilterResponse.h` (the Loop-filter Response: a filter in a feedback loop drawn after each pass, fainter each time, over the wet spectrum and the grid, a view a Time-effect View paints, with its cutoff handles placed and dragged along Frequency), `TimeEffectView.h` (the open frame a delay or reverb draws its echoes or tail in, with no well or outline and its edges dissolving into the window, what the plugin paints over the fades staying crisp: the View Switch, the State Light (left out when the view gives it no words), the name at top right, the Freeze tint and caption (across the top, or at the bottom right), the missing-sidechain message, and Handles with their Value Pills, each one undo step to drag, and the hints' fade, `hintAlpha()`, showing them only while the pointer is over the view or it has keyboard focus; `addControl` lets a plugin's own control, such as a Tap Lane, take presses on it), `TapLane.h` (the Tap Lane: a delay's Delay Taps as bars in the second colour between two main echoes on the Trail, dragged sideways for their fraction of Time and up and down for level, Alt-dragged for pan, with a Value Pill; a double-click adds or removes a tap, an optional floating + along its top adds one where clicked, and a right-click opens the Pattern menu, each one undo step; their host parameters are maxTaps fractions, levels and pans and a Count), `FieldFloor.h` (the Field's floor in perspective: its grid, depth marks, the input puck, the Width arrows and L and R, and the depth and pan a plugin places its own echoes by; "your input", the arrows at rest and L and R take the hints' fade), `InputHistory.h` (the input and key levels of the last few seconds, binned by age for drawing, and their envelope as drawn), `DuckBand.h` (the Duck band: the red band along a time view's edges, deeper where the key plays) and `KeyMeter.h` (the Key Meter beside the view: the key's level, with Gate Threshold's red line dragged on it while the Gate is on).
- **The help strip:** `HelpStrip.h` (the thin strip under the footer that says what the control under the pointer does; `EditorShell` lays it out) and `staple/Help.h` (`staple::setHelp`, a control's line for it; `staple::controlsWithoutHelp`, the check a plugin's test runs so every control has one, counting anything with a cursor of its own or marked `setPointedAt`, and `setNeedsNoHelp` for parts that need none). The shell's own controls (header, footer, Output popover, the strip's chevron) and the Tap Lane, Key Meter, Envelope Inset and Split Readout bring their own lines; a plugin's `setHelp` replaces them.
- **The footer** uses `PluginFooter.h` for layout and tab order. `OutputReadout.h` handles trim edits on the two `FooterReadout.h` controls. `OutputPopover.h` binds both trays to the parameters in `OutputParameters.h`. They share the positioning and dismissal logic in `FooterPopoverFrame.h`. Place product menus from `FooterSelector.h` between the trays. `FooterAdvanced.h` supports legacy expansion toggles and `PopoverSlider.h` provides linear controls inside a tray.
- **VU meters** use `VuDetector.h` for needle ballistics and `VuMeter.h` for the calibrated display.
- **Reverb controls** in `ReverbControls.h` pair the Brightness face with the Low Cut ring and lay out the time controls. `ReverbSpaceText.h` formats Space names and the blend percentage between neighbouring spaces for the host, wheel and Gallery.
- **Noise spectrum** (`NoiseView.h`) overlays input and measured profile or slow average, with provisional capture, harmonic markers and optional confidence. Call `advance` from the editor tick. All transforms run on the display thread.
- **The Analyzer and displays** (`display/`, namespace `plugkit::ui::display`): `AnalyzerSpectrum.h` (FFT, smoothing, Peak Hold, Tilt), `AnalyzerPopover.h` (spectrum sources and settings), `QualityPopover.h` (limiter quality and paired dither menu), `ReverbVisualizer.h` (tail, room, plate and stereo field), `LimiterStrip.h` (full and compact limiter controls), `LimiterDisplay.h` (combined peak history and ceiling), `LimiterFooter.h` (shared Quality and Style controls), `AnalyzerSettings.h`, `display/AnalyzerFrame.h`, `display/AnalyzerLayer.h`, `display/DisplayGeometry.h` (a display's Frequency range and narrow width), `display/DisplayRange.h` (the Display Ranges, ±6, 12 and 30 dB, and zooming out to fit what is drawn), `display/GridLayer.h` (grid lines and Frequency labels), `display/EdgeFadeLayer.h` (a display's edge fades), `display/DisplayFades.h` (the design system's edge fades as a ready layer), `display/CachedGradientFill.h` (a vertical gradient fill drawn once per size).
- **The EQ display's layers** (`eq/`, namespace `plugkit::ui::eq`, lifted from eq1 over a Band set of any size): `eq/EqFrame.h` (what a frame shows: the Bands as `DisplayBand`s, selection, hover, Global Bypass; Band colours; where a handle sits), `eq/CurvesLayer.h` (each Band's curve and fill, the Dynamic Range wash and the sum, rebuilt only where something changed; the Band under a point), `eq/HandlesLayer.h` (the Band handles, Dynamic Range Handles, drag readouts, marquee and the full message), `eq/GhostLayer.h` (the ghost Bell where a double-click adds one), `eq/BandParameters.h` (a plugin's own parameters behind a set of Bands, by field name, with fixed Bands for controls shown as Bands, and a Gain mapping for a Gain parameter that isn't in dB), `eq/BandEditing.h` (add, delete, drag, nudge, Q, Shape, Slope, Placement, Split, Paste, each as host gestures and one undo step), `eq/BandMenu.h` (the Band menu and the Slope list), `eq/BandClipboard.h` (Bands as clipboard text, by field), `eq/EqHost.h` (what the display asks its plugin beyond the Band parameters: undo history, sample rate, Display Range, Live Gains, Solo, Global Bypass, Analyzer taps, clipboard format; each optional but the first two), `eq/EqDisplay.h` (the EQ display itself: add, select, drag, marquee, nudge, wheel Q, Delete, Cut/Copy/Paste, the Band menu, Solo on a held handle, Spectrum Grab, Dynamic Range Handles, the Analyzer, screen reader elements; `paintUnder`/`paintOver` for a plugin's own curves), `eq/HoverCard.h` (the card over a resting handle: Frequency, Gain and Q, Bypass, Delete, Shape strip and menu; read-only where a fixed Band has no parameter), `eq/ShapeIcon.h` (each Shape's icon), `eq/DynamicsSection.h` (threshold, timing and detector controls), `eq/DetectionRangeBar.h` (band-bound detector limits), `eq/BandPanel.h` (eq1's Band panel for the selected Band: Bypass, Solo, ‹ n ›, Delete, Shape, Slope, Frequency, Gain, Q, Stereo Placement, each disabled where the Band set has no parameter for it; opt-in `BandDynamicsSection` between Gain and Q), `eq/DynamicRangeRing.h` (Dynamic Range as a ring round the panel's Gain knob, with the Live Gain over it).
- **Staple, the UI kit** (`staple/`, namespace `staple`): `staple/Tokens.h` (colours and sizes), `staple/LookAndFeel.h`, `staple/Fonts.h` (Manrope, and the fonts every plugin draws its text in), `staple/Icons.h`, `staple/Light.h` (hover and press brightening), `staple/Painting.h` (shared drawings: shadows and the like), `staple/WindowBackground.h`, `staple/CachedLayer.h` (drawing on whole device pixels), `staple/Layout.h` (a control row's groups spread evenly), `staple/Accessibility.h` (an element's role, title and value), `staple/TooltipWindow.h` and `staple/TipWatchdog.h` (tips that go when the pointer goes).
- **Staple's controls** (`staple/controls/`): `staple/controls/Knob.h`, `staple/controls/KnobTooltip.h` (the Knob Readout), `staple/controls/TypeIn.h` and `staple/controls/ParseValue.h` (typing a value: `parseValue` reads a number with its unit, "k" or "kHz" for thousands, "s" or "ms" converted, "%" on a percentage; `parseNoteValue` reads a note, "1/8", "3/16" (a dotted 1/8), "1/4d", "1/8t", "2 bars", or a bare "d" or "t" for the current note dotted or triplet), `staple/controls/LevelRing.h` (a level in a knob's ring), `staple/controls/CyclingRow.h` (a labelled choice that cycles on click, Space or Return), `staple/controls/TextChip.h`, `staple/controls/ChoiceChip.h`, `staple/controls/IconButton.h`, `staple/controls/EdgeSelector.h`, `staple/controls/Popover.h`, `staple/controls/Overlay.h` (where floating things go), `staple/controls/DragHandle.h` and `staple/controls/HandlePainting.h` (a display's drag handles: point, range and control handles), `staple/controls/RangeBar.h` (a Frequency range set on a display, eq1's Detection Range bar), `staple/controls/RangeRing.h` (a range set from a knob, in its ring, eq1's Dynamic Range ring), `staple/controls/ParameterRing.h` (a second parameter set in a knob's ring, the multi-function knob's), `staple/controls/DisplayRangeChip.h` (the Display Range chip), `staple/controls/LinkedDrag.h` (Alt-drag one control to move another the opposite way, limiter1's Gain against Ceiling), `staple/controls/Tween.h` (an eased value over time), and the suite's control row, one version for every plugin: `staple/controls/LabelledKnob.h` (a small knob with its name under it), `staple/controls/HeroControl.h` (a main row's large knob), `staple/controls/Wheel.h` (a strip's centre knob with its value in its face, a satellite knob and choice dots, icons at its corners and a component of the plugin's on its name line), `staple/controls/ArcSlider.h` (a control drawn only as an arc beside a knob, Timeless 3's Width), `staple/controls/PowerToggle.h` (a knob's power toggle in its face tied to a bool parameter; the toggle and a knob's end labels are on `Knob` itself), `staple/controls/KnobSideButtons.h` (two small toggles at a knob's base, left and right), `staple/controls/TapLabel.h` (a knob's name that turns into TAP and taps the tempo) and `staple/controls/SplitReadout.h` (a knob's name with a left and a right value chip beside it), `staple/controls/PillButton.h`, `staple/controls/ButtonHold.h` (shared click and long-press behaviour for toggles), `staple/controls/SegmentedSwitch.h` (a few choices in view at once), `staple/controls/ControlSlab.h` (the slab the controls sit on), `staple/controls/MainPanelRow.h` (the main panel's row: side controls beside the main knobs, the slab no wider than the row), `staple/controls/HeroRow.h` (the main knobs, each with a slide-out panel opening beside it where it has one), `staple/controls/CompactRow.h` (the Compact view's row of hero knobs and its meters), `staple/controls/FaderColumn.h` (the edge fader at a display's left, with its tray's pill, its value on the line over it or on a tag riding beside the thumb), `staple/controls/ControlGroups.h` (controls in captioned groups with hairlines between, for a tray and a Compact strip), `staple/controls/DisplayTray.h` (a display's tray: a « tab at its bottom-left that slides out a floating card of controls), `staple/controls/EnvelopeInset.h` (an envelope's timing in a display's corner: its rise, hold and fall as a shape with a draggable handle per part, gate1's Timing inset), `staple/controls/SlideOutPanel.h` (the slide-out panel, eq1's dynamics section: `SlideOutPanel`, `ThresholdFader` and `ThresholdAttachment`; it also opens as a card over a control) `staple/controls/SectionIcons.h` (a section's X, power and » over the knob that heads it), `staple/controls/ControlStrip.h` (the refined look's strip in place of a slab: a full-width gradient under a faint line that rises in a glowing bulge round the wheel; `tokens::strip` has its knob spacing), `staple/controls/SectionTab.h` (the refined look's tab over a group of knobs: a toggle on a bool parameter, or a section with power and »; `paintTabUnderline` its curved underline) and `staple/controls/ViewSelector.h` (the refined look's dropdown of the editor's own views, clear until hovered).

## Rules

- **Picking up work:** [`docs/HANDOFF.md`](docs/HANDOFF.md) says where each repository's work is tracked, how a session takes the next issue, the branch and PR conventions, the build and test commands, and that merges and tags are Pat's.
- **Shared decisions:** `docs/adr/` holds the decisions every plugin on plugkit shares, such as how Global Bypass dims the editor and settles live displays, that a tail rings out under it, and when a tip shows. A plugin respects them as they read at the `PLUGKIT_TAG` it pins, and keeps its own decisions in its own `docs/adr/`.
- **Copied from eq1, which is migrating onto it.** Most of plugkit started as a copy of eq1's code; the rest was lifted from another plugin or written here for one. A file carries one header form naming its source, and every eq1 change ported by hand says so in its header and commit: a **copy** says "Copied from eq1's <path> (eq1 at dbb1127)" (e.g. `dsp/include/plugkit/Smoother.h`: "// Copied from eq1's engine/src/Smoother.h (eq1 at dbb1127); listed in eq1#231."), and a file **created in plugkit** says "New in plugkit, lifted from eq1's <path> (eq1 at dbb1127): <what it lifts and what changed>" (e.g. `ui/plugkit/ui/OutputReadout.h`, which lifts eq1's OutputReadout as a FooterReadout) or, for a file with no eq1 piece to lift, "New in plugkit, for eq1 to take; listed in eq1#231." (e.g. `scripts/close-ticket.sh`). A file lifted from another plugin names it the same way, "New in plugkit, lifted from gate1's <path> (gate1 at <commit>)" (e.g. `ui/plugkit/ui/staple/controls/SegmentedSwitch.h`), and one written here for a plugin says which ("New in plugkit, for reverb1's tank", `dsp/include/plugkit/ReverbTank.h`). eq1 now moves onto plugkit before it ships, in slices tracked by [eq1#231](https://github.com/Patrick-M-Bourget/eq1/issues/231); meanwhile an eq1 change to a piece plugkit holds is made here first. See [ADR 0001](docs/adr/0001-two-modules-copied-from-eq1-until-eq1-ships.md).
- **Pinned per plugin.** Each plugin pins an exact plugkit tag or commit through FetchContent, never a branch. Bumping the pin is that plugin's own PR, through its full checks. See [ADR 0002](docs/adr/0002-each-plugin-pins-plugkit.md).
- **Grown in slices**, each just before a plugin needs it. comp1's were:
  1. CI and the check harness ([comp1#2](https://github.com/Patrick-M-Bourget/comp1/issues/2)).
  2. `plugkit-dsp` ([comp1#5](https://github.com/Patrick-M-Bourget/comp1/issues/5)).
  3. `plugkit-ui`: its foundation ([comp1#22](https://github.com/Patrick-M-Bourget/comp1/issues/22)), the meters and display layers ([comp1#36](https://github.com/Patrick-M-Bourget/comp1/issues/36)), session state ([comp1#37](https://github.com/Patrick-M-Bourget/comp1/issues/37)), the editor shell and header ([comp1#75](https://github.com/Patrick-M-Bourget/comp1/issues/75)) the footer's Output readout ([comp1#103](https://github.com/Patrick-M-Bourget/comp1/issues/103)) and the popover slider ([comp1#113](https://github.com/Patrick-M-Bourget/comp1/issues/113)).

## Linking plugkit-ui

- **JUCE is the plugin's.** Each plugin pins JUCE, and fetches it before plugkit: `plugkit-ui` links the `juce::` targets that already exist, and never fetches JUCE itself when they do. It links `juce_gui_basics`, `juce_audio_processors` and `juce_dsp` (the Analyzer's FFT), which a plugin that fetched JUCE has, and `plugkit::dsp`. Fetched by a project without them (an Engine-only build), plugkit defines no `plugkit::ui` and says so. plugkit's own build fetches JUCE 9.0.3, the version every plugin in the suite pins, to build and test it.
- **One target compiles it.** `plugkit::ui` is an interface library, as JUCE's modules are: its sources compile into the target that links it, with that target's JUCE settings. The plugin links it from its plugin target (`target_link_libraries(<name> PRIVATE plugkit::ui)`), and only there, or the executable that links that target gets plugkit-ui twice.
- **Choose the smallest UI module.** Use `plugkit::ui_dynamics` for Comp1 and Gate1, `plugkit::ui_delay` for Delay1, `plugkit::ui_reverb` for Reverb1, `plugkit::ui_eq` for EQ1, `plugkit::ui_limiter` for Limiter1 and `plugkit::ui_spectrum` for Noise1. Each includes its own dependencies. The Gallery and component tests use the complete `plugkit::ui` target. The module source lists live in `ui/CMakeLists.txt`. Add product implementation files to `plugin/Sources.cmake` so the plugin and the live Gallery editor compile the same sources.
- **The editor harness:** a test executable links `plugkit::editor_harness`, which brings the harness and plugkit-ui's headers, not its sources, and defines `PLUGKIT_HARNESS_VAR_PREFIX` as the plugin's `VAR_PREFIX`, so `check.sh screens` reaches `harness::writeSnapshot` through `<prefix>SCREENS`:

  ```cmake
  target_link_libraries(<name>_plugin_tests PRIVATE <name> plugkit::editor_harness Catch2::Catch2WithMain)
  target_compile_definitions(<name>_plugin_tests PRIVATE PLUGKIT_HARNESS_VAR_PREFIX="COMP1_")
  ```

  `harness::OpenEditor<Processor>` opens the plugin's editor in a window of its own; a plugin's subclass of it adds helpers for its own displays. The editor must be an `EditorTick::Host`. A test of where the pointer is (a hover card that must go when it leaves) puts the editor in a `harness::HostWindow` and moves the pointer through that window, so JUCE sends the enters and exits as it does in a host. The harness lives in plugkit's checkout, not the plugin's tests, so a plugin's `plugkit.conf` leaves `EDITOR_HARNESS` out.
- **Tokens:** Staple's tokens are the kit's (`plugkit/ui/staple/Tokens.h`), documented for every plugin in `ui/plugkit/ui/staple/design-system/` (the brand book, `tokens.json` and the component guidelines). A plugin's own colours and sizes live in its own tokens header, which its `TOKENS_DIR` names.

## Building a plugin

Use `plugkit_add_effect` in the product's `plugin/CMakeLists.txt`. The effect declaration keeps the permanent IDs, optional host categories and UI module visible. PlugKit owns the format list, source manifest, factory resources, JUCE flags, CLAP registration and release steps. The default categories are a stereo and mono audio effect. Additional VST3 and CLAP categories extend these defaults. Use `DIRECT_DSP` when a plugin needs a direct JUCE DSP link.

```cmake
plugkit_add_effect(comp1
    PRODUCT_NAME "comp1"
    COMPANY_NAME "comp1"
    BUNDLE_ID "com.pbourget.comp1"
    PLUGIN_MANUFACTURER_CODE Pmbg
    PLUGIN_CODE Cp01
    UI_MODULE dynamics
    VST3_CATEGORIES Dynamics
    AAX_CATEGORY AAX_ePlugInCategory_Dynamics
    CLAP_FEATURES compressor
    LTO "${COMP1_LTO}"
    STRIP "${COMP1_STRIP}")
```

The product must pin a revision containing `cmake/PlugkitEffect.cmake`. To validate an unpublished change across sibling checkouts, configure the product with `-DFETCHCONTENT_SOURCE_DIR_PLUGKIT=/absolute/path/to/plugkit`. Publish PlugKit first, then update the product pins before shipping. Engine-only builds bypass the effect declaration.

The underlying helpers are available for custom plugin layouts. Standard effects call the fetch and finish helpers internally.

- **`plugkit_fetch_clap_juce_extensions()`** fetches clap-juce-extensions at the commit plugkit pins, with plugkit's patches (`cmake/patches/`, applied by `cmake/ApplyPatch.cmake`), so a plugin can call `clap_juce_extensions_plugin()`. Call it after fetching JUCE. A local `FETCHCONTENT_SOURCE_DIR_CLAP-JUCE-EXTENSIONS` override skips the patch step. Use a patched copy at the pinned revision or clear the override. Rebuild the CLAP and run the parameter text test below to verify values such as −6.0 dB and ∞.
- **`plugkit_add_clap_text_test(<target>)`**, called from the plugin's `tests/CMakeLists.txt`, adds a test that loads the built CLAP as a host does and checks that every parameter reads back its own text (a value's text converts back to a value showing the same text), as clap-validator's param-conversions test does. Its host is `test-support/clap/ClapTextCheck.cpp`.
- **`plugkit_finish_plugin(<target> STRIP <value>)`** links, strips and signs each format's binary of the `juce_add_plugin` target: dead-stripping, debug information kept beside the bundle (a .dSYM or a PDB), local symbols stripped, the binary and then the whole bundle signed ad hoc. `STRIP` is the plugin's `<prefix>STRIP` option: empty (every configuration but Debug), `ON` or `OFF`. Call it after `clap_juce_extensions_plugin()`.

The new-plugin template calls all three (`plugin/CMakeLists.txt` the first and last, `tests/CMakeLists.txt` the CLAP text test), so plugkit's Template workflow builds and validates a plugin with them, on macOS and Windows, on every pull request; a plugin's pin bump checks them again in its own `validate`. A plugin calls them from a plugkit release that has them, the first after v0.14.0.

## Session state

A plugin's processor owns one `plugkit::ui::Session`, built after its parameters from the processor, its `AudioProcessorValueTreeState` and a `Session::Config`:

- **`isPresetSetting`:** the parameters a Preset and each A/B side hold; by default every one but `global_bypass`.
- **`productName`:** names the User Preset folder (`Documents/<name>/Presets`) and the per-user settings' folder and lock.
- **`presetFileExtension`** and **`presetType`:** a Preset file's extension, and its root type, the saved state's type.
- **`factoryPresets`:** name and data pairs, from the plugin's own `juce_add_binary_data`, each with an optional group (listed in a Factory subfolder, "Factory/Vocals") and hint (one line the browser shows under the list). With neither, the browser looks as before.
- **`stateVersion`** and **`migrate`:** the saved format's version and the plugin's migration to it. A plugin adding A/B Compare appends `ABCompare::initialState()` in that version's step.
- **`window`:** the window's default logical size and its limits.
- **`presetFolder`** and **`userSettingsFile`:** where User Presets and the per-user settings live; a shipped plugin passes `UserSettings::defaultFile (productName)`, and tests leave both empty or point them at a temporary folder.
- **Preset recall** loads Mix and Auto Gain. Input Gain, Input Pan, Output Gain, Output Pan, Pan Mode and Phase Invert remain unchanged. Adjusting these utility settings leaves the preset’s Modified indicator alone. A/B and session recall include the utility settings.

The processor saves and restores through it:

```cpp
void getStateInformation (juce::MemoryBlock& destData) override
{
    auto state = session.saved(); // the parameters, A/B Compare, the version, window size and UI Scale
    state.setProperty ("zoom", zoom, nullptr); // and the plugin's own view
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void setStateInformation (const void* data, int size) override
{
    clearTransientState(); // the plugin's own, such as its Clip Lights or Solo
    if (auto xml = getXmlFromBinary (data, size))
        session.restore (juce::ValueTree::fromXml (*xml), [this] (juce::ValueTree& state) {
            zoom = state.getProperty ("zoom", 1); // reads the plugin's view, and takes it off
            state.removeProperty ("zoom", nullptr);
        });
}
```

`restore` runs from any thread: it migrates, reads the window's size and UI Scale, calls the view reader, restores A/B Compare, restores every parameter (a missing one at its default, a non-finite value at its default unless it is an infinity the range ends at, an out-of-range one at the nearer end, and unknown content kept and saved again as it was), and empties the undo history. The editor gives its widgets the session, and its editor-wide keys its `editHistory()`.

## The editor shell

A plugin's editor derives from `plugkit::ui::EditorShell`, which lays out the Staple window:

- **The header** (`HeaderBar`), 52 px: the wordmark on the left, PresetBar centred in the window (‹, Presets and ›), and CompareGroup on the right. The Preset browser opens over everything.
- **The plugin's body** between the header and the footer, which takes whatever the window grows by, and **its footer**, 44 px, along the bottom. The window has 14 px padding and 12 px gaps (`staple::tokens::layout`).
- **The window:** resizable within the Session's `window` limits, sized and drawn at the UI Scale through one transform on the content (the overlay layer for popovers), with `staple::paintWindowBackground` under everything. It follows a restored session's size, UI Scale and view on its tick (EditorTick), which it owns.
- **Full and Compact views:** a plugin may offer a Compact view by giving its Session a `compactWindow` (its size and limits; limits equal to the size hold it there, not resizable). The UI Scale menu then has a "View" section, Full and Compact; a pick is `Session::setView`, saved with the session, not in Presets, not undoable, and a new instance opens Full. Each view keeps its own size. The plugin's `layOutBody` lays out for the view the window shows (`showsCompactView()`): in Compact, its main controls on `staple::compactRow` and its meters, nothing else.
- **The keys:** Cmd-Z undoes, Shift-Cmd-Z and Cmd-Y redo, Cmd-B toggles Global Bypass as one undo step (Ctrl on Windows), and with nothing focused Tab focuses the first control and Shift+Tab the last. KeyboardControl takes in every control.

The plugin passes the processor, its Session and an `EditorShell::Config`: `wordmark`, its name, and `globalBypassId`, the parameter shared by the top-right `HeaderBypass` power button and Cmd-B (`global_bypass` by default). For a single body, call `open (display, footer)` to set Tab order and fill the space between header and footer. Editors with several sections can add them to `content()`, number them from `firstFocusOrder`, override `layOutBody` and call `open (footer)`.

```cpp
class PluginEditor final : public plugkit::ui::EditorShell
{
public:
    explicit PluginEditor (PluginProcessor& p) : EditorShell (p, p.session(), { "delay1" }), display (p), footer (p)
    {
        open (display, footer);
    }

private:
    Display display;
    Footer footer;
};
```

Use `FooterSelector::presetChoice()` for choices that recall multiple settings, such as Limiter1 Style. Space and Return open the menu. Ordinary choices still support arrow keys. Keep product options inline, followed by Output, the optional ViewSwitch and UI Scale. The helper strip sits underneath.

## The footer's readouts

The footer's readouts (Output's, and any other setting's) and the frame of the popover each opens are shared; what a popover holds is each plugin's own.


- **`FooterReadout`:** a plain `staple::TextChip` titled by its setting ("Saturation"), whose text a screen reader reads as its value. The plugin sets its text on its tick ("SAT +6.0 dB"). Given less than its full width (`getIdealWidth`) it shows only its short label ("SAT"), clipped if it has less room even than `getShrunkWidth`; it is never hidden, and its title and value stay whole (`isShrunk` says which it shows). `setNotApplied (true)` draws it in text-4 while its setting is not applied; `setOpen` draws fill-2 behind it, and no hover, while its popover is open. `makeDraggable (settingName, tooltip)` lets it move its setting too, as a Knob does: a vertical drag (the whole range over 200 px, 800 px with Shift) and the up and down keys, each one undo step, and a double-click for the attachment's default, leaving open the popover its first click opened; a click without a drag, or Return, still opens its popover. The plugin attaches `setting()`, a hidden `KeyboardSlider`, to the parameter.
- **`OutputReadout`:** the `FooterReadout` titled "Output", shrinking to "OUT". The plugin sets its text with `outputReadoutText (db, silentDb)`: manual Output Gain, signed to one decimal ("+0.0 dB", "−1.8 dB"), or "−inf dB" at or below Output Gain's silent bottom (eq1's −80 dB; a range without one, comp1's, leaves `silentDb` out). It is not applied under Global Bypass. `makeDraggable()` makes it eq1's draggable Output readout, moving Output Gain (double-click for 0 dB) through `outputGain()`.
- **`FooterPopoverFrame`:** a `staple::Popover` whose `openFrom (readout)` opens it above the readout, aligned to the left edge for Input or the right edge for Output and kept inside the window. It closes on Escape or a click outside it and the readout. The plugin's popover derives from it, adds its controls, sizes its card and lays them out, and gives `followProcessor`: what it shows that no parameter attachment does (for example, whether the track is stereo). The frame calls it as the popover opens and on each editor tick while it is open; the plugin's constructor calls it once too.
- **`OutputToggle`:** one of a popover's toggles: an icon, or a letter (Auto Gain's "A"), on fill-2 in text-1 while on, else in text-3.
- **`PopoverSlider`:** a horizontal slider the popover's width, `PopoverSlider::height` (32 px) tall: a 6 px fill-2 track in a 14 px row, filled in text-2 from its centre past a centre tick (`Fill::fromCentre`, eq1's Output Pan) or from its left end (`Fill::fromLeft`, a level such as comp1's Dry and Wet), with a text-1 thumb, and beneath it a readout line in fs-1 text-3. The `readout` function gives the line's texts for a value, at its left, centred and at its right (eq1's "L", "40 L" and "R"); by default it shows the slider's title at the left and its value's text at the right. The slider travels as its range does, so a parameter's own mapping holds, an Off at −inf at its bottom included. A click on the track or a drag is one gesture (one undo step), landing on whole multiples of `setDragStep` if set (eq1's whole percent); its arrow steps, double-click return value and tooltip are the plugin's to set, as on any `KeyboardSlider`. The owner repaints it when something else its readout shows changes (eq1's Pan Mode).

The footer wires a readout to its popover with `attachTo`, as eq1's does: a click on the readout opens the popover or closes it, the readout shows it open, and on closing the popover goes back into the footer, hidden, so it stays on the editor's tick.

```cpp
outputPopover.attachTo (output, *this); // *this is the footer
addAndMakeVisible (output);
```

### The output section

eq1's output section, for any plugin: Output Gain, Output Pan with its Pan Mode (L/R or M/S), Phase Invert and Auto Gain, under eq1's parameter IDs (`output_gain`, `output_pan`, `pan_mode`, `phase_invert`, `auto_gain`), ranges and texts.

- **`OutputStage`** (plugkit-dsp): the last stage of the Engine (in a limiter, the last before its catch: see below). `setSettings (settings, extraGainDb, snap)` once a block, with Auto Gain's correction as the extra gain; it glides there with the Smoother and passes the audio bit for bit while at its identity.
- **`MeasuredAutoGain`** (plugkit-dsp): Auto Gain for a plugin that can't estimate its own (eq1 keeps its estimate from the EQ curve). `measureInput` before the plugin processes a block and `measureOutput` after, before the OutputStage; `correctionDb()` is what brings the output back to the input's loudness, within ±24 dB.
- **`addOutputParameters`** and **`OutputParameterReader`** (plugkit-ui): add the five parameters to a layout, and read them into `OutputSettings` and whether Auto Gain is on.
- **`PluginFooter`** binds the In and Out trays to the processor. Supply only one `mix` parameter in percent. Use existing product IDs and host ranges where they are already exposed.

For a new processor, append the standard parameters and use the shared footer.

```cpp
plugkit::ui::addInputParameters (layout);
plugkit::ui::addMixParameter (layout);
plugkit::ui::addOutputParameters (layout);

// In the editor, with the processor's state and session
auto config = plugkit::ui::PluginFooter::Config::standardOutput (apvts, "global_bypass", {});
plugkit::ui::PluginFooter footer (processor, apvts, session, config);
```

Apply InputStage to the main signal before the split. Align the dry path to the processed path, blend using Mix and apply OutputStage. The processor owns compensation, metering and bypass. See the starter template for the complete wiring.

**A plugin with a Ceiling (limiter1)** calls `TwoStageLimiter::setOutput (outputParameters.read(), 0.0, false)` once a block. The Output stage precedes the final catch, so it also catches boosts from Output Gain. Delta follows the same Output settings. True Peak reserves detector headroom for intersample peaks. See the [test procedure and tolerance](docs/TRUE-PEAK.md).

**Compatibility**. Comp1 uses `OutputExtras` with `legacyExtras` enabled so old patches retain their limiter and independent Dry and Wet levels. Fresh sessions show the standard controls.

## The check harness

`scripts/check.sh` runs a plugin's checks one stage at a time, as eq1's does: the same stages, checks and exit codes. Its header lists every stage. The git hooks in `.githooks/`, the Claude Code worktree hook in `.claude/hooks/`, and the helper scripts in `scripts/` come with it.

### Profiling the production editors

On macOS, use Python 3.9+ and matching Release Ninja builds of the product test targets. From PlugKit, run

```sh
python3 scripts/runtime-profile.py ../eq1/build-shared
python3 scripts/runtime-profile.py --dashboard suite.html --runs 3 ../{comp1,delay1,eq1,gate1,limiter1,noise1,reverb1}/build-shared
python3 scripts/runtime-profile.py --idle-only ../{comp1,delay1,eq1,gate1,limiter1,noise1,reverb1}/build-shared
```

Open the generated HTML locally. Each metric shows the median of the per-process means or 95th percentiles. Peak memory covers the entire probe through editor rendering, including the offscreen image. Select **Save JSON** to keep the individual samples. Open a later report and choose **Compare with JSON** to see changes on the same CPU and macOS version. Default-preset snapshots help identify where to investigate. Confirm changes with paired trials using the affected presets before accepting an optimization.

The probe links the production libraries in a temporary directory and uses fresh settings. It feeds stereo noise at 48 kHz in 128-sample blocks without opening an audio device. Audio percentages are calling-thread CPU time over the block budget, averaged over 25-block windows. They exclude background workers. Paint times force full offscreen redraws at 2× and cannot predict a DAW frame rate. The idle probe samples the requested editor rate during playback and at four and twelve seconds after callbacks stop. Run on a quiet machine for timing comparisons.

### Measuring build changes

`scripts/build-metrics.py` reads configured single-configuration Ninja builds without touching sources or triggering compilation. Supply one or more plugin build directories or the Gallery build. From PlugKit, run the first command before the change. Reconfigure and rebuild the same targets, then run the second command.

```sh
python3 scripts/build-metrics.py ../eq1/build-shared build-gallery > before.json
python3 scripts/build-metrics.py --before before.json ../eq1/build-shared build-gallery > after.json
```

The JSON report counts objects reachable from each plugin's shared code target or the Gallery. `change` gives signed differences and lists UI sources added or removed. Header counts use valid Ninja dependency records. Only compare sizes from equivalent, complete builds. Object bytes describe intermediates, and `scripts/check.sh size` measures shipping code. Summed UI job durations come from the latest log entry per object and can span several builds running jobs in parallel. Time a clean build separately for elapsed time.

### How a plugin runs it

The plugin calls the script from **its own repository**, which stays the working directory. The script finds its helpers through its own path and reads the plugin's settings from `plugkit.conf` at the plugin's root:

```sh
cd <plugin repo>
<plugkit checkout>/scripts/check.sh docs        # or build, test, cpu, validate, null <ref>, ...
```

The plugin keeps no copy of the harness. It uses the plugkit checkout at its pinned tag, in one of two places:

- **Locally:** the copy FetchContent has fetched, `.deps/plugkit-src` (the harness's default `FETCHCONTENT_BASE_DIR`).
- **In CI, before anything is configured:** a clone of the same tag. CI runs `docs` before `build`, so the harness has to be there before CMake fetches anything.

Keep the tag in one place so the two copies can't drift. One way to do that is a `PLUGKIT_TAG=v0.1.0` line in `plugkit.conf`, read by both the CMake and the CI:

```cmake
file(STRINGS plugkit.conf plugkit_tag REGEX "^PLUGKIT_TAG=")
string(REPLACE "PLUGKIT_TAG=" "" plugkit_tag "${plugkit_tag}")
FetchContent_Declare(plugkit GIT_REPOSITORY https://github.com/Patrick-M-Bourget/plugkit.git GIT_TAG "${plugkit_tag}")
FetchContent_MakeAvailable(plugkit)
```

**The pin check:** a linked worktree shares the main checkout's `.deps`. CMake configured that folder for the main checkout, so it doesn't fetch plugkit again when the worktree's `PLUGKIT_TAG` moves on, and the build fails later on whatever plugkit changed since. So in such a worktree, every stage checks that `.deps/plugkit-src` is at the commit `PLUGKIT_TAG` names, before its first CMake run.

- **On a mismatch:** the stage stops before CMake runs. It names the folder, the version it is at and the pinned one, and the two fixes: refresh that checkout (it prints the `git fetch` and `git checkout`, for a tag or a commit hash), or set `FETCHCONTENT_BASE_DIR` to the worktree's own `.deps`.
- **Not checked:** the main checkout, an explicit `FETCHCONTENT_BASE_DIR` and CI, where a changed pin reconfigures and CMake fetches it; without `PLUGKIT_TAG` (plugkit's own repository); and when `plugkit-src` is missing (a first build) or isn't a git checkout.

### Per-plugin config

`plugkit.conf` is a bash file of `KEY=value` lines. The harness sources it, so quote values that hold spaces. `PLUGKIT_CONFIG=<path>` names a different file, relative to the plugin's root. A stage that needs a key the file leaves empty stops and names that key. "Needed by" names exactly those stages, and in parentheses the optional uses; `hooks` checks it against `check.sh` (`scripts/needed-by.py`). The values in the table are eq1's.

| Key | What it is | Example (eq1) | Needed by |
|---|---|---|---|
| `PLUGKIT_TAG` | The plugkit tag (or full commit hash) the plugin pins, which its CMake fetches and its CI clones. Optional: plugkit itself leaves it out | `v0.15.0` | (optional: in a linked worktree, every stage that runs CMake checks the shared `.deps/plugkit-src` is at it) |
| `PLUGIN_NAME` | CMake target prefix: `<name>_engine_tests`, `<name>_plugin_tests`, `<name>_cpu_budget`, `<name>_render`, `<name>_sidechain_routing_check`, the plugin target `<name>` (artefacts in `<PLUGIN_DIR>/<name>_artefacts`), the Engine target `<name>_engine`; also the C++ namespace `size` attributes code to | `eq1` | every stage |
| `PRODUCT_NAME` | Bundle and binary name: `<product>.vst3`, `.component`, `.clap`, `.aaxplugin`, `.app`, `.exe` | `eq1` | `validate`, `size`, `install` |
| `VAR_PREFIX` | Prefix of the CMake options the harness sets (`<prefix>LTO`, `<prefix>STRIP`, `<prefix>BUILD_PLUGIN`, `<prefix>BUILD_TESTS`) and the environment variables it reads (`<prefix>REQUIRE_ASAN`, `<prefix>FIXES_RED_CI`) or sets (`<prefix>SCREENS`); `docs` refuses a test reading a `<prefix>` variable outside the editor harness | `EQ1_` | `docs`, `build`, `focus`, `screens`, `cpu`, `null`, `size`, `tsan`, `asan`, `rtsan`, `install`, the pre-push hook |
| `SOURCE_DIRS` | Directories, space-separated, where code may not cite a closed ticket or one the branch will close (`scripts/cited-tickets.sh`, also used by `merge-on-green.sh`; "Ticket citations") | `"engine plugin tools tests"` | `docs` |
| `TESTS_DIR` | The tests' source directory, and their build folder under `BUILD_DIR`; one directory | `tests` | `docs`, `screens`, `cpu`, `null`, `paint`, `size`, `validate` |
| `TEST_STEP` | The `test` stage's heading: the name of the CI step that runs it. Optional: it defaults to eq1's | `"Engine and Plugin Shell tests"` | (optional: heads `test`) |
| `TEST_TARGETS` | The test executables' CMake targets, space-separated, that `focus`, `asan`, `screens`, `paint` and `size` build. Optional: it defaults to `<name>_engine_tests <name>_plugin_tests` | `"eq1_engine_tests eq1_plugin_tests"` | (optional: built by `focus`, `asan`, `screens`, `paint`, `size`) |
| `PLUGIN_DIR` | The Plugin Shell's source directory and its build folder; the design checks read it. A library with no Plugin Shell (plugkit itself) leaves it out, and `docs` skips the design checks, saying so | `plugin` | `validate`, `size`, `install` (and `docs`, `design` and `colours` when set) |
| `ENGINE_DIR` | The Engine's build folder, for `size`'s code by library | `engine` | `size` |
| `EDITOR_HARNESS` | The one test file allowed to run timers, read `<prefix>` variables and open a Graphics on an image. Optional: leave it out when the harness comes from plugkit-ui, as every plugin in the suite does | (eq1 leaves it out) | (optional: read by `docs`) |
| `TOKENS_DIR` | The one place in `PLUGIN_DIR` allowed literal colours, fonts and corner radii. Optional: leave it out when the tokens come from plugkit-ui | `plugin/staple/` | (optional: read by `design` and `colours`) |
| `LAB_RANGES` | Parameter ranges, space-separated, that must match between the lab and the Engine. Optional: leave it empty to skip the comparison | `"frequency gain q slope"` | (optional: read by `docs`) |
| `LAB_SCRIPT` | The lab file holding `<NAME>_RANGE = (lo, hi)` lines | `tools/filter-lab/filterlab.py` | `docs`, when `LAB_RANGES` is set |
| `LAB_SETTINGS` | The Engine header holding `inline constexpr ParameterRange <name> { lo, hi };` lines | `engine/include/eq1/Settings.h` | `docs`, when `LAB_RANGES` is set |
| `SAMPLE_RATES` | Every sample rate the plugin supports, comma-separated, for pluginval | `44100,48000,88200,96000,176400,192000` | `validate` |
| `AU_ID` | The AU's type, subtype and manufacturer codes, for auval | `"aufx Eq01 Pmbg"` | `validate`, `install` (macOS) |
| `BUILD_INPUTS` | A bash array of what the build reads, so the hooks can check the tree they build is the one being committed or pushed | `(engine plugin tests cmake presets plugkit.conf '*CMakeLists.txt')` | the git hooks |
| `CI_JOBS` | A bash array of the CI jobs, by name, that `merge-on-green.sh` waits for and requires to pass; a job left out may be skipped (a Windows job that runs on `main` only), but not fail. Optional: it defaults to both platforms' jobs | `("macOS Universal")` | (optional: read by `merge-on-green.sh`) |

eq1's `plugkit.conf` reads (comments left out):

```sh
PLUGKIT_TAG=v0.15.0
PLUGIN_NAME=eq1
PRODUCT_NAME=eq1
VAR_PREFIX=EQ1_
SOURCE_DIRS="engine plugin tools tests"
TESTS_DIR=tests
PLUGIN_DIR=plugin
ENGINE_DIR=engine
TOKENS_DIR=plugin/staple/
LAB_RANGES="frequency gain q slope"
LAB_SCRIPT=tools/filter-lab/filterlab.py
LAB_SETTINGS=engine/include/eq1/Settings.h
SAMPLE_RATES=44100,48000,88200,96000,176400,192000
AU_ID="aufx Eq01 Pmbg"
BUILD_INPUTS=(engine plugin tests cmake presets plugkit.conf '*CMakeLists.txt')
CI_JOBS=("macOS Universal")
```

A plugin made from the template (`scripts/new-plugin.sh`) starts with fewer keys: it has no lab, takes its editor harness and tokens from plugkit-ui, and leaves `CI_JOBS` at its default. gate1's reads:

```sh
PLUGKIT_TAG=7175796c864c375133bf1066e03ccc5927b9d349
PLUGIN_NAME=gate1
PRODUCT_NAME="gate1"
VAR_PREFIX=GATE1_
SOURCE_DIRS="engine plugin tests"
TESTS_DIR=tests
PLUGIN_DIR=plugin
ENGINE_DIR=engine
SAMPLE_RATES=44100,48000,88200,96000,176400,192000
AU_ID="aufx Gt01 Pmbg"
BUILD_INPUTS=(engine plugin tests presets plugkit.conf '*CMakeLists.txt')
```

### What the plugin stages expect

The stages that build or run a plugin expect eq1's layout, named by the keys above:

- **CMake options:** `<prefix>LTO`, `<prefix>STRIP`, `<prefix>BUILD_PLUGIN` and `<prefix>BUILD_TESTS`.
- **Tests:** the tests' executables are built in `BUILD_DIR/<TESTS_DIR>`, with Catch2 tags `[.screens]`, `[paint]` and `[footprint]`, and ctest labels `response` and `sweep`.
- **CPU budget:** `<name>_cpu_budget` takes `scenes` and `run <scene> <rate> <seconds>`. A plugin made from the template has no CPU budget: the template defines no `<name>_cpu_budget` target and its CI has no CPU budget step, so `cpu`, and the default run that includes it, stops at the missing target until the plugin adds one (eq1 has one, and so does comp1).
- **Null check:** the render tool, `<name>_render`, is built from `<TESTS_DIR>/render/RenderTool.cpp` and takes `render <dir>` and `compare <a> <b>`.
- **CPU A/B:** copies `<TESTS_DIR>/cpu/` and `<TESTS_DIR>/engine/Measure.h` into the ref's tree.
- **Sidechain routing:** the check is a JUCE console app, `<name>_sidechain_routing_check`.

### Coding standards

plugkit's `CODING_STANDARDS.md` holds the coding standards plugkit and its plugins share. Each plugin keeps a copy at its root, where its agents and code review find it without looking anything up, at the version it pins:

- **The file:** the plugin's `CODING_STANDARDS.md` is plugkit's at the tag the plugin pins, byte for byte. A plugin with rules of its own adds a blank line, the marker, and its rules.
- **The marker:** the line `## <PLUGIN_NAME>'s own rules`, exactly, with the plugin's `PLUGIN_NAME`: `## comp1's own rules`. Everything below it is the plugin's own; everything above it is plugkit's. plugkit's own file has no such section.
- **The check:** `scripts/check.sh docs` compares the plugin's file with the `CODING_STANDARDS.md` of the plugkit checkout it runs from, which in CI is the pinned tag. A missing file, a difference above the marker, or no blank line before it fails, with the command that fixes it. Run on plugkit itself, it checks that the file exists and has no own-rules section.
- **Bumping `PLUGKIT_TAG`:** the same PR copies the new tag's file, from the plugin's root, with `$PLUGKIT` the new tag's checkout (`.deps/plugkit-src` once CMake has fetched it). Without own rules: `cp "$PLUGKIT/CODING_STANDARDS.md" .`. With them, keeping them:

  ```sh
  { cat "$PLUGKIT/CODING_STANDARDS.md"; echo; sed -n "/^## comp1's own rules\$/,\$p" CODING_STANDARDS.md; } > CODING_STANDARDS.md.new && mv CODING_STANDARDS.md.new CODING_STANDARDS.md
  ```

- **From v0.3.0:** the file and its check come with plugkit v0.3.0. A plugin pinning an earlier tag has neither; the PR that bumps it to v0.3.0 adds its copy.

### Ticket citations

Code points only at open tickets (`CODING_STANDARDS.md`, "Comments and docs state current behaviour"). `scripts/check.sh docs` asks GitHub through gh, in the repository the plugin's remote names, so both checks are skipped where gh isn't signed in. A repository with no closed issue skips only the first.

- **Closed tickets:** code under `SOURCE_DIRS` citing a closed issue fails, `file:line: points at closed ticket #N`.
- **Tickets the branch will close:** these count as closed too, so a citation the merge would turn stale fails on the branch, `file:line: points at #N, which this branch closes; say what the code does now`. When the branch has an open PR, they are its `closingIssuesReferences` to this repository's issues and each `Closes`/`Fixes`/`Resolves #N` in its body, read by `scripts/closing-tickets.sh`, as `merge-on-green.sh` reads them. A PR in plugkit that closes comp1#N doesn't make plugkit's #N count. With no PR yet, it is the number the branch name starts with (`<N>-...`), when that names an open issue in this repository. A number that doesn't, such as a plugkit branch named for a comp1 ticket, is skipped. On `main`, a detached HEAD (CI's PR checkout), or a branch with neither, only closed tickets count. Where gh can't list the branch's PRs, this check is skipped, saying so.
- **A citation:** a whole `#N` in a tracked file under `SOURCE_DIRS`, Markdown aside, as `scripts/cited-tickets.sh` reads it.
- **Closing a ticket by hand:** `scripts/close-ticket.sh <N> [--comment "<text>"]`, run at the plugin's root, closes it with `gh issue close` only when `origin/main`'s code, fetched first, doesn't cite it. Otherwise it lists each `file:line` and refuses, `NOT CLOSED #N: code cites it; say what the code does now, or point at an open ticket`. It guards a ticket closed by hand as `merge-on-green.sh` guards the tickets a PR closes.

### A plugin's CI

The plugin's workflow mirrors plugkit's own: the macOS Universal and Windows x64 matrix, with sccache and a cached `.deps`. Its jobs keep the names `macOS Universal` and `Windows x64`, because `merge-on-green.sh` waits for them by name: both, or the ones its `CI_JOBS` names. Each step calls one stage, from the plugin's checkout:

```yaml
    env:
      FETCHCONTENT_BASE_DIR: ${{ github.workspace }}/.deps
      GH_TOKEN: ${{ github.token }}
    steps:
      - uses: actions/checkout@v5
      # ... Ninja, the MSVC developer environment, sccache and the .deps cache, as in plugkit's ci.yml
      # plugkit is private: with a PLUGKIT_READ_TOKEN secret, every git fetch of it (this clone, FetchContent in
      # Build) signs in through a URL rewrite in GITHUB_ENV, so no runner's git config changes.
      - name: Sign in to plugkit
        env:
          PLUGKIT_READ_TOKEN: ${{ secrets.PLUGKIT_READ_TOKEN }}
        run: |
          if [ -n "$PLUGKIT_READ_TOKEN" ]; then
              echo "::add-mask::$PLUGKIT_READ_TOKEN"
              {
                  echo "GIT_CONFIG_COUNT=1"
                  echo "GIT_CONFIG_KEY_0=url.https://x-access-token:$PLUGKIT_READ_TOKEN@github.com/Patrick-M-Bourget/plugkit.insteadOf"
                  echo "GIT_CONFIG_VALUE_0=https://github.com/Patrick-M-Bourget/plugkit"
              } >> "$GITHUB_ENV"
          fi
      # A job's env can't read the runner context, so the later steps find the checkout through GITHUB_ENV, as a
      # path Git Bash runs scripts from on Windows too.
      - name: plugkit at the pinned tag
        run: |
          PLUGKIT=$(cygpath -u "$RUNNER_TEMP" 2> /dev/null || echo "$RUNNER_TEMP")/plugkit
          echo "PLUGKIT=$PLUGKIT" >> "$GITHUB_ENV"
          git clone --quiet --depth 1 --branch "$(sed -n 's/^PLUGKIT_TAG=//p' plugkit.conf)" https://github.com/Patrick-M-Bourget/plugkit.git "$PLUGKIT"
      - name: Doc references
        run: '"$PLUGKIT/scripts/check.sh" docs'
      - name: Build
        run: '"$PLUGKIT/scripts/check.sh" build'
      - name: Engine and Plugin Shell tests
        timeout-minutes: 8
        run: '"$PLUGKIT/scripts/check.sh" test'
      - name: CPU budget
        timeout-minutes: 3
        run: '"$PLUGKIT/scripts/check.sh" cpu'
      - name: Engine tests under ThreadSanitizer
        if: runner.os == 'macOS' && github.event_name == 'push'
        timeout-minutes: 15
        run: '"$PLUGKIT/scripts/check.sh" tsan'
      - name: Validate plugins (pluginval, auval, clap-validator, AAX and Standalone built)
        if: runner.os == 'Windows' || github.event_name == 'push'
        timeout-minutes: 8
        run: '"$PLUGKIT/scripts/check.sh" validate'
```

**Signing in to plugkit.** plugkit is a private repository, so a plugin's CI reads it with `PLUGKIT_READ_TOKEN`, a fine-grained token with read-only access to plugkit's contents, saved as an Actions secret in each plugin's repository. The "Sign in to plugkit" step above turns it into a URL rewrite that only the job's git sees. Locally, FetchContent signs in as your own git does for GitHub (`gh auth setup-git` sets that up).

**On a self-hosted Mac.** A private plugin's Actions minutes are budgeted, and macOS minutes count ten times. Its macOS job can run on a Mac of its own instead, registered as a self-hosted runner for the plugin's repository, at no cost in minutes: `runs-on: [self-hosted, macOS, ARM64]`. The runner keeps its folders between jobs, so the job fetches into a `FETCHCONTENT_BASE_DIR` outside the checkout, which `actions/checkout` cleans, and skips the `.deps` cache and the GitHub Actions cache for sccache, using the Mac's own. The Mac may be busy with other work, so there `cpu` measures nothing on a busy machine and exits 3, as it does locally: the step can turn that into a warning (`|| { [ $? = 3 ] && echo '::warning::CPU budget not measured: the Mac was busy'; }`). The Windows job can then run on `main` only, and `CI_JOBS=("macOS Universal")` lets `merge-on-green.sh` merge while it is skipped.

The other stages run by hand from the plugin's root: `null <ref>`, `cpu <ref>`, `paint`, `size`, `asan`, `rtsan` (macOS, with a clang++ that has RealtimeSanitizer: LLVM 20 or later from Homebrew, or `RTSAN_CXX`), `focus <regex>`, `screens <dir>`, and `install` (macOS), which builds the VST3 and AU in `BUILD_DIR-install`, installs them into `~/Library/Audio/Plug-Ins` for a host test over any older copy, runs auval, and prints the `rm -rf` line that uninstalls them: `validate` refuses to run while the AU is installed. `hooks` tests plugkit's own scripts. A plugin can run it, but plugkit's CI already does.

### Hooks

- **Git hooks:** run `<plugkit>/scripts/install-hooks.sh` from the plugin's root. It points `core.hooksPath` at plugkit's `.githooks`. pre-commit runs `docs`, then builds and tests the tree (`gate.sh`). pre-push gates the pushed branch the same way, and holds a push onto a branch whose CI failed until `<prefix>FIXES_RED_CI=1`.
- **Worktree hook:** add `.claude/hooks/one-branch-per-worktree.sh`, from plugkit's checkout, as a `PreToolUse` hook on `Bash` in the plugin's `.claude/settings.json`. It keeps the main checkout on `main`.

### Releasing on macOS

`scripts/release-mac.sh [--dry-run] <label>`, run from the plugin's root as `check.sh` is, builds the shipping configuration (Release, `<prefix>LTO=ON`, Universal), signs the VST3, AU and CLAP with a Developer ID (hardened runtime, secure timestamp), packages them in one installer, notarizes and staples it, and zips each bundle's .dSYM beside it, into `dist/<product>-<version>-<label>.pkg`. It reads `PLUGIN_NAME`, `PRODUCT_NAME`, `VAR_PREFIX` and `PLUGIN_DIR` from `plugkit.conf`, the version from the root `CMakeLists.txt`'s `project(<name> VERSION ...)`, and the package identifiers from the `BUNDLE_ID` in `<PLUGIN_DIR>/CMakeLists.txt`. The credentials stay in the login keychain: the two Developer ID identities (`SIGN_APP`, `SIGN_INSTALLER` choose among several) and a notarytool profile (`NOTARY_PROFILE`, default `<name>-notary`). `--dry-run` signs ad hoc and skips the installer's signature and notarization, to try the packaging without them. A plugin ignores `/dist/`.

### plugkit's own CI

plugkit is a library, so `.github/workflows/ci.yml` runs only `docs`, `hooks` (on macOS, where the hooks run), and `build` and `test` of `plugkit-dsp`, `plugkit-ui` and their tests, using its own `plugkit.conf`. It runs on pushes to `main` and on pull requests to any branch, but not on draft pull requests. `rtsan` (macOS) runs on `main` only, and the new-plugin template workflow makes its plugin on Windows alone for a pull request: GitHub's free plan runs only a few macOS jobs at once across the account, so a pull request's macOS job keeps to the quick stages.
