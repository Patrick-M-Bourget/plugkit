# Limiter1

Limiter1 raises level while controlling peaks. **Gain** drives the limiter, **Ceiling** sets the peak limit, and **GR** shows how much level the limiter removes. Choose the sound first, then measure the result over the entire programme.

![Limiter1 editor](images/limiter1.png)

See [Shared controls](shared.md) for presets, undo, A/B, global bypass and scaling.

## Quick start

1. Insert Limiter1 on the bus you want to control. Loop a loud passage with a clear attack and sustained bass.
2. Start with **Transparent**, True Peak on, Ceiling at −1 dBTP and Gain at 0 dB.
3. Raise Gain until the strongest hits show a little gain reduction. Listen for a softening of the attack, distortion in the low end or a dip after each hit.
4. Switch on **Unity** for a closer level comparison. Compare with bypass. Try **Delta** briefly to hear what changes. Turn both off when judging final level.
5. Open **Loudness** in Full view. Restart measurement and play the whole programme. Check Integrated loudness and the output peak before export.

## Signal flow

The optional DC Filter removes offset. Gain feeds Inflate, Clip and the two limiting stages. The transient stage catches brief peaks and the slower stage manages sustained reduction. Oversampling runs this part of the chain at a higher rate.

Output gain, pan and polarity come before a final peak catch. A positive output trim can therefore cause more limiting. Unity and Delta change what you hear after the catch. Dither follows. Global bypass crossfades to the unprocessed input delayed by the reported latency, so the two paths stay aligned.

## Controls

### Full and Compact

**Full** shows recent levels, the control strip, input and output meters, GR and optional loudness metering. The history combines channels using the louder side. Reduction hangs down from the top with occasional peak labels. The orange trace represents short-term loudness. Click a peak meter or focus it and press Space to reset its held value. On GR this resets the maximum reduction. Drag the Ceiling line or turn the Ceiling wheel to change the same limit.

**Compact** keeps the control strip with horizontal meters below it. Use **Meter Scale** to zoom the meters or choose the loudness panel. The editor opens in Full at 1100 × 700. Compact is fixed at 960 × 520 at 100% scale. The footer view icon changes layout while retaining your processing settings.

### Gain, Ceiling and Style

- **Gain** increases level before limiting. Alt/Option-drag Gain to move Ceiling the opposite way. Use this to audition more limiting with less change in listening level, then recheck the final ceiling.
- **Ceiling** is in dBTP with True Peak on and dBFS with it off. Lower it to leave more headroom. It does not set a loudness target.
- **Style** chooses the response and loads its Attack and Release together. Choose the style before fine-tuning. Changing only the Style parameter through host automation leaves the two manual timing parameters alone.

| Style | Attack | Release | Starting point |
|---|---:|---:|---|
| Transparent | 2 ms | 200 ms | General level control |
| Punchy | 5 ms | 120 ms | Preserve the impression of drum attacks |
| Dynamic | 3 ms | 500 ms | Longer recovery on moving material |
| Loud | 0.5 ms | 50 ms | Dense sound, check for pumping |
| Safe | 0 ms | 400 ms | Conservative peak control |

### Timing and stereo

**Lookahead** gives the limiter advance notice of a peak at the cost of latency. **Attack** controls how quickly the slower stage takes over. A longer attack leaves more work to the fast stage. **Release** sets recovery time. With **Auto Release** selected, recovery adapts to how sustained the reduction is. The Release knob still sets the timing reference.

**Transients** controls stereo linking for fast peaks. Its **outer ring** sets Release Link for the slower stage. At 100% both channels respond together. Less linking can keep a one-sided hit from pulling down the opposite channel. Listen for image movement, especially on centred vocals and bass.

### Inflate and Clip

**Effect** increases fullness before limiting. Its **Curve** ring changes which levels are emphasized. The ring can be set in advance and has no audible influence at zero Effect. **Clip** trims peaks before the limiter. Zero turns clipping off. Start with both processors off and introduce one at a time. A reduction in GR after adding Clip may mean clipping is doing more work.

### Footer and monitoring

