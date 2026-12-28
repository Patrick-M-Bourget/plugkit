# Gate1

Use Gate1 to turn down spill between drum hits, soften room tone between phrases or duck music under a voice. **Key** means the sound that triggers the effect. **Depth** sets how far the main audio can fall.

![Gate1 editor](images/gate1.png)

[Shared controls](shared.md) covers presets, A/B, undo, editing values and bypass.

## Quick start

1. Insert Gate1 on the track to clean up. Loop a passage containing the quietest wanted note, a tail and a gap.
2. Choose a starting sound from the preset browser at the top, or start with the default settings. Leave **Key** on Internal and the selector beside **Out** on Gate.
3. Start with **Depth** at −12.0 dB. Drag the Threshold line up until the gaps fall away. Back down until every wanted note opens the gate.
4. Watch the reduction meter. It should return toward zero on wanted sound. Check the ends of notes in particular.
5. Lengthen **Release** if tails disappear too abruptly. Increase Depth only as far as the mix needs.
6. Compare using the header power button. Check quieter passages before committing.

## Signal flow

The key comes from the main input or an external sidechain. Low Cut and High Cut shape the key. The louder detected channel controls a common gain change across the main channels, preserving the stereo image. The main audio passes through the lookahead delay when enabled, then gain reduction and output processing.

Hold **Key Listen** (headphones beside the Level and Detector tabs) to hear the filtered key. With the button focused, hold **Space**. Press **Escape** to cancel, then let go of Space before starting another hold. The right meter changes from OUT to [**KEY**](images/gate1-listening.png) while you listen. Release to return to the mix and restore OUT. Key Listen is temporary and is not saved with a preset. Global bypass returns the dry signal with latency compensation intact.

## Controls

In the Gallery, use [Trigger and timing](images/gate1-linked.png) to compare the threshold and timing handles with the control row below. Its levels are simulated. Use the live editor above for presets, Key and Undo.

From left to right, the row holds **Ratio**, **Attack**, **Threshold**, **Release** and **Depth**. Attack and Release sit on either side of Threshold. Turn the outer rings on Ratio for Knee, Threshold for Hysteresis and Release for Hold.

### Choosing a gate response

Choose **Style** in the footer to change how the gate opens and how long the detector remembers peaks. Your timing knobs stay where you set them. Style adds no latency. Duck keeps your selection and makes Style available again when you return to Gate.

| If you hear… | Try |
|---|---|
| A softened snare hit | **Drums** for a fast opening |
| Low notes fluttering | **Bass** for steadier detection |
| Words breaking up | **Vocal** to bridge short pauses |
| A missing pick attack | **Guitar** to let the initial pluck through |
| An abrupt opening | **Clean** for a smoother rise |

Choose **Classic** to return to the original response. For a starting point that also changes the control settings, load a preset such as **Drums – Fast Opening**.

### Timing

Start with a preset such as **Drums – Snare** or **Vocals – Expander**. Check Key, Gate/Duck and Lookahead after loading a preset. For individual changes, drag the handles in Level or use the controls below. Each time is independent and stays the same when you switch Key or change between Gate and Duck.

| Control | Gate | Duck |
|---|---|---|
| Attack | How quickly wanted audio comes through | How quickly the bed turns down |
| Hold, on the Release ring | Keeps the gate open before closing | Keeps the bed down before recovery |
| Release | How gradually the gap fades down | How gradually the bed comes back |

Enter a time in ms or s. Double-click a timing control to restore its initial value. For example, resetting Release gives 150 ms and leaves Attack and Hold alone.

### Level view and main controls

- **Threshold** sets the opening level. Drag the line or centre wheel. In Duck this is the trigger for reduction.
- **Hysteresis** on the Threshold ring separates the opening and closing points. At −40 dB with 6 dB hysteresis, the gate opens at −40 dB and begins counting Hold below −46 dB. A return above the lower boundary restarts Hold. Drag the lower guide to adjust this gap.
- **Ratio** controls how quickly sounds falling below the gate boundary are attenuated. Use a low ratio for expansion and infinity for a hard gate. Type `2.5` or `2.5:1` for the same setting, or `inf` for a hard gate. **Knee** on the outer ring smooths the transition.
- **Depth** shows the maximum cut in dB. Drag the depth guide down for deeper gaps. Type `12` or `-12 dB` to set −12.0 dB. Host automation calls this **Gate Range** and stores the amount as a positive number. Zero leaves the level unchanged.
- Use **Mode** beside Lookahead in the footer to choose **Gate** or **Duck**. Duck applies the selected Depth while triggered. Ratio and Knee are inactive in Duck and their values are retained.

### Detector and output

[Both detector filters off](images/gate1-detector-off.png)

Choose **Key** beside **In** in the footer. Internal follows this track. For External, send a second track to Gate1’s sidechain in the host. [**No bus**](images/gate1-no-bus.png) means External is selected but the host has disabled the sidechain input. Gate stays open and Duck applies no reduction. Enable the sidechain in your DAW or choose Internal. An enabled but silent send still reads **External** and can close the gate. Key Listen releases if the bus disappears or you bypass the plugin, even briefly in the host. Switching between Level and Detector also ends Key Listen. Hold the headphones again to resume listening.

Tab from the view tabs to **Key Listen**. Hold the headphones or hold **Space** to hear the filtered key. Release to return to the mix. In Detector, Tab continues through the available filter controls, then the output meter and the main controls. Inactive controls are skipped.

