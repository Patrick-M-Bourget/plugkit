# Seven plugins, one way to work

**Recommendation • Start with the decisions that can undo a mix.** Make it obvious what will change, what the user is hearing and how to get back. Then bring the paired editors closer together. Keep the existing visual language and the different reasons musicians reach for each tool.

## 01 / Review brief

Imagine a vocal that jumps forward, gets harsh on one word and disappears behind its own reverb. The engineer wants to finish the phrase while it is still looping. They need to identify the offending sound, make one change, compare at a similar level and keep the result. Every time they have to remember what a dot resets, which signal a headphone icon plays or why an arc will not move, the software interrupts that loop.

**First review milestone.** A producer should be able to move from Gate1 to Comp1, audition the same trigger, remove low-frequency spill, adjust the amount and compare without opening a manual or accidentally resetting their timing. Repeat that standard for a vocal send in Delay1 and Reverb1, then for cleanup in Noise1 and delivery in Limiter1.

**Scope.** All seven product guides, the index and Shared controls, Gallery 261 production-editor captures, current editor and shared-control code, selected processor paths and existing tests. The baseline includes the local monitoring pass after the power merges. The prior live checks establish that the editors run. This review traces workflows and identifies risks. It does not establish how frequently people encounter them. No new listening panel, DAW bounce, accessibility study or timed user test was performed. Exact values below are source findings or proposed test inputs. Success thresholds are proposals.

### Decisions for review

| Decision | Recommended direction | Trade-off |
| --- | --- | --- |
| What can a single click replace? | Keep sound-shaping defaults. Call out the affected settings before selection and retain one-step Undo. | Preserves familiar results. Deliberate audition of a different style still requires comparison or Undo. |
| What should a dim control do? | A bypassed target can be inspected and restored. A valid setting with no effect at the current amount remains editable. | Changes today's off-filter editing in Comp1. Test that case first. |
| How similar should pairs become? | Use common names, positions and gestures for the same task. Preserve different parameter laws and routing. | A few different ring assignments remain. Moving established parameters costs more than it saves. |
| What should survive closing an editor? | A held audition must end. Retain existing latched-mode behaviour for now and expose it clearly. Evaluate Limiter1 Delta separately in a DAW. | Avoids changing the audio when a window closes. A latched difference signal still requires an explicit exit. |
| What gets built first? | Approve the accuracy fixes and a Gallery comparison of detector workflows. Defer new controls, processing changes and global layout moves. | Reduces risk and leaves later decisions reversible. |

## 02 / The highest-value fixes

### A selector can replace much more than its label

A count of writes in the editor commands reveals four different meanings of a short selector. Counts include the selected value and describe the write list. Some values may already match. These are distinct from direct host automation.

| Editor action | Scope in current code | Suggested help before choosing |
| --- | --- | --- |
| Comp1 Style | Up to 22 entries including Follow, Auto Threshold, Auto Gain, timing, Gate, output limiter and ceiling | “Loads a starting setup, including Gate and Limiter. Undo restores yours.” |
| Gate1 Source | 14 entries including timing trims, Ratio, Knee, Hysteresis, key filters and Lookahead | “Resets response and filters and switches Lookahead off. Keeps Threshold and Depth.” |
| Delay1 Style | 3 entries including Low Cut and Tone | “Loads the style and both filter settings.” |
| Limiter1 Style | 3 entries including Attack and Release | “Loads the style’s Attack and Release.” |
| Reverb1 Space | Morphs between spaces while preserving other knob settings | “Drag to blend spaces. Your other controls stay put.” |

**Design rule.** One choice that writes a group should behave like one transaction. Use the current help strip on focus and on menu navigation. When a label already explains the action, keep it short. Test click, dots, keyboard, arrow stepping and Undo. Keep the existing host names, IDs, choice order, saved values and automation semantics. No extra confirmation dialog on a musical choice.

**First test.** In Gate1 set a custom detector cut, timing and Lookahead. Select Vocals, then Undo. Check every touched value, latency notification, graph and helper. In Comp1 choose Vocal and verify Gate and the output limiter even with their panels closed. In Delay1 audition a Style dot after tailoring the loop filters. In Limiter1 compare a UI style pick to a host Style write. The latter must leave timing alone.

