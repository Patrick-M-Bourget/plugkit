# Local power and bypass review

[Product manuals](manuals/README.md) document current behaviour. Use these rules when wiring a production editor or an isolated Gallery example.

## Interaction rule

Comp1 Colour and Noise1 Hum opt into activation on the first edit. Use `PowerToggleAttachment::activateOnEdit` for each linked dial or ring. Keep these controls available while dimmed. A user change and power form one undo step. Hover, cancelled entry, unchanged values, automation and preset recall do not implicitly enable the stage. Explicit power switches still preserve the amount.

Switch off the controls that no longer affect sound. Determine that separately for a knob face, its outer ring, an attached switch and the corresponding graph gestures. Keep the power target and any control needed to enable processing available. Keep stored values and parameter attachments live so automation and preset changes are reflected when the stage returns.

- Use the existing disabled face, dimmed title and quiet arc. Suppress hover glow, resize cursors, numeric entry and scroll edits for inactive values. Keep the power icon legible. Use the help strip to name the reason and the action, for example “Turn on Saturation to adjust Drive.”
- A local switch uses the product accent when active and a neutral resting colour when off. Reserve the fixed red power icon for global bypass. Avoid words on the knob and persistent status badges.
- Tab skips disabled targets. If a control loses availability during an edit, end its gesture, dismiss its editor and move focus to its switch where appropriate. Screen readers should expose the control name, value and disabled state. Only the documented first-edit controls may wake on a deliberate change. Cancelling a drag or switching its target must leave the next control untouched.
- Global bypass keeps the existing header behaviour. The whole editor remains editable while the body dims and meters settle. Release held Solo and Key Listen when their owner disappears or becomes unavailable. A focus change ends a keyboard hold. Keep the explicit latching choices for Unity, Delta and Listen Removed separate. Audition and Freeze change what the user hears. Sync changes the unit or source. Treat these separately from local power.
- Share the dependency logic with isolated studies. Use the same parameter state for a host change, preset, A/B, undo or button click. Check mode restrictions together with power when restoring controls.

## What remains available

| Product | Local power or dependency | Controls that remain available |
| --- | --- | --- |
| [Comp1](manuals/comp1.md) | Click Colour to bypass harmonics. Changing its amount turns it back on. Drag a detector node to activate it. Use the card’s power icon to switch it off. | Space or Return restores Colour. Auto Release uses the Release time. |
| [Gate1](manuals/gate1.md) | Lookahead controls its time. Detector slope needs at least one filter. Duck removes Ratio and Knee. | Moving a filter node enables it. Power lives on its card. Hold the headphones or hold Space with the button focused to listen. |
| [EQ1](manuals/eq1.md) | Band bypass prevents edits in the graph, card, menu and panel. Dynamics bypass disables the range and detector. | Select, navigate, solo, copy, delete or restore a band. Static EQ stays editable with only dynamics bypassed. |
| [Delay1](manuals/delay1.md) | Gate controls threshold and release. | Duck and key routing can work independently. |
| [Reverb1](manuals/reverb1.md) | Gate controls gating. Section bypass disables the entire Duck & Gate card and Duck ring. | Mix and section power remain available. With the section active, Auto can take over Release while Hold stays adjustable. |
| [Limiter1](manuals/limiter1.md) | Target Off hides the reference and difference. | Measurement continues. Auto Release uses the knob as its timing reference. |
| [Noise1](manuals/noise1.md) | Depth switches Hum, Amount switches Denoise and Threshold switches Expand. Hum mode, Frequency, Depth, Q and Harmonics stay editable while dimmed. Changing any of them enables Hum. | With Denoise on, set Amount, Sensitivity, Floor and Algorithm before learning. Learn works with Denoise off in Monitor and Studio. A compatible profile is needed to hear spectral reduction. |

## Regression checks

- Hold the pointer still on a dormant amount while changing the value from the host. Release to keep the host value without activation or an Undo step. Repeat and drag to continue from the new value. Change local power from the host during a press on its symbol. Releasing the old press must respect the new state.
- In a detector, press an inactive node and cancel before moving. Repeat with focus loss and a hidden view. Confirm the next drag starts a new edit. Secondary clicks on a card field leave the filter unchanged.

1. With a non-default value and the mouse over its face, turn power off through automation. Test drag, wheel, reset, arrow keys and typed entry. No edit should reach the host from the disabled control.
2. Exercise any active outer ring by mouse and keyboard. Confirm the underlying face value is unchanged. Turn the section back on and check the previous setting.
3. Repeat with A/B, preset recall, undo, Compact, an open drawer and Gallery studies. Check that focus can always reach the power button and that re-enabling respects other dependencies.
4. Compare Graphite and the product palette at Fit and 100%. Check ring-only hover, readable off states and keyboard focus. Verify audio in a host separately from these editor checks.

## Evidence

- PlugKit source paths include `ui/plugkit/ui/staple/controls/Knob.cpp`, `ParameterRing.h` in the same directory, `ui/plugkit/ui/WetGateBinding.h`, `GateControls.h`, `DetectorActions.h`, `eq/BandPanel.cpp`, `LimiterStrip.cpp` and `dsp/include/plugkit/AutoRelease.h`.
- Product paths include `comp1/plugin/MainPanel.cpp`, `CompactView.cpp`, `Display.cpp`, `comp1/engine/src/Engine.cpp`, and the Gate1, Reverb1, Delay1, Limiter1 and Noise1 `plugin/Body.cpp` files. The live Gallery check captures both saturation states in `gallery/NativeEditorChecks.cpp`.
