# Limiter1

Limiter1 raises level while controlling peaks. **Gain** drives the limiter, **Ceiling** sets the peak limit, and **GR** shows how much level the limiter removes. Choose the sound first, then measure the result over the entire programme.

![Limiter1 editor](images/limiter1.png)

See [Shared controls](shared.md) for presets, undo, A/B, global bypass and scaling.

## Quick start

1. Insert Limiter1 on the bus you want to control. Loop a loud passage with a clear attack and sustained bass.
2. Choose **Transparent** from Style in the footer. Start with True Peak on, Ceiling at −1 dBTP and Gain at 0 dB.
3. Turn the large **Gain** wheel until the strongest hits show a little gain reduction. Listen for a softening of the attack, distortion in the low end or a dip after each hit.
4. Switch on **Unity** for a closer level comparison. Compare with bypass. Try **Delta** briefly to hear what changes. Turn both off when judging final level.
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

Click a meter or focus it and press Space to clear its held maximum. Reset OUT after comparing in Unity or Delta, then check the programme again with both off.

Use **Level** for peaks and reduction, **VU** for average level and **Loudness** for LUFS. Short Term and Integrated keep measuring as you switch views. Ceiling stays editable at the top right.

**Level** shows the louder channel's output envelope. Red hanging from the top shows the measured reduction. A single GR tag marks the deepest reduction in the visible history. [Hover over the history](images/limiter1-inspect.png) to follow a hit as it scrolls. The reading shows the sample peak in dBFS and GR for that slice of time. In Delta, only GR appears. Move away to see the deepest reduction again.

Drag the **Ceiling** value up or down in any display. In Level you can also drag the white line or its handle. Hold Shift for finer moves. With Ceiling focused, the arrow keys adjust by 0.1 dB, or 0.01 dB with Shift.

Click the number or press Return to type. Enter a number such as `-1.25`, or include dB or the displayed unit. If the unit is wrong, the text stays selected and the label shows the expected unit. Replace the selection and press Return, or press Escape to cancel.

### Reading VU

![Stereo VU with independent output needles](images/limiter1-vu.png)

Use **VU** to judge how steadily a passage sits and whether one channel consistently runs louder. The needles follow average output with roughly a 300 ms response. Short peaks can pass before the needles move much. Watch OUT for those peaks. Open Loudness to check Integrated for the entire pass. On a mono track, VU shows one needle and DRIVE and OUT each show one bar.

**0 VU** chooses the peak level of a steady sine wave that reads zero. Choose −20, −18, −14 (default), −10 or −8 dBFS. If the needles spend most of the time at the right stop, try −10 or −8. The scale ends at +3 VU and the numbers keep reading above it. Changing the reference leaves Gain, Ceiling and the audio untouched. Drag the Ceiling value to adjust the limit while watching the needles.

### Compact

![Compact with Gain beside the Level history](images/limiter1-compact.png)

Use the view icon between **Output** and **UI Scale** to switch to **Compact** at 960 × 520. Turn **Gain** beside DRIVE and watch GR and OUT on the right. Choose **Level**, [VU](images/limiter1-compact-vu.png) or [Loudness](images/limiter1-compact-loudness.png) just as in Full. Switching layouts keeps the selected display, held peaks, OUT zoom and measurement in progress. Your session remembers the layout, display and 0 VU reference.

Return to **Full** to edit Lookahead, Timing, Link, Inflate or Clip. Their settings remain active in Compact. If Inflate or Clip is above zero, its value appears below Gain.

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

![Timing open with Attack and Release to the left of Lookahead](images/limiter1-timing.png)

In **Full**, click the double chevron **«** at the upper left of **Lookahead**. Attack and Release slide out to the left. The **A** at the upper right of Release toggles Auto Release. Leave the drawer open while you adjust Gain or Link and watch the meters. [The drawer also fits the smallest Full window](images/limiter1-timing-narrow.png).

Hover over the chevron or Tab to it to check both times and the Auto setting in the helper. Press Return to open, then Tab through Attack, Release and Auto Release. Click **»** or press Escape with focus in the drawer to close it. Switching to Compact closes the drawer and keeps your settings.

**Lookahead** gives the limiter advance notice of a peak at the cost of latency. **Attack** controls how quickly the slower stage takes over. A longer attack leaves more work to the fast stage. **Release** sets recovery time. With **Auto Release** on, the knob sets the base time. Sustained limiting can lengthen the recovery. Turn Auto off to use a fixed time.