### A knob should tell the truth about the next movement

A manual threshold in dB on Comp1’s centre wheel looks like a threshold control. The next movement can engage Follow and change Ratio too. In Comp1 Output, the manual says to turn a ring that is actually a meter. In Delay1 a single ring changes jobs between stereo modes. The graphics are close enough that the distinction must survive a glance, keyboard use and a change of palette.

| Target | At rest | On hover or focus | When unavailable |
| --- | --- | --- | --- |
| Face | Existing glyph or value and primary arc | Highlight the face alone. Show the effective value with unit. | Dim only the face and name. Leave a valid ring reachable. |
| Editable ring | Thin arc with its own endpoint | Accentuate the ring alone. Name the parameter in the strip and show its value. | No grab cursor, glow, write or fall-through to the face. |
| Meter | Moving trace without an editable endpoint | Describe the reading in help. No edit cursor or spurious Tab stop. | Let it settle. Retain any separate stored parameter. |
| Wheel satellite and dots | Secondary knob and discrete choices | Show the satellite value or name the choice before committing. | Disable only the unavailable target. |
| Footer value | Stable unit and alignment | Vertical drag for continuous values. Chevron for menus or panels. Explain dual actions. | Keep the restoring action visible. Give the reason on the nearest reachable control. |

**Practical exception.** Zero Shimmer can still accept a pitch for later. A disabled Saturation stage cannot take Drive edits. A display-only ceiling meter must never grab a gesture. This distinction is more useful than dimming every control that currently produces no sound.

### Monitoring should have an obvious exit

| What the engineer wants | Existing behaviour to preserve | Improvement to review |
| --- | --- | --- |
| Hear the trigger briefly | Hold headphones in EQ1, Gate1 and Comp1. Focused Space works in the local pass. | Keep key audition in a predictable display position. Name EQ1’s band Solo and detector separately. Test lost focus, hide, preset load and editor close. |
| Hear the difference over a whole phrase | Noise1 Listen Removed and Limiter1 Delta latch. Their calculations and exit rules differ. | Keep a persistent active treatment on the existing switch, even with help collapsed. Show the monitored signal where the meter actually measures it. |
| Compare level | Limiter1 Unity attenuates louder output. EQ1, Comp1 and Gate1 have different Auto Gain methods. | Give each one a one-line explanation of where it acts. Keep Output trim available. Never promise equal perceived loudness. |
| Sustain an effect | Freeze supports a short click to latch and a hold to audition. Infinite in Reverb1 admits new material. | Keep the snowflake and active treatment. Explain how to stop a sustaining tail, including when bypass is already on. |

**Do not silently change render behaviour.** Closing Noise1 ends Listen Removed. Limiter1 can keep Unity and Delta engaged after the editor closes. First verify the actual audio and meter routing in real-time and offline hosts. Compare keeping the current policy with making Delta cancel on close. A window closing during playback must not unexpectedly raise the level. Keep this decision separate from UI copy and never assume an offline render can be reliably detected.

## 03 / Dynamics and EQ

### Comp1 • Level a vocal without losing the quiet words

**Finding.** The main wheel shows Manual and a dB value in Full. Compact can show Manual alone. The rotary action maps to a percentage, while the graph and drawer edit actual threshold. The top-right CLEAN legend repeats the footer when the names coincide. The five-knob row already gives the editor a clear centre.

**Proposed.** Keep the wheel as an amount macro. Use the same effective threshold and Manual indication in both views, and percentage while following. On focus say “Turning Comp engages Follow and adjusts Threshold and Ratio. Drag the line for Threshold only.” Show the affected pair in the existing readouts while editing. Keep the drawer for Ratio and Knee. Avoid a second mode selector. Remove the character legend only where it duplicates a visible value. For a style such as Vocal, convey the underlying Clean character through Style help.

**Reduce silent edits.** In Clean and Vocal the Colour ring can look useful although that character contributes no distortion. Explain this in the ring help and test a subdued inactive treatment. Keep the stored setting intact. Keep Colour independent of Drive power for characters where it works. In Compact, make the SAT readout visibly openable while Drive is off. Name the output toggles Auto Gain and Limiter in focus text.

