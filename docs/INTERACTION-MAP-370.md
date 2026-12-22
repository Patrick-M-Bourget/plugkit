# What am I hearing?

The first priority is being able to answer that question with the helper closed. Keep temporary listening under the pointer, persistent comparisons in a stable location, and processing switches on the controls they own.

## Ready for review in Gallery 370

- **Noise1** guides a first capture from Quality to Learn to Amount. An unsuccessful first capture can be dismissed. A failed replacement keeps the existing profile. Clear Profile is explicit and undoable. Listen Removed changes to Stop Listening and the output meter reads REMOVED.
- **Limiter1** names Unity, Delta or both beside the held loudness readings, including Compact. The Meter selector now fits its full value.
- **Comp1 Full, Gate1, Delay1 and Reverb1** distinguish a disabled external bus from silence. No bus leaves External selected. EQ1 provides the same routing diagnosis in its dynamic band's help. An enabled bus cannot tell us whether a track is sending audio.

## 1 · Make listening predictable

Try the following in the existing controls first. The symbols below are proposals. The screenshots show the current editors.

| Intent | Control | Gesture and feedback |
|---|---|---|
| Hear a source | Headphones beside the source | Hold the button or Space. Releasing restores the mix. Name the source in help and accessible text. |
| Hear what changed | Δ in the existing toggle | Click to stay in difference mode while adjusting. Click again to exit. Keep Delta or REMOVED visible by the meter. |
| Compare levels | = in Limiter1’s Unity toggle | Click independently of Δ. Keep Unity visible while active. Unity only attenuates louder output. |
| Change the sound | Existing power or A | Power enables processing. Output Auto Gain changes the processed level. Keep both separate from comparison. |

**First trial** — compare the labelled Limiter1 footer against = and Δ at the smallest supported width. Keep the two targets fixed, at least 28 logical pixels wide, with pressed state, keyboard activation and full accessible names. Ask a first-time user to match level, hear the difference, then return to normal before export. If = suggests reset or users cannot find level matching, retain Unity and use Δ alone. Keep the combined state possible. Check the chosen fonts contain both symbols.

**Second trial** — use Δ for Noise1 only if the user can still identify Listen Removed without help. Retain the visible Stop Listening action during audition. Noise1 ignores Mix during this comparison. Limiter1 uses a gain-adjusted reference and allows Unity at the same time. Explain the actual signal in each guide.

## 2 · Give each switch one clear owner

Test the Gallery power-in-face knob on **Comp1 Drive** first. It can remove the floating Saturation switch. Leave Colour on its independent ring. A powered-off face must still offer a clear way back on. Disable movement, wheel and value entry for Drive alone, retain its value and let Colour keep working.

Before adoption, resolve the existing face glyph competing with power, a double click producing two toggles, and disabling the whole knob taking away the power target. Separate power activation from drag and reset. Test Space or Return for power, F2 for value entry, Shift for fine adjustment and a single undo step per action. Keep the corner switch if this costs direct access or makes the face ambiguous.

Leave Noise1’s switches beside Hum, Denoise and Expand because each owns several controls. Keep global bypass in the header. Do not add on/off parameters for continuously variable amounts such as Clip or Inflate.

## 3 · Use a short arc where its ends explain the adjustment

Compare **Ratio with Hard–Soft Knee** in Gate1 and Comp1 against the current full ring. A short ArcSlider gives the endpoints meaning, but offers less travel. Test the existing 14 px hit band and endpoint labels at minimum width, including Gate1 Duck. Preserve precise numeric editing, Alt-drag, keyboard access, reset and independent hover. Keep the full ring if the shorter gesture loses precision.

A second candidate is Gate1 Character beside timing, with Tight and Natural at the ends. It moves Attack, Hold and Release together. Only retire its footer control if a user can discover that relationship and still trim each time. Test one alternative at a time.

Keep full rings for dynamic range with live reduction, pan, Q and precise time controls. Leave Width on the main panel in Delay1 and Reverb1. Adding it to Mix would restore a duplicate.

## Suite review order

| Plugin | Task to test | Next change to evaluate |
|---|---|---|
| Limiter1 | Match loudness, inspect changes, return to export | Test = and Δ first in Compact, then Level, VU and Loudness. Check both on together and held readings returning to live. |
| Noise1 | Learn a replacement, recover a failed take, hear removed sound | Test Δ with REMOVED and explicit exit. Keep Learn separate from audition. |
| EQ1 | Solo a band and audition its detector | Preserve detector priority. Show which source owns the headphones and restore the correct source on release. |
| Comp1 | Hear the filtered key and compare saturation at constant Colour | Trial face power on Drive. Keep Key Listen beside the views. |
| Gate1 | Confirm the trigger and shape the opening | Compare the Knee arc with the existing Ratio ring, then review Character separately. |
| Delay1 | Route vocals to duck repeats | Keep Key Listen by Freeze. Replace the large missing-bus overlay with inline recovery guidance if the graph stays understandable. |
| Reverb1 | Check the same send while a tail rings | Mirror Delay1’s feedback. Verify the tail continues while listening and returns on release. |

## Release checks

1. Exercise the production editors in Gallery at minimum and default sizes, 100% and Fit, with Graphite and independent accent and readout colours. Inspect the matching isolated controls. Active states must remain readable without colour or hover.
2. Use mouse and keyboard. Release a held audition outside its button, change focus, close the editor and engage bypass. Check for stuck listening, unexpected parameter writes and accidental resets. Verify latched modes separately across preset changes and session reload.
3. In a DAW, compare disabled bus, enabled silence and a real external send. Check audible routing, level matching, normal playback and a short export after exiting comparison. Gallery uses generated input and runs silently.
4. Update the shared study, production editor screenshots, help and guide together. Remove a superseded control only once its replacement passes the same tasks.
