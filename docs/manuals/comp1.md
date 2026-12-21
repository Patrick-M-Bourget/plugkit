# Comp1

Comp1 controls level differences, from gentle vocal levelling to aggressive drum compression. Play a representative phrase and use Learn Threshold to find a starting point. You can also turn Comp to set the amount by hand.

![Comp1 editor](images/comp1.png)

[Shared controls](shared.md) covers presets, A/B, undo, editing values and bypass.

## Quick start

1. Insert Comp1 on your track. Loop a quiet phrase and a loud one.
2. Choose **Style** in the footer. Try Vocal for a voice or Clean for transparent control. Choose first, before editing timing or gates. Vocal also enables Gate and the output limiter. Check the quietest words.
3. Click the magnifying glass at the upper right of **Comp**. Keep playing until **Learn** finishes. The wheel returns to **Manual** and shows the learned threshold in dB. Watch **GR** on louder words. In Full view, drag the Level line down for more compression or up for less. Turning **Comp** instead switches back to the style’s Follow curve.
4. If the result loses punch, lengthen Attack. If the next phrase starts too quietly, shorten Release or Hold.
5. Open Output and match the perceived level to the original. Toggle the header power button to compare at similar loudness.

## Signal flow

The optional **Pre Gate** acts on the input before it splits into Dry and Wet. The Wet path passes through Pre saturation if selected, compression, the optional Post Gate, style Colour and Post saturation if selected, then Auto Gain. Dry and Wet meet before output gain, pan, phase and the final optional limiter. Comp1 aligns the parallel paths in time.

The detector decides when to compress. With Internal it listens to the track. With External it follows the host sidechain. Detection EQ shapes the trigger, leaving the main audio’s frequency balance alone. The Gate shares the detector source and EQ settings.

Global bypass crossfades to the dry input, retaining processing latency. Local power buttons affect only their own stages.

## Controls

### Learn Threshold

[Learning in Full](images/comp1-learning.png) · [Learning in Compact](images/comp1-compact-learning.png)

Choose the style and key first. Click **Learn Threshold** in Full or Compact and play a typical loud passage. The wheel shows progress. Click the same corner again to cancel. Switching between Full and Compact keeps the measurement running.

Learn measures three seconds of active signal through the detector, including its EQ. With External selected, play the sidechain too. Silence pauses progress. If too little signal arrives within 15 seconds, the settings stay unchanged. Closing the editor or changing processing settings cancels the measurement.

Learn aims for about 3 dB of reduction on louder moments, subject to Range and the available threshold limits. Actual GR also depends on timing and the material. It keeps the current ratio, switches Follow off and sets a fixed threshold. Quiet sections stay quiet without the threshold chasing them. Use Undo once to restore the previous settings.

**To keep the learned setting**, fine-tune Threshold in Level or in the Full view drawer. Turning Comp re-engages Follow and replaces the learned operating point. Auto Gain and Auto Release keep their own settings.

### Comp wheel, Follow and manual editing

[Manual threshold in Compact](images/comp1-compact.png)

**Manual** shows the current threshold in dB in Full and Compact. Dragging **Comp** engages **Follow** and shows the amount as a percentage. To edit only Threshold, use the line in Full view’s Level display or the drawer fader. Each style has a curve that maps the wheel’s percentage to a combination of Threshold and Ratio. A larger percentage gives more compression.

Use the chevron beside **Comp** to open the drawer. Drag the Threshold fader down for more compression or raise Ratio for stronger control above threshold. Touching either switches to manual control. The **Knee** ring around Ratio softens the transition. It stays independent of Follow.

Turn Follow off to keep the current effective threshold and ratio as editable values. Turning it back on finds the nearest threshold on the style curve, so the ratio may change. Follow and Auto Gain are separate. For host automation, choose one approach per passage. Automate Comp with Follow on or automate Threshold and Ratio with Follow off.

### Main row and displays

