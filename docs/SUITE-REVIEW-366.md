# Suite review · Gallery 366

**Start with Noise1’s first minute and the monitoring controls.** A user can recover from an awkwardly placed knob by looking around. It is much harder to recover from deleting a good noise profile, printing the difference signal or tuning a detector that has no signal.

The review covers seven production editors, their linked and simulated studies, all nine shared Gallery pages, the nine guides and the shared control inventory. We inspected the layouts at rest and rendered rest, hover and disabled states. Gallery uses generated inputs. The priorities below reflect the cost of a mistake and code paths we could verify. We have no listening-panel or user-frequency data. Check DAW routing, export and accessibility with real hosts before changing audio behaviour.

## What changed in this pass

- Tab reaches the help chevron after UI Scale. Return or Space toggles it. The Tooltips study now demonstrates the value and explanation of the same knob.
- Comp1 Compact uses Max GR and Low Cut. Switching from Attack to Vocal Gate Threshold clears the millisecond parser so a negative dB value works.
- Delay1 Time and Reverb1 Pre-delay explain the synced note duration at the current tempo. The helper refreshes while the pointer stays put. EQ1 refreshes the Auto Gain estimate after a sample-rate change.
- Noise1 explains whether Clear dismisses an error or removes a retained profile. The shared guide documents audition controls and missing external keys.
- Removed the duplicated Input/Output example from Meters, the second Delay1 timing row and the three-control Gate1 panel. The Comp1 Quick prototype runs only without a live editor. The separate Gallery Source exercise still applies a profile in one undoable operation.

## 1 · Prevent silent mistakes

| Task | What can go wrong | Smallest useful change | How to check it |
| --- | --- | --- | --- |
| Recover a Noise1 measurement | After a failed first capture, Clear dismisses the error. After a failed replacement the same word can delete the good profile. | Use **Dismiss** for an empty error and **Clear Profile** when data exists. Keep the previous profile visible as active during recovery. Use the existing button. | Learn a clean profile, retry with clipped audio, undo a deliberate clear. Repeat with no prior profile. Check the smallest width. |
| Start Noise1 | Live opens with several dim sections. Users seeking hiss removal must discover Quality before Learn. | Give the existing status line one actionable instruction for the current state. In Live, name Monitor and Studio. After capture, point to Amount or Denoise power. Keep Hum and Expand independent. | Remove hiss from a spoken phrase without opening a guide. Switching Quality must still respect pending host latency changes. |
| Confirm what will print | Limiter1 Unity and Delta survive editor close. Noise1 Listen Removed is latched. The headphones elsewhere are generally held. | Keep the existing On labels. Test a persistent cue next to the affected meter while auditioning. State whether the output is compensated, removed or normal even with help collapsed. Avoid resetting anything automatically on close. | Reopen with each mode active, test bypass and return, then export in a host. Verify the indication against the actual file. |
| Diagnose an external key | A missing sidechain leaves Gate1 and wet gates open. Comp1 receives silence and EQ1 gets no trigger. A connected silent send is different. | Use the existing Key selector and helper to identify an unavailable bus when the host exposes that information. Keep the current fail-safe behaviour. Never infer disconnection from a low meter. | Compare disconnected, routed silence and a pulsing source in each host. Verify the main signal, key audition and GR separately. |

## 2 · Simplify the job in each editor

