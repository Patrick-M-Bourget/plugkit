# Delay1

Build a single slap, a rhythmic stereo pattern or a sustained wash. Start with the **Time** wheel for the gap, the small **Feedback** dial on its rim for how long the pattern lasts, and **Out → Mix** for how much you hear.

![Delay1 editor](images/delay1.png)

See [Shared controls](shared.md) for preset handling, editing values, comparison and bypass.

## Quick start

1. Insert Delay1 on a vocal or guitar. Loop a short phrase with a gap at the end so you can hear each repeat.
2. Choose **Tape** with the dots on the Time wheel. On a stereo track, set **Mode** to **Single** in the footer. Click **Out** to set the blend for your routing.

    - **Insert** — start with **Mix** near 20%.
    - **Effects return** — set Mix to 100% and adjust the send level. Recheck Mix after loading a preset.

3. Turn **Sync** on beside Time. Focus the Time wheel, press Return, type `1/8d` and press Return again. With Feel and Spread at zero, this dotted eighth lands at 375 ms at 120 BPM or 500 ms at 90 BPM. Check the duration in the Time helper or on the first echo in Trail.
4. Start with Feedback around 30%. At zero you still hear the first echo and any enabled taps. Raise it until the repeats fill the gap, then ease it back if they obscure the next phrase.
5. In **Trail**, pull the first echo sideways to try a different rhythm. Reduce **Tone** to move the repeats behind the original.

## Signal flow

The dry signal takes a direct path to Mix. The wet path reads the delay line, sends a share of the echo back through the loop, and mixes the audible repeats with any extra taps. **Width**, **Gate** and **Duck** act on the wet sound before Mix. The Output section processes the combined result. A sidechain controls the wet level without entering the audio mix.

The loop matters. A low cut or darker tone progressively thins or darkens successive repeats. Duck can quiet an entire pattern without shortening the feedback loop, so the echoes can come back up between words.

## Controls

The seven controls run from Pitch, Diffuse and Feel through the Time wheel to Tone, Drive and **Width / Duck**. Turn the face for stereo width or its ring for ducking. On a mono track the last knob controls Duck directly.

### Time, Feedback and the wheel

- **Time** sets the main delay. With Sync on, choose a straight, dotted or triplet note at the host tempo. With Sync off, enter a time such as `120 ms` or `0.4 s`. The two modes keep separate settings. Hover over Time or focus it with Tab to see the selected note’s duration at the current tempo, before Feel and Spread. In Dual, the helper follows the selected channel. If the note exceeds 8 seconds, the helper shows its requested duration and the 8-second limit. Choose a shorter note or turn off Sync.
- **Tap tempo**, at the lower left of the wheel, sets the interval from repeated clicks. With Sync on, it picks the closest available note. Pause for more than two seconds to start a new count. Tapping also updates the other side in Dual.
- **Feedback**, the upper-right satellite, controls recirculation. At zero you still hear the first echo. Near 100% the tail can be very long. Above 100% the repeats can grow. Strong Resonance can sustain an echo even below 100%. Reduce monitoring level before trying extreme values.
- Use the **Style dots** on the Time wheel or focus them and use the arrow keys to choose Clean, Tape, Analog or Lo-Fi. Style changes saturation and how Wow moves. Switch styles to compare them with the same Low Cut and Tone settings. Loading a factory preset recalls its own filters.
- **Time Change** sets what you hear when the time moves. Glide bends pitch. Jump crossfades to the new rhythm. **Auto** (By Style in the host) uses Glide for Tape and Analog, Jump for Clean and Lo-Fi.

In the Gallery’s **Stereo** mode, the [Visualizer study](images/delay1-linked.png) shares edits with the live editor. Use the live footer to choose routing. Select **2 bars dotted** with Sync on. Drag the **BPM** readout in the Visualizer study to 60. The [Time helper](images/delay1-tempo60.png) shows that the note lasts 12 seconds and the delay plays at 8 seconds. Double-click the tempo to return to 120 BPM. The same note now plays at 6 seconds.

### Stereo and the Time ring

