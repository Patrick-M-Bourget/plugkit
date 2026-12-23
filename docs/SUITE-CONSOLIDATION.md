# Seven plugins, one set of habits

**Implementation update** · [Gallery 455 verification, product tasks and remaining release checks](SUITE-UX-VERIFICATION.md). The proposal below records the Gallery 407 baseline. Use the [current manuals](manuals/README.md) for operating instructions.

**Final consolidation proposal · PlugKit and the seven production editors · Gallery 407 baseline**

A musician should be able to get a useful result from the first large control, hear exactly what changed and move to a second plugin without relearning the interface. Give the main task the best space. Make less frequent decisions easy to find when they matter. Leave room for each product to do something distinctive.

**My recommendation is one coordinated interface release.** Keep the seven processors and their existing sounds. Consolidate how people operate them. Invest first in trustworthy monitoring, the shared footer and a Gallery that always shows the right editor. Finish the products in related groups. No new signal processor, new parameter or new control class is required for this plan.

## 01 · Impact at a glance

| Product | What changes for the user | What stays familiar | Impact |
|---|---|---|---|
| Comp1 | Find Ratio beside Threshold in both sizes. Choose style and channels in the footer. Understand Learn versus Auto before playback. | Threshold, reduction, three graph views and five Full controls. | Largest layout change |
| Gate1 | See attenuation in dB. Separate a multi-setting starting point from key routing. Know what Lookahead costs. | Small window, Threshold, Depth, envelope and detector. | Targeted layout and naming |
| Delay1 | Know which time the ring edits. Find Duck without help. Understand what a style change resets. | Time wheel, satellite, dots, Trail, taps and feedback behaviour. | Shared time controls |
| Reverb1 | Distinguish filtering from frequency-dependent decay. Find Duck in the same place as Delay1. | Space blending, Decay, Size, Tail, Room and Field. | Shared time controls and layer clarity |
| EQ1 | Distinguish local band edits, dynamic activity and total Gain Scale. Keep the card accessible at the edges. | Graph-first opening, precise band work, individual band colour and per-band key. | Protect the reference |
| Limiter1 | Follow Gain to GR to delivered peak. Recognize monitoring and the basis for Match before committing. | Gain-first operation, Ceiling line, Level, VU and Loudness, Full and Compact. | High consequence, little rearrangement |
| Noise1 | Choose hum, room noise or spill quickly. Know whether a profile is valid, requested or actually processing. | Three independent stages, seven knobs, two local drawers. | Workflow and recovery |
| PlugKit | Learn the same gestures, placement and state rules once. Review each product in one authoritative window. | Native shared controls, actual processors, isolated examples, theme experiments. | Largest engineering leverage |

**What changes in the sound?** The layout changes should make none. First-edit activation intentionally enables a process after a user changes an opted-in amount. It must never change the sound on loading a session, hovering or replaying automation. Any additional change to algorithms, thresholds, default presets, monitor persistence or latency is a separate decision.

### Four decisions to settle now

1. **Use the same positions for the same decisions.** Put session setup in the footer, the primary sound controls on the centre panel and display-specific actions beside the signal they affect.
2. **Choose fewer, clearer targets.** Replace repeated words with familiar icons where a single action is obvious. Keep words for named sounds, destructive actions and states that can change an export.
3. **Retire alternative product layouts in Gallery.** Keep one live editor per product, plus individual studies that teach something the complete editor cannot show easily.
4. **Finish in bounded batches.** A change earns its place by fixing a demonstrated error, removing a step, improving transfer between plugins or protecting a meaningful specialist workflow. Retain the existing layout on a tie.

## 02 · The shared editor

### One predictable path through every plugin

| Region | What belongs here | What leaves |
|---|---|---|
| Header | Product, presets and navigation, Undo/Redo, A/B, Copy, global power at far right. | Processing choices and repeated bypass text. |
| Graph | View names, current signal, local editing layers, direct manipulation, audition and essential measurement state. | General setup and unrelated dropdowns. |
| Centre panel | One dominant gesture and the small set of adjustments made while listening. | Secondary rows, detached buttons and duplicate Mix. |
| Local drawer | One related operation that benefits from simultaneous adjustment. | General Advanced sections and one-value drawers. |
| Footer | In and routing at left. Processing setup near Out. View when available, then UI Scale. | Secondary navigation bars and permanent explanatory copy. |
| Helper | One quiet line for the focused or hovered target, including why a setting is unavailable. | Duplicate floating explanations. Essential signal warnings stay visible with help closed. |

### Final footer map

Read each row left to right. All rows start with **In** and end with **Out**, the optional Full/Compact icon and **Scale**. The space between the two groups is intentional. The table uses representative settings. Do not force every value to carry its category name.

