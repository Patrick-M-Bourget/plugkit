# Limiter1 interaction review · Gallery 459

The first pass through a loud section should take one adjustment. Turn Gain until the level feels right, watch GR on the loud hits and check OUT against Ceiling. The first view should make that possible with timing closed and every listening switch off.

## What earns space in each view

| View | Primary question | Keep visible | Remove or consolidate |
| --- | --- | --- | --- |
| Level | Which hits are being limited? | One output trace with reduction, deepest event, Ceiling handle, hover inspection | Short Term and Integrated belong in Loudness. Avoid a second row or another GR status light. |
| VU | Are average levels steady and balanced? | One needle per channel, local calibration, GR and OUT | No peak-history speed choice here. Keep calibration independent of OUT zoom. |
| Loudness | Can this pass meet the delivery target? | Selected reading, three bars, programme duration, range, max true peak and Match preview | Show the selected number once. Explain a disabled Match through Target help. Preserve the difference between a manual pause and a monitoring hold. |
| Compact | Can I change level while checking the mix? | Gain, Ceiling and the same three views and meters | No second copy of the timing controls. Keep active Inflate and Clip amounts apparent when the knobs are hidden. |

Switching views must leave measurements, held peaks, processing, current target and monitor state intact. Only a pause or hold needs a caption in the space between the tabs and Ceiling. Keep the detailed mode and readings available to assistive technology. A narrow view must never push the plot down as the numbers change.

## Decisions on shared controls

- **Gain and Ceiling** carry different jobs. Gain drives the limiter. The line and editable readout set a maximum. Out remains manual trim inside the final catch. Keep DRIVE as the name of the post-Gain meter. Calling it IN would imply a different signal.
- **Timing** stays local to Lookahead. Preserve the chevron, typed entry, Auto Release and Escape to close. The link ring controls release linking and the face controls transient linking. Both should be unavailable on mono without erasing stereo settings.
- **Inflate and Clip** are independent ways to shape peaks before limiting. Their zero settings already switch them out. Additional power toggles or a combined intensity macro would make comparison harder. Keep the Curve ring adjustable in advance.
- **Style** selects a real transient response. A manual pick also loads Attack and Release. Keep one Undo and preserve edits on reselect. Automation should only change the mode. Delay1 illustrates a different case where changing the delay model can preserve both EQ cuts.
- **Display** owns history speed and OUT scale. Quality owns true peak, oversampling, DC, dither and measured latency. Keep dither depth visible when enabled. Keep export settings away from meter preferences.
- **Targets** share one ordered table across product and Gallery. Apple Music and Podcast currently share −16 LUFS. Preserve both saved identities. Their names express delivery intent and their values are starting points.

## Monitoring and export

The first Limiter1 implementation (1bebfb6) and the shared display already used named Unity and Delta toggles. PlugKit afb4a39 made the active state explicit. Both are latching, independently selectable and audible after closing the editor. Headphones elsewhere mean hold to listen. Keep both names at the footer and avoid repeating them in the visualizer and beside Match.

Unity attenuates for comparison. Delta isolates the difference. Auto Gain compensates before Mix. Match writes a new Gain value using the loudest short-term window. The large reading selection never changes that calculation.

**Highest remaining risk** — printing a comparison. Limiter1 746615b covers the current offline behaviour. A separate audio change should evaluate suppressing monitor-only signals during host-declared offline renders. Preserve the live selection on return. Test offline and real-time bounce, both switches together, bypass, the first and last blocks and held metering. A host can record live output without declaring an offline render. Keep the export warning until that case is addressed.

## Acceptance pass

1. Turn Gain on a kick loop. Set Ceiling with the line and type the same value. Compare DRIVE, GR and OUT. Verify that hovering a quieter hit temporarily replaces the deepest marker.
2. Switch to VU, change its reference and switch to Compact. Confirm the OUT scale and held peak are unchanged. Repeat with mono audio.
3. Choose each Loudness reading. Confirm the selected number is legible once and the other two remain readable. Pause, compare, leave monitoring and verify manual pause survives. Restart and measure a complete pass.
4. Try Unity, Delta and both. Reopen the editor. Confirm the footer identifies both states even with help collapsed. Verify Match recovery by focusing Target, then switch both off before rendering.
5. Compare the [live editor and controls](manuals/limiter1.md) at Fit and 100% in both layouts. Repeat with the longest Quality summary. Check access by Tab and Escape, plus the hidden drawer and monitoring state after preset recall.
