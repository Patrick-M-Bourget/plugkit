# Limiter1

Limiter1 raises level while controlling peaks. **Gain** drives the limiter, **Ceiling** sets the peak limit, and **GR** shows how much level the limiter removes. Choose the sound first, then measure the result over the entire programme.

![Limiter1 editor](images/limiter1.png)

See [Shared controls](shared.md) for presets, undo, A/B, global bypass and scaling.

## Quick start

1. Insert Limiter1 on the bus you want to control. Loop a loud passage with a clear attack and sustained bass.
2. Choose **Transparent** from Style in the footer. Start with True Peak on, Ceiling at −1 dBTP and Gain at 0 dB.
3. Turn the large **Gain** wheel until the strongest hits show a little gain reduction. Listen for a softening of the attack, distortion in the low end or a dip after each hit.
4. Open **Out** and select **=** (Unity) for a closer level comparison. Compare with bypass. Try **Delta** briefly to hear what changes. Turn both off when judging final level.
5. Open **Loudness** beside Level and VU. Restart measurement and play the whole programme. Check Integrated loudness and the output peak before export.

## Signal flow

Input trim and pan feed the dry and processed paths. On the processed path the optional DC Filter removes offset. Gain feeds Inflate, Clip and the two limiting stages. The transient stage catches brief peaks and the slower stage manages sustained reduction. Oversampling runs this part of the chain at a higher rate.

Mix blends the time-aligned input and processed signal. Output gain, pan and polarity come before a final peak catch. Even 0% Mix stays under the ceiling during normal playback. For example, set Ceiling to −3 dB and raise Out. Even at 0% Mix, peaks above −3 dB still trigger the final catch. Use header bypass to hear the original input. Unity and Delta change what you hear after the catch. Dither follows. Global bypass crossfades to the unprocessed input delayed by the reported latency, so the two paths stay aligned.

## Controls

### Full and Compact

**Full** opens at 1100 × 700. Choose **Level** for individual hits, **VU** for average channel levels or **Loudness** for the whole programme. Switch at the top of the display without interrupting measurement. Gain, Ceiling and the three side meters stay in place.

- **DRIVE** on the left shows the peak after input trim, the optional DC Filter and **Gain**, just before limiting. Raise Gain and DRIVE rises even if the source stays the same. A reading above 0 dBFS here can be normal. Check **OUT** on the right for the delivered level.
- **GR** shows the gain reduction applied across the limiting stages. The bar falls from zero as the limiter works harder. The number above it holds the deepest reduction.
- **OUT** measures the final output, including monitoring changes. True Peak mode shows estimated peaks in dBTP. With True Peak off it shows sample peaks in dBFS. Changing modes clears the previous peak.

Click a meter away from the Ceiling handle or focus it and press Space to clear its held maximum. Reset OUT after comparing in Unity or Delta, then check the programme again with both off.

Use **Level** for peaks and reduction, **VU** for average level and **Loudness** for LUFS. Short Term and Integrated keep measuring as you switch views. The peak above OUT is measured. The **Ceiling** value below GR and OUT is the limit you set.

**Level** shows the louder channel's output envelope. Red hanging from the top shows the measured reduction. A single GR tag marks the deepest reduction in the visible history. [Hover over the history](images/limiter1-inspect.png) to follow a hit as it scrolls. The reading shows the sample peak in dBFS and GR for that slice of time. In Delta, only GR appears. Move away to see the deepest reduction again.

Drag the marker on **OUT** or move the **Ceiling** value below the meters up or down in any display. In Level you can also drag the white line or its handle. Hold Shift for finer moves. With Ceiling focused, the arrow keys adjust by 0.1 dB, or 0.01 dB with Shift.

Click the number or press Return to type. Enter a number such as `-1.25`, or include dB or the displayed unit. If the unit is wrong, the text stays selected and the label shows the expected unit. Replace the selection and press Return, or press Escape to cancel.

### Reading VU

![Stereo VU with independent output needles](images/limiter1-vu.png)