| Product | After In | Before Out, left to right | Responsive rule |
|---|---|---|---|
| Comp1 | Key Internal | Zero Latency · Clean · Stereo | Retain placement glyph. On mono remove Stereo and remember the choice. |
| Gate1 | Key Internal | Lookahead · Setup Drums · Character · Gate | Keep power physically paired with Lookahead. Remove “Mode” before Gate/Duck. |
| Delay1 | Key Internal | Time Change · Single | Ping-Pong adds Start directly after routing. Dual puts Left/Right by the time control. |
| Reverb1 | Key Internal | Leave open | Space is chosen on the wheel. No second style menu. |
| EQ1 | Analyzer Pre + Post | Gain Scale 100% | Keep ±dB on its graph axis. No global Key. |
| Limiter1 | Unity · Delta · Scroll · Meter | Quality summary · Style | In VU and Loudness, omit the inactive Scroll control while keeping Meter stationary. Leave the existing disabled version if focus or position would jump. |
| Noise1 | Leave open | Quality Monitor · active delay · Algorithm | Tie delay to effective quality and reserve space for the pending state. |

**Fit before moving controls.** PluginFooter currently assigns right-hand items their ideal width before reducing left-side items. Measure both groups together. Reserve stable edge controls and visible listening states. Use short readouts such as “HQ 4×” and “Zero Lat.” when required, then tighten existing insets. Never truncate a signed number, shrink text to fit or drop an active state. Restore normal spacing when the window grows. Test the full accessible name and keyboard order after every reflow.

**Latency has three meanings.** A processing mode is selectable, lookahead is an editable time and host delay is a measured consequence. Keep them distinct. Comp1 shows mode in the footer and actual delay in its existing processing popover. Gate1 shows enabled Lookahead and its setting, with the fixed host cost in help. Limiter1 reports effective latency in Quality. Noise1 keeps active delay visible because recording versus spectral cleanup is a primary decision. No permanent zero-delay badge in the other three.

### In, Out and comparison

Use the existing matched small knobs in both trays. Drag the readout to trim, click to open, double-click or Home to reset that trim. Opening the other tray closes the first. Retain Input balance on its ring. Out contains gain, balance ring, L/R or M/S, polarity, Auto Gain and the single Mix knob. Reserve the Output readout for manual trim. Use the current Auto indication and helper to show the compensation separately.

Make **Mix** discoverable without adding a second knob. On Delay1 and Reverb1 use the existing output readout label **Out / Mix** at normal width. Keep the number explicitly in dB. Use “Out” at constrained widths, with “Output and Mix” as the accessible name and first help phrase across the suite. Compare the label against plain Out on a 100% wet return task. Revert if users read the dB number as a mix value.

Presets may change Mix and Auto Gain. Preserve input/output trims, pans, balance mode and polarity across ordinary preset changes. A/B and session recall retain their own broader state. Copy must make its direction clear. A preset, setup or style that edits several parameters gets a single undo action. Show the consequences in the selection help before committing.

![Current shared Output tray in Limiter1](manuals/images/limiter1-output.png)

## 03 · The control language

### Choose the smallest control that still tells the truth

| User need | Existing control | Contract |
|---|---|---|
| Make the main change | Wheel or direct graph handle | Visible value and units at rest. One value shared by wheel, line, card and automation. |
| Make a frequent independent adjustment | Knob face | A useful value or a familiar glyph and caption. No menu for Ratio, Feedback or Depth. |
| Refine an existing action | ParameterRing or RangeRing as appropriate | A visible editable marker, exclusive hover, own name, units, fine mode, reset and keyboard path. |
| See the effect of a setting | Live arc or vertical meter | Live ink follows the signal. A stored dot stays put. Never present a meter as a draggable setting. |
| Adjust a second important value near the main one | Satellite | Own target, accessible name and focus. Keep the upper-right positions of Feedback and Size. |
| Compare a stored process | Existing face power or local power | Click toggles without losing the amount. Dragging through a power target is a value gesture only. |
| Choose a setting | FooterSelector, shared menu or existing wheel dots | A selected value where practical. Preserve continuous space blends versus discrete styles. |
| Change what can be seen | Existing view tabs or ViewSwitch | No parameter edit, measurement restart or resize on a graph tab. Only the explicit layout switch can recall another window size. |

**Ring ownership.** The pointer must identify the target before anything changes. The face stays quiet when the outer ring lights. A ring drag keeps its owner when the pointer crosses the face. A wheel event over an unavailable ring must never change the face underneath. Preserve Option/Alt targeting and Shift precision where supported. Give editable and metering segments visibly different endpoints. No permanent second row of labels.

**Power has a scope.** Global power uses the standard red off icon, dims the editable body and footer, lets meters settle and respects each engine’s tail. A local power switch retains the amount. First meaningful edits may enable Comp1 Colour, Noise1 Hum and inactive Comp1/Gate1 detector nodes. Keep deliberate EQ band bypass, disabled routing and unavailable modes protected. Zero is sufficient for Clip, Inflate, Duck and Shimmer. Do not add switches to amounts that already have an unambiguous neutral value.

**Gestures are transactions.** Hover, focus, selection, rejected input, cancellation, a no-op at an end stop, reset and host automation must never cause accidental activation. One real edit and its power change undo together. End or cancel the original gesture before a preset, band, mode, channel or host power change can retarget it. In Gallery, page scrolling must not edit controls under the pointer.

### Icon and label decisions

