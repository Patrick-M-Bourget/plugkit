# EQ1

Use EQ1 to shape tone, remove a resonance or make space for another track when it plays. Start on the graph. Select a band to open its panel, then reach for the outer ring only when you want the correction to follow the signal.

![EQ1 editor](images/eq1.png)

See [Shared controls](shared.md) for presets, undo, A/B, global bypass and scaling.

## Quick start

1. Loop a passage that contains the problem. Double-click in the graph just below the centre line to create a small cut.
2. Drag the node left or right to find the frequency. Drag vertically to set gain. Scroll over the node to narrow or widen the band with Q. In a scrolling Gallery page, hold Shift while you scroll.
3. Hold **Solo** on the band panel to hear the region you picked. Release it to judge the whole sound.
4. Click the band's power icon to compare with that band bypassed. Leave it enabled if the correction helps.
5. If the cut helps only on loud notes, return Gain to 0 dB and pull the outer ring of Gain down to about −3 dB. The band can now cut up to 3 dB when triggered.
6. Match the listening level with Output, then compare using the header power button.

## Signal flow

Up to 24 bands process the input. Each band affects the selected stereo placement. A dynamic band uses the main input or external sidechain to decide how much gain to apply. The key signal controls the band without being mixed into the output.

**Gain Scale** multiplies band gain and dynamic range in dB. **Auto Gain** estimates a correction from the EQ settings. Output gain, pan and polarity follow. Global bypass crossfades to the original input, including bypassing the output adjustments.

## Controls

### Graph and band editing

- **Solo and sweep.** [Hold a band node](images/eq1-solo.png) still for about a third of a second until Solo lights up. Drag horizontally to hear the isolated region move and release to return to the mix. The band stays at the new frequency. Drag immediately to move it without Solo.
- **Add and select.** A faint preview shows where a new Bell would go. Double-click to add it, or drag from a spectrum peak to grab that peak. Click a handle or its filled curve to select a band. Click empty space to deselect.
- **Edit precisely.** Hover over a node, or focus it and press Return or F2 to open its card. Tab between values. Press Return or F2 on a value to type. Drag a value, or double-click the value, type and press Return. Escape cancels. The card edits that band alone.
- **Edit together.** Drag a rectangle from empty space to select several nodes. Shift-click to change the selection. Drag the selection together or nudge it with arrow keys. The wheel over a node adjusts its Q. Away from a node it adjusts the selected bands.
- **Organize.** Right-click a node or focus it with Tab and press Shift+F10 for actions on the selection, including bypass, copy, cut, paste and split. Use Command+A on Mac or Ctrl+A on Windows to select all bands while the graph has focus. Delete removes the selection.
- **Pick one of two overlapping nodes.** Click the stack, then use the panel’s Previous Band and Next Band arrows. They step through bands in frequency order, using band number to break ties. Hover over the stack to open the selected band’s card.
- **Split.** In stereo, split a Stereo band into separate Left and Right bands. Drag one node away from the other to hear the difference. Each split requires a free slot. If space is limited, the lowest frequencies go first.

### Band power

[Band bypassed](images/eq1-band-off.png)

Switch a band off with the power icon at the left of its panel to compare the result. Its settings stay stored. You can still select the node, navigate, copy or delete it, and turn it back on from the panel, hover card or node menu. Dragging, nudging and scrolling skip bypassed bands. Select active bands alone to use group processing commands.

**Dynamics Bypass** returns the band to its static gain and keeps the detector settings. Switching it on mid-drag stops the ring at its last setting and clears its highlight. You can still edit static Gain on the face. The ring, graph range handle and detector controls resume when you restore dynamics. Global bypass in the header keeps active bands editable.

### Band panel

In the Gallery, select a node in the **EQ display** example. The **Band panel** and **Node hover card** follow that selection. Try the panel arrows to move to the next band. These three examples share their own bands, so experimenting here leaves the live editor’s curve alone.