On a [mono track](images/limiter1-mono.png), Link and its ring are dimmed. DRIVE and OUT each show one bar. The balance rings and Pan Mode are hidden. Switch back to stereo to use the saved settings.

**Link** controls stereo linking for fast peaks. Its **outer ring** sets Release Link for the slower stage. Start a drag on the ring and you can cross the face without changing the fast link. At 100% both channels respond together. Less linking can keep a one-sided hit from pulling down the opposite channel. Listen for image movement, especially on centred vocals and bass.

### Inflate and Clip

**Inflate** increases fullness before limiting. Its **Curve** ring changes which levels are emphasized. The ring can be set in advance and has no audible influence at zero Inflate. **Clip** trims peaks before the limiter. Zero turns clipping off. Start with both processors off and introduce one at a time. A reduction in GR after adding Clip may mean clipping is doing more work.

### Footer and monitoring

After **In**, use **Unity** and **Delta** for listening. Open **Display** to change the view settings. On the right, the quality summary and current style sit beside **Out**. Click the style name, such as **Transparent**, to choose another response.

| Control | Behaviour |
|---|---|
| Unity | Reduces louder output for comparison. It never boosts a quieter result. Allow about three seconds to settle. With both switches on, this correction also applies to Delta. |
| Delta | Plays the difference between the gain-adjusted reference and the processed result. Inflate and Clip can contribute to what you hear. Lower monitoring level before switching back. |
| Display → History speed | In Level, choose Fast, Medium, Slow or Off. Off freezes the picture while processing and metering continue. The footer reads **Scroll Off**. In VU and Loudness, the menu omits this setting. |
| Display → OUT scale | Zoom the output meter to −48, −32 or −16 dB, or choose K-14 to put the scale zero at −14 dBFS. The held peak keeps its absolute units. Zoom leaves GR, Gain and Ceiling unchanged. |
| Quality summary | Click the abbreviated readout, such as TP · 4×, to open the quality settings. |
| In | Drag vertically to trim the source by up to ±24 dB. Click for the Input knob and left/right pan ring. The central Gain wheel still sets limiter drive. |
| Out | Drag for final trim. Click for Output Gain, the pan ring, L/R or M/S balance, polarity, Auto Gain and Mix. Mix starts fully processed at 100%. |
| Auto Gain | **A** offsets the Gain wheel by the same dB amount on the processed path before Mix. Hover over Out to check the offset. The footer value stays at your manual trim. This changes the rendered sound. Leave it off for louder masters and use Unity for listening comparisons. |

Presets recall Mix and Auto Gain while keeping your input and output trims, pan settings and polarity. A/B and session recall restore the full parameter state.

Click **Unity** or **Delta** in the footer to switch it on. The active labels read **Unity On** and **Delta On**, even in Compact with help collapsed. Click again to turn each one off. Closing the editor or temporarily bypassing the plugin leaves the switches as you set them. Loading a preset or session resets them.

**Before exporting**, switch Unity and Delta off and reset the held OUT peak. When the host signals an offline render, the limiter omits both listening modes from the first sample and preserves your live selections. Real-time recording and unflagged bounces can still capture the quieter Unity signal or the Delta signal, which can exceed Ceiling. Check both buttons again when playback resumes.

### Loudness and Match

![Loudness showing the loudest three-second window and the proposed Gain](images/limiter1-loudness.png)

Choose **Loudness** beside Level and VU. Start playback at the beginning of the material you want to measure and press **Restart**. Watch **Integrated** to judge the entire pass. The white line marks the selected target. An occasional excursion beyond that line can be normal.

- **Measured** counts audio included since Restart. It stops during Pause and monitoring holds.
- **Range** shows the spread in loudness, in LU. A dash means too few qualifying windows. A steady passage can give a valid 0.0 LU.
- **Max true peak** shows the highest estimated programme peak since Restart in dBTP, even if True Peak limiting is off. The OUT meter has its own reset and follows what you hear during comparisons.

Use the menu below the large number to choose a reading. The highlighted bar follows that number. The other two values sit beside their bars. **Momentary** covers the last 0.4 seconds, **Short Term** the last 3 seconds and **Integrated** the programme measured since restart. Pause holds the readings without stopping audio. Restart clears elapsed time, Integrated, Range, Max true peak and the reading used by Match. Momentary and Short Term continue to roll. The scale menu changes how the bars are displayed, with two target-relative scales and a fixed −36 to 0 LUFS scale.