- **Icons alone** — power, Undo, Redo, arrows, close, audition while held, Freeze, note Sync, Tap, polarity, pause, restart, View, Scale and drawer chevrons. Keep a usable target larger than the artwork and a visible focus treatment.
- **Icons attached to an owner** — A beside Threshold, Release or Out. Learn sparkle on Comp1 Threshold. Shimmer artwork remains inside its named knob. Use the musical note for sync throughout. Retire the metronome from recommended examples.
- **Values with context** — Clean, VCA, FET, Opto, Gate, Duck, Single, Dual and Ping-Pong. Preserve a short category when “Internal”, “Left” or “100%” could mean several things. L/R and M/S convey the active balance domain better than a generic stereo symbol.
- **Words worth keeping** — view names, Copy, preset names, Noise1 Learn and Clear Profile, Match, Unity and Delta. Two persistent monitor switches must be distinguishable without hovering. A headphone alone cannot explain whether a signal will keep playing.
- **Menus and drawers** — rounded shared menus with a down marker even if they open upward. Sideways chevrons for inline expansion. A tab opens a local card where the row has no room. Opening any drawer is silent. Escape returns focus. No drawer covers its own opener, current value or critical meter.
- **Keyboard** — Tab and Shift+Tab follow visible order. Arrows adjust, Shift refines, F2 enters a number, Escape cancels, Home resets where supported. Space toggles power or holds audition according to the target. Keep Return’s established action and describe it. All icons announce owner, state and action.

## 04 · Signals, measurement and trust

**Put the measured signal where people expect it.** Use the left edge for IN, KEY or DRIVE when present. Place GR beside OUT at the right. Reserve the longest caption with the shared meter layout. Do not add input columns to every graph. Keep a local key meter beside a wet gate and preserve the space EQ1 needs for its spectrum.

| Situation | What the user must know | Expected way back |
|---|---|---|
| Held Key Listen, band Solo or detector audition | Which signal is being heard and which control owns it. | Release, loss of capture, keyboard focus loss, bypass or closing the editor ends the audition as applicable. Retest overlap and precedence. |
| External key | Distinguish disabled bus from an enabled but silent send. | Choose Internal or reconnect. A disabled bus gives Comp1 and EQ1 no trigger. Gate1 and the time effects leave the gate open and Duck inactive. A silent enabled key can close a gate. |
| Latched Noise1 Listen Removed | The right meter reads REMOVED. Mix and Auto Gain are suspended for this audition. | Click the same control again. Verify OUT and the expected mix return. |
| Limiter1 Unity and Delta | Either or both can remain active after closing the editor. Show both active names even with help hidden. | Turn each active mode off. Confirm measurement resumes. Verify the actual rendered audio. |
| Freeze and Infinite | Freeze holds existing material. Reverb1 Infinite accepts new sound. | Release a held action or unlatch it. Leave Infinite before a finite bounce. Test tails in the target host. |
| Auto Gain | A persistent processing setting. The method varies by engine. | Toggle A in Out. Resetting manual trim must not disable it. Compare at matched level. |

**Measurement rules.** Distinguish current, held and integrated numbers. Keep dB, dBFS, dBTP, VU, LU and LUFS meaningful. A peak reset must not restart a loudness pass. Modes that change units clear incompatible holds. Keep meter scale and position stable while switching graph tabs. Never make a status distinction depend on colour alone.

**Graph rules.** Use the common EQ card for filter parameters and one anchored readout for physical handles. Keep selection while crossing onto a card. Resolve coincident points, clamp against edges, hide unsupported fields and dismiss inactive editors on a layer change. Show both the stored value and the live result only when that distinction helps. No second explanation tooltip.


## 05 · Comp1

**Outcome** — A singer can level a performance with Threshold and Ratio, then open Detector only if the wrong sounds trigger compression.

![Comp1 before the proposed changes](manuals/images/comp1.png)

**Proposed row** — Attack · Ratio (Knee) · **Threshold** (GR, Auto, Learn) · Release (Hold, Auto) · Colour (power)

**Compact** — Ratio · **Threshold** · Release. Keep Level, Key Listen, IN, GR and OUT. Make the same footer available. Do not change the host window when selecting a graph.

1. **Clear the graph first.** Move Character and Stereo Placement from Display into Footer, reusing the existing selectors and removing their old focus targets. Order the right group by processing cost, character, affected channels and output. Show “Clean” rather than a second Style label. Keep the placement glyph so Mid/Side processing is distinct from output balance. The choice affects compression and Colour.
2. **Adopt the central trio.** Current Full puts Release before Threshold and Ratio after it. Move Ratio left and Release right. This matches Compact and Gate1’s first three positions. Test this separately from the footer. Retain the existing order if users make more timing errors without gaining speed finding Ratio.
3. **Make the main decision simple.** Drag the line or wheel for a fixed threshold. The sparkle learns once from three seconds of active detector signal. Silence pauses it. Timeout or cancellation retains the prior setup. Success preserves Ratio and leaves a fixed threshold. A tracks changing material. No persistent “Manual” text. Keep Auto Release and Auto Gain attached to their own controls.
4. **Make takeover predictable.** An intentional Threshold move takes over, a Ratio change leaves tracking active. Turning Auto off in the editor captures the current value. Host automation turning it off returns to the stored value. Explain this in the manual and test both paths.
5. **Keep the advanced operations contextual.** Curve edits Threshold, Ratio and Knee. Detector shows the filtered key, fixed cuts and movable band. First real movement enables an inactive node. Use one card and show KEY on the left. Keep the precise GR readout at the right and quieter live movement on the wheel. No threshold drawer, gate or maximum-reduction control.

