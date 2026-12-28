# Comp1

Use Comp1 to even out a voice, preserve drum transients or make one track move out of the way of another. Start with **Threshold**. Pull it down for more compression and up for less. Watch **GR** to see how much level comes off.

![Comp1 in Full](images/comp1.png)

[Shared controls](shared.md) · [All manuals](README.md)

## Quick start

1. Loop a quiet phrase and a louder one. Leave Key on Internal. Start with Clean or choose **Vocals – Gentle Levelling** in the preset browser.
2. Play a loud phrase and click the sparkle on the upper right of Threshold. Give **Learn** three seconds of active audio. It sets a fixed threshold for roughly 3 dB of gain reduction on louder moments.
3. Adjust the wheel or drag the horizontal line in Level. Listen for quiet words becoming easier to hear relative to the loudest ones. Reduce Ratio if the performance sounds flattened.
4. Open Out and adjust the output level. Compare with header bypass at similar loudness. Check OUT for peaks before exporting.

In the Gallery the real compressor receives generated phrases that change level every six seconds. Try Learn, then compare Auto. The Gallery runs silently. Use a DAW to judge tone and level.

### Full and Compact

Start at **Threshold** in the centre. Turn **Ratio** on its left to control how firmly peaks are held back. Turn **Release** on its right to set how fast the level recovers. Drag the [ring on Ratio](images/comp1-ratio-knee.png) for Knee or the [ring on Release](images/comp1-processing-ring.png) for Hold.

The view icon between Out and UI Scale switches layouts. Compact keeps those three knobs in the same order, along with the Level graph, meters, Key, Style, Mode and Quality. The two layouts remember separate sizes. Switching views preserves your sound and any Learn measurement. Return to Full for Attack, Colour, Curve and Detector.

![Compact with three controls](images/comp1-compact.png)

## Signal flow

Input trim and pan feed the internal detector and the dry/wet split. An external key replaces the detector input only. The wet path runs through compression, Colour and optional Auto Gain. Mix blends it with the time-aligned dry signal before output gain, pan and polarity. Global bypass returns the latency-matched original input.

## Controls

| Control | What to listen for |
| --- | --- |
| Attack | Shorten it to catch peaks. Lengthen it to let the front of a drum hit through. |
| Ratio | Set how firmly Comp1 controls levels above Threshold. At 4:1, a 4 dB rise above a hard knee corresponds to a 1 dB rise on the static curve. At 1:1 there is no compression. Type `4` or `4:1` for the same setting, or `inf` for limiting. |
| Knee | Drag the Ratio ring to soften the transition around Threshold. |
| Threshold | Set the level above which compression takes effect. The outer arc shows live gain reduction and takes no edits. |
| Release | Set how quickly gain returns. Shorten it if the next phrase starts too quietly. The A beside Release adapts recovery after sustained compression. |
| Hold | Drag the Release ring to delay recovery. A little Hold can calm rapid changes between closely spaced notes. |
| Colour | Add harmonics after compression. Use the centre power symbol to compare at the same stored amount. |

### Learn once or follow the performance

[Before Learn](images/comp1-learn-start.png) · [Learn in Full](images/comp1-learning.png) · [Learn in Compact](images/comp1-compact-learning.png)

**Learn** measures three seconds of active audio after the detector EQ. With **Internal**, play a loud phrase on this track. With **External**, play the signal on the sidechain send. Success leaves Ratio alone, turns off Auto Threshold and sets a fixed threshold. Undo restores the previous settings.

After half a second without active audio, including when playback stops, **Waiting** replaces **Learn** above the percentage in both views. Resume playback or check the send. Measurement continues from that percentage when the signal returns. Click the **×** in place of the sparkle to cancel. If Learn cannot collect enough audio within 15 seconds, it stops without changing your settings. Editing processing settings or closing the editor also ends capture.

If **Key** reads **No bus**, Learn is unavailable. Losing the sidechain during Learn cancels the measurement and keeps your threshold. Enable the sidechain in your DAW or select Internal, then click the sparkle again.

[Auto in Full](images/comp1-auto.png) · [Auto in Compact](images/comp1-compact-auto.png)

**Auto Threshold** suits a singer moving toward and away from a microphone. Click A at the upper left of Threshold. After about a second of active signal the threshold begins tracking louder passages. It rises faster than it falls. Silence pauses tracking. The wheel and line show the moving threshold. The target is about 3 dB of reduction. Actual reduction depends on the input, ratio, timing and character.