In the Gallery, set **Key** to External in the plugin footer. Set **Sidechain** above the editor to **Silent** and [hold Key Listen](images/gate1-sidechain.png). The right meter reads KEY and the footer still reads External. Release the headphones to see OUT again. Set Depth to −24 dB and Ratio to ∞:1. Let the GR meter settle. A silent key gives 24 dB of gain reduction in [Gate](images/gate1-silent-gate.png) and 0 dB in [Duck](images/gate1-silent-duck.png). Choose **Offbeat**. Each pulse opens Gate or turns the audio down in Duck. Choose **No bus** and GR settles at 0 dB in both modes.

Select **Detector** to see the filtered key. Drag **Low Cut** right to reject rumble and kick bleed, or **High Cut** left to reject cymbal spill. Moving a node turns on just that cut. Selecting it leaves the sound alone.

Hover for the [node card](images/gate1-detector-card.png), or focus a node and press Return or F2. Escape returns to the node. Drag its frequency or double-click to type. Use the card’s power icon to compare with the cut off. The **12, 24 and 48 dB/oct** choices above the graph set the slope for both cuts. They become available when either cut is active. Hold **Key Listen** to confirm the wanted trigger remains clear. Return to Level to check the envelope.

Open [**Lookahead**](images/gate1-lookahead.png) in the footer and use the power icon to enable it. Adjust the advance in the same panel. A little advance can rescue a missing transient. A 2 ms advance adds 10 ms of host latency. That cost stays fixed even at 0 ms while Lookahead is on. Switch it off for zero latency.

Drag **In** at the far left of the footer to trim the input by up to ±24 dB. Click it for the Input knob. On stereo tracks the outer ring balances the channels. The trim affects the dry and processed paths. Double-click a gain readout to return to 0 dB. Presets recall Mix and Auto Gain while preserving input and output levels, pan, pan mode and polarity. Global bypass restores the original input.

An external key keeps its own input level. Click **Out** to adjust Output Gain and Mix. On stereo tracks the outer ring balances left and right or, in M/S mode, mid and side. Double-click the ring to centre it. **Ø** reverses polarity. Mix blends the time-aligned dry input with the gated signal. Depth sets how far the gate closes. Mix lets some original signal through even when the gate closes fully. Key Listen takes priority over Mix. Auto Gain measures loudness and adds a correction under the manual trim. Leave it off while judging how far the gaps drop.

On a [mono track](images/gate1-mono.png), the [output tray](images/gate1-mono-output.png) keeps Gain, Mix, polarity and Auto Gain. Both pan rings and Pan Mode return with their saved settings when the track is stereo again. The sidechain can still be stereo. The louder key channel drives the gate, while Key Listen plays the average of the two channels through the single output.

## Workflows

### Keep ghost notes on a snare

Load **Drums – Snare** in the header, then raise Threshold slowly while looping the ghost notes. If the kick opens the gate, drag Low Cut to the right and hold **Key Listen** to check the result. For a snare that rattles as it decays, increase Hysteresis a little, then Hold. Reduce Depth if the room sounds unnaturally quiet.

### Tidy a voice without clipping breaths

Choose **Vocals – Expander** in the header. Start at 2:1 with 6 dB Knee and Depth between −6 and −12 dB. Lengthen Release to let quiet endings fade smoothly. Check consonants at the start of phrases and lower Threshold if they vanish. For breaths that remain distracting, increase Depth gradually.

### Duck a music bed under speech

Insert Gate1 on the music track. Send the voice to its sidechain. Load **Mix – Duck Under Voice**. Confirm Key reads External and the selector beside Out reads Duck. Try Depth at −6 dB. Hold **Key Listen** to confirm the voice arrives, then release it. Set Threshold so each phrase triggers reduction. Increase Hold to bridge short pauses and lengthen Release until music returns smoothly.

## Troubleshooting

| Symptom | Check |
|---|---|
| Chattering around quiet notes | Increase Hysteresis or Hold. Check the detector for unrelated sounds. |
| Late or missing attacks | Lower Threshold, shorten Attack or enable a little Lookahead. |
| GR stays at zero | Check bypass, Depth, Gate or Duck mode and sidechain routing. Hold Key Listen to check the trigger. |
| GR moves but the gaps sound unchanged | Open **Out** and raise Mix. GR measures the reduction before the dry signal is blended in. |
| The gate closes between syllables | Increase Hold to bridge the gaps, then lengthen Release if the fade still sounds abrupt. |
| Only the trigger is audible | Release the headphones button or Space. |

### Opening older projects

Gate1 converts saved timing settings to milliseconds when it loads older sessions and presets. If you automated the previous timing trims, Gate Source or Character in your DAW, recreate those changes with the new Attack, Hold and Release parameters. The plugin cannot rewrite automation lanes stored by your host.

## Reference

Initial settings refer to a fresh instance. Loading a preset can change them.

| Parameter | Range | Initial |
|---|---|---|
| Gate/Duck / Key | Gate or Duck / Internal or External | Gate / Internal |
| Style | Classic, Clean, Drums, Vocal, Guitar, Bass | Classic |
| Threshold / Depth | −80 to 0 dB / 0 to −90 dB | −40 / −40 dB |
| Ratio / Knee | 1.5:1 to ∞:1 / 0–24 dB | ∞:1 / 0 dB |
| Hysteresis | 0–12 dB | 6 dB |
| Attack / Hold / Release | 0.01–100 / 0–2000 / 5–4000 ms | 0.05 / 40 / 150 ms |
| Low Cut / High Cut | 20–4000 Hz / 250 Hz–20 kHz | Both off, 100 Hz / 10 kHz |
| Slope | 12, 24 or 48 dB/oct | 12 dB/oct |
| Lookahead | 0–10 ms | Off, 2 ms stored |
| Input Gain / Pan | ±24 dB / left to right | 0 dB / centre |
| Mix | 0–100% | 100% |
| Output | Silence to +36 dB | 0 dB, pan centred, Auto Gain off |