**Review task** — Level a quiet and loud phrase, stop bass from triggering the compressor, compare Clean and Opto, change to Mid, then match Output. A beginner must be able to stop after the first step. Confirm changing Character preserves tuned values and changing Placement leaves pan untouched.

![Current Comp1 Compact](manuals/images/comp1-compact.png)

## 06 · Gate1

**Outcome** — Set the opening point with one hand and the amount of attenuation with the next move. Keep quiet notes and natural tails.

![Current Gate1](manuals/images/gate1.png)

**Proposed row** — Attack · Ratio (Knee) · **Threshold** (Hysteresis) · Depth · Release (Hold)

1. **Keep the smaller panel.** Show Depth numerically in dB using the existing value style. Its direction icon alone gives little indication of the resulting attenuation. Keep Ratio on the face. In Duck, dim and skip Ratio and Knee while retaining both settings. Do not shift the other targets.
2. **Separate routing from a starting sound.** Rename the visible Source label **Setup**. Keep host IDs intact. Key chooses a signal. Setup can change timing, Character, Ratio, Knee, Hysteresis, detector filters and slope and turn Lookahead off while retaining its time. Explain the scope before selection. Preserve Threshold and Depth. Let one Undo restore the entire setup.
3. **Keep Character as the quick timing macro.** Use the same effective times in the envelope inset, dials and manual. Retain individual trims and relative resets. Anchor the inset away from the decision line and fade moving traces behind the tabs. Keep GR and OUT legible. Add no permanent meter column solely for symmetry.
4. **Keep Detector familiar.** Use the shared node behaviour for the two cuts. Label the single shared 12/24/48 dB-per-octave slope clearly. Do not create two apparently independent slope controls. In Detector, reserve left space for a KEY meter only if the actual measured key tap is available and the narrow display still fits. Otherwise use the live spectrum and existing audition.
5. **Pair Lookahead power with its value.** An enabled setting of 2 ms can cost 10 ms of host latency, even the zero setting still incurs that fixed delay while enabled. Explain this in context. Require explicit enablement because this affects recording latency.

**Review task** — Gate a drum with quiet ghost notes, use Hysteresis to stop chatter, ease Depth, switch to Duck and back. At −40 dB Threshold with 6 dB Hysteresis, confirm the lower guide sits at −46 dB. Swap Internal and External without resetting timing. Test a silent send separately from a removed bus.

## 07 · Delay1

**Outcome** — Place an echo, decide how long it repeats and make space for the dry sound. A return should take one visit to Out.

![Current Delay1](manuals/images/delay1.png)

**Proposed row** — Pitch · Diffuse · Feel · **Time** (Feedback, style, Sync, Tap) · Tone (Low Cut) · Drive (Wow) · Width (Duck)

1. **Keep one Time owner.** The satellite sets Feedback, the dots set style, the note toggles Sync and the ripple taps tempo. Remove any second style selector. Selecting a style also changes Low Cut and Tone. Say so before the change and group it for Undo. Time Change chooses how transitions sound, so it remains separate.
2. **Make routing legible.** Single uses Spread on the ring. Dual identifies the selected channel beside the time controls and removes Spread from hit testing. Ping-Pong exposes Cross on the ring and Start beside routing. Switching modes while touching Time cannot send the next event to the wrong parameter.
3. **Keep Trail as the primary editor.** Horizontal movement sets Time, vertical movement sets Feedback. A diagonal edit is one gesture. Preserve the separate tap-edit action and up to eight taps. Field edits the same relationships spatially. Frequency shows the four passes and fixed-slope Low Cut and Tone. Vertical Tone movement sets Resonance. Never offer ineffective slope choices.
4. **Show the limits that matter.** Display the effective time beside the requested note when the eight-second sync cap applies. Feedback at zero still produces the first repeat. Above unity, and with strong resonance even below unity, repeats can sustain. Explain that in the existing helper, with no added safety processor or silent cap.

**Review task** — At 120 BPM and neutral offsets, set a dotted eighth and check 375 ms. Alternate sides, reverse Start, edit a tap, duck the repeats and set a fully wet return. Compare an insert at partial Mix. Check tempo automation, a missing tempo and the end of an offline bounce. A held echo can exceed the 30-second tail estimate.

## 08 · Reverb1

**Outcome** — Place a sound in a space, hear the difference between changing its tone and its length, and keep consonants clear.

![Current Reverb1](manuals/images/reverb1.png)

**Proposed row** — Pre-delay (Sync) · Shimmer (Pitch) · Distance · **Decay** (Size, Space) · Tone (Low Cut) · Character · Width (Duck)

