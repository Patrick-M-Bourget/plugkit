# Reverb1

Choose a space, set how long it rings, then shape the sound around the source. **Decay** controls duration, **Size** changes the apparent dimensions, and **Distance** moves the source nearer or farther away. Adjust one at a time to hear the difference.

![Reverb1 editor](images/reverb1.png)

See [Shared controls](shared.md) for editing values, presets, comparison and bypass.

## Quick start

1. Insert Reverb1 on a vocal or instrument. Loop a phrase with a clear stop. Listen through the gap after it.
2. Click a **Space** dot around the central wheel. Try Hall for a flowing tail or Room for a more immediate sense of place.
3. Click **Out** in the footer. Set **Mix** near 15% for an insert. On a dedicated effects return, set it to 100% and adjust the track's send. Recheck Mix after loading a preset.
4. Open **Tail**. Pull the end of the tail horizontally until it clears the next phrase. Start around 1.5 seconds for a vocal.
5. Set **Pre-delay** near 25 ms to give consonants space before the reflections arrive. Turn the centre of **Tone** down if the tail exaggerates breaths or cymbals.
6. Check the result in the full mix. Use the output readout to trim level before comparing.

## Signal flow

**Input Gain** and **Input Pan** affect both paths. The direct path reaches Mix immediately. The wet path passes through Low Cut and Pre-delay, then produces early reflections and a sustained tail. Size, Distance and Character shape this space. Brightness and frequency-dependent decay act inside the tail. Shimmer shifts some of the sound recirculating through it.

The wet sound then passes through the extra EQ bands after the tank, Width, Gate and Duck. Mix blends this with the direct path before the Output section. Changing Duck or Gate changes what comes out of the reverb while the sound inside can continue ringing. A sidechain controls the wet level without joining the mix.

## Controls

### The Decay wheel

- **Space dots** select Room, Chamber, Hall or Plate. Click a dot or focus the dots and use the arrow keys to choose a space. Drag between dots to blend neighbouring spaces. [Hall 60% Plate](images/reverb1-space-blend.png) means the sound is 60% of the way from Hall to Plate. Undo restores the previous space or blend in one step. Decay, Size and the other knobs keep their settings. Plate has no separate room reflection pattern.
- **Decay** sets the midrange time to fall by 60 dB. Turn the main wheel to change it. The upper endpoint reads **Infinite**. Reduce it below the endpoint to restore a fading tail.
- **Size**, the small upper-right dial, scales reflection timing and the dimensions of the reverb. A larger space can still have a short decay. Try increasing Size with Decay fixed to hear the change in spacing.

### The main strip

To the left of Decay you’ll find Pre-delay, Shimmer and Distance. On the right, Tone sets the frequency balance, followed by Character and Width.

In the Gallery’s **Stereo** mode, drag the **BPM** readout at the upper right of the [Space study](images/reverb1-linked.png) to change host tempo for both the study and the embedded Reverb1 editor. Turn on Pre-delay Sync and choose a dotted half note. At 60 BPM the [Pre-delay helper](images/reverb1-tempo60.png) shows that the note lasts 3 seconds and the reverb starts after 2 seconds. Double-click the BPM readout to reset to 120 BPM and see the same note at 1.5 seconds.

| Control | What to listen for |
| --- | --- |
| Pre-delay | The gap between the dry sound and the reverb. Use the note icon for Sync. With Sync on, hover over Pre-delay or focus it with Tab to see the note’s duration at the current tempo. Switch Sync off to set milliseconds. If the selected note exceeds 2 seconds, the helper shows its requested duration and the 2-second limit. Try a shorter note. The selected note stays intact as the tempo changes. |
| Shimmer | Sends part of the tail through a pitch shifter on each pass. Turn the outer ring for the interval. At zero amount, changing the interval has no audible effect. |
| Distance | Near brings early reflections forward. Far softens them, brings up the tail and slows its build. It does not delay the dry sound. |
| Tone · Brightness | Turn the centre to soften or brighten the tail. Lower settings make the highs fade sooner. |
| Tone · Low Cut | Drag the outer ring right to remove more bass before it enters the reverb. The arc starts at Off on the left and rises clockwise to 1 kHz. |
| Character | Low values sound steady. Higher values add motion and a chorus-like quality. Listen to sustained notes for pitch movement. |
| Width | Changes the stereo spread of the wet sound. Zero centres it, 100% preserves it and higher settings widen it. Check mono playback when widening. |
| Width / Duck | Turn the ring to lower the tail under the key. Use **Out → Mix** to set the wet share. |

