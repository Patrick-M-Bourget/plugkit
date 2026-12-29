# Limiter1 interaction review · Gallery 462

The first pass through a loud section should take one adjustment. Turn Gain until the level feels right, watch GR on the loud hits and check OUT against Ceiling. The first view should make that possible with every listening switch off.

## What earns space in each view

| View | Primary question | Keep visible | Remove or consolidate |
| --- | --- | --- | --- |
| Level | Which hits are being limited? | One output trace with reduction, deepest event, Ceiling handle, hover inspection | Short Term and Integrated belong in Loudness. Avoid a second row or another GR status light. |
| VU | Are average levels steady and balanced? | One needle per channel, local calibration, GR and OUT | No peak-history speed choice here. Keep calibration independent of OUT zoom. |
| Loudness | Can this pass meet the delivery target? | Integrated and its difference from Target, 30-second history, duration, Short Term, Range and Max true peak | Edit the reference directly without changing Gain. Preserve the difference between a manual pause and a monitoring hold. |
| Compact | Can I change level while checking the mix? | Gain, Ceiling and the same three views and meters | No second copy of the timing controls. Keep Clip on Gain and show active Inflate. |

Switching views must leave measurements, held peaks, processing, current target and monitor state intact. The display header shows a pause, a monitoring hold or a reminder when a measured pass spans processing edits. Keep the detailed mode and readings available to assistive technology. A narrow view must never push the plot down as the numbers change.

## Decisions on shared controls

- **Gain and Ceiling** carry different jobs. Gain drives the limiter. The OUT marker, Level line and editable readout set a maximum. Out remains manual trim inside the final catch. Keep DRIVE as the name of the post-Gain meter. Calling it IN would imply a different signal.
- **Timing** flanks Gain. Keep Auto on Release and Lookahead with latency in Quality. The link ring controls release linking and the face controls transient linking. Both should be unavailable on mono without erasing stereo settings.
- **Inflate and Clip** are independent ways to shape peaks before limiting. Their zero settings already switch them out. Additional power toggles or a combined intensity macro would make comparison harder. Keep the Curve ring adjustable in advance.
- **Style** selects a real transient response. A manual pick also loads Attack and Release. Keep one Undo and preserve edits on reselect. Automation should only change the mode. Delay1 illustrates a different case where changing the delay model can preserve both EQ cuts.
- **Display** owns history speed and OUT scale. Quality owns true peak, oversampling, DC, dither and measured latency. Keep dither depth visible when enabled. Keep export settings away from meter preferences.
- **Targets** share one ordered table across product and Gallery. Apple Music and Podcast currently share −16 LUFS. Preserve both saved identities. Their names express delivery intent and their values are starting points.

## Monitoring and export

Unity (=) in Out and Delta (Δ) beside In latch independently. Closing the editor leaves both active. Keep the equals sign beside Out and highlight Delta during comparison. Both names remain available through the helper and screen readers.

Unity attenuates for comparison. Delta isolates the difference. Target is a reference. Users adjust Gain by ear and measure a new pass.

**Export protection.** A host-declared offline block skips the final Unity and Delta blend, including any fade already in flight. Test each button and both together, bypass, the first and last blocks and the return to live playback. A real-time recorder or a host that omits the offline flag can still capture the monitored signal. Keep the active buttons and export warning visible.

## Acceptance pass

1. Turn Gain on a kick loop. Set Ceiling with the line and type the same value. Compare DRIVE, GR and OUT. Verify that hovering a quieter hit temporarily replaces the deepest marker.
2. Switch to VU, change its reference and switch to Compact. Confirm the OUT scale and held peak are unchanged. Repeat with mono audio.
3. Drag Target, undo, then type a Custom value. Check that Integrated stays primary and Gain remains unchanged. Pause, compare, leave monitoring and verify manual pause survives. Restart and measure a complete pass.
4. Try Unity, Delta and both. Reopen the editor. Confirm the footer identifies both states even with help collapsed. Switch both off and verify measurement recovers before rendering.
5. Compare the [live editor and controls](manuals/limiter1.md) at Fit and 100% in both layouts. Repeat with the longest Quality summary. Check access by Tab and Escape, plus Clip and monitoring state after preset recall.