Use **VU** to judge how steadily a passage sits and whether one channel consistently runs louder. The needles follow average output with roughly a 300 ms response. Short peaks can pass before the needles move much. Watch OUT for those peaks. Open Loudness to check Integrated for the entire pass. On a mono track, VU shows one needle and DRIVE and OUT each show one bar.

**0 VU** chooses the peak level of a steady sine wave that reads zero. Choose −20, −18, −14 (default), −10 or −8 dBFS. If the needles spend most of the time at the right stop, try −10 or −8. The scale ends at +3 VU and the numbers keep reading above it. Changing the reference leaves Gain, Ceiling and the audio untouched. Drag the Ceiling value to adjust the limit while watching the needles.

### Compact

![Compact with Gain beside the Level history](images/limiter1-compact.png)

Use the view icon between **Output** and **UI Scale** to switch to **Compact** at 960 × 520. Turn **Gain** beside DRIVE and watch GR and OUT on the right. Choose **Level**, [VU](images/limiter1-compact-vu.png) or [Loudness](images/limiter1-compact-loudness.png) just as in Full. Switching layouts keeps the selected display, held peaks, OUT zoom and measurement in progress. Your session remembers the layout, display and 0 VU reference.

Use the small **Clip** dial on Gain in either layout. Open **Quality** to change Lookahead. Return to **Full** for Link, Attack, Release and Inflate. They keep working in Compact. Active Inflate appears below Gain.

### Gain, Ceiling and Style

- **Gain** increases level before limiting. Alt/Option-drag Gain to move Ceiling the opposite way. Use this to audition more limiting with less change in listening level, then recheck the final ceiling.
- **Ceiling** is in dBTP with True Peak on and dBFS with it off. Lower it to leave more headroom. It does not set a loudness target.
- **Style** changes the response and replaces both Attack and Release. Open the menu with a click, Space or Return and choose a different style to load its timing. Picking the checked style keeps your edits. Undo restores the previous style and both times in one step. Auto Release stays as set. Automating Style alone leaves your manual times unchanged.

| Style | Attack | Release | Starting point |
|---|---:|---:|---|
| Transparent | 2 ms | 200 ms | General level control |
| Punchy | 5 ms | 120 ms | Preserve the impression of drum attacks |
| Dynamic | 3 ms | 500 ms | Longer recovery on moving material |
| Loud | 0.5 ms | 50 ms | Dense sound, check for pumping |
| Safe | 0 ms | 400 ms | Conservative peak control |

### Timing and stereo

In **Full**, Attack sits to the left of Gain and Release to the right. Use the **A** in the upper corner of Release to switch Auto Release on or off.

**Attack** controls how quickly the slower stage takes over. A longer attack leaves more work to the fast stage. **Release** sets recovery time. With **Auto Release** on, the knob sets the base time. Sustained limiting can lengthen the recovery. Turn Auto off to use a fixed time.

On a [mono track](images/limiter1-mono.png), Link and its ring are dimmed. DRIVE and OUT each show one bar. The balance rings and Pan Mode are hidden. Switch back to stereo to use the saved settings.

**Link** controls stereo linking for fast peaks. Its **outer ring** sets Release Link for the slower stage. Start a drag on the ring and you can cross the face without changing the fast link. At 100% both channels respond together. Less linking can keep a one-sided hit from pulling down the opposite channel. Listen for image movement, especially on centred vocals and bass.

### Inflate and Clip

**Inflate** increases fullness before limiting. Its **Curve** ring changes which levels are emphasized. The ring can be set in advance and has no audible influence at zero Inflate.

**Clip** is the small dial at the upper right of Gain. Turn it independently to trim peaks before limiting. Drag to adjust or type a value from 0 to 6 dB. At zero the dial shows only the Clip icon. Double-click to return to zero. Start with both processors off and introduce one at a time. A reduction in GR after adding Clip may mean clipping is doing more work.

### Footer and monitoring