To clear up a muddy vocal, start with the **Low Cut** ring around 150 Hz. If the tail still sounds sharp, lower **Brightness** on the face. Each has its own value, reset and automation. Double-click the readout to type a frequency. The ring also accepts **Off**.

[Brightness on the face](images/reverb1-tone-brightness.png) · [Low Cut on the outer ring](images/reverb1-tone-low-cut.png)

### Editing the display

All four views edit the same sound. Switch views without changing the preset. In Tail, Room and Field, move the pointer over the display to reveal the names. Hover over a node or Tab to it to see its value and drag direction in a dark card. In Field, Width follows the arrow you use. The other names fade while you drag.

| View | Gestures |
| --- | --- |
| Tail | Move the filled dots sideways to change timing or Character. Drag the hollow ring up or down for Brightness. |
| Room | Drag the upper right corner sideways for Size, including on Plate. Pull the listener ring down for more Distance or up to move closer. Drag the dot on the outer echo ring right for a longer Decay. The far edge reaches Infinite. Freeze hides this dot. |
| Field | Drag the first reflection up for more Pre-delay. Pull the far ring up for a longer Decay. Move the swirl dot right for more Character. Drag either side arrow outward to widen the reverb. The value appears beside the arrow you use. |
| Frequency | Inspect the input and reverb spectra. Select **Tone & EQ** to change tone or **Decay EQ** to change how long frequency ranges persist. |

[Room controls](images/reverb1-room-names.png) · [Distance](images/reverb1-room-distance.png) · [Field controls](images/reverb1-field-names.png) · [Width](images/reverb1-field-width.png)

### Shaping the tail

The time scale holds steady while you drag. Check the time markings after you let go because the display adapts to the new duration.

![Tail with all six controls labelled](images/reverb1-tail-names.png)

| Control | What to listen for |
| --- | --- |
| Pre-delay | Pull the first dot right to leave more space before the reverb starts. With Sync on, it steps through note values. |
| Character | Drag the bend right for a softer swell or left for a more immediate start. |
| Brightness | Pull the ring down to soften the highs and make them fade sooner. Lift it for a brighter tail. Your host may call this parameter Tone. |
| Decay | Drag the end right to sustain the sound longer. Double-click to reset Decay. |
| Low Decay and High Decay | Drag either lower dot right to stretch that band or left to shorten it. The readout shows a multiplier of Decay. |

With **Gate** on, the dashed line marks the cut. The Character dot and Brightness ring stay separate even on short tails. Gate hides the Decay dot when it cuts the tail short. The two band controls hide during Gate, Freeze and Infinite.

[See Brightness on a gated tail](images/reverb1-tail-gated.png)

### Shape the tone or the decay

Use the switch at the top right of Frequency to choose which layer to edit. Both layers keep processing when you switch. Pause over a node and move onto its card. Drag a value to adjust it or double-click to type. The same card follows the node as you drag it. Tab to a node and press **Enter** or **F2** to reach its card. Press **Escape** to return to the node.

[**Tone & EQ**](images/reverb1-post-card.png) shows Low Cut and Brightness as the two fixed end bands. The low band follows the Tone ring and the high band follows the face. Edits work in both directions. The filters keep their original places in the signal path. Double-click the graph to add up to four additional bands. Drag a node to position it. Its card offers frequency and, depending on the filter shape, gain, Q and slope in dB/oct. The two fixed nodes offer frequency alone. These additional bands shape the wet output.