| Editor | Keep | Next refinement |
| --- | --- | --- |
| [EQ1](manuals/eq1.md) | Direct graph editing and the dynamic band drawer | Unify the pinned node card and the Band 3 exercise around one example state. Keep the production editor flat on first open. Make the card exercise show which filter shapes support slope. |
| [Comp1](manuals/comp1.md) | Central threshold, visible Ratio and the independent Max GR limit | Distinguish Learn once, continuous Auto and linked Follow in the existing help. Show which settings a Style change replaces before selection. The separate Source exercise changes many settings and should stay out of the product. |
| [Gate1](manuals/gate1.md) | Threshold in the middle, Ratio on the face and Hysteresis on the ring | Distinguish **Source** as a starting setup from **Key** as audio routing. Check that a user can change routing without resetting timing. Keep Gate and Duck in the same control. |
| [Delay1](manuals/delay1.md) | Time, Feedback satellite, Style dots and one Tone graph | Keep Time Change and Start in the footer. Use the four-pass curve to teach Resonance. Consider retiring the extra loop painter if it adds no information beyond Frequency. |
| [Reverb1](manuals/reverb1.md) | Decay, spectral decay multipliers and the editable Tail | Keep Post and Decay as editing layers. Show a short task in the helper when changing layers. Cut bass on the way in for an immediately boomy sound or shorten Low Decay when bass lingers. |
| [Limiter1](manuals/limiter1.md) | Gain first, Ceiling on the output meter and secondary timing in the drawer | Keep **DRIVE** because it includes gain before limiting. Separate the monitoring purpose of Unity and Delta from the render-changing Auto Gain. Test moving the experimental fader tray out of the product page. |
| [Noise1](manuals/noise1.md) | Three independently useful processes and one row | Fix Clear and the Live handoff first. Keep the Detection and Timing drawers local. Show an Algorithm choice only with an explanation of what enables it. |

## 3 · Consolidate the Gallery and shared controls

The strongest remaining duplication is a full Limiter1 simulation in **Complete editor**, **Plugin footer** and **Limiter1**, alongside the real editor. Each copy can show a different signal, preset state and timing. Keep one shell example under Complete editor with the documented footer controls. Let Plugin footer link to it. Retain the production Limiter1 and its individual studies. Preserve existing page links until the replacement is verified.

| Gallery area | Decision for the next pass |
| --- | --- |
| Complete editor and Plugin footer | Merge the repeated editor example. The real footer trays, selector, view switch and scale are enough to practice the individual tasks. |
| Meters | Keep calibrated VU, stereo peak/RMS and gain reduction examples. Move the experimental Limiter1 fader and horizontal loudness alternatives here only if they test a distinct interaction. |
| Switches and tabs | Prefer SegmentedSwitch for visible peers, FooterSelector for a named footer choice and ChoiceChip for an in-graph choice. Treat ViewSelector with navigation arrows as optional legacy behaviour. |
| Knobs and rings | Keep Knob for ordinary values. Use Wheel for a central control with satellite, dots or corner actions. Compare attached versus metering rings. Remove a visual example only when its gesture and state are represented elsewhere. |
| Tooltips | Keep numeric entry floating and explanations in the strip. Test a compact width with a long value, typing, keyboard focus and a disabled target. |
| Noise spectrum | Keep the deterministic synthetic sample. Label its different signal clearly and link to it from Noise1. The live Hum panel and footer already share the real processor through NoisePreview. |
| Icons and Tokens | Show roles and product usage beside tokens. Flag icons with no production caller before deleting exported names. Preserve independent surface, accent and value ink. |

A direct source scan found no references to FooterAdvanced, DisplayTray or ViewSelector in the seven product plugin directories. DisplayTray and ViewSelector still have examples. Check indirect consumers, templates and external API compatibility before retiring public headers. Keep FooterSelector as the labelled wrapper around ChoiceChip. Keep ViewSwitch for layout only. Give the existing wet gate and time-effect bindings responsibility for shared hold, release, bypass and teardown behaviour before adding another custom controller.

## Validation order

1. Run each task at 100% and minimum width with help open and collapsed. Start from factory state, edit once, Undo, Redo and reopen.
2. Repeat with Tab, Shift+Tab, Return, Space and Escape. Verify focus after switching views, hiding controls, changing style and closing drawers.
3. Compare the live editor and isolated study in both directions. A graph gesture should be one edit. A layer change should leave the sound alone.
4. Check every page at rest, hover and disabled. Repeat with a non-default accent, surface and ink. Compare names to the guide, including mode-dependent units.
5. Validate render-sensitive items in a DAW with real sidechains, tempo changes, silence and an offline bounce. Listen at matched output and check the delivered file.