Use **Δ** (Delta) beside **In** to isolate the difference. Open **Out** and choose **=** (Unity) to compare at a similar level. Click either listening button or focus it and press Return. Repeat to switch it off. Closing the editor leaves both settings unchanged. Open **Display** to change the view settings. On the right, the quality summary and current style sit beside **Out**. Click the style name, such as **Transparent**, to choose another response.

| Control | Behaviour |
|---|---|
| Out → = (Unity) | Reduces louder output for comparison. It never boosts a quieter result. Allow about three seconds to settle. With both switches on, this correction also applies to Delta. |
| Δ (Delta) | Plays the difference between the gain-adjusted reference and the processed result. Inflate and Clip can contribute to what you hear. Lower monitoring level before switching back. |
| Display → History speed | In Level, choose Fast, Medium, Slow or Off. Off freezes the picture while processing and metering continue. Open **Display** again to see the check beside Off or resume scrolling. Loudness offers Show Momentary. VU omits history settings. |
| Display → OUT scale | Zoom the output meter to −48, −32 or −16 dB, or choose K-14 to put the scale zero at −14 dBFS. The held peak keeps its absolute units. Zoom leaves GR, Gain and Ceiling unchanged. |
| Quality summary | Click the abbreviated readout, such as TP · 4×, to open the quality settings. |
| In | Drag vertically to trim the source by up to ±24 dB. Click for the Input knob and left/right pan ring. The central Gain wheel still sets limiter drive. |
| Out | Drag for final trim. Click for Output Gain, the pan ring, L/R or M/S balance, polarity, Unity and Mix. Mix starts fully processed at 100%. |

[**Compare at a similar level.**](images/limiter1-unity.png) If you add 6 dB of Gain and the result measures 3 dB louder, Unity gradually lowers playback by about 3 dB. Your Output trim stays unchanged. An **=** beside **Out** reminds you that Unity is on.

Presets recall Mix while keeping your input and output trims, pan settings and polarity. A/B and session recall restore the full parameter state.

The **Δ** button stays highlighted while Delta is active. Click either active control again to turn it off. Closing the editor or temporarily bypassing the plugin leaves the switches as you set them. Loading a preset or session resets them.

**Opening an earlier session.** The former Auto Gain setting is discarded. If it was on, the session may play louder. Lower your listening level before playback and recheck Gain and OUT.

**Before exporting**, switch Unity and Delta off and reset the held OUT peak. When the host signals an offline render, the limiter omits both listening modes from the first sample and preserves your live selections. Real-time recording and unflagged bounces can still capture the quieter Unity signal or the Delta signal, which can exceed Ceiling. Check both buttons again when playback resumes.

### Loudness

![Integrated loudness, target and short-term history](images/limiter1-loudness.png)

**How loud is the whole track?** Open **Loudness**, return to the start of the track, press **Restart** and play through the end. The large **Integrated** number covers the audio measured since Restart. A partial pass or repeated loop describes only what you played. The timer counts measured audio. Switching views and closing the editor leave measurement running while the processor receives audio.

**How far am I from my target?** Compare Integrated with the reference above the graph. At −13.2 LUFS against −14 LUFS the track is 0.8 LU above target. Short passages can cross the line without the entire track being above target. Adjust **Gain** by ear, watch GR and repeat the pass after changes. If Gain is at zero and the track is still too loud, lower **In**. Setting a reference never changes the sound. Point at the graph for guidance in the helper strip. Gain stays under your control.

**When should I restart?** Audio measured before and after a processing change contributes to the same result. Undo restores the control but keeps the audio already measured. Once you’re happy with the sound, press **Restart** and play the track from the beginning. Changing only the target, view or graph options keeps the pass valid.

- **Target** offers Streaming −14, Apple Music / Podcast −16, Broadcast −23 and Loud master −9 LUFS. These are starting points. Check your delivery brief.
- Drag the horizontal line to set a [Custom reference](images/limiter1-custom-target.png). For precise entry, select **Custom**, click its value or focus it and press Return. Enter −36 to −5 LUFS in 0.1 LU steps. Return applies the edit, Escape cancels and Undo restores the previous reference.
- Select [Off](images/limiter1-target-off.png) to hide the reference and difference. Measurement continues.