[**Decay EQ**](images/reverb1-decay-card.png) has two shelves. Move a shelf sideways to set the crossover or vertically to change its decay multiplier. The card shows both settings and estimates the band’s decay time. For example, with the main Decay at 2 s, **1.50× ≈ 3.00 s** means a nominal three-second decay. Type the multiplier to edit it. Brightness, crossover blending and Gate can shorten what you hear. The card shows **Frozen** or **Infinite** in place of the estimate while the tail is held. Your multiplier still applies when finite decay resumes.

If the reverb is boomy from the first reflection, raise Low Cut or use Tone & EQ. If the attack sounds right and the bass lingers, shorten Low Decay instead.

### Make room for the source

Turn the outer ring of **Width** to raise **Duck**. When the key plays, the reverb recedes. Listen for the sound coming back between phrases. The dot marks the amount you set and the brighter arc shows the current reduction. At 100%, a strong key can reduce the wet level by 24 dB. Double-click the ring for zero. Duck works even with Gate off.

Click **Key** or its value beside **In** in the footer. **Internal** follows this track. For **External**, first route another track to the sidechain in your DAW. Both Duck and Gate follow that signal. [**No bus**](images/reverb1-no-bus.png) means External is selected but the host has disabled the sidechain input. Duck applies no reduction and Gate stays open. Key Listen releases and the headphones dim until a key is available. Enable the sidechain in your DAW or choose Internal. An enabled but silent send still reads **External** and can close the gate.

Hold the **Key Listen** headphones beside Freeze to hear what drives Duck and Gate. With the headphones focused, hold Space. Escape ends the audition early. Release Space before listening again. The right meter changes from **OUT** to **KEY** while you listen. If it reads KEY but stays empty, check the send level and routing in your DAW. Release Space or move focus with Tab to hear the mix again and restore **OUT**. The effect keeps running while you listen. Loading a preset or restoring a session ends Key Listen and Freeze, even during a hold. Release and press again to start a new hold.

In the Gallery, choose **External** in the plugin footer. Set the Gallery’s **Sidechain** to **Offbeat** and hold Key Listen to see the pulses on **KEY**. Compare **Silent** (connected, no signal) with **No bus** (headphones unavailable). Choose **Internal** to use the track again.

[Key Listen](images/reverb1-key-listen.png) · [Duck on the Width ring](images/reverb1-duck-amount.png) · [Gate off](images/reverb1-gate-off.png)

### Shape the end of the sound

Open **Gate** above Width and click the power icon. Watch the key level behind the threshold fader. The gate passes the wet sound while the key is strong and closes when it falls below the threshold. Gate power leaves Duck, Width and Mix unchanged.

- **Manual**. With **A** off, drag the fader to set Threshold. The outer ring of **Release** sets Hold, the time the gate stays open before the fade. The face sets how quickly it fades. Use the note icon to switch Hold between milliseconds and beats. Each remembers its last setting. With the ring focused, press F2 and enter `250 ms` in free time or `1/8` in Sync.
- **Auto**. Click **A** to follow the key automatically. Hold sets the duration and determines the release time. Threshold and the Release face dim. The Hold ring and note icon remain active. Turn off A to return to your saved manual settings.
- **Older sessions**. If the drawer says **Restore**, the saved Duck and Gate section is bypassed. Click power once to restore both saved settings. If the host automates this bypass it can switch them off again.

[Manual threshold](images/reverb1-slide-on.png) · [Automatic timing](images/reverb1-slide-auto.png) · [Restore older settings](images/reverb1-section-off.png)

### Freeze, Infinite and bypass

**Freeze** captures what is ringing and stops new sound entering the reverb. Click the snowflake or focus it and tap Space to latch. Click or tap again to release. The helper distinguishes a temporary hold from a latch and tells you how to release it. For a temporary freeze, hold the button or Space for at least 300 ms and release. Closing the plugin window ends a hold but leaves a latch active. [The graph reads **FROZEN**](images/reverb1-freeze.png) and gains an ice-blue accent. Loading a preset or restoring a session releases Freeze.