1. **Keep the wheel distinctive.** Space dots can blend continuously and leave the other knobs alone. Size scales reflection spacing. Decay sets the midrange fall time. Preserve the satellite and endpoint Infinite. Keep the Pre-delay note attached to its knob. Expose requested and effective duration at the two-second sync limit.
2. **Rename the Frequency editing layers to Tone & EQ and Decay EQ.** “Post EQ” currently includes fixed Low Cut and Brightness nodes that retain their own positions in the signal path. The new label avoids implying every node acts after the tank. In the manual identify the additional four possible bands as wet-output EQ. Preserve the underlying parameters. Both layers keep processing when switching.
3. **Make the units answer the question.** Fixed nodes offer frequency. Added bands offer only parameters supported by their shape. Decay shelves offer crossover and a time multiplier. With a two-second decay, show 1.5× as a nominal three-second low tail. Do not promise an exact measured decay when other damping applies.
4. **Keep the spatial tools.** Tail edits timing, shape and brightness. Room edits size, position and reflection geometry. Field edits the stereo result. Share label placement and edge logic. Handle short tails and coincident nodes. A cut-off tail, Freeze and Infinite can legitimately suppress handles. Cancel stale focus and preserve hidden values.

**Review task** — Use Low Cut on a boomy onset, then shorten only the lingering bass with Low Decay. Switch layers, verify both edits persist and move a node at each graph edge. Compare a frozen chord with Infinite accepting new sound. Release Freeze and exit Infinite for a finite render.

### Shared time-effect decision

**Keep Duck directly on the Width ring.** The shared binding already names Duck in the helper. Repeating that advice would not improve discovery with help closed. Use the existing caption text **WIDTH / DUCK** in both products. The face remains Width and the ring remains Duck. Reserve the visible dot for the stored amount and the brighter arc for actual reduction up to 24 dB. Gate power has no effect on either Width or Duck. Do not add a second Duck knob.

**Keep Gate as a separate local card.** Put Key level and threshold at left, power and Auto together, Release with Hold on its ring, and note Sync attached to Hold. In Auto, keep Hold lit and reachable while Release and manual threshold dim. Preserve the two products’ different stored timing defaults and Reverb1’s legacy Restore path. Opening the card is silent. If the paired caption fails a help-closed task, the fallback is one Duck control moved into the existing drawer, with the corresponding ring removed. Do not build both arrangements into a product.

![Automatic wet gate with Hold available](manuals/images/delay1-slide-auto.png)

## 09 · EQ1

**Outcome** — Correct one resonance quickly and make it dynamic only when needed. Preserve the interface that already works well.

![Current EQ1 with local dynamics open](manuals/images/eq1-slide.png)

**Proposed row** — Frequency · **Gain** (Dynamic Range plus live change) · Q

1. **Protect the graph.** Open flat. Keep automatic simulated input in Gallery. Double-click to create, drag to tune, scroll Q and hold Solo. Keep the panel opaque with a subtle crest and a selected-node wash. The selected band owns its power, shape, placement and detector. Move its corner actions as one unit on band change.
2. **Label the two different scales.** Keep the graph’s ±dB display range on the axis. Explicitly name Gain Scale in the footer. At zero, cuts can remain active. Clarify that the control scales gain and dynamic range. Bypass is the complete comparison.
3. **Keep the dynamics doorway small.** Pull the outer ring or range handle to create range. Reveal the local chevron for nonzero range. Show the stored range separately from live action. Explicit dynamics bypass protects the range but leaves static Gain available. Clear Dynamics and resetting Range have different effects. Keep destructive clearing in the existing menu.
4. **Preserve per-band keying.** Band follows the edited region. Free selects a separate trigger interval. Keep external routing local and distinguish Solo from detector audition. Maintain detector priority. For multiselection make edit scope explicit. Bypassed bands remain selectable without being accidentally reactivated by group gestures.

**Review task** — Create two overlapping bands and a third near the graph edge, then select by mouse and keyboard. Add a −5 dB range to a +2 dB band at 100% scale. Verify up to −3 dB absolute gain. Bypass dynamics, edit static gain and undo. Test up to 24 bands, filter-specific slope, mono, zoom and a key with no bus.

## 10 · Limiter1

**Outcome** — Raise one Gain wheel, hear the trade-off, verify the delivered peak and measure the whole programme with confidence.

![Current Limiter1](manuals/images/limiter1.png)

**Proposed row** — Lookahead (Timing) · Link (Release Link) · **Gain** · Inflate (Curve) · Clip

1. **Keep Gain primary.** Set Ceiling via its readout in every view or the line in Level. Leave Timing behind Lookahead’s existing chevron with Attack, Release and Auto Release. Keep Style near Quality and announce its Attack/Release changes. No separate Ceiling knob or parallel fader layout.
2. **Preserve DRIVE.** It measures after input trim, optional DC filtering and Gain. Show GR falling from zero and OUT in its delivered units. Keep one deepest reduction tag. Keep scales stationary across Level, VU and Loudness. Switching view must never clear ongoing measurement. VU reference changes display calibration only.
3. **Protect comparisons.** Keep Unity and Delta visible with explicit On text. OUT follows the heard signal. Measurement can be held for monitoring or paused deliberately. Keep those reasons distinct. Auto Gain offsets Gain on the processed path. Unity is for comparison. Neither is Match.
4. **Make Match honest.** Retain the command and proposed Gain. Name its basis “Max short term” immediately beside the preview. After three seconds of valid material it uses the loudest short-term reading, not Integrated. Present the reason when unavailable without adding a disabled popup. A real Gain change restarts measurement. Prompt for a fresh full pass.
5. **Preserve Compact.** Retain Gain, Ceiling, stationary meters, all three measurement views and the active processing summary. No second set of tuning controls. Full remains one icon away. Keep Scroll only where it affects the picture and verify Meter, monitoring, focus and the right-hand group stay fixed.