On a stereo track, open **Mode** beside **Time Change** in the footer. The menu shows the current routing. In Ping-Pong, **Start** appears immediately to its left. **Key** stays beside Input at the left.

| Stereo setting | What plays | What to adjust |
| --- | --- | --- |
| Single | Both sides use the left time. | Turn the outer ring for Spread. It adds time to the left and subtracts the same amount from the right. |
| Dual | Each side repeats at its own interval. | [Select Left or Right](images/delay1-dual-right.png) to edit that side with Time or the first echo in Trail and Field. Hover or focus the handle to check **L** or **R**. The Spread ring is disabled. |
| Ping-Pong | The input is summed to mono and the first repeat goes to the Start side. | Pick **Start** in the footer. The Time ring becomes Cross. At 100% each repeat crosses sides. Lower values keep some energy on its original side. |

On a [**mono track**](images/delay1-mono.png), Time and Tap tempo set the single audible interval, stored as Left. [Field](images/delay1-mono-field.png) shows the repeats down the centre. Drag the first repeat to change the delay or the tail to change Feedback. Turn **Duck** on the far right to make space for the key.

Stereo routing, Start, the channel switch, the Time ring, Pitch Mirror and Width disappear on mono tracks. Returning to stereo brings back your routing, right interval and stereo settings. To hear alternating repeats, insert Delay1 on a stereo track or stereo return.

**Feel** offsets the timing in milliseconds. Negative values play early and positive values play late. **Width**, at the far right, adjusts the stereo image of the wet signal. At zero the repeats meet in the centre. Check stereo effects on a stereo output.

### Colour and pitch

| Control | What you hear |
| --- | --- |
| Tone and Low Cut | The Tone face rolls off highs. Its outer ring cuts lows. The highlighted band shows what passes through the loop. |
| Resonance | In **Frequency**, drag the Tone node up or down. Resonance emphasises the Tone cutoff on every pass. It does nothing with Tone off. Strong resonance can sustain a pitched whistle even below 100% Feedback. |
| Drive | Adds saturation to the style's own colour. |
| Wow | Turn the ring around Drive. Wow varies delay time slightly, bending pitch like a moving tape transport. |
| Diffuse | Smears the repeats on each pass. Turn it down for crisp rhythmic detail. |
| Pitch | Shifts repeats in whole semitones. At zero the shifter is inactive. **In Loop** shifts each successive pass again. Turn it off for a single shift on the audible echoes. **Mirror** reverses the shift on the right channel. |

### Working in the display

Hover over a handle in Trail or Field, or press Tab to reach it. The arrow in the dark card shows which way to drag. In Dual, **L** or **R** identifies the channel you’re editing. With Sync on, [Time shows the note and its duration](images/delay1-trail-time.png).

- **Trail** shows the rhythm. Drag the first echo horizontally for Time or vertically for Feedback, or move diagonally to change both. While you hold the first echo, [one card shows both values](images/delay1-trail-pair.png) when a feedback handle is present. A straight vertical drag preserves the selected note even at the 8-second limit. Drag the tail up or down for Feedback. Double-click the tail to reset Feedback.
- **Field** shows stereo position and time. Move the first echo farther away for a longer delay. Drag the farthest echo to change Feedback and, on stereo tracks, the edge arrows for Width. Pull either arrow outwards to widen the repeats. [Width follows the arrow you use](images/delay1-field-width.png).
- **Frequency** shows how the filters shape four successive passes. Drag [Low Cut](images/delay1-lowcut-card.png) or [Tone](images/delay1-tone-card.png) sideways to set the cutoff. Drag Tone vertically to adjust Resonance in percent. Pause over either node and move onto its card to make a fine adjustment. Drag a value or double-click it to type. Both filters have a fixed slope. Tab to a node and press **Enter** or **F2** to reach its card. Press **Escape** to return to the node.