| Control | What to listen for |
|---|---|
| Frequency | The centre of a Bell or the corner of a cut or shelf. |
| Gain | Positive boosts and negative cuts. The knob controls the starting gain even when dynamics are active. |
| Q | Higher values concentrate the effect around the chosen frequency. On a cut, listen for resonance near the corner. |
| Slope | Controls the steepness of supported shapes. On the hover card, drag the slope value or double-click to type a rate in dB/oct. Low Cut and High Cut offer Brickwall. Start gently and check transients. |
| Stereo Placement | Stereo processes both sides. Left or Right isolates a channel. Mid addresses common material and Side addresses differences. On a mono track the selector keeps showing its saved choice and cannot be edited. A Side band has no effect until the track returns to stereo. |
| Band power | Bypasses the whole band and retains its settings. The dimmed band remains selectable. |
| Solo | Hold to isolate the region of the input affected by this band. Release to resume normal monitoring. |

**Shape guide.** Bell emphasizes or reduces a local region. Low Shelf and High Shelf change the level below or above the corner. Tilt Shelf and Flat Tilt rebalance lows against highs around a pivot. Flat Tilt ignores Q and Slope. Bell ignores Slope. Low Cut removes lows and High Cut removes highs. Notch rejects a narrow region, Band Pass keeps a region, and All Pass shifts phase. Cuts, Notch, Band Pass and All Pass ignore Gain and dynamics but remember those settings when you switch back.

### Dynamic bands

[Band controls with dynamics open](images/eq1-slide.png)

A new band starts with **Internal** and **Band**, so its detector follows the selected frequencies in the main input. To recover a deleted band with its original sidechain and trigger range, use **Undo**.

1. Select a gain-capable shape. Drag the **Gain outer ring** or the smaller handle below a selected static node to set **Dynamic Range**. Negative values cut and positive values boost. A starting gain of +2 dB with a range of −5 dB can reach −3 dB at 100% Gain Scale.
2. Once the range is nonzero, the chevron above Gain shows or hides the dynamics drawer. The ring sets the maximum change. Watch the moving arc for the actual correction.
3. Leave **Threshold** on Auto for adaptive triggering. Drag down from the top step for a fixed threshold. Compare the incoming detection level with the thumb. Double-click the fader to return to Auto.
4. Choose **Internal** for the main input or **External** for a host-routed sidechain. Hold **Detection Audition** to hear the selected trigger. Release it to return to the mix.
5. **Band** follows the region being processed. **Free** exposes a bar above the panel. Drag its ends to narrow the trigger region or move the segment as a unit. This changes what the detector hears while the EQ stays put.
6. **Attack** determines how quickly gain moves into the change. **Release** controls recovery. Both use percentages with 50% as automatic timing. Lower is faster and higher is slower.

**Check the sidechain.** If the [external bus is unavailable](images/eq1-no-bus.png), External stays selected and the headphones dim. Losing the bus ends an active audition. Enable the sidechain in your DAW or switch Detection Source to Internal, then hold the headphones again. If you can audition External but hear silence, check the send level and routing in your DAW.

**Listen temporarily.** Hold Space with **Solo** or **Detection Audition** focused. Release Space, press Escape or move focus away to stop. After Escape, release Space before listening again. The helper identifies the isolated band or detector source. Global Bypass or hiding the editor ends a held audition and cancels any pending node Solo. Press again to listen after returning. Detection Audition takes priority over Solo and is unavailable when the band, its dynamics or the plugin is bypassed. Neither listening mode is saved.

With keyboard focus on the ring use arrows for 1 dB steps or Shift for 0.5 dB. Alt/Option plus arrows on Gain also adjusts the range.

| Goal | Action |
| --- | --- |
| Compare with static EQ | Click the power above Gain. Click again to restore dynamics. |
| Set range to zero | Double-click the Gain ring or range handle. Detector settings stay stored. |
| Reset dynamics and detector settings | Choose **Clear Dynamics** in the node menu for the selection, or in the hover card menu for that band alone. Restore band and dynamics power first. Undo restores the setup in one step. |
| Remove a band entirely | Use the × beside the band navigation arrows. |

### Display, analyzer and output

The display range menu offers ±6, ±12 and ±30 dB. The graph zooms out when an edited gain exceeds the current view. It stays there until you choose a smaller range. Dynamic movement alone does not change the zoom.

Click **Analyzer** or its current value in the footer to open the same panel. Pre shows the input, Post the result and Sidechain the external feed. The footer shows [Sidechain on its own](images/eq1-analyzer-sidechain.png), **SC** beside Pre or Post, **All** for all three sources and **Off** when none are selected. Peak Hold retains peaks. Range changes visible depth, Resolution changes spectral detail, Speed changes responsiveness and Tilt changes the visual weighting of highs. These settings affect the display only.