**Review task** — Raise Gain by 4 dB and compare DRIVE with OUT. Set −1 dBTP. Check held peaks, independent resets, True Peak off and on, VU calibration and positive output trim. Test the final catch at 0% Mix. Compare with Unity and Delta, close and reopen, return to normal, restart and measure Integrated through the entire piece. Verify the exported audio separately.

![Current Limiter1 monitoring state](manuals/images/limiter1-monitoring.png)

## 11 · Noise1

**Outcome** — Remove a steady buzz, residual hiss or spill in pauses without mistaking one operation for another.

![Current Noise1](manuals/images/noise1.png)

**Proposed row** — Frequency (Q) · Depth (Harmonics) · Sensitivity · **Amount** · Floor · Threshold (Hysteresis) · Ratio (Range)

1. **Keep three local owners.** Depth powers Hum, Amount powers Denoise and Threshold powers Expand. A genuine Hum edit enables Hum. Keep explicit Denoise and Expand power. A missing profile never justifies silently learning from the programme. Leave Amount usable before capture when the stage and quality permit.
2. **Use one instruction at the point of action.** No profile — “Play 3 s of noise alone”. Learning — show capture progress and Cancel. Ready — show the profile trace and drop the repeated success text. Live — “Choose Monitor or Studio to learn”. Pending — identify the active mode until host preparation finishes. Stale measurement — explain what changed and how to recover.
3. **Protect the recording.** A failed first attempt offers Dismiss. An interrupted replacement keeps the good profile. Clear Profile is a separate deliberate action. Changing Hum cancels an in-progress capture. A factory starting point preserves the current profile, a user preset can replace it with an empty one. Explain replacement at selection. A/B retains independent profiles.
4. **Keep Quality and Algorithm together.** At 48 kHz verify Live 0, Monitor 1,024 and Studio 4,096 samples. Read effective latency from the running engine. Do not hardcode these times across sample rates. Keep Algorithm available for comparing Wiener and Subtraction on the same profile. In Live, keep an understandable path back to spectral processing.
5. **Keep two anchored drawers.** Detection appears for the relevant Hum mode. Timing adjusts Expand Attack and Release with Hold on Release. Opening one closes the other. Ratio’s ring is Range here, a genuine exception to the dynamics pair. Name the parameter immediately on focus.

**Review task** — In Live tune 50/60 Hz without Learn, undo and re-enable. Return to Monitor, learn room tone, audition REMOVED and reduce processing until speech remains intact. Compare alternative algorithms. Interrupt a replacement with a Hum edit, change rate, recall both A/B sides and confirm the previous usable measurement can be recovered. Closing the editor, engaging bypass or loading a session ends Listen Removed.

![Current Noise1 difference audition](manuals/images/noise1-removed.png)


## 12 · Gallery and component consolidation

**One live editor per product, first on its page.** Build from the same editor and processor sources as the shipping formats. Put focused examples below. A designer should be able to compare the complete task with one isolated interaction without losing the preset, palette or edit. Label each example in its existing caption as live, linked, independent or fallback. Show which values are shared and which measurement history is independent.

| Gallery area | Final disposition | What must survive |
|---|---|---|
| Complete editor and Plugin footer | Merge the generic editor demonstration into Plugin footer. Keep the former route working. | One working shell with linked controls, helper beneath footer, In, Out, selector, inline toggle, View and Scale. |
| Limiter1 | Remove the extra complete simulation when the production editor is available. Move the alternative fader tray out of the product page. | Real Level/VU/Loudness, compact mode, measured controls, Quality and Timing studies. Keep one isolated fader example only if coverage would be lost. |
| Comp1 and Gate1 | Keep linked control rows and detector studies. Reduce the second complete Gate1 window to the unique timing or trigger exercise. | Production timing values, comparison of fixed and automatic behaviour, inactive node activation, Curve, shared detector interactions. Flag independent timing diagrams. |
| Delay1 and Reverb1 | Strip duplicate whole-editor framing from visualizer studies. Retire the static loop painter demonstration if the editable view proves all its behaviour. | Controllable simulated tempo, short and long tails, style/space, satellites, taps, EQ layers, routing, Freeze and Gate edge cases. |
| EQ1 | Use one linked band exercise for panel, card and drawer. Keep an independent fixture for multi-band and boundary cases. | A clean first-open editor. No manual sweep input, diagnostic columns or artificial band edits leaking into production. |
| Noise1 and Noise spectrum | Keep linked Hum/Denoise/Expand and Quality studies. Retain a dedicated spectrum study for repeatable analysis states. | Calibrated 50/60 Hz examples, capture success/failure, stale profile and audition, clearly identified synthetic data. |
| Knobs, switches and icons | Organize by operation. Start with value, refinement, power, meter, satellite and dots. Show a menu and a view switch separately. | Every interaction remains inspectable. Move ArcSlider, obsolete symbols and unapproved variants out of the recommended path. |
| Tokens, meters and tooltips | Show the same control at rest, hovered, focused, disabled and active. | Independent surface, accent and value colours. Stereo VU, OUT and GR scales, peak reset, value-only hover and one linked help strip. |

