# Reverb1

Choose a space, set how long it rings, then shape the sound around the source. **Decay** controls duration, **Size** changes the apparent dimensions, and **Distance** moves the source nearer or farther away. Adjust one at a time to hear the difference.

![Reverb1 editor](images/reverb1.png)

See [Shared controls](shared.md) for editing values, presets, comparison and bypass.

## Quick start

1. Insert Reverb1 on a vocal or instrument. Loop a phrase with a clear stop. Listen through the gap after it.
2. Click a **Space** dot around the central wheel. Try Hall for a flowing tail or Room for a more immediate sense of place.
3. Set **Mix** near 15% for an insert. On a dedicated effects return, set it to 100% and adjust the track's send. Enable **Lock Mix** in the preset bar to keep this balance while browsing presets.
4. Open **Tail**. Pull the end of the tail horizontally until it clears the next phrase. Start around 1.5 seconds for a vocal.
5. Set **Pre-delay** near 25 ms to give consonants space before the reflections arrive. Lower **Brightness** if the tail exaggerates breaths or cymbals.
6. Check the result in the full mix. Use the output readout to trim level before comparing.

## Signal flow

**Input Gain** and **Input Pan** affect both paths. The direct path reaches Mix immediately. The wet path passes through Low Cut and Pre-delay, then produces early reflections and a sustained tail. Size, Distance and Character shape this space. Brightness and frequency-dependent decay act inside the tail. Shimmer shifts some of the sound recirculating through it.

The wet sound then passes through the additional Post EQ bands, Width, Gate and Duck. Mix blends this with the direct path before the Output section. Changing Duck or Gate changes what comes out of the reverb while the sound inside can continue ringing. A sidechain controls the wet level without joining the mix.

## Controls

### The Decay wheel

- **Space dots** select Room, Chamber, Hall or Plate. Click a dot for a distinct space or drag between dots to blend neighbouring spaces. Moving between spaces preserves your other knob settings. Plate has no separate room reflection pattern.
- **Decay** sets the midrange time to fall by 60 dB. Turn the main wheel to change it. The upper endpoint reads **Infinite**. Reduce it below the endpoint to restore a fading tail.
- **Size**, the small upper-right dial, scales reflection timing and the dimensions of the reverb. A larger space can still have a short decay. Try increasing Size with Decay fixed to hear the change in spacing.

### The main strip

In the Gallery, drag the **BPM** readout at the upper right of the Space study to change host tempo for both the study and the embedded Reverb1 editor. Turn on Pre-delay Sync and choose a dotted half note. At 60 BPM the requested three seconds reach the two-second limit. Check the helper strip, then double-click the BPM readout to reset to 120 BPM and see the same note at 1.5 seconds.

| Control | What to listen for |
| --- | --- |
| Pre-delay | The gap between the dry sound and the reverb. Use the note icon for Sync. Switch Sync off to set milliseconds. If the selected note exceeds 2 seconds, the Pre-delay helper shows the limit. Try a shorter note. The selected note stays intact as the tempo changes. |
| Character | Low values sound steady. Higher values add motion and a chorus-like quality. Listen to sustained notes for pitch movement. |
| Shimmer | Sends part of the tail through a pitch shifter on each pass. Turn the outer ring for the interval. At zero amount, changing the interval has no audible effect. |
| Distance | Near brings early reflections forward. Far softens them, brings up the tail and slows its build. It does not delay the dry sound. |
| Brightness | Rolls off highs inside the reverb and makes them fade sooner. At the maximum setting the reverb is brightest. |
| Low Cut | Removes bass before it excites the space. Turn fully left for Off. |
| Width | Changes the stereo spread of the wet sound. Zero centres it, 100% preserves it and higher settings widen it. Check mono playback when widening. |
| Mix | Sets the wet share. The outer ring controls Duck independently of the dry/wet balance. |

### Editing the display

All four views edit the same sound. Switch views to inspect a different aspect without changing the preset.

| View | Gestures |
| --- | --- |
| Tail | Drag the leading edge sideways for Pre-delay. Drag the top vertically for Brightness and the end horizontally for Decay. Double-click the end to reset Decay. Drag the bend near the start right for more Character. |
| Room | Move the back corner sideways for Size and the listener up or down for Distance. Pull the outer echo ring outward to lengthen Decay. The far edge reaches Infinite. |
| Field | Move the first reflection for Pre-delay, the far edge of the haze for Decay and the side arrows for Width. Drag the swirl edge right for more Character. |
| Frequency | Inspect the input and reverb spectra. Select **Post EQ** to change tone or **Decay EQ** to change how long frequency ranges persist. |

In Tail, drag **LOWS** or **HIGHS** horizontally to lengthen or shorten that part of the tail. These handles hide when Freeze, Infinite or the active Gate changes how the tail ends. The horizontal scale adapts to duration. Check the time markings when comparing different settings.

### Post EQ and Decay EQ

**Post EQ** shows Low Cut and Brightness as the two fixed end bands. They are linked to the strip and keep their original places in the signal path. Double-click the graph to add up to four additional bands. Drag a node to position it, then use the band controls to refine frequency, gain and Q where the chosen shape supports them. These additional bands shape the wet output.

**Decay EQ** has two shelves. Move a shelf horizontally to change where it takes effect and vertically to change the duration multiplier. For example, a 2 s Decay with Low Decay at 1.5× gives a 3 s low tail. At 0.5× it gives 1 s. Brightness also shortens the highs, so High Decay at 1× can still fade faster than the midrange.

If the reverb is boomy from the first reflection, raise Low Cut or use Post EQ. If the attack sounds right and the bass lingers, shorten Low Decay instead.

### Duck & Gate

[Duck amount](images/reverb1-duck-amount.png) · [Gate off](images/reverb1-gate-off.png) · [Whole section bypassed](images/reverb1-section-off.png)

