# Comp1

Comp1 controls level differences, from gentle vocal levelling to aggressive drum compression. For a consistent recording, use Learn to set a fixed threshold. For a voice that moves toward and away from the microphone, try Auto Threshold.

![Comp1 editor](images/comp1.png)

[Shared controls](shared.md) covers presets, A/B, undo, editing values and bypass.

## Quick start

1. Insert Comp1 on your track. Loop a quiet phrase and a loud one.
2. Choose **Style** in the footer. Try Vocal for a voice or Clean for transparent control. Choose first, before editing timing or gates. Vocal also enables Gate. Check the quietest words.
3. Click the sparkle at the upper right of **Comp**. Keep playing until **Learn** finishes. The wheel shows the learned threshold in dB. Watch **GR** on louder words. Drag **Comp** down for more compression or up for less. In Full you can also drag the Level line.
4. If the result loses punch, lengthen Attack. If the next phrase starts too quietly, shorten Release or Hold.
5. Open Output and match the perceived level to the original. Toggle the header power button to compare at similar loudness.

## Signal flow

Input trim and pan feed the internal detector and both parallel paths. The external sidechain keeps its own level. The optional **Pre Gate** acts on the input before it splits into Dry and Wet. The Wet path passes through Pre saturation if selected, compression, the optional Post Gate, style Colour and Post saturation if selected, then Auto Gain. Dry and Wet meet before output gain, pan, phase and the final optional limiter. Comp1 aligns the parallel paths in time.

The detector decides when to compress. With Internal it listens to the track. With External it follows the host sidechain. Detection EQ shapes the trigger, leaving the main audio’s frequency balance alone. The Gate shares the detector source and EQ settings.

Global bypass crossfades to the dry input, retaining processing latency. Local power buttons affect only their own stages.

## Controls

### Auto Threshold

[Auto in Full](images/comp1-auto.png) · [Auto in Compact](images/comp1-compact-auto.png)

Click **A** at the upper left of **Comp** in Full or Compact. The wheel shows **AUTO** and the working threshold in dB. The **A** on Release controls recovery separately.

Play several phrases. After about one second of active signal the threshold starts to follow the louder parts of the selected key. It rises as the recording gets louder and lowers more slowly when the signal gets quieter. Silence pauses tracking. The Level line and Comp wheel show the same changing value.

Auto aims for roughly 3 dB of reduction on louder moments, limited by Max GR. The GR meter shows the actual result. Ratio, Knee and timing still matter. Try a Ratio above 1:1 and raise Max GR above zero. With External selected, the sidechain drives Auto. With Auto Gain on, compensation uses the stored settings while the threshold moves.

| To do this | Use this action |
|---|---|
| Keep the current threshold | Click **A** on Comp again. The footer returns to Threshold. |
| Protect the contrast between a verse and chorus | Use the sparkle to Learn once. A successful measurement turns Auto off. |
| Set Threshold or Ratio yourself | Drag the Level line, turn Comp or adjust Ratio. This leaves Auto. |
| Return to the style’s amount control | Choose Follow from Comp in the footer. |

In the Gallery, choose Internal and watch the Level line through two or three phrases. The generated input changes level every six seconds. Compare with a fixed threshold by switching Auto off.

### Learn Threshold

[Learning in Full](images/comp1-learning.png) · [Learning in Compact](images/comp1-compact-learning.png)

Choose the style and key first. Click **Learn Threshold** in Full or Compact and play a typical loud passage. The wheel shows progress. Click the same corner again to cancel. Switching between Full and Compact keeps the measurement running.

Learn measures three seconds of active signal through the detector, including its EQ. With External selected, play the sidechain too. Silence pauses progress. If too little signal arrives within 15 seconds, the settings stay unchanged. Closing the editor or changing processing settings cancels the measurement.

Learn aims for about 3 dB of reduction on louder moments, subject to Max GR and the available threshold limits. Actual GR also depends on timing and the material. It keeps the current ratio, switches Follow off and sets a fixed threshold. Quiet sections stay quiet without the threshold chasing them. Use Undo once to restore the previous settings.