**Consolidate behaviour before classes.** Keep Knob for regular dials and Wheel for rich central values, satellites and dots. Share parsing, formatting, power, focus, ring targeting and reset rules. Preserve editable rings, signed ranges and pure meters as distinct contracts. Keep inline SlideOutPanel for EQ1 and Limiter1, anchored existing cards for wet Gate and Noise1. Use the shared EQ display wherever filter behaviour actually matches. Each product owns parameter limits and DSP. Do not write a new special-purpose widget for a one-off difference.

**High-value additions using existing tools**

- A repeatable review sequence in native editor checks for the tasks in sections 05–11. Use fixed signal and preset conditions for before/after captures. Save each outcome with the editor revision, kit revision, dimensions, view, scale and palette.
- A small shared set of audio examples for host validation. Include speech with silence, a transient with ghost notes, a bass-heavy mix, a stereo impulse and a noisy recording with room tone. Use approved recordings or generated signals. Keep playback controls outside production UI.
- A checked interaction inventory. For every shipped control record its owner, parameter or command, display unit, neutral state, exact-entry parser, power policy, help, automation behaviour and Gallery coverage. Start with exceptions and generate repeatable checks from existing declarations where possible. Avoid a second manually maintained parameter list.

## 13 · Visual direction and size

**Calm at rest, precise in motion.** One main value leads. The graph shows cause and effect. Suppress competing accents and keep secondary data visible when it is useful. Use a fully opaque centre with a continuous crest and soft edge fades. Maintain clear density differences between captions, normal values, hero values and helper text. Align signs and units on a stable baseline. Do not make type smaller to fit an overloaded panel.

| Product | Logical editor size | Optional surface · accent · ink |
|---|---|---|
| EQ1 | 1200 × 760 | Neutral with selected-node wash · Ivory controls · Ivory |
| Comp1 | 1100 × 700 / 760 × 584 Compact | Warm charcoal · Amber · Ivory |
| Gate1 | 960 × 640 | Warm charcoal · Green · Ivory |
| Delay1 | 1200 × 760 | Navy · Mint · Ivory |
| Reverb1 | 1200 × 760 | Plum · Lilac · Ivory |
| Limiter1 | 1100 × 700 / 960 × 520 Compact | Graphite · Ice · Ivory |
| Noise1 | 1200 × 760 | Forest · Mint · Ivory |

Keep Graphite as the default review baseline, glass on hold and product palettes optional. Try Ivory ink in Delay1 in place of the earlier mint-on-mint proposal. Keep red bypass, clipping and warning meanings stable. Verify rings, end dots, node cards, hover, focus, drawers and tray borders with independent colour overrides. Use shape, endpoint or text as an additional cue. Preserve selected-band identity in EQ1.

**Size discipline.** Compare at Gallery 100% with editor UI Scale 100%, then Fit, then each minimum supported size. Preserve the existing size tiers and saved dimensions. Comp1 Compact at 680 × 560 is the critical footer test. Also test signed trim extremes, External or No bus, active Auto Gain, HQ oversampling, Dual Mono, open menus and hidden help. Test small displays, high pixel density, keyboard focus, reduced colour discrimination and a screen reader. No disappearing targets, clipping, false disabled states or text jumping during live updates.

## 14 · Build once and deliver in batches

There are eight repositories. PlugKit owns shared controls, the starter, Gallery and manuals. Each product owns its parameter mapping, processor, window constraints and product tests. Use one integrator for the shared surfaces and independent owners for the product lanes. Work on disjoint changes in parallel. Avoid seven separate implementations of the same rule.

| Batch | Deliverable | Exit condition |
|---|---|---|
| 0 · Establish the baseline | Record source revisions. Verify the local Hum/Colour work separately. Capture one reference per editor and linked study. Map duplicate simulations and their unique functions. | Reproducible default and recovery state for every product, including builds without sibling repos. |
| 1 · Shared shell and Comp1 | Fix two-sided footer measurement. Move Character and Stereo. Verify mono, scale, help and compact focus. Consolidate the shared shell example in parallel. | All seven footers fit. No lost parameter or broken study. Review Comp1 Full and Compact before changing knob order. |
| 2 · Shared interactions | Consolidate gesture targeting, grouped Undo, audition release, visible monitor states, meter naming, card focus and palette inheritance. Cover automated edits during gestures. | The same gesture has the same outcome everywhere it applies. Protected states stay protected. |
| 3 · Product lanes | Dynamics pair, time pair, EQ editing, Limiter1 delivery and Noise1 recovery. Apply shared controls. Implement each product’s manual and linked study beside it. | All seven primary tasks and recovery paths pass. No extra general settings page or alternative product layout. |
| 4 · Release candidate | Freeze geometry, settle palettes, remove proven duplicates, refresh examples, screenshots and guides, validate installed formats and host sessions. | The candidate passes the checks below. Publish one Gallery and one manual set tied to the verified revisions. |

**Pinning and rollback.** Test sibling builds first. Keep shared changes additive until all consumers migrate. Merge compatible PlugKit changes, pin each product to the verified kit revision, rebuild in clean checkouts and compare with Gallery. Validate the starter as another consumer. Revert a failing product change with its pin if required. Delete a replaced API only after verifying no production, template, fallback or test consumer remains. Preserve host parameter IDs, ranges, defaults, automation order and stored state. Any required migration gets its own review.