**Acceptance.** Choose Vocal, hear the quietest word, find Gate, make a small Comp move, edit just Threshold, then restore Follow. The user can predict what happens to Ratio, see the same state after switching views and recover the prior settings with Undo. Verify the eight Compact style mappings, especially VCA/Bus where the switch beside Attack controls a filter.

### Gate1 • Remove spill while keeping ghost notes

**Finding.** Gate1 uses Level and Detector with headphones next to the tabs. Comp1 uses Level, Curve and Spectrum with headphones on the opposite edge of the editor. Gate1 calls the cuts Low Cut and High Cut. Comp1 calls them High-Pass and Low-Pass. Gate1 Source is a starting response. Key controls the input that triggers the effect.

**Proposed.** Keep Gate1’s smaller size, single row and prominent Ratio. In Comp1 test “Detector” in place of “Spectrum” and put audition beside the view selector. Use Low Cut and High Cut on both displays. Include the technical synonyms in help, search and manuals. Keep Comp1’s Free Band and independent slopes. Preserve Gate1’s shared slope. Use “Style” for the response choice in a Gallery comparison, retaining Gate Source in automation. Leave Key for routing.

**One interaction to resolve.** Comp1’s detector handles can move an off filter while its audio stays unchanged. Gate1 uses the EQ band model. Compare the two with both filters off. Recommend allowing selection of the dim node, exposing its power action and requiring explicit enable before editing. Never activate a filter just because a drag crossed it. Test the readout, mouse wheel, keyboard and graph together.

**Acceptance.** Use the same kick-and-snare loop in both plugins. Cut bass from the trigger without changing the audible track’s tone. Hold and release headphones. Confirm no audition survives a page change. Switch Gate to Duck, preserve Ratio and Knee, return to Gate, then repeat with a disconnected external key and a connected silent key.

### EQ1 • Tame one harsh note without dulling every phrase

**Finding.** An active dynamic band can show two power buttons, two headphone targets, two × actions and a chevron. One × clears dynamics and another deletes the band. Turning the range to zero, bypassing dynamics and clearing dynamics have different consequences. A user working by location alone can destroy a useful setup.

**Proposed.** Keep the graph and floating panel. Put the band's power and Solo with its identity, the detector headphones inside the open drawer and the dynamics bypass by its range. Test moving Clear Dynamics to the existing band menu. Leave Delete at the band edge. Explicitly name the target on focus before an irreversible-looking click. Use the existing ring readout for signed range and a distinct moving arc for actual correction. Avoid another label row.

**Acceptance.** Make a +2 dB Bell with −5 dB range at 100% Gain Scale. The maximum cut reaches −3 dB. Bypass dynamics to hear the static +2 dB, then restore it without losing the detector. Check Band versus Free, multi-selection including a bypassed band, overlap at the screen edge, and an accidental Clear followed by Undo.

## 04 / Time and space

### Delay1 • Make a vocal throw that leaves room for the next line

**Finding.** The Time wheel combines a note, style dots, a Feedback satellite, Tap, Sync and a mode-dependent ring. The user must distinguish tapping a tempo from editing extra taps. In Dual, tapping changes both channels even if one side is selected.

**Proposed.** Keep the wheel hierarchy. Name the actions “Tap tempo” and “Edit taps” in the strip and accessible names. When Dual is active, say “Tap sets both channels. Turn Time to edit only the selected side.” Name the ring Spread in Single, mute the lane in Dual and call it Cross in Ping-Pong. Keep graph and wheel on the same side and note. Give the first meaningful edit priority over showing extra labels at rest.

**Acceptance.** At 120 BPM choose a dotted eighth with Feel and Spread at zero and verify 375 ms. Set Feedback to zero, distinguish the first echo from extra taps, then try Dual and Ping-Pong. At 60 BPM select a dotted two-bar delay and verify the eight-second cap. Return to 120 BPM and confirm the note survives. Check that feeding a continuous vocal to the external key ducks a throw after the send closes.

### Reverb1 • Put a vocal in a room without blurring the words