| Control | Behaviour |
|---|---|
| Unity | Reduces louder output for comparison. It never boosts a quieter result. Allow about three seconds to settle. With both switches on, this correction also applies to Delta. |
| Delta | Plays the difference between the gain-adjusted reference and the processed result. Inflate and Clip can contribute to what you hear. Lower monitoring level before switching back. |
| Display | Fast, Medium, Slow or Off changes history scrolling. Off leaves processing active. |
| Loudness | Shows or hides the Full view loudness panel. Hiding it leaves more room for history. |
| Quality summary | Click the abbreviated readout, such as TP · 4x · DC, to open the quality settings. |
| Output | Adjust level, the pan ring, L/R or M/S balance and polarity. There is no Auto Gain here. Use Unity for listening comparisons. |

Click **Unity** or **Delta** in the footer to switch it on. The active labels read **Unity On** and **Delta On**, even in Compact with help collapsed. Click again to turn each one off. Closing the editor or temporarily bypassing the plugin leaves the switches as you set them. Loading a preset or session resets them. Turn both off before rendering.

### Loudness and Match

[Target off with Match unavailable](images/limiter1-target-off.png)

Choose the large number's reading. **Momentary** covers the last 0.4 seconds, **Short Term** the last 3 seconds and **Integrated** the programme measured since restart. Pause holds the readings without stopping audio. Restart clears the measurement history. The scale menu changes how the bars are displayed, with two target-relative scales and a fixed −36 to 0 LUFS scale.

**Target** is a reference. Its built-in starting points are Streaming −14, Apple Music −16, Podcast −16, Broadcast −23 and Loud master −9 LUFS. These are plugin presets. Check the actual delivery brief. Off disables Match.

**Match uses the loudest short-term reading, not the integrated reading.** Play a representative loud section first. Hover over Match or focus it to preview the reading and proposed Gain. The preview updates as louder material arrives. Pause to keep a reading while you decide. With Match unavailable, focus Target for the reason. Match adds the difference between Target and the loudest measured short-term value to Gain, bounds the result to 0–24 dB and restarts measurement only when Gain changes. If Gain cannot move or the target is already met, Match stays dim and preserves the reading. One Undo reverses the Gain edit. For example, with Gain at +3 dB, a loudest short-term value of −17 LUFS and a target of −14 LUFS, Match sets Gain to +6 dB. Limiting can change the result. Measure again.

### Quality and export

- **True Peak** catches estimated peaks between samples. **Oversampling** offers Off, 2x, 4x and 8x. Higher settings cost more CPU and can reduce aliasing.
- **DC Filter** removes offset that can use up headroom.
- **Dither** offers Off, 16 bit and 24 bit with Flat, Light or Strong noise shaping. Use it once, at the final reduction to the delivery bit depth. Leave it off if another export stage applies dither.
- **Latency** depends on Lookahead, Oversampling and True Peak. These three settings are excluded from host automation. Set them before a pass and let the host update its compensation.

## Workflows

**Transparent master.** Start with Transparent and both links at 100%. Increase Gain gradually. If the kick makes the mix breathe, back off Gain, then compare release settings using Unity. Verify the final peak and Integrated reading over a complete playthrough.

**Preserve drum impact.** Try Punchy with Clip off. Listen in Delta for sustained musical content. Reduce Gain if the groove disappears. Add a small amount of Clip only if shaving individual hits sounds better than more limiting.

**Low-latency monitoring.** Set Lookahead to 0 ms, Oversampling to Off and True Peak off for zero reported limiter latency. The ceiling now refers to samples. Restore the intended delivery settings and measure again before export.

## Troubleshooting

- **Match is dim.** Choose Target and play a loud passage with measurement running. A paused reading remains usable. Gain may already be at its limit. To reduce a hot input further, lower the upstream level.
- **The mix sounds thin or unexpectedly quiet.** Check Delta, Unity and global bypass. Confirm the output trim and pan.
- **Peaks change after export.** Check True Peak, downstream processing and conversion. Measure the delivered file and leave additional headroom if necessary.
- **The graph is missing.** Return to Full and choose a Display speed other than Off.

## Reference

| Setting | Range | Initial setting |
|---|---|---|
| Gain | 0–24 dB | 0 dB |
| Ceiling | −12 to 0 dB | −1 dBTP |
| Lookahead | 0–5 ms | 1 ms |
| Attack / Release | 0–10 ms / 1–1000 ms | 2 ms / 200 ms, Auto on |
| Transients / Release Link | 0–100% each | 100% each |
| Effect / Curve | 0–100% / −50 to +50 | 0% / 0 |
| Clip | 0–6 dB | Off |
| Target | Five references or Off | Streaming, −14 LUFS |
| Quality | True Peak, Oversampling, DC Filter, Dither | On, 4x, on, off |