### What we will not spend another pass on

No global Advanced drawer, second Mix, Mix Lock, output meter visibility switch, redundant safety stage, Comp1 gate, maximum reduction control, restored Quick prototype, new graphical theme engine or extra processing tier. Preserve specialist features with a demonstrated use, including EQ1 Gain Scale, Gate1 Character, Comp1 Curve, Limiter1 VU, Noise1 Algorithm and both time effects’ spatial displays. Retiring UI duplication does not justify deleting a processor capability.

## 15 · Release scorecard

**Use real work as the test.** Give people the task before showing the route. First try it without the manual or helper, then with assistance. Compare against the current build with the same material. Record the first action, unnecessary menu visits, wrong targets, recovery, time to a useful result and whether the person can identify the audible signal. Exclude required capture and playback time. Compare the products in both orders.

| Scenario | What must be demonstrated |
|---|---|
| Vocal chain | Noise1 removes the buzz, Gate1 keeps the quiet word, Comp1 levels the phrase and EQ1 catches an occasional harsh vowel. Reuse what was learned about Threshold, keying and audition. |
| Two effects returns | Set both 100% wet. Make an echo and a tail yield to the same vocal. Switch Key, disable Gate, confirm Duck still works, recall a preset and recheck Mix. |
| Mix bus | Process only the Mid in Comp1 without altering output balance. Move to Limiter1, gain-match a comparison, leave listening modes, measure a full pass and export. |
| Tracking to mix | Start in low-latency modes. Change quality, confirm the host has actually applied it, check profile compatibility and compare a time-aligned render. |
| Recovery | Lose an external key mid-audition, resize a drawer, interrupt Learn, switch A/B, reopen a session, undo a grouped setup and recover a failed measurement. |

**Proposed acceptance standards**

1. **Productivity.** Aim for at least four of five representative users to complete each changed primary task without coaching. No extra action on the main path. Re-test a changed position against baseline before finalizing it. A small panel guides decisions and does not establish broad preference.
2. **Trust.** Everyone must identify the active monitoring signal and return to normal before export. One reproducible wrong-signal render, lost profile, stuck audition, misdirected edit or unreachable primary control blocks the affected change.
3. **Audio integrity.** Compare deterministic renders before and after layout work. Match latency and state, control randomness, use a null comparison where valid and investigate unexpected differences. Verify every peak and loudness tap with reference signals. Exercise silence, transients, sustained and asymmetric stereo, clipping, high feedback and bypassed tails. UI work must add no audio-thread blocking or avoidable real-time load.
4. **Host integrity.** Verify standalone and plugin builds where supported. Use real AU, VST3 and CLAP hosts for routing, offline bounce, automation playback and writing, session reload, two instances, transport changes and window restoration. Include mono/stereo layouts where supported, common sample rates plus product boundaries, small and large buffers, tempo changes and host bypass. Check the supported OS and scale combinations. Do not infer a host result from Gallery.
5. **Gallery integrity.** Cycle every page, reopen menus during playback, test fallback and live configurations, adjust shared values in each direction, undo and reload. Compare actual-size, narrow and compact screenshots. Test page scrolling over an inactive knob. No crashes, leaked editors, stale highlights, duplicate help or misleading synthetic state.
6. **Documentation.** Each changed workflow ships with a one-minute starting path, annotated result, recovery case, mouse and keyboard instructions, host automation aliases, setup side effects and current screenshots. Update all seven product guides plus shared controls and the index, the component inventory, Gallery layout notes, help, power rules and starter. Run document and broken-link checks. Publish only verified behaviour.

**Stop rule.** One batch review includes a runnable Gallery, same-size before/after images, the exact task, a pass/fail record and known gaps. Fix blockers before proceeding. Once a task passes, reopen it only with new evidence. Aesthetic preferences go into one final comparison, not a rolling redesign.

## 16 · Evidence and status

This is a design and engineering plan. The images show existing interfaces. Proposed control sequences are specifications. No new user benchmark, DAW listening test, shipped palette or audio change is claimed.

The review used the Gallery 407 baseline, shared and product guides, product editor sources, component inventory and the previous suite review. Revisions were PlugKit 3710ccb, Comp1 4bddcbc, Gate1 6d8937f, Delay1 8c59b88, Reverb1 b871a51, EQ1 cdaeed7, Limiter1 0fd604a and Noise1 07a018e, including local first-edit work in PlugKit, Comp1 and Noise1. Gallery runs actual production editors and processors against generated inputs where available. Some studies remain independent.

**Verification sources** — PlugKit’s `PluginFooter.cpp`, `FooterSelector.cpp`, `WetGateBinding.h`, `DetectionHandles.cpp`, `LimiterDisplay.cpp`, `QualityPopover.cpp`, `PowerToggle.cpp`, `gallery/Pages.cpp`, `gallery/NativeEditors.cpp` and `gallery/NativeEditorChecks.cpp`. The product editors and their guides in `docs/manuals` describe current behaviours. The earlier [detailed interaction review](SUITE-UX-PLAN.md) provides additional examples. This plan takes precedence for future layout decisions.