| Control | What to listen for |
|---|---|
| Attack | Shorter times catch peaks. Longer times preserve the leading edge of a note. |
| Release | Sets recovery speed. The **A** button adapts recovery to the signal, extending the base time after sustained compression. |
| Hold, on the Release ring | Delays recovery. Use a little to reduce flutter between closely spaced peaks. |
| Range | Caps compressor gain reduction. At zero there is no compressor reduction. The maximum removes the cap. |
| Drive | Sets the level into the separate saturation stage. Enable it with the power icon above Drive. |
| Colour, on the Drive ring | Adds the style’s own distortion as gain reduction grows. It works independently of Saturation. Clean and Vocal use the Clean character, which adds none. |

**Level** shows the signal over time. Drag the threshold line to set compression. The dashed Gate line appears when the Gate is on and its threshold is in view. **Curve** shows how the input maps to output. Use it to judge knee and ratio. **Detector** edits the trigger filters over the input and compressed signal spectra. **GR** shows compressor gain reduction in dB, increasing downward. **OUT** shows output level. Check the output limiter separately if peaks sound flattened despite little GR.

### Gate and saturation

Open **Gate** above Attack and switch it on. Set the gate threshold with the vertical fader. Range limits how far quiet passages drop. Attack controls opening speed. Hold on the Release ring delays closing. Release smooths the fade. Turning the Gate off keeps its settings.

- **Gate Pre** affects both Dry and Wet. **Gate Post** affects only Wet, after compression. With Internal, Post listens to the compressed signal. For parallel compression, use Post to leave the dry performance intact.
- **Saturation Pre** feeds the saturated sound into the compressor and its internal detector. **Saturation Post** adds texture after compression. Use the footer selector to choose placement. The power icon controls Drive, independently of placement. Switching off preserves Drive’s setting. In Compact, open the SAT readout for the switch, placement and Drive. Turning Saturation off disables Drive in both views. The Drums slot follows the same switch.

### Key and Detector

Set **Key** to Internal or send another track to Comp1’s sidechain and choose External. Select **Detector** and hold the headphones beside the view tabs to hear the filtered key. With the button focused, hold **Space**. Release to return to the mix. The audition is temporary.

In **Detector** choose Low Cut, Free Band or High Cut. Low Cut is the high-pass filter and High Cut the low-pass. Click a dim handle to inspect its saved values. Turn on the selected band with its power control before editing. Turning it off keeps the settings. Drag the handles to change frequency and the free band’s gain. Scroll over Free Band or Alt-drag vertically to change Q. Use the parameter readouts for precision. A high-pass reduces triggering by bass, and a low-pass reduces triggering by treble. Use a bell or shelf on the free band to favour or de-emphasize a region. Narrow a bell with higher Q. Press Return to accept a typed value or Escape to cancel.

### Style and Compact view

Choosing a style in the editor loads a starting compression response and turns on Follow and Auto Gain. It also resets Colour, the Gate and the output limiter. Vocal enables both Gate and Limiter. Other styles switch them off. Check these stages when comparing styles. Undo restores the previous settings. Saturation and its placement are separate choices.

Use the footer view icon to switch to Compact. The centre Comp control stays available. The surrounding controls change with Style. Switch back to Full to reach the rest of the settings.

| Style | Compressor character | Compact left controls | Compact right controls |
|---|---|---|---|
| Clean | Clean | Attack, Knee | Release, Auto Release |
| VCA | VCA | Attack, High-Pass switch | Release, Auto Release |
| FET | FET | Attack, Colour | Release, Hold |
| Opto | Opto | Colour, Range | High-Pass frequency and switch |
| Vocal | Clean | Gate Threshold and switch | Release, Auto Release |
| Instrument | Opto | Attack, Knee | Release, Auto Release |
| Bus | VCA | Attack, High-Pass switch | Release, Auto Release |
| Drums | FET | Attack, Hold | Drive, Saturation switch |

### Stereo, quality and output