**Target** is a reference. Its built-in starting points are Streaming −14, Apple Music −16, Podcast −16, Broadcast −23 and Loud master −9 LUFS. These are plugin presets. Check the actual delivery brief. [Off disables Match](images/limiter1-target-off.png).

**LUFS held** means measurement is suspended. In Level, VU and Loudness, check the footer for [Unity, Delta or both](images/limiter1-compact-held.png). These modes change what you hear. In [Loudness](images/limiter1-monitoring.png), focus Target to find out why Match is unavailable. Turn off Unity and Delta, enable the limiter and let audio play to resume.

**LUFS paused** means you pressed Pause. A valid reading is still available for Match. Press Resume to keep measuring from where you stopped.

**Match uses the loudest three-second window.** Integrated measures the whole programme. Choosing a different reading for the large number leaves Match unchanged.

1. Set a Target, leave **Mix** at 100% and switch **Auto Gain** off. Press **Restart** and play at least three seconds of a representative loud passage.
2. Check **Max short term** and the proposed Gain beside Match. In Compact, look above the controls. Pause to hold a reading while you decide. If Match is unavailable, focus **Target** for the reason. A manual pause survives Unity and Delta. Press **Resume** to continue measuring after the comparison.
3. Click **Match** once. A Gain change restarts measurement and [prompts a full pass](images/limiter1-matched.png). If you used the keyboard, focus moves back to Target. Press **Resume** if paused. Play the programme from the beginning and check **Integrated** and **Max true peak** before export. One Undo reverses the Gain edit.

For example, with Gain at +3 dB, Max short term at −17 LUFS and a target of −14 LUFS, Match adds 3 dB and sets Gain to +6 dB. Limiting can change the result. **(limit)** means the proposal reached the 0–24 dB Gain range boundary. If Gain cannot move or the target is already met, Match stays dim and preserves the reading.

### Quality and export

Click the footer summary next to Style, such as **TP · 4×**, to open [Quality](images/limiter1-quality.png). **TP** means True Peak is on. **Sample Peak** means it is off. Open Quality to check the DC Filter. **No OS** means oversampling is off. If dither is enabled, its bit depth appears in the summary.

- **True Peak** catches estimated peaks between samples. **Oversampling** offers Off, 2x, 4x and 8x. Higher settings cost more CPU and can reduce aliasing.
- **DC Filter** removes offset that can use up headroom.
- **Dither** offers Off, 16 bit and 24 bit with Flat, Light or Strong noise shaping. Use it once, at the final reduction to the delivery bit depth. Leave it off if another export stage applies dither.
- **Latency** shows the processing delay in milliseconds and samples at the current sample rate. Compare the readout as you change Oversampling or True Peak. Lookahead also contributes. These three settings are excluded from host automation. Set them before a pass and let the host update its compensation.

## Workflows

**Transparent master.** Start with Transparent and both links at 100%. Increase Gain gradually. If the kick makes the mix breathe, back off Gain, then compare release settings using Unity. Verify the final peak and Integrated reading over a complete playthrough.

**Preserve drum impact.** Try Punchy with Clip off. Listen in Delta for sustained musical content. Reduce Gain if the groove disappears. Add a small amount of Clip only if shaving individual hits sounds better than more limiting.

**Low-latency monitoring.** Set Lookahead to 0 ms, Oversampling to Off and True Peak off for zero reported limiter latency. The ceiling now refers to samples. Restore the intended delivery settings and measure again before export.

## Troubleshooting

- **Match is dim.** Turn off Unity, Delta, Auto Gain and global bypass. Set Mix to 100%. Choose Target and play a loud passage with measurement running. A paused reading remains usable. Gain may already be at its limit. To reduce a hot input further, lower the upstream level.
- **The mix sounds thin or unexpectedly quiet.** Check Delta, Unity and global bypass. Confirm the output trim and pan.
- **Peaks change after export.** Check True Peak, downstream processing and conversion. Measure the delivered file and leave additional headroom if necessary.
- **The graph is missing.** Select Level, click **Scroll Off** and choose a history speed.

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
| Target | Five references or Off | Streaming, −14 LUFS |
| Quality | True Peak, Oversampling, DC Filter, Dither | On, 4x, on, off |
