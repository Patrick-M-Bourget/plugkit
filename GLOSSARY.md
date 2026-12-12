# plugkit

The terms plugkit's code uses, shared by every plugin built on it. A plugin's own GLOSSARY.md defines its own terms and refers here for these; where a plugin narrows one (comp1's Gate Position, its Styles), its glossary says so. README.md, "Every header", says where each piece lives.

## A plugin

**Engine**:
The DSP, plain C++ with no JUCE (a plugin's `engine/`, built on plugkit-dsp).

**Plugin Shell**:
The JUCE processor around the Engine: host parameters, saved state and the editor (a plugin's `plugin/`, built on plugkit-ui). It reads the host parameters into the Engine's Settings once a block.

**Global Bypass**:
The plugin's own click-free switch that passes the input through unchanged, separate from the host's bypass. It belongs to no Preset or A/B Compare side, Cmd-B toggles it, and a display dims under it but never hides (ADR 0003).

**Output Gain**:
The gain applied to the plugin's output, in dB, gliding to each new value.

**Run grid**:
The 16-sample runs the Engine cuts the audio into, whatever the host's blocks: settings and glides step once a run.
_Avoid_: Block (a host's block is any length)

**Glide**:
How a setting moves to a new value over the Smoother's time constant rather than jumping; with snap (at `prepare()`) it is there at once.

**Crossfade**:
The one fade a plugin's switches share (Global Bypass, a solo, an audition, a filter's change of structure), so none clicks.

**Dry** / **Wet**:
The unprocessed and the processed signal, summed by DryWet with the Dry delayed to match the Wet's latency.

**Oversampling**:
Running a nonlinear stage's residual at 2x, 4x or 8x the host's sample rate, capped so the internal rate stays in range.

**Saturation**:
A soft-clip distortion with first-order ADAA on its residual; an OversampledSection can run that residual oversampled.

**Placement**:
Which part of the stereo signal a stage processes: Stereo, Left, Right, Mid or Side. On a mono track it is all Mid.

## Dynamics (`plugkit::dynamics`)

**Detection Level**:
The level of the signal a dynamics stage listens to, in dB where a full-scale sine reads 0.

**Detection Source**:
What the detector hears: Internal (the main input) or External (the Sidechain).

**Sidechain**:
The plugin's separate audio input, used only for detection.

**Detection EQ**:
The High-pass, Low-pass and one free band (Bell, Low Shelf or High Shelf) that shape what the detector hears without changing the processed sound.

**Stereo Placement**:
Which part of a stereo signal a dynamics stage detects and processes: Stereo, Mid or Side.

**Transfer Curve**:
The Gain Reduction asked for at each steady Detection Level, set by Threshold, Ratio, Knee and Range. An editor draws it from the same function the Engine plays.
_Avoid_: Static curve

**Threshold**:
The Detection Level above which a compressor starts reducing gain.

**Ratio**:
How many dB the input must rise above Threshold for the output to rise by 1 dB, up to ∞:1.

**Knee**:
The width of the region around Threshold over which compression fades in.

**Range**:
The most Gain Reduction a stage will apply, in dB. For a Gate, how far it lowers the signal while closed.

**Attack** / **Release**:
How quickly Gain Reduction rises once asked for, and how quickly gain comes back.

**Hold**:
How long Gain Reduction is held where it is once it stops rising, before Release begins.

**Auto Release**:
Release that follows the material: short after transients, longer after sustained compression.

**Gain Reduction**:
How far a dynamics stage is lowering the level at this moment, in dB.

**Lookahead**:
How far a dynamics stage sees ahead of the audio it processes: the audio is delayed by the whole Lookahead budget and the detection signal by the budget less Lookahead, so moving Lookahead never resamples the audio.

**Gate**:
A hard gate: it lowers the signal by its Range once the Held Level falls the hysteresis under Gate Threshold and Gate Hold runs out, and opens again when the Held Level reaches Gate Threshold.

**Gate Threshold**:
The Held Level at which the Gate opens.

**Gate Hold**:
How long the Gate stays open after the Held Level falls the hysteresis under Gate Threshold, before it closes.

**Held Level**:
The loudest Detection Level over a short window ending now (the level hold, 10 ms by default), so a low tone's zero crossings don't close the Gate.

**Hysteresis**:
How far under Gate Threshold the Held Level must fall before the Gate closes (6 dB by default), so a level wavering about Gate Threshold doesn't flip it.

## Levels and meters

**Output Level**:
What the plugin sends on, per channel: its sample peak and its RMS over 300 ms, in dBFS.

**Output Meter**:
The display of the Output Level per channel, with a Clip Light. It rises at once and falls at 20 dB/s.

**Clip Light**:
A per-channel light that comes on when the output peaks above 0 dBFS and stays on until clicked or a session is restored.

**Tap**:
A copy of a signal the Engine hands from the audio thread to one reader (the Analyzer, a meter) through a TapRing, never blocking.

**Analyzer**:
A display's spectrum of a tap, with smoothing, Peak Hold and Tilt.

## The editor

**Editor Shell**:
The base of a plugin's editor: the window, its limits and the header.

**Editor tick**:
The editor's one timer, at 60 Hz while something moves and 10 Hz when idle. Everything that follows the processor reads on it.

**Staple**:
The UI kit plugkit-ui holds: tokens, the Manrope font, icons, the LookAndFeel and the controls.

**UI Scale**:
How large the editor is drawn, per instance. It changes the view, never the sound.

**Footer readout**:
A setting's value as text in the editor's footer ("SAT +6.0 dB"). A click can open its popover.

## Session state

**Session**:
What the Plugin Shell saves and restores beyond the parameters: undo history, A/B Compare, the Preset Library and the window.

**Preset**:
A saved, named set of every setting that affects the sound (every parameter but Global Bypass, unless the plugin says otherwise).

**Factory Preset** / **User Preset**:
A Preset bundled with the plugin, or one the user saved in Documents/<product>/Presets.

**Loaded Preset**:
The Preset last loaded onto, or saved from, an A/B Compare side.

**Modified**:
An A/B Compare side whose settings differ from its Loaded Preset's.

**A/B Compare**:
Two independent sets of the settings a Preset holds, in one instance, to switch between.

**Edit**:
What the editor sets inside one gesture, undone and redone as one step.