**Finding.** Delay1 and Reverb1 have similar wheels and Mix locations. On Delay1 the Mix ring is Width and Duck is inside the card. On Reverb1 the ring is Duck and Width has a separate knob. Reverb1’s tab can bypass the whole section. Its inner power affects Gate only. Auto can leave the Hold ring usable around a dim Release.

**Proposed.** Preserve both Mix rings and the current main rows. Make the Duck & Gate card the reliable place to find Duck in both products. First try an existing readout in Reverb1’s open card bound to the same Duck parameter, with the Mix ring as a shortcut. If that crowds the card or creates two confusing focus stops, reference the Mix ring from the existing tab helper instead. Retain the distinction between Gate power and section bypass. Never add a decorative power button to Delay1 without an actual matching function.

**Acceptance.** Browse presets, check the recalled blend, set both returns to 100% wet, duck the vocal with Gate off and verify Width stays put. In Reverb1 use Auto, adjust Hold with Release inactive, then bypass the section and verify Mix remains editable. Compare low-frequency boom at the start with a tail that rings too long. Use Low Cut for the former and Decay EQ for the latter. Verify Freeze, Infinite, bypass and the end of a bounce.

**Gallery check.** In the Space study, drag BPM to 60. A dotted half note requests three seconds, so Pre-delay should stop at two and the helper should explain the limit. Double-click BPM to return to 120. The same note should now play at 1.5 seconds. Check both the study and the embedded editor. The tempo readout belongs only in the Gallery.

## 05 / Cleanup and delivery

### Noise1 • Clean dialogue without losing consonants

**Finding.** A fresh instance shows nine dim knobs. The most prominent instruction says Learn needs Monitor or Studio even when the task is mains buzz. Advanced sits under Expand, yet it opens Hum controls too. Expand Attack and Hold then appear under Denoise. The user can reasonably infer the wrong owner.

**Proposed.** Keep Live and the initially inactive stages. Make the first instruction task-specific using the existing status area. For example, “Buzz? Turn on Hum. Hiss? Choose Monitor to Learn.” After choosing a path give the next valid action only. A hum-only workflow should never require a profile. Test two labelled entry points for the existing secondary settings, one under Hum and one under Expand. Open one existing drawer at a time. If seven extra controls do not fit cleanly, retain the expanded area and group it by actual owner with headings. Do not add a second permanent row.

| State | Next useful instruction or action |
| --- | --- |
| Quality or Hum pending | Keep the active latency visible. Identify what the host still needs to apply. |
| Monitor or Studio ready, no profile | “Play three seconds of noise alone and press Learn.” |
| Capturing | Show progress and Cancel. Preserve the old profile until success. |
| Profile ready, Denoise off | “Turn on Denoise to use this profile.” |
| Profile incompatible | Name the changed condition and offer restoration or relearning in the help text. |
| Listening to removed signal | Keep REMOVED visible. Explain that Mix is ignored and click again to return. |

**Acceptance.** Complete a 50 Hz hum-only fix in Live. Then learn three seconds of room tone, cancel a replacement and confirm the old measurement still works. Load a factory preset and a user preset with no profile on separate A/B sides. Confirm what survives. In a real host, check pending quality, missing audio and a loop crossing during Learn. Gallery’s automatic noise-only interval makes this easier than a real session.

### Limiter1 • Know what will leave the master bus

**Finding.** The large number can show Integrated while Match uses the loudest Short Term reading. The button is enabled by Target alone. With no finite measurement the processor returns without making a change. With valid input the command can clamp Gain to an endpoint and restart measurement. A user can lose the reading without hearing a change.

**Proposed.** Keep Gain and Ceiling prominent. Keep Unity, Delta, Display and Loudness in the footer. Let the existing Target and Match area explain the next action. Before a valid reading, offer “Play a loud passage first.” With Target Off, point to Target. When ready, use “Match short-term” if it fits, otherwise keep Match and show the source reading and proposed gain change in the strip. If no gain movement is possible, explain the limit and preserve the measurement. Handle equal-target and clamped cases separately. Reuse the same decision in Full and Compact.

**Keep three tasks separate.** Drive the limiter with Gain. Compare with Unity or Delta. Measure the final programme with both off. Neither Ceiling nor Output trim sets the loudness target. Keep the current Match algorithm for compatibility. An Integrated matching mode would be a separate product decision.