- Click A again to keep the current threshold. Moving Threshold yourself also takes over. Adjusting Ratio leaves tracking active.
- For a deliberate difference between a verse and a chorus, use Learn once.
- The host stores the Auto switch and starting threshold. Turning Auto off through host automation returns to the stored threshold. To capture the live value, turn it off in the editor.
- Auto Release changes recovery. Auto Gain in Out estimates level compensation. Both work independently of Auto Threshold.

### Style and Colour

Change **Style** (called Character in the host) in the footer to compare responses with the same Threshold, Ratio, timing, detector and Colour settings. In Full or Compact, Undo restores the previous Style in one step. Compare Clean for direct peak control, VCA for an averaged level response, FET for feedback compression and Opto for recovery that depends on recent levels. Presets load a complete starting point.

[Colour on](images/comp1-colour.png) · [Colour bypassed](images/comp1-colour-off.png) · [First edit at 36%](images/comp1-colour-edit.png)

In Full, drag **Colour** up from zero. It works with all four characters, even without gain reduction. It also responds to how hard the compressor works. The detector hears the signal before Colour. Start small and compare sustained vowels, cymbals or bass notes at matched level.

Click the centre power symbol to compare with Colour off. Your amount stays stored. Drag the knob, scroll or type a different amount to turn Colour back on at the new value. One Undo restores the previous amount and switches Colour back off.

With Colour focused, press Space or Return to toggle power. Press F2 or double-click the readout to type a percentage. Confirm with Return or cancel with Escape. If you enter [36 dB](images/comp1-colour-retry.png), the field stays open. Replace it with **36%** to apply the change. Cancelling or accepting an unchanged entry leaves Colour off and keeps any amount set by automation. Double-click the rim or press Home to reset to zero without turning Colour on.

### Level, Curve and Detector

**Level** shows the signal over time. The line sets Threshold. IN on the left shows input peaks. Click the IN or KEY meter or focus it and press Space to reset its peak. GR on the right shows compression in dB, increasing downward. OUT shows the final level.

[Curve](images/comp1-curve.png) shows the relationship between input and output. Drag the Threshold and Ratio handles, or adjust the Knee marks. Alt-drag the Threshold handle to change Knee. The timing graph shows Attack and Release, including the delay from Hold.

[Detector](images/comp1-detection.png) shows the filtered key signal that drives compression. The left meter reads **KEY**. The EQ curve shows how the filters shape the trigger. To see how much the track is compressed, watch GR or return to Level.

If a kick drum makes the whole mix dip, drag **Low Cut** to the right while listening. The first movement turns the cut on. Press Escape before moving to [leave it off](images/comp1-detection-cancel.png). Use **High Cut** to reduce triggering by cymbals. Each cut has its own slope in dB per octave.

Drag the [Free Band](images/comp1-detection-narrow.png) across for frequency and up or down for gain. Scroll over the node for Q. In a scrolling Gallery page, hold Shift while you scroll to edit Q. Use the shape icon on its card to choose Bell, Low Shelf or High Shelf.

Hover over a node to open its [card](images/comp1-detection-card.png). Drag a value or double-click to type. From a focused node, Return or F2 opens the card. Press Escape to return to the node. Changing a value activates that filter. Click the card’s power icon to compare with the filter off. Undo restores the previous value and power state together.

In Full and Compact, choose **Key** beside **In** in the footer. Internal follows the track. External follows the host sidechain. Find the headphones beside the view tabs, or at the top left of the graph in Compact. Hold **Key Listen** to hear the filtered key. With the button focused, hold **Space**. Press **Escape** to cancel, then let go of Space before starting another hold. The right meter changes from OUT to [**KEY**](images/comp1-listening.png) while you listen. Release to return to the mix and restore OUT.

[No bus](images/comp1-no-bus.png) means External is selected and the host has disabled the sidechain input. Enable it or choose Internal. An enabled external input can still be silent if no track sends audio. Key Listen releases if the bus disappears or you bypass the plugin, even briefly in the host. Changing display tabs or switching between Full and Compact also ends Key Listen. Hold the headphones again to resume listening.

In the Gallery, set **Key** to External in the plugin footer. Set **Sidechain** above the editor to **Silent** and [hold Key Listen](images/comp1-sidechain.png). The right meter reads KEY and the footer still reads External. Release the headphones to see OUT again. Start Learn and look for [Waiting](images/comp1-learn-waiting.png) above the percentage. Choose **Offbeat** to [resume the measurement](images/comp1-learn-resumed.png) with pulses between the main hits. Choose **No bus** to see Learn and Key Listen become unavailable.

### Which channels should I compress?