- **Stereo** applies compression to both channels. At 100% Link both follow the larger reduction. At 0% they respond independently, which can shift the image. Mid processes the centre and Side the difference. Link applies in Stereo. Mono uses a single channel.
- **Zero Latency** suits tracking. Switch to **High Quality** for Lookahead and Oversampling. Lookahead anticipates peaks. Oversampling reduces aliasing in nonlinear processing and uses more CPU. High Quality reserves a fixed delay at each sample rate, even at zero Lookahead. The host receives that latency.
- **Output** opens Dry, Wet, Auto Gain, gain, pan, phase and limiter controls. Auto Gain estimates compensation from compression settings on the Wet path. Match by ear afterwards. Dry and Wet have separate gains, so summing them can raise output level. Use **A** for Auto Gain and **L** for the limiter. Turn the Ceiling knob to set the limit. Its outer ring shows limiter gain reduction. Zero Latency limits sample peaks and High Quality limits true peaks.

In Compact, turn on the Opto High-Pass to edit its frequency. In Vocal, turn on Gate to adjust Gate Threshold. A High-Pass switch paired with Attack affects only the detector filter. Attack stays editable.

## Workflows

### Level a vocal

Choose Vocal and check the quietest syllables. If words disappear, turn Gate off while setting compression. Try Learn Threshold on a louder phrase, then open the drawer and reduce Ratio for gentler control. Enable Gate only if needed. Raise its threshold slowly and use a modest Gate Range to retain natural breaths.

### Keep a drum bus punchy

Choose Bus. Try 20 ms Attack, 100 ms Release and 3 dB Range. In Detector, enable Low Cut if the kick pulls the whole kit down. Watch for GR to recover between hits. Add Colour for character, then try Post saturation if you want extra edge without changing the detector response.

### Make room for a kick

Insert Comp1 on bass. Route the kick into its sidechain and choose External. Hold the headphones button to verify the kick arrives. Set a short Attack and lower Threshold until each hit makes space. Set Range to limit the dip, then adjust Release in time with the groove.

[Saturation off](images/comp1-saturation-off.png) · [Saturation on](images/comp1-saturation-on.png)

## Troubleshooting

| Symptom | Check |
|---|---|
| Learn does not start or finish | Turn on Comp1, raise Range above zero and use a Ratio above 1:1. Check Key and playback. If the signal is too quiet, check input level. |
| No GR | Check bypass, Range, ratio and threshold. With External and no sidechain, the detector receives silence. |
| Threshold or ratio seems to move by itself | Check Follow and host automation. Open the drawer to edit either manually. |
| Drive is dim | Enable Saturation with the power icon. Its placement selector only chooses where it operates. |
| Colour has little effect | Try FET or VCA with audible GR. Clean and Vocal have no style distortion. |
| The dry path also cuts out | Check Gate placement. Pre gates both paths. |
| Pumping persists after reducing Ratio | Check detector bass, Gate, Hold and the output limiter. Compare one stage at a time. |

## Reference

Host automation calls Low Cut **Detection High-Pass** and High Cut **Detection Low-Pass**.

Initial settings apply to a fresh Clean instance. A preset or style change can replace them.

| Parameter | Range | Initial |
|---|---|---|
| Comp / Follow | 0–100% / on or off | 50%, Follow off |
| Threshold / Ratio | −60 to 0 dB / 1:1 to ∞:1 | −18 dB / 4:1 |
| Knee / Range | 0–72 dB / 0–60 dB | 6 dB / uncapped |
| Attack / Hold / Release | 0.005–250 / 0–500 / 5–5000 ms | 10 / 0 / 100 ms, Auto Release off |
| Gate | Threshold, Range, Attack, Hold, Release | Off, Pre, −40 dB, 20 dB, 1 / 20 / 100 ms |
| Drive / Colour | 0–24 dB / 0–100% | 6 dB, Saturation off, Post / 100% |
| Dry / Wet | Off through +12 dB each | Off / 0 dB |
| Stereo Link | 0–100% | Stereo, 100% |
| Lookahead | 0–5 ms | Zero Latency, 0 ms stored |
| Limiter Ceiling | −30 to 0 dBFS | Limiter off, 0 dBFS |
