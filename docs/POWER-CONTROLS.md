# Local power and bypass review

[Product manuals](manuals/README.md) document current behaviour. This review distinguishes the changes made to Comp1 from proposals for the other products.

## Interaction rule

Switch off the controls that no longer affect sound. Determine that separately for a knob face, its outer ring, an attached switch and the corresponding graph gestures. Keep the power target and any control needed to enable processing available. Keep stored values and parameter attachments live so automation and preset changes are reflected when the stage returns.

- Use the existing disabled face, dimmed title and quiet arc. Suppress hover glow, resize cursors, numeric entry and scroll edits for inactive values. Keep the power icon legible. Use the help strip to name the reason and the action, for example “Turn on Saturation to adjust Drive.”
- A local switch uses the product accent when active and a neutral resting colour when off. Reserve the fixed red power icon for global bypass. Avoid words on the knob and persistent status badges.
- Tab skips disabled targets. If a control loses availability during an edit, end its gesture, dismiss its editor and move focus to its switch where appropriate. Screen readers should expose the control name, value and disabled state. Do not silently enable processing when the user turns a dial.
- Global bypass keeps the existing header behaviour. The whole editor remains editable while the body dims and meters settle. Audition and Freeze change what the user hears. Sync changes the unit or source. Treat these separately from local power.
- Share the dependency logic with isolated studies. Use the same parameter state for a host change, preset, A/B, undo or button click. Check mode restrictions together with power when restoring controls.

## Product findings and next steps

| Product | Current evidence | Recommended action |
| --- | --- | --- |
| Comp1 | Saturation now disables Drive in the main row, compact Drums slot and SAT panel. The separate style Colour ring remains available. Pre/Post still selects routing. | Keep this separation. Clean and Vocal use a character with no Colour contribution. Consider disabling the ring in those styles, with a help hint explaining why. |
| Gate1 | Lookahead already disables its time control. Duck removes the Ratio and Knee adjustment. Detector Listen latches, while Comp1 uses press and hold. | Use Lookahead as the model. Align the headphone gesture with Comp1 or explicitly say “Click again to stop” in the helper. Correct the Depth helper to describe the 90 dB maximum. |
| EQ1 | A bypassed band fades while its parameters remain editable. Shape-based restrictions are separate. | Keep band selection, navigation, delete and power available. If local bypass locks editing, lock panel and graph together. For dynamics-only bypass, leave static Gain and Q working. Preserve an explicit way to reactivate an inactive node. |
| Delay1 | Shared Gate power disables threshold and release. Duck can still work without Gate. | Keep Duck and key routing available. Describe Gate power as Gate only. Keep timing changes, sync and Freeze independent. |
| Reverb1 | The Gate switch and the separate Duck & Gate bypass have different scope. Auto can disable the Release face with Hold still active. | Retain the independent ring. Distinguish the two power scopes in the helper. Check that a section bypass cannot strand a user with no active restore target. Update Shimmer help to include intervals other than rising octaves. |
| Limiter1 | Automatic release uses the selected Release time as a base. Match depends on a loudness target. | Keep Release editable in Auto. Explain the dependency in the helper. Keep Match unavailable without a target and identify which setting enables it. |
| Noise1 | Hum, Denoise and Expand power are connected to processing. Most section controls remain editable with power off. Live quality excludes spectral processing. | First priority after Comp1. Disable each inactive group including its advanced controls. Preserve Quality, Learn and Clear where valid. Combine Hum power with mode restrictions. Explain a missing measurement or pending quality change without locking the recovery path. |

## Regression checks

1. With a non-default value and the mouse over its face, turn power off through automation. Test drag, wheel, reset, arrow keys and typed entry. No edit should reach the host from the disabled control.
2. Exercise any active outer ring by mouse and keyboard. Confirm the underlying face value is unchanged. Turn the section back on and check the previous setting.
3. Repeat with A/B, preset recall, undo, Compact, an open drawer and Gallery studies. Check that focus can always reach the power button and that re-enabling respects other dependencies.
4. Compare Graphite and the product palette at Fit and 100%. Check ring-only hover, readable off states and keyboard focus. Verify audio in a host separately from these editor checks.

## Evidence

- PlugKit source paths include `ui/plugkit/ui/staple/controls/Knob.cpp`, `ParameterRing.h` in the same directory, `ui/plugkit/ui/WetGateBinding.h`, `GateControls.h`, `DetectorActions.h`, `eq/BandPanel.cpp`, `LimiterStrip.cpp` and `dsp/include/plugkit/AutoRelease.h`.
- Product paths include `comp1/plugin/MainPanel.cpp`, `CompactView.cpp`, `Sections.cpp`, `comp1/engine/src/Engine.cpp`, and the Gate1, Reverb1, Delay1, Limiter1 and Noise1 `plugin/Body.cpp` files. The live Gallery check captures both saturation states in `gallery/NativeEditorChecks.cpp`.