**To keep the learned setting**, fine-tune the wheel or the Level line. Auto Gain and Auto Release keep their own settings.

### What the Comp wheel changes

Choose **Comp** in the footer. The wheel behaves the same in Full and Compact.

| Setting | What to expect |
|---|---|
| Threshold | The wheel shows dB. Turn it down to compress more while keeping your ratio. |
| Follow | The wheel shows a percentage. Turn it up to increase compression. The selected Style links threshold and ratio. |
| Auto | The wheel tracks the detector and shows the working threshold. Turn the wheel to take over at that value. |

[Threshold in Compact](images/comp1-compact.png) · [Follow in Full](images/comp1-follow.png)

**Ratio** sits to the right of Comp in Full. At 4:1, an input rise of 4 dB above threshold produces a 1 dB rise in output once the compressor has settled, assuming a hard knee and no reduction cap. Changing Ratio keeps the current threshold and leaves Follow or Auto. Drag the outer **Knee** ring to soften the transition.

Choose **Threshold** to leave Follow and keep the current effective threshold and ratio as editable values. Selecting Follow again finds the nearest threshold on the style curve, so the ratio may change. Follow and Auto Gain are separate. For host automation, choose one approach per passage. Automate Comp with Follow on, or automate Threshold and Ratio with Follow and Auto Threshold off. If the host enables both modes, Follow takes priority. Auto’s moving value stays out of the automation lanes. The host stores the Auto switch and starting threshold. Switching Auto off from the host returns to the stored threshold. Use the editor’s A button to keep the live value.

### Main row and displays

| Control | What to listen for |
|---|---|
| Attack | Shorter times catch peaks. Longer times preserve the leading edge of a note. |
| Release | Sets recovery speed. The **A** button adapts recovery to the signal, extending the base time after sustained compression. |
| Hold, on the Release ring | Delays recovery. Use a little to reduce flutter between closely spaced peaks. |
| Comp | Sets the threshold or the linked amount according to the footer selection. |
| Max GR, on the Comp ring in Full | Caps gain reduction in dB. At 3 dB, even a loud hit can only be turned down by 3 dB. Zero prevents compression. The maximum removes the cap. |
| Ratio | Controls how firmly the compressor reduces levels above threshold. Drag its outer ring for Knee. |
| Drive | Sets the level into the separate saturation stage. Enable it with the power icon above Drive. |
| Colour, on the Drive ring | Adds the style’s own distortion as gain reduction grows. It works independently of Saturation. Clean and Vocal use the Clean character, which adds none. |

**IN** on the left shows the louder input channel in Level and Curve. In Detector it changes to **KEY** so you can check what triggers compression. **GR** and **OUT** stay on the right.

**Level** shows the signal over time. Drag the threshold line to set compression. The dashed Gate line appears when the Gate is on and its threshold is in view. **Curve** shows how the input maps to output. Use it to judge knee and ratio. **Detector** edits the trigger filters over the input and compressed signal spectra. **GR** shows compressor gain reduction in dB, increasing downward. **OUT** shows output level. In older sessions or presets, check for a legacy limiter if peaks sound flattened despite little GR.

### Gate and saturation

[Gate controls](images/comp1-gate.png)

Open **Gate** above Attack and switch it on. Set the gate threshold with the vertical fader. Range limits how far quiet passages drop. Attack controls opening speed. Hold on the Release ring delays closing. Release smooths the fade. Turning the Gate off keeps its settings.

- **Gate Pre** affects both Dry and Wet. **Gate Post** affects only Wet, after compression. With Internal, Post listens to the compressed signal. For parallel compression, use Post to leave the dry performance intact.
- **Saturation Pre** feeds the saturated sound into the compressor and its internal detector. **Saturation Post** adds texture after compression. Use the **Sat** footer selector to choose placement. The power icon controls Drive, independently of placement. Switching off preserves Drive’s setting. In Compact, open the SAT readout for the switch, placement and Drive. Turning Saturation off disables Drive in both views. The Drums slot follows the same switch.