On a stereo track, open **Mode** between Style and Quality in the footer in Full or Compact. The choice applies to compression and Colour.

- **Stereo** keeps the stereo image steady. Both channels follow whichever needs more gain reduction. Start here for a mix or drum bus.
- [Mid](images/comp1-mid.png) compresses the centre. Try it when a centred vocal jumps forward.
- **Side** compresses the difference between the channels. Try it when wide ambience swells around a steady centre.
- [Dual Mono](images/comp1-dual-mono.png) lets left and right respond independently. A peak on the left can pass without pulling down the right. Listen for shifts in the stereo image.

On a [mono track](images/comp1-mono.png), Comp1 processes the single channel and hides Mode. The [mono output tray](images/comp1-mono-output.png) keeps Gain, Mix, polarity and Auto Gain. Both pan rings and Pan Mode return with your saved settings when the track is stereo again. The sidechain can still be stereo. Key Listen plays its two channels averaged together on the single output.

### Footer

In both views, choose the detector **Key** beside **In**. On the right, choose **Style**, **Mode** and **Quality** before **Out**. The host calls Mode Stereo Placement. Mono tracks skip it.

- **In** trims the input before the internal detector and the dry/wet split. On stereo tracks its ring balances the channels. The external key retains its own level.
- Open **Quality** for Processing Mode. **Zero Latency** suits tracking. Select High Quality for Lookahead and Oversampling. Lookahead anticipates peaks. Oversampling reduces aliasing from Colour. High Quality reserves a fixed delay even at zero Lookahead. Click the [Quality readout](images/comp1-processing-mode.png) to check the delay reported to your host in samples and milliseconds. In narrow windows, Zero Lat. or Zero means Zero Latency. HQ shows the active oversampling factor. Dual means Dual Mono.
- **Out** contains gain, polarity, Auto Gain and Mix. Hover over Out or Tab to it to see any active Auto Gain correction in the helper strip. The footer value stays at your manual trim. On stereo tracks L/R and M/S choose what the output ring balances. They leave the compressor’s channel selection unchanged. At 0% Mix the input and output adjustments still apply.

## Workflows

### Level a vocal

Try **Vocals – Vocal Control**, then Learn on a loud line. Listen to the first consonant after a pause. Lengthen Attack if it loses definition or shorten Release if the preceding word holds it down. For spill between phrases, insert [Gate1](gate1.md) before Comp1.

### Keep a drum bus punchy

Start with **Mix Bus – Gentle Glue**. Try 20 ms Attack and 100 ms Release. Raise Threshold until GR recovers between hits. If kick energy dominates, drag Low Cut to the right in Detector and audition the key. Add Colour gradually.

### Make room for a kick

Insert Comp1 on bass and send the kick to its sidechain. Choose **Bass – Duck Under Kick (Sidechain)**. Hold the headphones to verify the kick arrives. Lower Threshold until each hit creates space. Set Release in time with the groove.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Learn is dim | For No bus, enable the sidechain or select Internal. Start Learn again. |
| Learn shows Waiting | Start playback and check the detector filters. For External, hold Key Listen to check the send. |
| Learn will not start or GR stays at zero | Check bypass and raise Ratio above 1:1. |
| Threshold moves by itself | Check Auto Threshold and host automation. |
| Colour seems inactive | Check its power symbol, amount, Mix and the selected stereo component. |
| The output clips | Lower Out or disable Auto Gain and compare. Use [Limiter1](limiter1.md) after Comp1 when a peak ceiling is needed. |
| Compression pumps | Check the key with the headphones, then adjust Low Cut, Hold and Release. |

## Reference

Initial settings apply to a fresh instance. Host automation calls Low Cut Detection High-Pass and High Cut Detection Low-Pass.

| Parameter | Range | Initial |
| --- | --- | --- |
| Style (Character) | Clean, VCA, FET, Opto | Clean |
| Threshold / Ratio | −60 to 0 dB / 1:1 to ∞:1 | −18 dB / 4:1 |
| Knee | 0–72 dB | 6 dB |
| Attack / Hold / Release | 0.005–250 / 0–500 / 5–5000 ms | 10 / 0 / 100 ms |
| Colour | 0–100% | Enabled, 0% |
| Auto Threshold / Auto Release / Auto Gain | On or off | Off |
| Input Gain / Pan | ±24 dB / left to right | 0 dB / centre |
| Mix | 0–100% | 100% |
| Mode (Stereo Placement) | Stereo, Mid, Side, Dual Mono | Stereo |
| Lookahead | 0–5 ms | Zero Latency, 0 ms stored |