**Which passages stand out?** The graph keeps the latest 30 measured seconds. Hover to inspect past values. **Short Term** covers three seconds. In the footer, choose **Display → Show Momentary** to compare faster changes over 400 ms. Your session remembers Show Momentary. The graph scale stays steady until you change the target.

- **Range** shows the spread of loudness in LU. A dash means there are too few qualifying windows. A steady passage can give a valid 0.0 LU.
- **Max true peak** shows the highest estimated peak since Restart in dBTP, even with True Peak limiting off. OUT has its own reset and follows the signal you hear.
- **Pause** freezes the measurement while playback continues. **Resume** continues the same pass. **Restart** clears the history, Integrated, duration, Range and Max true peak. The live short windows keep rolling. Loading a preset starts a fresh measurement.
- [Unity and Delta](images/limiter1-monitoring.png) hold the measurement automatically, as does bypass. Turn off both listening modes, enable the limiter and play audio to continue. If you paused manually, press Resume.

### Quality and export

Click **Quality** or its summary, such as **TP · 4×**, to open [Quality](images/limiter1-quality.png). **TP** means True Peak is on. **Sample Peak** means it is off. Open Quality to check the DC Filter. **No OS** means oversampling is off. If dither is enabled, its bit depth appears in the summary. The summary follows Undo and host automation even when Quality is closed. A screen reader announces the peak mode, oversampling rate and dither depth.

- **True Peak** catches estimated peaks between samples. **Oversampling** offers Off, 2x, 4x and 8x. Higher settings cost more CPU and can reduce aliasing.
- **DC Filter** removes offset that can use up headroom.
- **Dither** offers Off, 16 bit and 24 bit with Flat, Light or Strong noise shaping. Use it once, at the final reduction to the delivery bit depth. Leave it off if another export stage applies dither.
- **Lookahead** lets the limiter anticipate peaks. Drag the track, click the value or focus the slider and press Return to enter 0–5 ms. A longer lead adds latency.
- **Latency** shows the processing delay in milliseconds and samples at the current sample rate. Watch it as you change Lookahead, Oversampling or True Peak. These three settings are excluded from host automation. Set them before a pass and let the host update its compensation.

## Workflows

**Transparent master.** Start with Transparent and both links at 100%. Increase Gain gradually. If the kick makes the mix breathe, back off Gain, then compare release settings using Unity. Verify the final peak and Integrated reading over a complete playthrough.

**Preserve drum impact.** Try Punchy with Clip off. Listen in Delta for sustained musical content. Reduce Gain if the groove disappears. Add a small amount of Clip only if shaving individual hits sounds better than more limiting.

**Low-latency monitoring.** Set Lookahead to 0 ms, Oversampling to Off and True Peak off for zero reported limiter latency. The ceiling now refers to samples. Restore the intended delivery settings and measure again before export.

## Troubleshooting

- **Waiting for audio.** Play the track with the limiter enabled. Check Pause, Unity and Delta if the timer stays still.
- **The mix sounds thin or unexpectedly quiet.** Check Delta, Unity and global bypass. Confirm the output trim and pan.
- **Peaks change after export.** Check True Peak, downstream processing and conversion. Measure the delivered file and leave additional headroom if necessary.
- **The graph is missing.** In Level, open **Display** and choose a history speed other than Off.

## Reference

| Setting | Range | Initial setting |
|---|---|---|
| Gain | 0–24 dB | 0 dB |
| Ceiling | −12 to 0 dB | −1 dBTP |
| Lookahead | 0–5 ms | 1 ms |
| Attack / Release | 0–10 ms / 1–1000 ms | 2 ms / 200 ms, Auto on |
| Link / Release Link | 0–100% each | 100% each |
| Inflate / Curve | 0–100% / −50 to +50 | 0% / 0 |
| Clip | 0–6 dB | Off |
| Target | Four references, Custom or Off | Streaming, −14 LUFS |
| Quality | True Peak, Oversampling, DC Filter, Dither | On, 4x, on, off |