### Key and Detector

Set **Key** to Internal or send another track to Comp1’s sidechain and choose External. In Level, Curve or Detector, hold the headphones beside the view tabs to hear the filtered key. With the button focused, hold **Space**. Release to return to the mix. The audition is temporary.

[Detector and KEY meter](images/comp1-detection.png) · [Curve and IN meter](images/comp1-curve.png)

In **Detector** choose Low Cut, Free Band or High Cut. Low Cut is the high-pass filter and High Cut the low-pass. Click a dim handle to inspect its saved values. Turn on the selected band with its power control before editing. Turning it off keeps the settings. Drag the handles to change frequency and the free band’s gain. Scroll over Free Band or Alt-drag vertically to change Q. Use the parameter readouts for precision. A high-pass reduces triggering by bass, and a low-pass reduces triggering by treble. Use a bell or shelf on the free band to favour or de-emphasize a region. Narrow a bell with higher Q. Press Return to accept a typed value or Escape to cancel.

### Style and Compact view

Use the view icon in the footer to switch between Full and Compact. The window size and UI scale stay the same. Compact keeps the **Level** graph in view. Drag the threshold line down for more compression and watch **GR** to see how much gain comes off. Compare **IN** and **OUT** to check the level change. The ring around Comp tracks the detector level.

Choosing a style in the editor loads a starting compression response, turns off Auto Threshold and turns on Follow and Auto Gain. It also resets Colour, the Gate and the output limiter. Vocal enables Gate. Every style starts with the legacy limiter off. Check these stages when comparing styles. Undo restores the previous settings. Saturation and its placement are separate choices.

Choose **Style** in the footer to change the controls on either side of Comp. The table lists each side from left to right. In Opto, the **Max GR** knob sets the same limit as the Comp ring in Full. In Vocal, double-click Gate Threshold to enter a level such as −36 dB. Switch back to Full for the five main controls, Gate and sidechain audition. Full returns to the last tab you used, including Curve or Detector.

| Style | Compressor character | Compact left controls | Compact right controls |
|---|---|---|---|
| Clean | Clean | Knee, Attack | Release, Auto Release |
| VCA | VCA | Low Cut switch, Attack | Release, Auto Release |
| FET | FET | Colour, Attack | Release, Hold |
| Opto | Opto | Max GR, Colour | Low Cut frequency and switch |
| Vocal | Clean | Gate switch, Gate Threshold | Release, Auto Release |
| Instrument | Opto | Knee, Attack | Release, Auto Release |
| Bus | VCA | Low Cut switch, Attack | Release, Auto Release |
| Drums | FET | Hold, Attack | Drive, Saturation switch |

### Stereo, quality and output

- **Stereo** (shown as **ST** in a narrow footer) applies compression to both channels. At 100% Link both follow the larger reduction. At 0% they respond independently, which can shift the image. Mid processes the centre and Side the difference. Link applies in Stereo. Mono uses a single channel.
- **Zero Latency** suits tracking. Switch to **High Quality** for Lookahead and Oversampling. Lookahead anticipates peaks. Oversampling reduces aliasing in nonlinear processing and uses more CPU. High Quality reserves a fixed delay at each sample rate, even at zero Lookahead. The host receives that latency.
- **In** adjusts the level feeding the compressor. Drag the footer value vertically or open it for the Input knob and its pan ring.
- **Out** opens Output Gain, the pan ring, L/R or M/S balance, polarity, Auto Gain and Mix. **A** estimates gain compensation from the compression settings on the Wet path. The dot beside Out indicates a correction. Hover over Out to check the amount separately from your trim. At 100% Mix you hear the processed sound. Turn Mix down to bring back the time-aligned dry sound. At 0% the Pre Gate, Input and Output adjustments still apply.
- **Legacy levels** appear when older sessions, host automation or presets use independent Dry and Wet gains. At 100% Mix the original sum plays unchanged. Lower Mix to blend that sum with the dry path. A legacy limiter appears when active. **L** switches it off. Ceiling sets its peak limit, with the ring showing reduction.
- Presets recall Mix and Auto Gain while keeping your input and output trims, pan settings and polarity. A/B and session recall restore the whole signal chain.