**Acceptance.** Check Target Off, no measurement, pause with a valid stored reading, restart, equal target and both Gain bounds. With Gain at +3 dB, loudest Short Term −17 LUFS and Target −14 LUFS, preview and apply +6 dB total Gain. Show Integrated during this test. Undo should restore Gain. Check the actual output with Unity and Delta individually and together, including close, reopen, bypass, preset recall and export.

## 06 / Manuals as part of the interface

The guides already follow the same six sections. Keep that structure, the task-based index and F1 access. Improve what readers learn in the first screen and keep technical detail available below. The biggest editorial gain comes from separating a first result from all the alternatives.

### Corrections and omissions

| Priority | Guide or helper | Change for the next pass |
| --- | --- | --- |
| P0 | Comp1, Stereo, quality and output | Replace “The limiter’s Ceiling ring sets the final limit” with “Turn the Ceiling knob to set the limit. Its outer ring shows limiter gain reduction.” The Output pan ring beside it remains editable. |
| P0 | EQ1, Band power | Replace “freezes the dynamic correction” with “Dynamics Bypass returns the band to its static gain and keeps the detector settings.” Align with the later Dynamic bands paragraph. |
| P0 | Limiter1, Gain help | Remove the promise that linked movement keeps loudness level. Say “Alt/Option-drag raises one and lowers the other by the same dB amount. Check the final Ceiling.” |
| P0 | Gate1, Source help | Explain the reset beyond timing. The snare recipe should say “Fairly tight” alongside 0.3 because the footer displays words. |
| P1 | Comp1, quick start | Say “Drag Comp up for more” and give the manual alternative immediately. Mention Vocal’s Gate and Limiter before the first comparison. Identify the shared Gate key. |
| P1 | Delay1, quick start | Split insert and send at the Mix step. Explain that Echo 1 remains at zero Feedback. Mention the effect of Tap on Dual before use. |
| P1 | Reverb1, Duck & Gate | Put a two-line map of section power, Gate power and the Duck ring beside the first ducking recipe. Explain why Release is dim in Auto. |
| P1 | Noise1, quick start | Offer three short routes for hum, hiss and pauses. Put the three-second capture requirement only on the hiss route. Name the controls that affect a saved profile before instructing users to change them. |
| P1 | Shared controls and index | Give hold, latch and Freeze separate examples. Add a comparison table for level, monitoring and output. Link directly to “I hear only the trigger”, “My settings changed” and “Why is this dim?” with product-specific answers. |

### A repeatable writing pattern

1. Lead with a recognisable problem. Give one short route to sound, using the exact visible label and a location for icon-only controls.
2. Give an audible checkpoint and a recovery action. Example for Gate1 — “Listen to the quietest hit. If its first edge is missing, lower Threshold before increasing Depth.”
3. Move alternate modes and parameter ranges into Controls and Reference. For settings that write several values, give the consequence and Undo route before the instruction.
4. Use a screenshot when a spatial relationship matters. Capture the active task, interaction and recovery where useful. Include captions and alt text. Link each isolated study back to the matching editor state when it shares data.
5. Keep display names distinct from host terminology. List old automation names in Reference. Document which values travel with A/B, presets and sessions, and which follow the host. Do not promise that every host passes Space or F1 through.

### What the code should check

The existing manual checker verifies section order, expected links and local files. Add checks for anchored links in both Markdown and rendered HTML before deep-linking. Derive defaults and units from parameter definitions when possible. Hand-check computed settings such as Gate1 timing, Comp1 Follow and Delay1 note caps. Use Gallery tests to check that each documented action reaches the intended parameter, a meter cannot write, and an inactive target exposes a recovery path. Use the checked-in guide as the source for both F1 and offline HTML. Avoid maintaining duplicate text in a separate Gallery simulation.

## 07 / Implementation order

Each row is a reviewable unit. Scope is relative engineering effort, with S for copy or a bounded change, M for several bindings and tests, and L for paired layout or workflow work. These estimates exclude host certification. Start with the accuracy pass and the detector comparison. Do not begin seven parallel layout redesigns.