For a clearer view of the result, turn off Pre and leave [Post selected](images/eq1-analyzer-linked.png). In the Gallery, the Analyzer example and the live footer share this setting. Changing the display leaves your last EQ edit available to Undo.

Drag **Gain Scale** beside **Out** to vary the overall correction. The ±dB menu on the graph changes only the display range. Double-click to restore 100%. At 0%, band gain and dynamic range have no audible effect. The stored values stay intact and cuts still work. Raise Gain Scale above zero before dragging a dynamic range handle on the graph. Use global bypass for a complete comparison.

Drag **In** at the far left of the footer to trim the input by up to ±24 dB. Click it for the Input knob and stereo balance ring. The trim affects the dry and processed paths. Double-click a gain readout to return to 0 dB. Presets recall Mix and Auto Gain while preserving input and output levels, pan, pan mode and polarity. Global bypass restores the original input.

**Mix** in the Output panel blends the trimmed dry input with the entire EQ response, including cuts. Start at 100% and turn down to soften the effect. Auto Gain compensation scales with Mix. Solo and detection audition remain audible at 0% Mix.

Drag the **Out** readout vertically for level or click for the panel. Double-click the readout for 0 dB. The outer ring pans. L/R balances left and right, M/S balances common and difference signals. Double-click the ring to centre it. Phase Invert reverses polarity. Auto Gain estimates level compensation and does not track each dynamic move. Hover over Out to see the estimated correction in the help strip. It updates when the EQ curve or host sample rate changes. The footer keeps showing your manual trim. Check the output meter for headroom. On a mono track both pan rings and Pan Mode are hidden. Their saved settings return with stereo playback.

## Workflows

**Tame an occasional vocal resonance.** Grab the offending peak, use Solo to confirm it, then set a Bell to 0 dB with −3 dB of dynamic range. Narrow Q until nearby vowels stay natural. If consonants still jump out, speed up Attack slightly. If the next word sounds dull, shorten Release.

**Make space for a vocal in a guitar bus.** Insert EQ1 on the guitars. Route the vocal to EQ1's sidechain in the host. Start with a broad Bell near 2 kHz, 0 dB Gain and −2 dB range. Choose External. Audition the detector and use Free to exclude low rumble. Confirm the guitars recover between phrases.

**Check low-end width.** Select Side on a stereo low shelf. Try a small low-frequency cut. Compare in stereo and mono before increasing it. Leave Mid untouched to preserve centred bass.

## Troubleshooting

- **No dynamic movement.** Check the shape, nonzero range, both bypass states, Gain Scale and threshold. For External, check the sidechain bus first. If the headphones are available, audition the send. A silent send supplies no trigger.
- **Can't add or split.** Check the 24-slot limit. Bypassed bands still occupy slots. Delete unused bands to free them.
- **A sound seems isolated.** Release Solo or Detection Audition. Header bypass ends the audition. Press again after re-enabling EQ1 if you want to keep listening.
- **Band and graph gains differ.** Check Gain Scale and live dynamic movement. The graph shows the fully processed EQ response before Mix. Live gain is limited to ±30 dB.

## Reference

| Setting | Range or choices | Initial setting |
|---|---|---|
| Bands | Up to 24 | None active |
| Frequency | 10 Hz–30 kHz | Set by insertion point |
| Gain | −30 to +30 dB | Set by insertion point |
| Q | 0.025–40 | 1 |
| Slope | 0–96 dB/oct, subject to shape limits | 12 dB/oct |
| Dynamic Range | −30 to +30 dB | 0 dB |
| Threshold | −60 to 0 dB or Auto | Auto |
| Detection | Internal or External, Band or Free | Internal, Band |
| Free limits | Graph handles span 20 Hz–20 kHz | 20 Hz and 20 kHz |
| Attack and Release | 0–100% | 50% each |
| Input Gain / Pan | ±24 dB / left to right | 0 dB / centre |
| Gain Scale | 0–200% | 100% |
| Mix | 0–100% | 100% |
| Output | Silence to +36 dB | 0 dB, pan centred, Auto Gain off |
