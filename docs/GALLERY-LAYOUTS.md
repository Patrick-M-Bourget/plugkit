# Playable Gallery layout audit

With [local plugin checkouts](COMPONENTS.md#review-the-production-editors), the first card on each available plugin page runs its production editor, processor, engine and factory presets against the current PlugKit tree. Use this card for design review. The Gallery supplies deterministic signals and a playhead. Host automation, real sidechain routing and audio playback still need host testing.

Open Presets from the live editor header. Factory should show all bundled presets in stepping order, including those in groups. Select a category or type a name or folder. The first match is highlighted. Move with Up and Down and check that the sound and undo history stay unchanged. Return loads the highlighted preset in one edit and leaves the browser open. A dot marks the loaded preset. Press Escape and reopen to check the loaded row and clear search field. Repeat in the Comp1 and Limiter1 compact windows. The isolated studies retain their small example libraries.

On a live editor, hover the output bars or Tab to the meter. The helper follows the held peaks in dBFS, one per channel. Move up to the lights. Only the strip above the bars clears clip lights on a primary click. Space or Return clears them from the keyboard. In Limiter1, check Input, Output and Gain Reduction. Clicking a meter resets its peak or maximum reduction. The Output number follows the same Ceiling colours in Full, Compact and the metering study. Crossing to another control, hiding the meter or closing help stops the live updates.

Scroll down a tall Gallery page with the pointer over a knob. The page should move without changing the sound. In Output, hold Shift and turn the wheel over Pan, then Gain. Each step moves only the highlighted value by 1% or 0.1 dB respectively. Try the same gesture on the closed footer readout and on a processing ring in the main panel. Undo each step and check both the live editor and its linked study.

On editors with an Output panel, Tab to Output, press Return to open the panel, then press Return on Output Gain. Enter `-3.25 dB`. Check that the study follows, Undo restores both, and Escape in the field leaves the panel open. Repeat on the pan ring with the pointer resting on the gain face. On knobs that toggle power, F2 should edit the amount while Space and Return still switch power.

In each Output panel, enter `3 kHz` for gain. Expect the field to stay open with the text selected and a dB hint. Escape should keep the previous level. In L/R, enter `40 M` on the pan ring, type over the selection with `40 L` and press Return. Check that one Undo restores the prior pan and that gain stays put. In M/S the correction should suggest M or S.

On all six Output panels, move from the gain face to the pan ring and then onto its value. The helper and readout should both follow Pan. Tab to the ring and press an arrow. Check that the value appears briefly and clears when focus leaves. Double-click the readout and enter `40 L`, then check the study and undo the edit. Switch to M/S and try `25 S`. Reverb1 Input stays L/R. Check that the Comp1 Ceiling meter stays passive.

On each card with a pan ring, open Output, narrow the window, then widen it again. Check that the panel stays open and the entire footer fits at 100% scale. Tab to Output. An arrow moves gain by 1 dB and Shift with an arrow moves it by 0.1 dB. Repeat on the gain knob inside the panel and check that both readouts agree. Tab from the knob to its outer ring. Pan right, then left, and check that gain stays put. Reverb1 has matching rings on Input and Output. Help should describe Output until the pointer moves. Set a different gain per product and revisit each page to check that the readout and linked studies follow the correct processor.

Double-click a knob readout in each live editor. Enter an incompatible unit, press Return and check that the original value stays put and the selected text is ready to replace. Correct it and undo once. Try `2k` on EQ1 Frequency, `-18 dB` on Gate1 Depth, `0.22 s` on Comp1 Release and `3 dB` on Limiter1 Gain. Delay1 Time accepts `1/4t` in Sync and `250 ms` in free time. Reverb1 Decay accepts `1650 ms` and `Infinite`.

Check an outer ring independently of its centre. Tab to the ring, press Return, try an incompatible unit and replace the selected text. Use `-4.5 dB` for EQ1 Dynamic Range, `4 dB` for Gate1 Hysteresis, `0.08 s` for Comp1 Hold, `62%` for Limiter1 Release Link or `8 ms` for Delay1 Spread in Single mode. For Reverb1 Shimmer Pitch try `+9 st`, then `+7 st`. The second entry selects a fifth. Verify the brief readout and unchanged face, then undo once. The linked studies follow the edit and undo. EQ1 keeps its fixed band examples independent.

Compare a linked study with its live control at the same dial position and after a double-click. For example, turn off Sync in Delay1 and set the left time to half travel. Both should show about 63 ms. Reset to 375 ms. Switch between Delay1 and Reverb1 to check that Mix resets to 30% and 25% respectively.

| Product | Check in the live editor | How the studies differ |
| --- | --- | --- |
| Noise1 | Choose Monitor, enable Hum in Adaptive mode and Denoise, then Learn. Cancel a replacement and check that the profile survives bypass. Switch to Studio and check the new latency. | The panel and footer attach to the real processor. The Gallery supplies noise alone during Learn and prepares the processor after configuration edits settle. |
| Reverb1 | Drag the Decay wheel and Size satellite, blend spaces, edit the post EQ, then try Freeze and Duck & Gate. | The Space study uses a simplified tank and its own visualizer state. Decay, Freeze, post EQ and mapped controls share edits. |
| Delay1 | Adjust Trail, Field and Frequency, switch Sync, edit taps, change routing and try Freeze. | Tap and Sync flank the lower corners of Time. Feedback sits at the upper right. Dual adds the channel selector above Feel. Frequency uses the shared EQ display with fixed Low Cut and Tone nodes. Drag Tone vertically for Resonance. The live editor shows input and wet spectra. The study shows the same four filter curves without audio, uses a simplified repeat envelope and adds a BPM readout to set the simulated host tempo. |
| Gate1 | Switch Gate and Duck, try the external key, drag timing handles and compare the timing dials. | The studies expose milliseconds. The live processor applies the relative trims, Source and Character. The studies have their own graph history. Detector uses the same two fixed EQ cuts, with a live key spectrum in the production editor. |
| EQ1 | Add bands, edit the dynamics and detection range and open the analyzer and Output settings. | The examples keep independent bands and detector signals so their intended cuts and boosts stay visible. Gain Scale, Bypass and output parameters are linked. |
| Comp1 | Switch between Level, Curve and Detector. Hold the headphones in each. Adjust Ratio and Knee, open Gate and try Compact. | Quick and Detail are prototypes. Picking a Quick source changes the simulated signal and applies starting settings to the live editor. Live Undo restores the settings. The simulated source stays selected. |
| Limiter1 | Raise Gain, drag Ceiling and check Level, VU and Loudness in Full and Compact. | The metering study has a separate history, loudness measurement and monitor state. Matching gain, timing, quality and output controls share edits. |

## Checking a shared interaction

On each editor, adjust Output and press Home with the readout focused. Undo should restore the trim in both places. On editors with pan, press Home on the outer ring and check that gain stays put. Home should leave text editing and modified shortcuts alone.

Compare the Gallery and production editor at the same logical size, palette, parameter values and mode. Use Graphite with Match fill for both colour choices first. Then change the surface, accent and knob ink separately in the Gallery. Verify the assembled editor and isolated study respond together.

- **Output** opens from the gain readout on the six editors with pan. Noise1 adjusts gain directly. Check that the chevron reverses when the panel opens and resets on Escape. Double-click with the panel closed and again with it open. Each reset should preserve the prior panel state. Drag a linked study control, then Undo and Redo from the live header. Both values should move together. Drag through zero and into double digits. Adjacent controls should stay in place. Compare the gain faces with the study on Meters and footer. Try EQ1's Output Pan ring and Reverb1's Input Pan ring. Check that the face keeps showing gain while the ring reports pan. Change the accent and readout colours independently.
- **Comp1** starts in Level. Verify that IN becomes KEY in Detector and headphones work on all three tabs. Choose Follow in the footer and turn Comp. Change Ratio and check that Threshold stays fixed. Undo once. Try the Knee and Max GR rings independently, then compare Auto and Learn. From Detector, switch to Compact. Verify the Level graph, draggable threshold, IN, GR and OUT. Change Style and check the controls flanking Comp. Return to Full and verify Detector is restored. Switching views should preserve window size, scale and wheel value.
- **Delay1** starts in Tape and Single. Switch Sync to compare milliseconds and note values. Turn Spread on the Time ring, switch to Ping-Pong and adjust Cross on the same ring. In Dual, check that the ring no longer takes edits and that switching channels recalls each time. Open Duck & Gate above Mix. Time Change stays in the footer. Start appears only in Ping-Pong. Feel sits beside Time, Resonance beside Tone, and Mirror and In Loop above Pitch. Check that Freeze follows changes in either the live editor or the study.
- **Gate1** opens on Drums with Internal key. Set Threshold to −40 dB and hysteresis to 6 dB. The dashed guide should read −46 dB on ring hover. Dragging either the ring or dashed guide should leave Threshold unchanged. Double-click the ring to reset it. Hover the depth handle and check that Depth alone lights. Switch Key to External and use Listen to compare the key with the main input.
- **EQ1** uses the selected band for all three faces. Switch bands, sweep Frequency and Q, then drag Dynamic Range. The Gain face should keep the static gain while the outer ring and response reflect dynamics. Check that each editable readout clears the dynamics icons and footer.
- **Reverb1** should keep the same decay time when switching visualizer views. Set Input to −6 dB and move the pan ring. Check that both input settings follow edits in the Space study and the editor while Output stays unchanged. Adjust Size, then freeze the tail from the study and release it in the live editor.
- **Limiter1** should show different reduction on alternating peaks. Inspect a hit in Level and check that peak and GR follow the same hit. Change OUT zoom and switch to Compact. Check that the held peak, zoom, Gain and Ceiling survive. Both layouts keep DRIVE, GR and OUT visible. Select VU, change the reference and confirm the needles move independently. Save and reload a session to check the layout, display and reference. In Loudness, check that switching layouts preserves elapsed time and the proposed Gain. Raise Inflate and Clip in Full and check their values below Gain in Compact.

### Small controls

Compare the range and loudness cards to the menus in the live editors. Pick a value on the card, then restore the original from the editor. Check that the other control follows, including the active row and full menu names. In Knobs and rings, compare the plain Wheel, satellite and four corner positions with the assembled examples. Reverb1’s Sync note belongs just outside the upper right of Pre-delay. In Delay1, keep Tap and Sync clear of both the Spread ring and the Dual channel selector.

In both Duck & Gate panels, switch Gate off and check that Duck still responds. In Reverb1, enable Gate, drag Threshold to Auto, and drag the lit Hold ring around the dim Release face. Switch Sync on, choose a beat, then switch back. Hold should return to the previous time in milliseconds. Drag again and check that the stored beat stays unchanged. Repeat in the isolated studies. They use simulated keys. Drag BPM in the Reverb1 Space study or Delay1 Visualizer study to change the simulated host tempo for that editor. Enable Sync in Delay1 first. Double-click BPM to restore 120.

Open EQ1 dynamics, Comp1’s Gate card and Duck & Gate in both time effects. Check the small dials against the refined faces on the main row. In the Comp1 Saturation and stereo study, turn off saturation and adjust Colour on the outer ring of Drive. Check that Drive stays put and that the live editor shows the new Colour value. In Delay1 compare the centre wheel and curved strip with Reverb1. Check that all nine captions line up. Choose a Style dot and check the footer, Low Cut and Tone. Undo once in the live editor to restore all three. Check again with Duck & Gate open at the narrower Gallery width. Tone’s Low Cut ring must stay fully reachable.

### Gate and time effect controls

Use `gate::configurePanel` and `gate::layOutPanel` in the editor and the studies. Keep Timing on the left, Character, Threshold and Depth in the centre and Detector on the right. Check the Low Cut and High Cut readouts with each power switch off and on. Drag the thin ring around Ratio to change Knee without moving Ratio. Switch to Duck to confirm that both dim together, then return to Gate.

Use [TimeEffectActions](../ui/plugkit/ui/TimeEffectActions.h) for the shared IconButton bindings. Sync uses the active accent and follows host automation. Turn Sync on and off from the study and the live editor. The same knob should keep focus, with separate values for milliseconds and beats. Try both channels in Delay1 Dual. In Reverb1, Pre-delay Sync and Gate Hold Sync work independently.

Use `timeEffect::bindFreeze` and `TimeEffectView::freezeBounds` for Freeze. Loading a preset releases Freeze. Delay1 and Reverb1 use the display’s own segmented tabs with the snowflake beside them. Visit each view without opening a menu. Reverb1’s Frequency tab exposes Post EQ and Decay EQ. A quick click latches Freeze and another click releases it. From off, hold for at least 300 ms and release to stop freezing. The lit snowflake and frozen display share the ice colour. Check that releasing restores the selected accent. Keyboard and accessibility activation toggle the latch.

## Window sizes at 100%

Use **Size → 100%** in the Gallery toolbar to compare typography at the same scale. Set each plugin’s footer **UI Scale** to 100% as well. If a preview exceeds the viewport, scroll horizontally or vertically to see the rest. **Fit** uses one zoom factor across all three size tiers, based on the 1200-pixel editor. Smaller windows keep their proportions. Manually widened editors beyond 1200 pixels can shrink further to fit. The Gallery remembers this choice across pages and launches. Switching between Fit and 100% preserves the active editor and its own UI Scale.

The table lists each plugin’s default logical window size. The individual studies can use different layouts from the production editor.

The [PlugKit layout tokens](../ui/plugkit/ui/staple/Tokens.h) set the default size of new instances. Restored windows keep their saved size within the plugin’s resize limits.

| Tier | Editor | Full | Compact |
| --- | --- | --- | --- |
| Small | Gate1 | 960 × 640 | — |
| Medium | Comp1 | 1100 × 700 | Same window as Full |
| Medium | Limiter1 | 1100 × 700 | 960 × 520 |
| Large | EQ1, Reverb1, Delay1, Noise1 | 1200 × 760 | — |

## Checks for future changes

Compare the assembled editor first, then its isolated studies. Exercise the narrow layout, footer scale and full/compact switch where available. Check that edits survive a view change and reach the same controls in the studies. Review rest, hover and disabled renders with independent surface, accent and readout colours. Generated traces and peak values can vary between captures.

### Dropdowns

Run the Gallery binary with `--verify-editors <folder> --menus` for focused menu captures. Each live editor opens UI Scale. Limiter1 also opens Loudness Reading with Graphite and a second palette. Check the transparent corners over the analyzer and the inset highlight around the focused row. Keep the JUCE popup background colour translucent so the window supports transparent corners. Use the surface fill for the menu face and the accent for selection.

For a choice list, open the dropdown with Return or Space. The row with the current value should be highlighted. Press Down once. The highlight should advance from that row while the checkmark remains on the applied value. Escape must preserve both the setting and the undo history. Try UI Scale at 100% in each editor, then the Loudness Reading menu in Limiter1. A custom EQ slope between listed values has no selected row.