| Order | Work and owner | Scope | Exit evidence |
| --- | --- | --- | --- |
| 0 | PlugKit and manuals • record the working baseline and fix the four P0 wording problems | S | Guide diff, nine validated guides, current screenshots and matching F1 build. Preserve the unmerged monitoring work separately. |
| 1A | PlugKit, Gate1, Comp1 • common detector language and audition placement | M | Paired captures and keyboard recordings. Verify inactive nodes, free band, slope and sidechain states. |
| 1B | PlugKit and product owners • disclose grouped edits and test recovery | M | Parameter diffs before and after each command, Undo and Redo. No additional confirmation dialogs. Can run alongside 1A. |
| 1C | Limiter1 and Noise1 • measurement readiness and monitoring | M | Full and Compact Match checks, learn/cancel cases and closed-editor render comparison. Can run alongside 1A. |
| 2A | Comp1 and EQ1 • macro versus manual, range versus meter, clear versus bypass | L | Compare exact same input and settings before and after edits. Include Compact, overlap and screen-reader focus. Depends on 1A. |
| 2B | Delay1 and Reverb1 • Duck discovery and time modes | M | One send workflow in both editors, independent Mix/Width/Duck changes and host-tempo cap tests. Depends on the ring rules. |
| 2C | Noise1 • separate Hum and Expand settings by owner | L | Compare current expanded panel with a local drawer approach at minimum width. Pick the lower-error option. Depends on 1C. |
| 3 | PlugKit integration • visual polish, accessibility, documentation and release validation | M | Seven production editors, linked studies, manual bundle, host test sheet and before/after findings. |

**Integration rule.** One owner coordinates shared PlugKit files. Build against the same local revision throughout a slice. Merge reviewed shared changes before updating plugin pins. Confirm the pinned builds and local Gallery use the same behaviour. Every slice includes the relevant manual, isolated study and production checks. New UI components or variants require design approval. No DSP, default, saved session or automation changes are bundled into visual work.

### Visual direction and restraint

- Preserve Graphite, independent accent and readout ink, the recessed help strip, curved central surfaces and quiet dividers. Use highlights to identify the current target. Keep red for header bypass and established metering warnings.
- Keep the main controls visible while opening a drawer. Anchor it to its owner and return focus on close. Keep destructive actions away from routine comparisons. Avoid stacked Advanced pages, duplicate status labels and explanatory hover popups.
- Match physical font sizes and spacing at actual size before comparing Fit. Check the smaller Gate1 against Comp1 without stretching it to fill a larger canvas. Keep the right end of the footer stable for Output, view switch where applicable and UI Scale.
- Preserve the wheel for a centre control with satellites or choices. Use the shared knob for a single value with optional ring. Document where either can show a value, own a gesture or display a meter. Avoid a visual rewrite simply to reduce class count.

## 08 / How to decide whether it is simpler

### Gallery review script

Use the current build as the baseline. Run candidate builds with identical input, transport point, preset, palette and size. First try without help, then with the strip, then with F1. Record which step required each. Return to the same page after visiting another product. Keep Gallery diagnostics outside the production editor.

| Task | What to record | Failure that blocks rollout |
| --- | --- | --- |
| Copy A to B, change one setting, compare, Undo | Wrong-side writes, number of actions, ability to identify active side | Silent loss of the starting setting or incorrect recall |
| Soften one EQ peak only on loud notes | First target grabbed, time to range, bypass versus clear | Accidental deletion, stored gain edited instead of range |
| Level a vocal and reject kick bleed in Comp and Gate | View changes, lost attacks, wrong control, release of key audition | Stuck audition, unrequested filter power, changed key routing |
| Use both wet effects on a locked send | Mix after preset change, accidental width edit, ability to stop the tail | Dry leakage from changed Mix or unexplained continuing Freeze |
| Remove hum, then learn hiss in Noise1 | First action, time in pending state, successful cancellation | Overwritten measurement after cancel or stale readiness shown |
| Set delivery ceiling and match a loud passage | Which meter the user predicts will drive Match, gain delta, state at export | Wrong monitoring path, misleading readout or discarded history on a no-op |