[Infinite](images/reverb1-infinite.png) keeps the tail alive while allowing more sound into the space. Reverb1 reduces new excitation as the held sound builds.

To compare the two on a dedicated return, set **Out → Mix** to 100%. Focus Decay, press Return, type `Infinite` and press Return again. Play a chord, let it ring, then [latch Freeze](images/reverb1-infinite-frozen.png). The next chord stays out of the reverb. Release Freeze and play again to layer another chord. Decay still reads Infinite. To let the sound fade, release Freeze and turn Decay down or type a shorter time such as `2.4 s`.

**Global bypass** restores the dry path and stops feeding the space. Existing sound can ring out over it. To hear only the dry signal immediately, release any hold and set Mix to zero before comparing.

### Input and output

Open **In** at the left of the footer for Input Gain and its Pan ring. Both affect the dry and wet paths. Open **Out** for Output Gain, Pan, Pan Mode, Phase Invert, Auto Gain and Mix. Use Input Gain to change the level feeding the space and Output Gain to trim the final balance.

Drag either footer readout vertically to trim gain. Double-click to reset to 0 dB. In each tray, drag the outer ring to pan and double-click it to centre. Output Pan balances left and right or mid and side. Use **Out** to change Mix. Turning Width or Duck leaves the blend unchanged.

On a [mono track](images/reverb1-mono-input.png), Reverb1 sends the input to both sides before applying Input Pan. Both pan rings and Width stay active. If a centred vocal sounds off to one side, check both rings. With a ring focused, press **Home** to centre it.

Presets recall Mix and Auto Gain. Input and Output gains, both pans, Pan Mode and Phase Invert stay as you set them.

## Workflows

### Keep a vocal articulate

Try Chamber, 25–45 ms Pre-delay and 1.2–1.8 s Decay. Raise Low Cut towards 150 Hz. Bring up Duck on the Width ring until words come through clearly and the reverb rises in the gaps. If the tail swells too much after each word, back off Duck.

### Make a gated snare

Choose Plate. Start with 1.5 s Decay. Set Key to Internal in the footer. Open Gate above Width, switch it on and select A. Try an eighth-note Hold with Hold Sync. Shorten Hold if the next hit arrives before the tail closes. For a more abrupt cut, choose a manual threshold and a short Release.

### Build a wide, pitched pad

Choose Hall and raise Size. Try 4 s Decay, 10% Shimmer and +12 semitones on its ring. Increase Character gently. Play one chord and hold Freeze after the attack. Release between chord changes, or try Infinite for overlapping harmonies.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| The space seems silent | Check Out → Mix, Gate threshold, Duck and sidechain routing. Release Freeze if it captured silence. |
| Release is dim while Gate is on | Auto derives Release from Hold. Edit the Hold ring or switch A off. |
| Decay is long but the tail stops abruptly | Switch off Gate and listen again. Gate can close before the reverb decays naturally. |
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
| Extra bands in Tone & EQ | 10 Hz–30 kHz, ±30 dB, Q 0.025–40, slope 6–96 dB/oct where applicable | None active |
| Width / Duck | 0–150% / 0–100%, up to 24 dB reduction | 100% / 0% |
| Gate / Key | Off or On / Internal or External | Off / Internal |
| Threshold / Hold / Release | Auto or −60 to 0 dBFS / 10–1,000 ms or synced / 10–1,000 ms | Auto on, −40 dBFS stored / 250 ms, Sync off / 60 ms stored |
| Input Gain / Pan | ±24 dB / left to right | 0 dB / centre |

Reverb1 accepts mono or stereo input and produces stereo output. It reports zero processing latency. Freeze and Infinite report an endless tail to the host. For a finite offline bounce, release Freeze and automate Decay below Infinite before the end.