**Edit taps** beside Freeze switches on a lane in Trail. These are extra echoes placed at fractions of the left delay time, even when you edit Right in Dual. They follow timing changes and repeat with the pattern without adding energy back into the loop. Double-click an empty position to add a tap or a tap to remove it. Drag sideways for timing, up or down for level, and Option-drag on Mac or Alt-drag on Windows for pan. Right-click for Even, Ramp or Random. **Tap tempo** sets the interval. **Edit taps** changes the pattern.

### Make room for the source

Raise **Duck** with the outer ring of **Width** on stereo tracks or the Duck knob on mono tracks. When the key plays, the echoes recede. Listen for the sound coming back between phrases. On the stereo ring the dot marks the amount you set and the brighter arc shows the current reduction. At 100%, a strong key can reduce the wet level by 24 dB. Double-click Duck for zero. Duck works even with Gate off.

Choose **Key** beside **In** in the footer. **Internal** follows this track. For **External**, first route another track to the sidechain in your DAW. Both Duck and Gate follow that signal. [**No bus**](images/delay1-no-bus.png) means External is selected but the host has disabled the sidechain input. Duck applies no reduction and Gate stays open. Key Listen releases and the headphones dim until a key is available. Enable the sidechain in your DAW or choose Internal. An enabled but silent send still reads **External** and can close the gate.

Hold the **Key Listen** headphones beside Freeze to hear what drives Duck and Gate. With the headphones focused, hold Space. Escape ends the audition early. Release Space before listening again. The right meter changes from **OUT** to **KEY** while you listen. If it reads KEY but stays empty, check the send level and routing in your DAW. Release Space or move focus with Tab to hear the mix again and restore **OUT**. The effect keeps running while you listen. Loading a preset or restoring a session ends Key Listen and Freeze, even during a hold. Release and press again to start a new hold.

In the Gallery, choose **External** in the plugin footer. Set the Gallery’s **Sidechain** to **Offbeat** and hold Key Listen to see the pulses on **KEY**. Compare **Silent** (connected, no signal) with **No bus** (headphones unavailable). Choose **Internal** to use the track again.

[Key Listen](images/delay1-key-listen.png) · [Duck on the Width ring](images/delay1-duck-amount.png) · [Gate off](images/delay1-gate-off.png)

### Shape the end of the sound

Open **Gate** above the last knob and click the power icon. Watch the key level behind the threshold fader. The gate passes the wet sound while the key is strong and closes when it falls below the threshold. Gate power leaves Duck, Width and Mix unchanged.

- **Manual**. With **A** off, drag the fader to set Threshold. The outer ring of **Release** sets Hold, the time the gate stays open before the fade. The face sets how quickly it fades. Use the note icon to switch Hold between milliseconds and beats. Each remembers its last setting. With the ring focused, press F2 and enter `250 ms` in free time or `1/8` in Sync.
- **Auto**. Click **A** to follow the key automatically. Hold sets the duration and determines the release time. Threshold and the Release face dim. The Hold ring and note icon remain active. Turn off A to return to your saved manual settings.

For a quarter-note delay, try a dotted quarter-note Hold to let the first repeat through after a short phrase. At 120 BPM this keeps the gate open for 750 ms. Synced Hold stays within 10–1,000 ms. If the end sounds abrupt, switch off Auto and lengthen Release. Older sessions start in Manual with a 10 ms Hold.

[Manual threshold](images/delay1-slide-on.png) · [Automatic timing](images/delay1-slide-auto.png)

### Freeze and bypass

Use **Freeze** while an echo is audible to hold the loop and stop new input entering it. Click the snowflake or focus it and tap Space to latch. Click or tap again to release. The helper distinguishes a temporary hold from a latch and tells you how to release it. For a temporary freeze, hold the button or Space for at least 300 ms and release. Closing the plugin window ends a hold but leaves a latch active. [The graph reads **FROZEN**](images/delay1-freeze.png). Loading a preset or restoring a session clears Freeze. Global bypass brings back the full dry signal and stops feeding new sound into the loop. Existing repeats continue, including a frozen loop. Release Freeze and lower Feedback if you need the sound to die away.

### Output