In Compact, turn on the Opto High-Pass to edit its frequency. In Vocal, turn on Gate to adjust Gate Threshold. A High-Pass switch paired with Attack affects only the detector filter. Attack stays editable.

## Workflows

### Level a vocal

Choose Vocal and check the quietest syllables. If words disappear, turn Gate off while setting compression. Try Learn Threshold on a louder phrase, then reduce Ratio on the main row for gentler control. Enable Gate only if needed. Raise its threshold slowly and use a modest Gate Range to retain natural breaths.

### Keep a drum bus punchy

Choose Bus. Try 20 ms Attack, 100 ms Release and 3 dB of Max GR. In Detector, enable Low Cut if the kick pulls the whole kit down. Watch for GR to recover between hits. Add Colour for character, then try Post saturation if you want extra edge without changing the detector response.

### Make room for a kick

Insert Comp1 on bass. Route the kick into its sidechain and choose External. Hold the headphones button to verify the kick arrives. Set a short Attack and lower Threshold until each hit makes space. Set Max GR to limit the dip, then adjust Release in time with the groove.

[Saturation off](images/comp1-saturation-off.png) · [Saturation on](images/comp1-saturation-on.png)

## Troubleshooting

| Symptom | Check |
|---|---|
| Learn does not start or finish | Turn on Comp1, raise Max GR above zero and use a Ratio above 1:1. Check Key and playback. If the signal is too quiet, check input level. |
| No GR | Check bypass, Max GR, ratio and threshold. With External and no sidechain, the detector receives silence. |
| Threshold or ratio seems to move by itself | Check Auto Threshold, Follow and host automation. Choose Threshold in the footer and adjust Comp and Ratio separately. |
| Drive is dim | Enable Saturation with the power icon. Its placement selector only chooses where it operates. |
| Colour has little effect | Try FET or VCA with audible GR. Clean and Vocal have no style distortion. |
| The dry path also cuts out | Check Gate placement. Pre gates both paths. |
| Pumping persists after reducing Ratio | Check detector bass, Gate, Hold and any active legacy limiter. Compare one stage at a time. |

## Reference

Host automation calls Max GR **Range**. It calls Low Cut **Detection High-Pass** and High Cut **Detection Low-Pass**.

Initial settings apply to a fresh Clean instance. A preset or style change can replace them.

| Parameter | Range | Initial |
|---|---|---|
| Auto Threshold | On or off | Off |
| Comp / Follow | 0–100% / on or off | 50%, Follow off |
| Threshold / Ratio | −60 to 0 dB / 1:1 to ∞:1 | −18 dB / 4:1 |
| Knee / Max GR | 0–72 dB / 0–60 dB | 6 dB / uncapped |
| Attack / Hold / Release | 0.005–250 / 0–500 / 5–5000 ms | 10 / 0 / 100 ms, Auto Release off |
| Gate | Threshold, Range, Attack, Hold, Release | Off, Pre, −40 dB, 20 dB, 1 / 20 / 100 ms |
| Drive / Colour | 0–24 dB / 0–100% | 6 dB, Saturation off, Post / 100% |
| Input Gain / Pan | ±24 dB / left to right | 0 dB / centre |
| Mix | 0–100% | 100% |
| Legacy Dry / Wet | Off through +12 dB each | Off / 0 dB |
| Stereo Link | 0–100% | Stereo, 100% |
| Lookahead | 0–5 ms | Zero Latency, 0 ms stored |
| Legacy Limiter Ceiling | −30 to 0 dBFS | Limiter off, 0 dBFS |
