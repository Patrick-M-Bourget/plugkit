# plugkit

The terms plugkit's code uses, shared by every plugin built on it. A plugin's own GLOSSARY.md defines its own terms and refers here for these; where a plugin narrows one (comp1's Gate Position, its Styles), its glossary says so. README.md, "Every header", says where each piece lives.

## A plugin

**Engine**:
The DSP, plain C++ with no JUCE (a plugin's `engine/`, built on plugkit-dsp).

**Plugin Shell**:
The JUCE processor around the Engine: host parameters, saved state and the editor (a plugin's `plugin/`, built on plugkit-ui). It reads the host parameters into the Engine's Settings once a block.

**Global Bypass**:
The plugin's own click-free switch that passes the input through unchanged, separate from the host's bypass. It belongs to no Preset or A/B Compare side, Cmd-B toggles it, and the editor dims while live signals settle (ADR 0003). A Tail rings out under it (ADR 0005).

**Output Gain**:
The gain applied to the plugin's output, in dB, gliding to each new value.

**Output section**:
The last stage of a plugin and the popover its footer's Output readout opens: Output Gain, Output Pan with its Pan Mode, Phase Invert and Auto Gain, from eq1 (`OutputStage.h`, `MeasuredAutoGain.h`, `OutputParameters.h`, `OutputPopover.h`). At its identity (0 dB, centred, not inverted) it passes the audio bit for bit.

**Output Pan**:
The balance of the plugin's output between the two sides of its Pan Mode; the centre leaves both alone. Unavailable on mono.
_Avoid_: Balance, Pan (unqualified) when a Band's Placement could be meant

**Pan Mode**:
What Output Pan balances: Left against Right (L/R), or Mid against Side (M/S).
_Avoid_: Stereo mode, Channel mode

**Phase Invert**:
Flipping the polarity of the plugin's output.
_Avoid_: Polarity flip, phase flip, invert

**Auto Gain**:
Automatic compensation of the output level, so that a change is heard without a loudness bias. eq1 estimates it from its EQ curve; a plugin that can't estimate its own uses the measured Auto Gain (`MeasuredAutoGain.h`), which compares the K-weighted loudness of its input and its output over the last 3 seconds and glides to the difference, holding while the input is silent, within ±24 dB. The OutputStage takes it as an extra gain on top of Output Gain.
_Avoid_: Gain compensation, make-up gain

**Latency**:
How many samples the Engine's output lags its input, for its settings at the sample rate. The Plugin Shell tells the host at `prepareToPlay()`, and again from the message thread when a setting changes it (`LatencyReporter.h`), so the host delays the other tracks to match. Global Bypass doesn't change it.

**Tail**:
How long the output rings on after the input stops, such as a delay's repeats or a reverb's decay. The Engine gives it for its settings and the Plugin Shell tells the host, which keeps calling the plugin that long after silence.

**Trails**:
A Tail ringing out under Global Bypass: the input stops going into it, with the bypass fade, and what is in it plays on over the input (ADR 0005).
_Avoid_: Spillover

**Processing Mode**:
How the whole plugin trades latency against quality, such as comp1's Zero Latency or High Quality (with Oversampling and Lookahead). DryWet takes it as a flag, Dry delayed or not.
_Avoid_: Phase mode, quality setting

**Host Automation**:
Parameter changes recorded and played back by the DAW hosting the plugin. Every glide and fade in plugkit treats them as any other change, so they are click-free.
_Avoid_: Automation (unqualified)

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

**Inflate**:
A waveshaper ahead of a limiter that lifts everything under full scale without passing it, for density. Effect sets how much (0% passes the audio through as it is); Curve moves the lift between the quiet parts (-50) and the parts near full scale (+50).
_Avoid_: Inflator, exciter

**Clip**:
Saturation's soft clip set a number of dB under a limiter's Ceiling, so the sharpest peaks are rounded off before the limiter. 0 dB is off.
_Avoid_: clipper (in the UI), hard clip

**Placement**:
Which part of the stereo signal a stage processes: Stereo, Left, Right, Mid or Side. On a mono track it is all Mid.

## Filters (`Biquad.h`, `ShapeDesign.h`, `BandShape.h`, `OnePole.h`, `Svf.h`, `Crossover.h`)

**Crossover**:
Where a multiband processor splits its input into bands, each split a Linkwitz-Riley pair at 24 dB/oct: the band below and the band above meet 6 dB down, in phase, and sum back to the input through an allpass, so the bands together are flat (`Crossover.h`). A crossover frequency glides when moved.
_Avoid_: Split point, band edge (an eq1 Band has no edges)

**Band**:
One independently controlled filter, defined by its Shape, Frequency, Gain, Q and Slope (`BandShape`). eq1's Bands and the Detection EQ's bands are designed the same way.
_Avoid_: Node, point, filter (when meaning the whole band)

**Shape**:
The kind of filter a Band applies: Bell, Low Shelf, Low Cut, High Shelf, High Cut, Notch, Band Pass, Tilt Shelf, Flat Tilt or All Pass (`plugkit::Shape`, in that order).
_Avoid_: Type, filter type, mode

**Frequency**:
The center or corner frequency of a Band, in Hz.
_Avoid_: Freq, cutoff (except informally for Cut shapes)

**Gain**:
The size of a Band's boost or cut, in dB, as the user sets it.
_Avoid_: Level, amount, boost

**Q**:
How sharply a Band's curve bends around its Frequency: its width on a Bell, its resonance at the corner of a Shelf or Cut.
_Avoid_: Bandwidth, width, resonance (as the control's name)

**Slope**:
How steeply a Band's curve rolls off beyond its Frequency, in dB per octave. The design rounds it to a whole order and keeps the set value, so switching Shape and back restores it.
_Avoid_: Order, steepness, poles

**Brickwall**:
The steepest Slope, on Low Cut and High Cut only, removing everything beyond Frequency.
_Avoid_: Infinite slope, wall

**Sweepable filter**:
A filter that can be moved every sample without blowing up: the One-pole and the SVF, in the topology-preserving (zero-delay feedback) form, whose state is the analogue integrators' own. A Biquad is for a filter that glides, not one swept every sample.
_Avoid_: TPT filter, ZDF filter (as the name), modulated biquad

**One-pole**:
A first-order Sweepable filter giving low-pass, high-pass and first-order allpass from one step (`OnePoleState`).
_Avoid_: One-pole biquad, RC filter

**SVF**:
The state-variable filter: a second-order Sweepable filter giving low-pass, band-pass, high-pass, notch, peak and allpass from one step, and bell and shelves as mixes of them (`SvfState`, `SvfShape`).
_Avoid_: State variable (without "filter"), multimode filter

**DC blocker**:
A One-pole high-pass at 10 Hz by default that removes a DC offset from audio, as a feedback loop needs.
_Avoid_: DC filter, DC offset filter

**Solo**:
Auditioning only the region of the spectrum a Band affects. It switches through the shared Crossfade.
_Avoid_: Listen, audition (for Bands)

## Reverb (`EarlyReflections.h`, `ReverbTank.h`)

**Early Reflections**:
The first echoes of a space, off its nearest walls, before its tail: a few distinct reflections, each at its own time and gain and on the left or the right, read from a Delay Line of the input's Mid. They play as a wet signal, at their Level.
_Avoid_: Taps (a meter's or the Analyzer's), ER

**Reflection Pattern**:
Which space's Early Reflections play: Room (strong and close together, within 40 ms), Chamber (medium and even, within 60 ms), Hall (wide and late, the first after about 17 ms, within 100 ms), or None (silence, as a plate has). A switch crossfades.
_Avoid_: Room type, preset

**Reflection Size**:
How far apart a Reflection Pattern's reflections land, from 50% to 200%: every time scales by it, the gains stay. A change crossfades.
_Avoid_: Room size (unqualified)

**Reverb tank**:
The loop at a reverb's heart: eight Delay Lines of different prime lengths, read before they are written, each read losing what the Decay asks and mixed into all eight through an orthogonal (Householder) matrix. Its lengths spread between a shortest and a longest, scaled by a Size, and each read can wobble (Modulation).
_Avoid_: FDN (in the UI), reverb (for the tank alone)

**Decay**:
A reverb's RT60 in the mid band: how long its tail takes to fall 60 dB, in seconds. Low Decay and High Decay multiply it below the low crossover (250 Hz) and above the high one (4 kHz), so the bass or the treble rings longer or shorter.
_Avoid_: Reverb time, length

**Lossless**:
A Reverb tank with no loss and no damping, every pass returning exactly what went round, so its tail holds: a reverb's Freeze (with its input faded out by the plugin) and its Infinite Decay.
_Avoid_: Hold, sustain

**Feedback stage**:
A stage run on what a Reverb tank feeds back (its two output sums, each sample), with a share from 0 to 1 of those sums replaced by what it makes: Shimmer's pitch shifter. At share 0 the tank is bit for bit as with none.

## Tempo and sync (`Transport.h`, `NoteValue.h`)

**Transport**:
The host's tempo and play head at the start of a block: tempo, beat position (in quarter notes), bar start, time signature, whether it plays and loops. Each part is empty when the host doesn't give it; a synced time uses 120 BPM when the host gives no tempo.
_Avoid_: Play head (JUCE's object the Plugin Shell reads it from), host info

**Note Value**:
A length that follows the tempo, from 1/64 to 4 bars, straight, dotted (half as long again) or triplet (two thirds as long). A bar is a bar of 4/4. A synced delay time or LFO rate is set as one.
_Avoid_: Division, sync rate

## Modulation (`Lfo.h`, `PitchShifter.h`)

**LFO**:
A low-frequency oscillator from -1 to 1 that moves a setting: a delay's read for a chorus or vibrato, a gain for a tremolo, a filter for a phaser. Its shape is sine, triangle, saw up or down, square (with smoothed edges), sample-and-hold or smooth random.
_Avoid_: Modulator (any source), oscillator (unqualified)

**Rate**:
How many cycles an LFO makes a second, in Hz, or one cycle a Note Value when synced.

**Synced**:
An LFO whose cycles are laid on the host's beat: cycle k starts at beat k times its Note Value, so it lands on the same phase at the same beat on every pass of a loop. Stopped, it runs on at its Note Value's rate.
_Avoid_: Tempo sync (unqualified), locked

**Stereo Spread**:
How far each channel's LFO phase leads the one before, in degrees of a cycle: 90 degrees is the usual chorus, 0 keeps the channels in phase.
_Avoid_: Phase offset (unqualified), width

**Retrigger**:
A free-running LFO restarting at the start of its cycle when the host's transport starts.

**Pitch Shifter**:
Shifts a wet signal by an interval from -24 to +24 semitones: two heads sweep a Delay Line at 1 less the pitch ratio, each wrapping after a window (0.06 s by default) and crossfading with the other over a raised cosine where it wraps. The heads' gains sum to 1, so it never adds gain and is safe inside a Feedback loop (a reverb's Shimmer). A new interval glides.
_Avoid_: Harmonizer, pitch shift (for the piece)

## Dynamics (`plugkit::dynamics`)

**Detection Level**:
The level of the signal a dynamics stage listens to, in dB where a full-scale sine reads 0.

**Detection Source**:
What the detector hears: Internal (the main input) or External (the Sidechain). A plugin's switch for it may read Key, as gate1's does.

**Sidechain**:
The plugin's separate audio input, used only for detection.

**Detection EQ**:
The High-pass, Low-pass and Free band that shape what the detector hears without changing the processed sound.

**High-pass** / **Low-pass**:
The Detection EQ's bands that take out what lies below (High-pass) or above (Low-pass) their Frequency, at their Slope: plain Butterworth, with no Brickwall.
_Avoid_: Low cut, high cut (for the Detection EQ), HPF, LPF

**Free band**:
The Detection EQ's third band, a Bell, Low Shelf or High Shelf with its own Frequency, Gain and Q.
_Avoid_: Mid band, peak band

**Detection Audition**:
Listening to the signal the detector hears instead of the plugin's output. It switches through the shared Crossfade. The Gate hands out the detection signal it listened to, and how far it ran ahead of the audio, so a plugin plays it with no second detection stage. A plugin's button for it reads Key Listen.
_Avoid_: Sidechain solo, Solo (for detection)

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
The most Gain Reduction a compressor will apply, in dB. The Gate's is Gate Range.
_Avoid_: Depth, max GR; Range (unqualified) for the Gate's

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
A downward expander, a hard gate at its default Gate Ratio: it closes once the Held Level falls the hysteresis under Gate Threshold and Gate Hold runs out, and opens again when the Held Level reaches Gate Threshold. Closed, it lowers the signal by its expansion curve at the Held Level, which at the hard gate is all of Gate Range.

**Gate Threshold**:
The Held Level at which the Gate opens.

**Gate Range**:
The most the Gate lowers the signal, in dB: at the hard gate it asks for exactly this much Gain Reduction while closed, and none while open.
_Avoid_: Gate depth, floor

**Gate Ratio**:
How steeply the Gate lowers the signal under Gate Threshold: at 2:1 the output falls 2 dB for each dB the input falls, so it asks for 1 dB more Gain Reduction for each dB under, up to Gate Range. ∞:1, the default, is the hard gate. Held in code as its inverse, 0 at the hard gate.
_Avoid_: Expansion ratio, Ratio (unqualified) for the Gate's

**Gate Knee**:
The width in dB, centred on Gate Threshold, across which the Gate's expansion curve bends from none to its full slope; at the hard gate, from none to all of Gate Range. 0, the default, is a hard knee.

**Gate Lookahead**:
How early the Gate hears the audio it gates, so it opens in time for a drum hit's first edge: Lookahead for the Gate, from 0 up to the Lookahead budget it was prepared with. It switches on and off; on, the budget is the Gate's latency, and off, the default, the Gate has none. Switching crossfades the audio, so it makes no click.

**Gate Mode**:
Gate, the default, or Duck. Duck turns the Gate around: it lowers the signal by exactly Gate Range while the Held Level is loud, for a bed ducked under a voice on the Sidechain. Ducking starts when the Held Level reaches Gate Threshold and stops when the Gate would close; Gate Ratio and Gate Knee do nothing in Duck, and with External and no Sidechain connected it does not duck. Switching it glides the Gain Reduction, so it makes no click.
_Avoid_: Ducking mode, and Ducker for this mode (the Ducker is its own piece, below)

**Gate Attack** / **Gate Release**:
How quickly the Gate opens once the Held Level reaches Gate Threshold, and how quickly it closes once Gate Hold has run out. In Duck, how quickly Gate Range comes in once ducking starts, and how quickly it goes once it stops.

**Gate Hold**:
How long the Gate stays open after the Held Level falls the hysteresis under Gate Threshold, before it closes.

**Held Level**:
The loudest Detection Level over a short window ending now (the level hold, 10 ms by default), so a low tone's zero crossings don't close the Gate.

**Hysteresis**:
How far under Gate Threshold the Held Level must fall before the Gate closes (6 dB by default), so a level wavering about Gate Threshold doesn't flip it.

**Ducker**:
Lowers a wet signal (a delay's repeats, a reverb's tail) while its key is loud, and lets it back up in the gaps. Unlike Gate Mode Duck, which lowers by exactly Gate Range or not at all, it ducks further the louder the key: none at or under Duck Floor, all of Duck Depth at Duck Full and over, a straight line in dB between, coming in at Duck Attack and going at Duck Release. With no key it ducks nothing.
_Avoid_: Sidechain compressor

**Duck Depth**:
The most the Ducker lowers the wet signal, in dB, with the key at Duck Full and over. At 0 the Ducker leaves the wet signal as it is, bit for bit.

**Duck Floor** / **Duck Full**:
The key's Held Level at which the Ducker starts to duck (−50 dBFS by default), and the one at which it ducks by all of Duck Depth (−20 dBFS).

**Duck Attack** / **Duck Release**:
How quickly the Ducker's ducking comes in as the key gets louder (10 ms by default), and how quickly it goes as the key gets quieter (250 ms).

**Wet Gate**:
The Gate on a wet signal (a delay's repeats), keyed by Key Source, so the repeats stop when the part that keys them stops: open while the key's Held Level is at or over Gate Threshold, closing after Gate Hold (10 ms unless the plugin sets one, as reverb1's gated sounds do) over Gate Release to silence. With Key Source Sidechain and no sidechain connected it stays open.
_Avoid_: Repeat gate, Echo gate

**Key Source**:
What a stage on a wet signal listens to: Input, the dry input before the wet path, or Sidechain, the plugin's sidechain bus, with nothing heard when none is connected. Never the wet signal or a feedback path, so the repeats can't key themselves.
_Avoid_: Detection Source, which is a dynamics stage's choice between its own audio and the Sidechain

**Two-Stage Limiter**:
limiter1's limiter: Gain, then Inflate and Clip, then two stages of Gain Reduction at the Oversampling's rate over the Lookahead, then the Limiter as a catch. The Release Stage follows the level over the Ceiling with Attack and Release; the Transient Stage takes what the Release Stage leaves, held over the Lookahead so the gain is down before a peak arrives. Audio under the Ceiling with Inflate and Clip off comes out as it went in, delayed by its latency.
_Avoid_: Maximizer, Brickwall

**Limiter Style**:
How the Two-Stage Limiter moves: Transparent, Punchy, Dynamic, Loud or Safe. Each sets the Release Stage's Attack and Release, which the user may move after, and the Transient Stage's own release, which they can't.

**Transient Link** / **Release Link**:
How far each stage of the Two-Stage Limiter acts on all channels alike: at 1 (the default) every channel takes the loudest channel's Gain Reduction, so the stereo image holds; at 0 each channel takes its own.

**Unity**:
Lowers what is heard by the loudness the limiter adds, measured K-weighted over 3 s, so Gain and the limiting can be judged at the same loudness as the input. It never raises the level.

**Delta**:
Plays what the limiter takes away instead of the output: the input after Gain, delayed, less the output. Delta and the output add up to the input.

## Delays (`DelayLine.h`, `DelayTime.h`, `FeedbackLoop.h`, `Freeze.h`, `Diffuser.h`)

**Delay Line**:
A ring of each channel's past samples, read at a delay in samples, whole or between samples. Written then read, it is a plain delay (0 passes the input through); read then written, it closes a feedback loop, whose echoes come a whole delay apart.

**Delay Tap**:
An extra Delay read between a delay's main echoes, at a fraction of Time, with its own level and pan (Tap Set, up to 8, in `TapSet.h`). A Tap Pattern (Even, Ramp, Random) sets every Delay Tap at once.
_Avoid_: Tap alone (a meter's or the Analyzer's), echo (the main delay's repeat), voice

**Delay read**:
One read of a Delay Line: whole-sample, or between samples by linear, Lagrange, Hermite or allpass interpolation. Several a sample make a multi-tap delay; each channel can read at its own delay.
_Avoid_: Tap (a meter's or the Analyzer's), voice

**Feedback loop**:
A Delay Line read before the sample is written, and the read (filtered, saturated, scaled) summed into what is written, so each echo returns a delay later at the loop's gain.

**Diffuser**:
A chain of Schroeder allpass stages, each a short Feedback loop on a Delay Line, that smears each echo into a dense wash and leaves the spectrum flat. Each channel's stages have lengths of their own, so a stereo Diffuser decorrelates left from right. A reverb diffuses its input before its tank.
_Avoid_: Smearer, allpass (for the whole chain)

**Diffusion**:
How much a Diffuser smears, 0 to 1: each stage's allpass coefficient, up to 0.75. At 0 the input passes through bit for bit.

**Delay time change**:
How a delay moves when its time is set: in Glide mode the time slides there (one smoothed glide, 0.1 s by default), bending the pitch of what is in the line like tape; in Crossfade mode the read jumps and the old read fades into the new over the switch glide (7 ms), with no bend. A change that comes during a crossfade waits for it to finish.
_Avoid_: Tape mode, jump mode

**Synced delay time**:
A delay time set as a Note Value, followed as the host's tempo changes, with the change made in the delay's Glide or Crossfade mode.
_Avoid_: Tempo delay

**Loop Stage**:
What each echo goes through on its way back into a Feedback loop, in order: a low cut and a high cut (one-pole), saturation at 1x (the soft clip with ADAA), a DC blocker and a soft limit. Each part can be off; with all off an echo passes bit for bit. The high cut can take a **Resonance**, 0 to 1: above 0 it becomes a 2-pole low-pass (the SVF) whose Q rises from 0.707 to 4, so each pass rings a little at the corner; at 0 it is the one-pole, bit for bit.

**Feedback**:
How loud each echo is against the last, as a gain: 1 is 100%, where echoes hold. Above 100% they grow until the Loop Stage's soft limit holds what feeds back at twice its ceiling, so an echo stays under the Feedback times twice the ceiling, plus the input.
_Avoid_: Regeneration, repeats

**Feedback Routing**:
Where each echo feeds back on a stereo loop: Straight (each side to itself), Cross-feed (each side to the other, so echoes alternate) or Ping-pong (Cross-feed with the input summed to mono into the left, so the first echo is on the left).
_Avoid_: Feedback mode

**Loop Channels**:
Whether a stereo loop runs on Left and Right or on Mid and Side (encoded and decoded as Stereo Placement does), so the Mid and the Side can each take a delay and a Loop Stage of their own. Ping-pong always bounces between Left and Right.

**Freeze**:
Holding what is in a Feedback loop, or a reverb's tank, as it is: no new input goes in, and what goes back round is the loop's content at 100%, through no Loop Stage, so it neither fades nor changes. On and off it fades over the glide (the input share out and the hold share in, and back). Global Bypass fades the input too and leaves a Freeze held (ADR 0005). Freeze is never saved in a Preset.
_Avoid_: Infinite hold, loop hold

## Levels and meters

**Output Level**:
What the plugin sends on, per channel: its sample peak and its RMS over 300 ms, in dBFS.

**Output Meter**:
The display of the Output Level per channel, with a Clip Light. It rises at once and falls at 20 dB/s.

**Clip Light**:
A per-channel light that comes on when the output peaks above 0 dBFS and stays on until clicked or a session is restored.

**True Peak**:
The loudest the audio reaches between its samples once a converter rebuilds it (ITU-R BS.1770), read at 8 points a sample; in dBTP.
_Avoid_: intersample peak (in the UI)

**Loudness**:
How loud audio sounds after ITU-R BS.1770: K-weighted, summed over the channels, in LUFS. Momentary loudness reads the last 400 ms, Short-term loudness the last 3 s.

**Integrated Loudness**:
The loudness of everything since the meter last started, gated at -70 LUFS and 10 LU under its own mean, so pauses don't count. What a streaming service's target names.

**Loudness Range**:
How far the loudness moves, in LU: the short-term readings from the 10th to the 95th percentile, gated (EBU Tech 3342).
_Avoid_: dynamic range, LRA in prose (LRA on a meter's label)

**Loudness Meter**:
The display of the Loudness: Short-term loudness as a bar from -36 to 0 LUFS with its number above, Momentary as a line over it, the Target as a tick. Its tooltip lists Momentary, Short-term, Integrated, Loudness Range and True Peak; a click restarts Integrated, Loudness Range and True Peak.

**Dither**:
Noise added before the audio is rounded to a word length (16 or 24 bit), so the rounding error is a steady hiss that never follows the music. The last stage before the output.

**Noise Shaping**:
How Dither's noise is spread: Flat, or Light and Strong, which lower it around 3.5 kHz, where the ear hears it most, and raise it toward Nyquist.

**Tap**:
A copy of a signal the Engine hands from the audio thread to one reader (the Analyzer, a meter) through a TapRing, never blocking.

**Analyzer**:
A display's spectrum of a tap, with smoothing, Peak Hold and Analyzer Tilt.

**Peak Hold**:
A faint line on the Analyzer that holds the highest level each frequency reached, then falls back slowly.
_Avoid_: Freeze, max hold

**Analyzer Tilt**:
A display-only slope applied to the Analyzer's spectra so that typical music looks level; it never changes the sound.
_Avoid_: Tilt (unqualified) for the Analyzer, since Tilt Shelf and Flat Tilt are Shapes

**Display Range**:
How many dB above and below 0 dB a display shows: ±6, 12 or 30 dB, picked from its chip. It zooms out by itself when a gain changes beyond it, never back in. It changes the view, never the sound.
_Avoid_: Zoom, scale

**Threshold Line**:
A line across the Level and Gain Reduction Graph at a dynamics stage's Threshold, on the graph's own dB scale, that the user drags up and down to set it. It is not drawn while Threshold is under the scale.

**Depth Line**:
A dashed floor on the same graph, Gate Range below the Threshold Line, that the user drags down to lower the signal further.

**Envelope Inset**:
A small card in a display's corner showing an envelope's timing as one shape: each timed part (a rise, a hold, a fall, such as a gate's Attack, Hold and Release) side by side, with a handle the user drags left and right to set that part's time.
_Avoid_: Timing inset (gate1's name before plugkit had it)

**Peak History Graph**:
A limiter's last 5 seconds of peaks, left channel in the top half and right in the bottom half, mirrored, 0 dBFS towards each outer edge: the output peak as an amber area, and what the limiter removed (from the output peak up to the peak before it) in red. In Delta it shows only the red.
_Avoid_: waveform, Level Graph (that is the Level and Gain Reduction Graph)

**Ceiling Line**:
A line across both halves of the Peak History Graph at the limiter's Ceiling, that the user drags to set it, outwards for louder.

## The editor

**Editor Shell**:
The base of a plugin's editor: the window, its limits and the header.

**Editor tick**:
The editor's one timer, at 60 Hz while something moves and 10 Hz when idle. Everything that follows the processor reads on it.

**Staple**:
The UI kit plugkit-ui holds: tokens, the Manrope font, icons, the LookAndFeel and the controls.

**UI Scale**:
How large the editor is drawn, per instance. It changes the view, never the sound.

**Tooltip**:
The help text a control shows while the pointer rests on it, centred below the control over its label (above it where there is no room below). It goes as soon as the pointer does (ADR 0004).
_Avoid_: Hint, help bubble

**Help strip**:
The thin strip under the footer that names the control under the pointer and says what it does, as Ableton's info view does. It replaces the hint line under a knob; a knob's control row shows only its name. It starts open, and closes to a lip that opens it again; whether it is open is the user's, kept across instances.
_Avoid_: Hint bar, info bar, status bar

**Knob Readout**:
The card showing a knob's title and value while it is hovered or dragged, placed as a Tooltip is; a double-click on it types a value.
_Avoid_: Knob tooltip, value popup

**Point handle**:
One of several points on a display, each in its own colour from the suite's palette, as eq1's Band handles. One of the three Handle types with the Range handle and the Control handle.
_Avoid_: Node, dot

**Range handle**:
The ▲▼ that drags a range up or down from a Point handle, as eq1's Dynamic Range Handle.

**Control handle**:
One setting drawn on a graph, as comp1's Threshold and Ratio on its Transfer Curve inset, drawn as a Point handle in curve-main.

**Range bar**:
A Frequency range set on a display: a line across it with the range between two pill handles, as eq1's Detection Range bar.

**Range ring**:
A range set from a knob's value, drawn in the knob's outer ring, as eq1's Dynamic Range ring around its Gain knob.

**Slide-out panel**:
The card a plugin slides out beside a control to hold its detection settings, at eq1's size and with eq1's look (eq1's dynamics section made general): the Threshold Fader at its left, and to its right up to two icon buttons, one control under them and two small knobs. The plugin chooses what it holds and attaches it. A panel can hold a whole section (delay1's Duck & Gate); then its opener is lit while the section is on, even with the panel closed.
_Avoid_: Drawer, flyout

**Threshold Fader**:
A Threshold set as a vertical fader over the level it is set against, so the user sets it against what the detector hears. It can have one more step at the top for an automatic Threshold (eq1's Auto Threshold, comp1's Follows Comp). Dragged only; a double-click sets the automatic step, or the top of the range without one.

**Footer readout**:
A setting's value as text in the editor's footer ("SAT +6.0 dB"). A click can open its popover.

## Time-effect views (`TimeEffectView.h`, `TapLane.h`, `FieldFloor.h`, `InputHistory.h`, `DuckBand.h`, `KeyMeter.h`)

**Loop-filter Response**:
A Time-effect View's picture of a filter in a feedback loop (delay1's Low Cut and Tone, reverb1's damping): its curve after one pass as a solid line and after each further pass fainter, so the user sees each repeat darken, over the wet signal's spectrum, with a handle on each cutoff dragged along Frequency.
_Avoid_: EQ curve (that is eq1's, a filter heard once)

**Time-effect View**:
The frame a delay or reverb draws its echoes or tail in, at the top of its editor: the View Switch and State Light at top left, the plugin's name for what it shows at top right, the Freeze tint, the missing-sidechain message and the Handles. The plugin paints what is inside it, such as each Style's echoes.
_Avoid_: Visualizer (that is a plugin's own class), scope

**View Switch**:
The switch at a Time-effect View's top left that picks what it shows, two or three views such as delay1's Trail and Field. Which view shows is editor state the processor saves with the session, never an undo step.
_Avoid_: Tabs, mode

**State Light**:
The dot and word beside the View Switch saying what the effect is doing: ECHOING or RINGING in the main colour, FROZEN in ice blue while Freeze holds.

**Freeze tint**:
The ice-blue wash over a Time-effect View while Freeze holds, with a caption saying the sound holds until you let go: across its top (delay1's), or at its bottom right where its top row names the sound (reverb1's).

**Handle**:
A point on a Time-effect View the user drags to set a parameter, such as the first echo for Time or the tail for Feedback. Each drag is one undo step, Shift drags finely, a double-click sets it back to its default, and a screen reader reads it as a slider.
_Avoid_: Node, grip

**Tap Lane**:
A delay's Delay Taps drawn on the Trail between two main echoes, each a thin bar in the second colour (teal) standing at its fraction of Time, as tall as its level (`TapLane.h`). Drag a tap sideways for its time and up and down for its level, or with Alt for its pan; double-click an empty spot to add one, or a tap to remove it; right-click for the Pattern menu. Each is one undo step.
_Avoid_: Tap row, multi-tap strip

**Value Pill**:
The rounded label beside a Handle showing the value it sets ("1/4 · 500 ms"), filled with the accent while the Handle is hovered or dragged.
_Avoid_: Tooltip (that follows the pointer onto a control)

**Field**:
A view of a time effect as a stereo floor in perspective: what comes later stands deeper, panned sound stands to its side, and the input sits at the front centre. A plugin places its own echoes or reflections on it by depth and pan.
_Avoid_: Room (reverb1's name for its own view), stage

**Hints**:
The small words and marks on a Time-effect View that explain it to someone new, such as the Field's "your input", its Width arrows at rest and L and R. They show while the pointer is over the view or it has keyboard focus, and fade away after (`TimeEffectView::hintAlpha`), so a view at rest shows only the sound. A lit Width arrow and its readout stay whole, because they show a setting at work.
_Avoid_: Labels (those stay), help text (that is the strip under the bottom bar)

**Input History**:
The input and key levels of the last few seconds, as a Time-effect View draws them: delay1's Trail shows its input travelling along with its echoes.
_Avoid_: Trails (a Tail under Global Bypass), waveform

**Duck band**:
The red band along the top and bottom edges of a Time-effect View showing Duck at work: as deep as Duck is set, and deeper where the key plays, held over the gaps between notes and ramping in and out as the Ducker's release does.
_Avoid_: Duck shading, sidechain band

**Key Meter**:
The meter beside a time effect's Time-effect View, labelled KEY, showing the level of the key its Gate and Ducker listen to (the input, or the Sidechain), 0 to −60 dBFS. While the Gate is on, Gate Threshold is a red line on it, dragged up and down to set it. A screen reader reads it as Key Level.
_Avoid_: Sidechain meter (the key is often the input), input meter

## Session state

**Parameter Table**:
A plugin's host parameters declared once, one row each in the order hosts list them: its ID, name, range and the travel the range moves by, default and text (`ParameterTable.h`). The host's layout is made from it. A row's ID never changes, as sessions and automation store it.
_Avoid_: Parameter list, parameter spec

**Session**:
What the Plugin Shell saves and restores beyond the parameters: undo history, A/B Compare, the Preset Library and the window.

**Preset**:
A saved, named set of every setting that affects the sound (every parameter but Global Bypass, unless the plugin says otherwise).

**Factory Preset** / **User Preset**:
A Preset bundled with the plugin, or one the user saved in Documents/<product>/Presets.

**Preset Group**:
A Factory subfolder a plugin sorts some of its Factory Presets into, such as Factory/Vocals, listed after Factory and before User, its Presets in the plugin's order.

**Preset Hint**:
One line a plugin gives a Factory Preset, shown under the browser's list while that Preset is highlighted, such as "Try: Mix, then Feedback".

**Loaded Preset**:
The Preset last loaded onto, or saved from, an A/B Compare side.

**Modified**:
An A/B Compare side whose settings differ from its Loaded Preset's.

**A/B Compare**:
Two independent sets of the settings a Preset holds, in one instance, to switch between.

**Lock Mix**:
A switch in the Preset bar, shown when the plugin has a Mix (its Dry/Wet balance), that keeps Mix where it is while a Preset loads, so a plugin at 100% wet on an aux send can browse Presets without jumping to an insert's mix. Everything else loads as saved. It is saved with the Session, off by default, and in no Preset or A/B Compare side.
_Avoid_: Mix lock, Keep Mix

**Edit**:
What the editor sets inside one gesture, undone and redone as one step.