Open **In** at the left of the footer for Input Gain (±24 dB) and its Pan ring. They affect both paths and the internal key. An external sidechain keeps its own level. Open **Out** for Output Gain, Pan, Pan Mode, Phase Invert, Auto Gain and Mix. Output Gain trims the combined sound. On an insert, use Mix when you want to change the echoes alone relative to the dry signal. On a return, keep Mix fully wet and use the return fader for the combined echo level.

Drag either footer readout vertically to trim gain. Double-click to reset to 0 dB. In each tray, drag the outer ring to pan and double-click it to centre. Output Pan balances left and right or mid and side. Pan is unavailable in mono. Use **Out** to change Mix. Turning Width or Duck leaves the blend unchanged.

Presets recall Mix and Auto Gain. Input and Output gains, both pans, Pan Mode and Phase Invert stay as you set them.

## Workflows

### A clear vocal throw

Use Single and a synced quarter note. Set Mix to 100% on a return. Send the final word of a phrase to Delay1. Raise Duck if the repeat competes with the next line. If the send stops before the next line, route the uninterrupted lead vocal to the sidechain and use it as the key.

### A compact slap

Pick Clean, disable Sync, set Time near 95 ms and Feedback to zero. Disable Taps. Start at 12% Mix on an insert. On stereo tracks, add a few milliseconds of Spread for width, then check the result summed to mono.

### An alternating shimmer

Use a stereo track. Choose Ping-Pong, Start Left and Cross 100%. Set a dotted eighth and turn off Taps. Start at zero Feedback to hear the first echo on the left. Raise Feedback to 25% and listen for the second echo on the right. Switch Start to Right to reverse the pattern. Try Pitch at +7 semitones with In Loop on. Turn Mirror on for opposite shifts. Reduce Resonance and Feedback if individual notes build up.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Time snaps back to a note | Switch Sync off before entering milliseconds. For tiny beat offsets use Feel. |
| Both repeats changed after tapping | On stereo tracks, Tap writes both channels. Select Dual and edit each side with Time. |
| Extra hits with Feedback at zero | Turn Taps off. The first main echo and enabled taps play even without feedback. |
| Repeats never stop | Release Freeze. Reduce Feedback and Resonance together. Bypass lets existing tails play. |
| Echoes disappear under the source | Set Duck to zero and turn off Gate, then check the selected key and Mix. |
| The pitch bends when I change Time | Choose Jump in Time Change to crossfade between delay times in every Style. |

## Reference

These are initial settings for a new instance. Presets may change them.

| Parameter | Range or choices | Initial setting |
| --- | --- | --- |
| Style / Mode / Time Change | Four styles / three routings / three transitions | Tape / Single / Auto |
| Time per side | 1–4,000 ms or 1/64 to 2 bars with straight, dotted and triplet variants | Sync on, dotted eighth, 375 ms stored |
| Feedback / Mix | 0–200% / 0–100% | 40% / 30% |
| Feel / Spread | −20 to +20 ms / 0–25 ms | 0 / 0 ms |
| Cross / Start / Width | 0–100% / Left or Right / 0–100% | 100% / Left / 100% |
| Low Cut / Tone | 20 Hz–2 kHz, minimum off / 1–20 kHz, maximum off | 80 Hz / 6 kHz |
| Resonance / Wow / Diffuse | 0–100% each | All zero |
| Drive / Pitch | 0–24 dB / −12 to +12 semitones | 0 dB / 0 semitones, In Loop on, Mirror off |
| Taps | Up to eight | Off, four evenly spaced |
| Duck / Key | 0–100%, up to 24 dB of reduction / Internal or External | 0% / Internal |
| Gate Hold / Sync / Auto | 10–1,000 ms or a note length / off or on / off or on | 10 ms, eighth note / off / off |
| Gate Threshold / Release | −60 to 0 dBFS / 10–1,000 ms | Gate off, −40 dBFS / 150 ms |

Delay1 reports zero processing latency. A synced delay is capped at eight seconds. The host receives a tail estimate of up to 30 seconds, including under Freeze. A held or self-sustaining sound may continue beyond that estimate. Check the end of an offline bounce.