Drag **Duck** below the key selector in **Duck & Gate**, or turn the Mix ring. Both edit the same amount. Leave Mix at 100% on a return and adjust Duck without changing Width or Mix. The tab’s power switches Duck and Gate together. The power inside the card switches Gate alone.

Open **Duck & Gate** above Mix to inspect the key and set the Gate. Choose **Input** to follow the track, or route another track to the host's sidechain input and select **Sidechain**. The fader meter shows key level. A disconnected sidechain leaves the gate open and applies no ducking.

- **Gate power** enables the wet gate. With Gate off its timing and threshold controls are unavailable. Duck can still work.
- **Auto** on the threshold fader follows key level and derives timing from **Hold**. Use the ring around Release to set Hold even when the central Release knob is disabled. Use Hold Sync for a tempo-based duration.
- For manual control, drag the fader away from Auto to a threshold in dBFS. After the key falls below that threshold, Hold keeps the gate open and Release fades the wet signal down. Drag back to Auto to resume automatic behaviour.
- **Section power** on the tab bypasses both Duck and Gate while preserving settings. You can open the card to inspect its settings and still turn the Mix face. To edit the card or Duck ring again, switch the section back on above Mix. The Mix helper points you there while the section is bypassed. **Clear** in the card sets Duck to zero and switches Gate off in one undo step. Use section power to compare, Clear to start again.

### Freeze, Infinite and bypass

**Freeze** captures what is ringing and stops new sound entering the reverb. Hold the snowflake for a momentary effect, or click once to latch and again to release. The display gains an ice-blue accent. Loading a preset or restoring a session releases Freeze.

**Infinite** keeps the tail alive while allowing more sound into the space. Reverb1 reduces new excitation as the held sound builds. Use Freeze to isolate a chord and Infinite to layer several chords. To clear a sustained sound, release Freeze and turn Decay down from Infinite.

**Global bypass** restores the dry path and stops feeding the space. Existing sound can ring out over it. To hear only the dry signal immediately, release any hold and set Mix to zero before comparing.

### Input and output

Open the footer's output readout for input and output settings. Input Gain and its Pan ring change what reaches the dry and wet paths. Output Gain, Pan, Phase Invert and Auto Gain act on the result. Use Input Gain to change the level feeding the space and Output Gain to trim the final balance.

## Workflows

### Keep a vocal articulate

Try Chamber, 25–45 ms Pre-delay and 1.2–1.8 s Decay. Raise Low Cut towards 150 Hz. Bring up Duck on the Mix ring until words come through clearly and the reverb rises in the gaps. If the tail swells too much after each word, back off Duck.

### Make a gated snare

Choose Plate. Start with 1.5 s Decay. Open Duck & Gate, set Key to Input, switch Gate on and use Auto. Try an eighth-note Hold with Hold Sync. Shorten Hold if the next hit arrives before the tail closes. For a more abrupt cut, choose a manual threshold and a short Release.

### Build a wide, pitched pad

Choose Hall and raise Size. Try 4 s Decay, 10% Shimmer and +12 semitones on its ring. Increase Character gently. Play one chord and hold Freeze after the attack. Release between chord changes, or try Infinite for overlapping harmonies.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| The space seems silent | Check Mix, section bypass, Gate threshold, Duck and sidechain routing. Release Freeze if it captured silence. |
| Release is dim while Gate is on | Auto derives Release from Hold. Edit the Hold ring or move the threshold fader out of Auto. |
| Decay is long but the tail stops abruptly | Bypass Duck & Gate and listen again. Gate can close before the reverb decays naturally. |
| Pre-delay snaps to beats | Turn off the note icon for milliseconds. Very long synced values are capped at two seconds. |
| The highs still die quickly | High Decay and Brightness work together. Raise Brightness as well as High Decay. |
| The dry sound changed | Check Input Gain and Pan as well as the Output settings. Both sections affect the direct path. |

## Reference

Initial values apply to a new instance. Presets may change them.

| Parameter | Range or choices | Initial setting |
| --- | --- | --- |
| Space / Decay / Size | Four spaces with continuous blends / 0.2–20 s, top endpoint Infinite / 50–200% | Hall / 2.4 s / 100% |
| Pre-delay | 0–500 ms or 1/64 to 1/2, straight, dotted or triplet | 20 ms, Sync off, 1/16 stored |
| Character / Distance / Mix | 0–100% each | 30% / 40% / 25% |
| Shimmer / Pitch | 0–100% / −12, +7, +12, +19 or +24 semitones | 0% / +12 |
| Brightness / Low Cut | 1–20 kHz / 20 Hz–1 kHz, minimum off | 7 kHz / 80 Hz |
| Low Decay / crossover | 0.5–2× / 50 Hz–1 kHz | 1.2× / 250 Hz |
| High Decay / crossover | 0.2–1× / 1–16 kHz | 0.6× / 4 kHz |
| Additional Post EQ bands | 10 Hz–30 kHz, ±30 dB, Q 0.025–40, slope 6–96 dB/oct where applicable | None active |
| Width / Duck | 0–150% / 0–100%, up to 24 dB reduction | 100% / 0% |
| Gate / Key | Off or On / Input or Sidechain | Off / Input |
| Threshold / Hold / Release | Auto or −60 to 0 dBFS / 10–1,000 ms or synced / 10–1,000 ms | Auto on, −40 dBFS stored / 250 ms, Sync off / 60 ms stored |
| Input Gain / Pan | ±24 dB / left to right | 0 dB / centre |

Reverb1 accepts mono or stereo input and produces stereo output. It reports zero processing latency. Freeze and Infinite report an endless tail to the host. For a finite offline bounce, release Freeze and automate Decay below Infinite before the end.