**Proposed evaluation.** Recruit six users, including two relatively new mixers, two experienced engineers and two who use keyboards heavily. Alternate baseline and candidate order. Use matched but different passages for repeat tasks. Ask users to predict the effect before touching a control. Record first correct action, wrong-target edits, reversals, help opens, completion time and an unprompted explanation of what they now hear. Count creative adjustments separately from navigation. Use these sessions to identify problems. A group this size cannot establish statistical significance.

**Proposed acceptance thresholds.** At least five of six complete each primary workflow without coaching and correctly describe the monitored signal. Zero unrecoverable edits, stuck holds or unintended changes to the export path. For workflows with repeated navigation, aim for one fewer unnecessary action or a 20% lower median time with no increase in mistakes. Prefer the simpler implementation if results are tied. Record baseline values first. No improvement is claimed yet.

### Production and host checks

- **Gallery** — check fresh, loaded, bypassed, disabled, re-enabled, side-by-side and reopened states at Fit and 100%, plus minimum supported size. Exercise Graphite and product palette, independent accent and icon choices, mouse, trackpad, Tab, Shift, Alt/Option, text entry, Escape and focus loss.
- **Host** — test representative macOS AU and VST3 sessions and a Windows VST3 host if available. Include mono and stereo where supported, 44.1/48/96 kHz, sidechain missing versus silent, transport stop, automation playback, latency changes, session reload, editor closed and offline render. Record unavailable host combinations explicitly.
- **Audio** — use quiet and loud vocal phrases, a snare with ghost notes and spill, bass with external kick, a vocal send, room tone with buzz and a short full mix. Compare level-matched passages. For UI-only changes compare rendered output at identical parameter states, accounting for time-varying or random effects. Listen to the end of the bounce.
- **Accessibility** — tab through disabled sections, test focused Space with and without host interception, verify meaningful names and values with a screen reader, and confirm focus returns to the opening control. A dim target cannot be the only place that explains its recovery.

## 09 / Evidence map

The review uses the local Gallery 261 worktrees on `feature/monitor-consistency`. Paths below are relative to each repository. The seven production editors were previously exercised by the live Gallery checks. The plan proposes additional checks beyond that coverage.

| Repo | Places to verify a decision |
| --- | --- |
| PlugKit | `docs/manuals/`, `scripts/manuals.py`, `gallery/NativeEditorChecks.cpp`, `gallery/NativeEditors.cpp`, `gallery/Pages.cpp` |
| PlugKit UI | Under `ui/plugkit/ui/` inspect `CompareGroup.cpp`, `OutputPopover.cpp`, `staple/controls/LevelRing.h`, `DetectionHandles.cpp`, `GateControls.h`, `WetGateBinding.h`, `TimeEffectActions.h` and `LimiterStrip.cpp` |
| EQ1 | `engine/src/Dynamics.cpp`, `engine/include/eq1/Settings.h`, `tests/plugin/BandPanelTest.cpp` and PlugKit’s `eq/BandPanel.cpp` |
| Comp1 | `plugin/PluginProcessor.cpp` functions `styleWrites`, `followComp` and `stopFollowingComp`, plus `plugin/SpectrumDisplay.cpp`, `plugin/OutputPopover.cpp` and `plugin/MainPanel.cpp` |
| Gate1 | `plugin/PluginProcessor.cpp` function `chooseSource`, `plugin/PluginEditor.cpp`, `plugin/Parameters.cpp` and `tests/plugin/BodyTest.cpp` |
| Delay1 | `plugin/PluginProcessor.cpp` function `chooseStyle`, `plugin/Body.cpp`, `plugin/PluginEditor.cpp` and Gallery’s `DelayPreview.h` for the paired timing comparison |
| Reverb1 | `plugin/Body.cpp`, `plugin/Visualizer.cpp`, `plugin/PluginProcessor.cpp` and Gallery’s `NativeEditors.h` for default tempo |
| Limiter1 | `plugin/Body.cpp` for both Match buttons, `plugin/PluginProcessor.cpp` functions `match` and `chooseStyle`, `tests/plugin/BodyTest.cpp` |
| Noise1 | `plugin/Body.cpp` for the advanced layout and readiness, `plugin/PluginEditor.cpp`, `plugin/PluginProcessor.cpp`, `tests/plugin/WorkflowTest.cpp` |
