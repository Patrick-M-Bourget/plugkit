# Seven plugins, one workflow

**Implementation update** · [Gallery 455 verification, product tasks and remaining release checks](SUITE-UX-VERIFICATION.md). The proposal below records the Gallery 407 baseline. Use the [current manuals](manuals/README.md) for operating instructions.

**Revision 2 · Review proposal · Gallery 407**

**Make the first move obvious, the second move easy to find and the result easy to trust.** The strongest controls already do this. In Limiter1, turning Gain makes a visible difference to GR and OUT. In EQ1, a single node leads naturally to a deeper edit. Use those as the benchmarks.

The biggest remaining problems are hidden relationships, conflicting meanings and too many places to test the same interface. Keep the current silhouettes. Spend the next round on those problems before changing colours or adding controls.

## 1. Decisions for review

| Priority | Recommendation | Cost or risk addressed |
|---|---|---|
| First | Consolidate duplicate Gallery windows and establish one trustworthy live editor per plugin. Keep the specialist studies. | A designer can approve the wrong layout or simulated behaviour. |
| First | Move Comp1 Character and Stereo into the common footer. Test minimum width before migrating the other six. | Remove two unrelated decisions from the graph without crowding the bottom row. |
| First | Give every listening mode an unmistakable exit. Verify automation, missing keys and monitor state on reopen. | A convincing display can still represent the wrong signal. |
| Next | Align the two dynamics rows and make secondary controls discoverable. Fix the shared time-effect Gate drawer. | Reduce hunting and accidental changes without introducing another panel. |
| Next | Separate setup, listening and display preferences. Refine only the controls that fail a task. | Protect existing muscle memory and keep compact layouts practical. |
| Last | One visual pass across the suite, then freeze layouts. | Avoid another round of per-plugin restyling. |

**Recommended cuts** — duplicate complete simulations, obsolete product studies that suggest a different way of working, repeated captions that only restate an obvious value, inactive display controls that have no job in the current view and standalone icons whose parent is unclear. Keep source and fallback coverage until replacements are verified.

**Keep out** — universal Advanced tabs, a second Mix, Mix Lock, meter-visibility switches, extra global bypass wording, floating explanation balloons, a Comp1 gate or Max GR, and ArcSlider in production. No new UI component, custom variant, parameter removal or changed sound is required for the first batch.

**The tests below are proposals.** Images are current production-editor captures, not mockups of the recommendations. This review covers all seven product pages, all nine other Gallery pages, the manuals and the relevant control and layout sources. It does not establish listening quality or user preference.

## 2. Which things should become icons?

**Use a symbol for an action, a value for a setting and a short name for a choice whose consequence is hard to predict.** Prefer the existing PlugKit icon library. A familiar symbol earns a smaller visual footprint, never a smaller usable target.

| Use | Decision |
|---|---|
| Icon only | Power, close, undo/redo, previous/next, polarity, tap, note Sync, Freeze, momentary Key Listen, pause/restart, drawer chevrons, View and Scale. Learn uses the shared sparkle on Comp1 Threshold. Keep each attached to its owner. |
| Symbol or value with context | A belongs to the local automatic function. L/R and M/S name the active balance domain. Stereo placement shows its glyph and value. Use the selected shape icon in EQ1 with readable shape names in its menu. Keep a small visible label for an unfamiliar knob glyph. |
| Value alone where obvious | Comp1 Clean, VCA, FET or Opto. Gate or Duck in Gate1 makes “Mode” redundant. Try “Single”, “Dual” or “Ping-Pong” without a Stereo prefix in Delay1. Keep Key and Start where “Internal” or “Left” alone could mean several things. |
| Keep words | Preset names, Copy, graph views, Post EQ and Decay EQ, Quality where context is weak, Match, Clear Profile, Unity and Delta. Keep Noise1 Learn beside its instructions. A sparkle there alone could look like automatic cleanup. |
| Never rely on a bare symbol | A latched difference signal, missing bus, pending host change, stale profile or destructive action. Retain REMOVED, Delta On, Unity On and comparable explicit feedback. Do not reuse the headphones alone for both hold and latch. |

**Two icon collisions to fix.** Use the musical note everywhere for tempo sync and retire the metronome from the recommended examples. Keep the Shimmer motif inside its labelled knob and the Learn sparkle as a command. An A on Release means Auto Release, an A on Threshold means Auto Threshold and an A inside Out means Auto Gain. Give each its full spoken name, state and one-line help. If a person has to open help to distinguish two neighbouring icons, restore the shorter word.

**Shared geometry.** Prefer the existing corner positions over floating buttons. Primary satellite at upper right, local automatic action at upper left when paired with Learn, time actions in free corners. Preserve a proven placement if moving it would collide with a ring, dots or satellite. Use a generous invisible hit area, visible keyboard focus and a single lit target. Test the boundary at the smallest supported size and UI scale. Reserve downward marks for menus, sideways chevrons for horizontal expansion and an explicit open state for drawers.

## 3. Control orchestration

### Allocate the face first

A face is the value someone will reach for repeatedly. The ring is an optional refinement of the same action. A satellite is a second frequently used value that deserves its own target. Use a drawer for a local group. Avoid burying a frequent parameter in a menu or a very narrow arc. A metering arc never changes a parameter.

**Recommended face order from left to right.** Parentheses describe the second interaction. The bold entry is the visual anchor.

| Product | Proposed arrangement and control ownership |
|---|---|
| Comp1 | Attack · Ratio (Knee) · **Threshold** (GR indication, Auto, Learn) · Release (Hold, Auto) · Colour (face power). Compact keeps Ratio · Threshold · Release. |
| Gate1 | Attack · Ratio (Knee) · **Threshold** (Hysteresis) · Depth · Release (Hold). In Duck, retain the positions and stored Ratio/Knee but disable those targets. |
| Delay1 | Pitch · Diffuse · Feel · **Time** (Feedback satellite, style dots, Tap, Sync, mode-dependent ring) · Tone (Low Cut) · Drive (Wow) · Width (Duck). |
| Reverb1 | Pre-delay (Sync) · Shimmer (Pitch) · Distance · **Decay** (Size satellite, Space dots) · Tone (Low Cut) · Character · Width (Duck). |
| EQ1 | Frequency · **Gain** (Dynamic Range plus live change) · Q. Keep shape, placement, slope and dynamics local to the selected band. Preserve graph-first editing. |
| Limiter1 | Lookahead (Timing drawer) · Link (Release Link) · **Gain** · Inflate (Curve) · Clip. Ceiling remains a draggable line and value. Compact keeps Gain beside the graph and Ceiling available. |
| Noise1 | Frequency (Q) · Depth (Harmonics, Hum power) · Sensitivity · **Amount** (Denoise power) · Floor · Threshold (Hysteresis, Expand power) · Ratio (Range). |

**Do not repurpose the same control mid-gesture.** Finish or cancel the gesture on its original parameter before a mode, preset, channel or band changes. In particular, switching Delay1 to Ping-Pong must never transfer an in-progress Spread drag to Cross.

**Dynamics trial.** Change only Comp1’s order in a separate Gallery comparison after the footer. Both products would then share the left pair and centre, and Comp1’s central trio would match Compact. Keep Gate1 Depth next to Threshold because the fastest setup is to set the boundary and the attenuation. Release remains at the edge in Gate1. Do not move both products to force symmetry. Reject the trial if switching between Attack and Release gets harder without a clear gain in finding Ratio.

**Readouts versus artwork.** Always show the primary threshold, time, gain, decay or amount. Prefer a number for Ratio and values people reproduce, especially Gate1 Depth in dB. Try replacing the anonymous arrow inside Depth with the existing numeric treatment. For Width, Tone and Character, keep the quiet glyph at rest. For Colour and Noise1 powered faces, keep the actual value legible while editing, with a stable power target. Never substitute a new font when the state changes.

### Rings that need special handling

- **Ratio** — Knee on both dynamics products. Noise1 Ratio controls expansion range on its ring. Preserve Range because it sets a useful maximum. Name it immediately on hover, focus and entry. Do not silently assign Knee there.
- **Threshold** — Comp1 shows reduction. Gate1 and Noise1 set Hysteresis. Use live ink with no draggable endpoint for the former. Give the latter an edit marker, parameter name and independent focus. Hysteresis changes the closing point, not Threshold.
- **Time** — Single exposes Spread, Dual selects a channel and disables Spread, Ping-Pong exposes Cross. Clear stale ring focus on mode change. Do not redirect a disabled ring gesture to Time. Explain the active role before movement and retain each stored value.
- **Tone** — Low Cut always begins at Off on the left and rises clockwise. Delay1’s face filters repeats. Reverb1’s face controls Brightness. Match how they move and preserve their distinct readouts.
- **Width and Duck** — The weakest pairing. Retain the direct ring for the first pass. Change the existing Width helper to name both jobs and identify the ring as Duck before a drag. Preserve the stored dot and separate live reduction arc. Test finding Duck with help hidden. If it fails, trial moving Duck to the existing local drawer beside Gate with separate ownership. Rename the drawer only if both actions actually live there. Compare that extra click against discoverability. Never leave two editable Duck controls or let Gate power disable Duck.
- **Release** — Hold is its outer ring in both dynamics plugins, Noise1 Timing and the wet Gate drawers. In automatic wet gating the face becomes unavailable while Hold remains useful. Keep the ring, note icon and keyboard path active and readable. Do not dim the whole composite.
- **In and Out** — Keep the three small knobs the same size. In has trim and balance. Out has gain and balance, L/R or M/S, polarity, Auto Gain and the single Mix. Hide unavailable stereo operations on mono without disturbing the other targets. Keep the distinction between manual trim and effective gain.

### Power, drawers and recovery

| User intent | Rule | Specific application |
|---|---|---|
| Compare a stored amount | Use face power when that knob owns the process. A press that becomes a drag must not click power. | Colour, Hum Depth, Denoise Amount, Expand Threshold. Keep an unambiguous centre or symbol hit area and independent access to the amount. |
| Make a first edit | Activate only on a real changed user value. Group activation and value in one Undo. | Hum, Colour and detector nodes. Do not generalize to every dim control. Keep deliberately bypassed EQ bands protected. |
| Set a value to zero | Avoid another switch where zero already removes the effect. | Clip, Inflate, Duck, Shimmer amount. Preserve stored secondary settings at zero. Feedback at zero still produces the first repeat. |
| Set up an unavailable action | Keep the prerequisite visible and the way back reachable. | Learn in Live, Ratio in Duck, gated timing in Auto, external key without a bus. Do not silently switch a host mode or a learned profile. |
| Refine one local process | Use existing horizontal expansion where the row has space. Use the established anchored drawer for a compact group. Keep the opener visible. | EQ1 dynamics and Limiter1 Timing expand sideways. Noise1 Detection/Timing and the time-effect Gate drawers stay with their parent groups. |

**Drawer acceptance.** A chevron opens or closes only its panel. Opening a drawer must never power the process or change the sound. One local drawer per group. Avoid covering the edited handle, meter scale or live value. In a disabled panel the power action retains full contrast. Close with Escape or the opener and return focus. Closing a panel preserves values. Delay1 and Reverb1 must keep Gate power, Auto, threshold, Hold sync and Release in the same order. Preserve Reverb1’s Restore path for older sessions.

![Delay1 automatic Gate with Hold available](manuals/images/delay1-slide-auto.png)

![Limiter1 Timing attached to Lookahead](manuals/images/limiter1-timing.png)


## 4. Meters and visualizers

**Use the signal path as the layout.** Put an input or detector meter on the left where present. Keep GR beside OUT on the right. Avoid adding identical meter columns to all seven. The graph should answer the question the musician is asking in that view.

| Product | At a glance | Remove or reduce |
|---|---|---|
| Comp1 | IN on Level, KEY in Detector, GR and OUT on the right. The threshold line, wheel and graph agree. | Keep the GR column as the precise reference. Use the ring for quick peripheral feedback without repeating the numeric peak. Preserve it in Compact. |
| Gate1 | See opening, closing and maximum attenuation on one time axis. Keep the quietest wanted note visible. | Stop the trace painting through view labels. Use the established soft fade behind the tabs. Keep the inset within the graph’s quiet area and check its footprint at minimum width. |
| EQ1 | Response, selected band, dynamic movement and OUT. | De-emphasize unselected curves during a drag. Keep the analyzer’s frequency and gain scales readable and leave the graph clear at first open. |
| Delay1 and Reverb1 | Time or tail, spectral layers, Duck activity, key threshold in the Gate drawer and OUT. | Keep the key meter local. Avoid extra input columns. Hide helper geometry when neither selected nor focused. Preserve visible handles. |
| Limiter1 | DRIVE, GR and OUT remain stable across views. Gain affects DRIVE. OUT reflects delivered signal including monitor changes. | Keep one deepest GR label. Remove Scroll from VU and Loudness only if Meter stays in place and keyboard focus moves safely. Keep the last scroll speed when returning to Level. |
| Noise1 | IN, a readable input/profile spectrum, harmonic markers and the correct OUT or REMOVED destination. | Remove repeated status text once the graph proves success. Keep missing or invalid profile guidance visible. |

**Measurement rules.** Distinguish the moving value, held peak and reset action. A held maximum reset must not reset integrated loudness. Clear incompatible held units after a true-peak mode change. Keep dBFS, dBTP, LUFS and VU explicit where the scale could be misread. Keep the trigger and effect visually distinct even in greyscale. Check silence, steady tone, a transient train, linked and asymmetric stereo, short peaks, a clipped input and a bypassed tail. Compare taps against known input and a reference render before changing ballistics or names.

**Graph editing rules.** One hovered target, one contextual readout, one selected node. Opening a card or changing layers must not change the sound. The pointer must reach the card without losing it. Test coincident nodes, panel edges, switching bands with a drawer open and controls beneath the card. Keep EQ-specific slope and shape editing where implemented. Tail, Room, Field and Trail keep their physical handles and use the same label placement and dismissal rules.

![Comp1 Detector with KEY and a filter card](manuals/images/comp1-detection-card.png)

![Limiter1 with both monitoring states active](manuals/images/limiter1-monitoring.png)

## 5. What to cut and consolidate

**First remove duplication from the review environment.** Gallery is where layout decisions are made. A second window that looks like the product but responds differently is more expensive than an extra control.

| Current evidence | Decision |
|---|---|
| Complete editor, Plugin footer and Limiter1 all call the simulated editor builder in Pages.cpp. Limiter1 also has its real editor. | Retain one simulated shell on the shared footer page where the exercises depend on it. Point Complete editor there, preserving the old page route. On Limiter1 keep the real editor plus isolated meter and quality studies. Load the simulated full editor only as an explicitly marked fallback when production is missing. |
| Limiter1 includes an alternative Gain/Ceiling fader tray. | Remove it from the product page. If FaderColumn lacks coverage elsewhere, keep a single labelled control study in the shared catalogue. Retain the approved Gain wheel and Ceiling line. |
| Gate1, Reverb1 and Delay1 show large secondary recreations beneath their live editors. | Keep the unique exercises and cut the duplicate chrome. Gate1 needs timing and trigger examples. Time effects need a controllable tempo, editable displays and Freeze/Gate studies. Preserve the linked BPM control before retiring anything. |
| Delay1 has a static LoopFilterResponse exercise alongside the editable four-pass display. | Keep the live interaction. Archive the static example if it demonstrates no additional renderer behaviour. Preserve painter tests. |
| EQ1 exercises use independent example bands. Noise spectrum has an independent synthetic example. | Keep independent data where it teaches a purposeful state. Identify it as a sample in the card caption. Never imply a change affected the live editor. Keep a flat production EQ on first load. |
| The knob catalogue shows both Knob and Wheel, generic rings, face power and ArcSlider. | Reorganize by decision — ordinary value, second editable value, live meter, powered amount, wheel with satellite. Keep the specializations. Move experimental examples out of the recommended path. |
| Switches, icons, meters, tokens and tooltips show techniques without always showing consequences. | Show the same actions in off, available, armed, active and unavailable states where relevant. Demonstrate a held audition beside a latched one, one local drawer and one missing-key recovery. Reuse existing controls. |

**Before deletion** — classify each example as live, linked, independent or fallback in its existing caption. A linked parameter does not imply shared measurements. Limiter1’s study has separate history and monitoring. Gate1’s study uses absolute times while production derives effective timing from trims. Time effects simplify their signals. Preserve one exercise for each unique gesture, test navigation links and build both with and without sibling repositories. Keep the Gallery’s actual-size option. Do not add a second Gallery-wide helper.

**Product feature candidates.** Start with the already-disabled Scroll selector on Limiter1 VU and Loudness. Keep Gate1 Character until a comparison proves its linked timing macro is redundant. Keep Noise1 Algorithm, Limiter1 VU, EQ1 Gain Scale, Comp1 Curve and both time-effect Frequency views because they expose distinct decisions or measurements. Do not delete audio parameters on the strength of screenshot density. If a control still looks unnecessary, remove it from a comparison layout, run its specialist task and reject the change if a useful result becomes unreachable or slower to recover.


## 6. Comp1 is the first proof

**Current Full and Compact**

![Comp1 Full](manuals/images/comp1.png)

![Comp1 Compact](manuals/images/comp1-compact.png)

**Proposed reading order in both views**

`In +0.0 dB  ·  Key Internal ⌄       Zero Latency ⌄  ·  Clean ⌄  ·  Stereo ⌄  ·  Out +0.0 dB  ·  View  ·  Scale`

The dots indicate groups for this document. Use spacing in the actual interface. Keep the existing icons for View and Scale.

1. Move the two existing FooterSelector instances from Display to Footer. Keep each bound to the same parameter, session history and keyboard commands. Remove the old targets and their tab stops. No second copy in Compact.
2. Leave Level, Curve, Detector and held Key Listen near the display. In Compact, keep Key Listen and let Level use the freed width. Leave the meter scale and Threshold handle fixed. A graph switch must never resize the editor.
3. **Zero Latency** names the processing mode. Keep Lookahead and Oversampling in its existing popover. Show actual reported latency there in ms and samples, including the fixed delay at zero Lookahead in High Quality. Show the effective oversampling factor when capped. Never imply the knob time equals host delay.
4. **Clean, VCA, FET, Opto** are the compression styles. Show just the current value. Use “Character” consistently in help and the manual to match the existing control name. Explain that Colour adds harmonics separately. A character change must preserve the tuned values.
5. **Stereo, Dual Mono, Mid, Side** choose what gets processed. Retain the placement glyph. Keep pan and L/R or M/S balance in Out. Hide the processing choice on mono and reclaim its space.
6. Start at Full 1100 × 700 and Compact 760 × 584. Test the minimum Compact 680 × 560 with External, signed trims, High Quality, Dual Mono and Auto Gain active. The reference Compact capture has about 190 px between Key and the mode. Losing 80 px makes a straight transplant risky.

**Shared dependency.** PluginFooter currently reserves the right items at ideal width before it compresses the left. Measure both groups before placement. Reserve In, Out, View and Scale, shorten mode text first (“HQ 4×” or “Zero Lat.”), then tighten selector insets within existing limits. Retain full accessible names and menu text. Restore padding on expansion. If still too wide, revisit wording before adding another menu. Reject clipping, tiny fonts, a second row or hidden processing state.

**Acceptance.** Tune a vocal with Learn, compare two styles at the same Ratio, process the Mid, trim Out and switch views. The graph, audio, keyboard focus, undo history and current selections must follow the same instance. Verify that processing a Mid does not change the output pan mode.

### Put each control where the decision happens

| Place | Stable purpose | Limit |
|---|---|---|
| Header | Presets, history, A/B, Copy and far-right global power | No extra status text. Global bypass dims the editable body. Let traces settle and tails finish according to the engine. |
| Display | See the signal, grab a handle, choose the view, hear a relevant signal | Every movable handle has a useful readout. One active card. No duplicate tooltip or setup selector over unrelated data. |
| Centre | The one main move and its most frequent companions | Keep the curved, opaque surface and uninterrupted top edge. Keep related controls close. A ring shares a purpose with its face. |
| Local drawer | Fine control for one named function | Anchor to its owner. Open one at a time. Escape restores focus. No general Advanced shelf. |
| Footer left | In, then Key wherever a global key exists | Leave EQ1's per-band key on its band. No empty slots for unsupported routing. |
| Footer right | Processing setup, then Out, optional View and Scale | Keep Output Gain, Pan ring, Pan mode, polarity, Auto Gain and Mix in the shared tray where supported. No duplicate Mix knob. |
| Help | One quiet line explaining the current target or how to recover | Hover and keyboard focus agree. Keep popups for values and editing. Closing help must never hide essential signal or routing state. |

**Footer destinations** are listed between In and Out. Keep the two groups visually separated by flexible space. Reuse the established controls and popovers. Any genuinely new component or variant needs separate approval.

| Plugin | Left after In | Right before Out | Deliberate exception or reduction |
|---|---|---|---|
| Comp1 | Key | Processing mode · Character · Stereo | Keep continuous Auto and one-shot Learn on Threshold. |
| Gate1 | Key | Lookahead · Setup · Character · Gate/Duck | Relabel Source as Setup in the UI after testing comprehension. Keep the reset warning and one-step undo. Pair power and time so the icon has an obvious owner. |
| Delay1 | Key | Time Change · Stereo · Start when Ping-Pong | Keep Start adjacent to Stereo. Style stays on Time. Sync stays with the time it changes. |
| Reverb1 | Key | Leave clear | Keep Space on Decay. Keep Post/Decay inside Frequency. |
| EQ1 | Analyzer | Gain Scale | Identify the ambiguous 100% as Scale in the readout or its existing label. Keep the graph range on the axis. |
| Limiter1 | Unity · Delta · Scroll · Meter | Quality · Style | Keep direct controls in both layouts. Only show Scroll in Level after checking stable placement and focus. Test whether users still notice active monitoring. |
| Noise1 | No global Key | Quality with effective delay · Algorithm | Keep latency visible when it matters to recording. Explain Live limitations at Learn. Do not make selecting a quality silently clear a profile. |

**No new toolbar.** The minimum useful move is to remove a decision from the wrong place. A setting moves only if its new owner is clear and frequent tasks take no extra steps.

## 7. One interaction contract

**State before styling.** Document the owner, stored value, effective value and route to recovery for each control. Use the existing focus, accent, power and help treatments. Verify with colour removed.

| State | What a person can do | Test that catches a regression |
|---|---|---|
| Ready | Drag, scroll, step, type, fine-adjust or reset where supported. | Drag up, Shift-drag, arrow-step, F2, Escape and Home. One deliberate gesture gives one undo step. |
| Off, editable | A real value change activates opted-in targets. Keep explicit power for comparing saved values. | Comp1 Colour, Noise1 Hum and Comp1/Gate1 detector nodes. Hover, selection, invalid or unchanged input, cancelled edits, preset recall and automation must not activate them. Undo restores both value and power. |
| Unavailable | Explain the prerequisite and keep the way back reachable. | Live cannot learn a Noise1 profile. A disabled bus cannot be auditioned. Ineligible items cannot intercept a drag or receive a dead tab stop. |
| Automatic | Distinguish a moving estimate from a stored setting. State what a hand adjustment will do. | Compare Learn once and Auto Threshold through silence, new audio, a Ratio change that keeps Auto active and a Threshold edit that takes over. Check the engine value against the line and wheel. |
| Read-only | A meter can identify its value without suggesting drag. | A GR arc must never steal a threshold edit. On an editable ring, highlight only the ring and name the parameter with its unit. Test the seam, satellite and dots. |
| Global bypass | Keep settings editable while meters settle. Retain the fixed red header icon. | Tune while bypassed, then restore. Check tails, host bypass, latency compensation and that a local edit never clears global bypass. |

**Keyboard and pointer.** Keep F2 for numeric entry, Space for power, Return for the existing focused action, Escape for dismissal and Tab order matching the visible layout. Use Shift for fine movement and Option/Alt for eligible rings. A centre press that turns into a drag must never also count as a click. Anchor a readout near its target, clamp at edges and reserve space for signed values and units. Put instructions in the helper. A slider under a popover must never receive a scroll meant for the popover.

### What am I hearing?

| Action | Contract to preserve or prove | Visible evidence and recovery |
|---|---|---|
| Key Listen, EQ1 detector audition and band Solo | Hold while listening. End on release, lost capture, focus loss, bypass or editor destruction as applicable. | Light the existing owner, name the signal while active and verify return to the mix. Distinguish no bus from a silent connected send. |
| Noise1 Listen Removed and Limiter1 Delta | Click to latch, click again to leave. Both can fundamentally change the signal being monitored. | Retain the existing active state with a plain signal name on the relevant meter or control, visible with help closed and in Compact. Never rely on an icon’s colour alone. |
| Limiter1 Unity | Comparison level, distinct from output Auto Gain and loudness matching. It can coexist with Delta. | Make both states legible together. Verify the actual output and measurements before and after closing the window. |
| Delay1 and Reverb1 Freeze | Preserve click to latch and hold to audition. Reverb1 Infinite accepts new sound. | Verify the feedback on the graph and how to release a held chord. Never conflate Freeze with a monitoring switch. |

Do not silently change persistence, export behaviour or host automation as a visual cleanup. Record what the rendered file contains with each monitoring state. If surprising, prioritize a separate audio behaviour decision before shipping. Do not replace Unity and Delta with identical headphone icons.

## 8. Seven product tests

Run each starting from the default state, then repeat from a saved session with a different routing or mode. The first sentence is the task to give a tester. Avoid naming the control in the prompt.

### Comp1 · Level a vocal without flattening it

“Make the quieter words easier to hear, then keep the compressor from reacting to bass.”

- **Path** — Threshold or Learn, Ratio, Release, then Detector only if needed. Confirm GR follows the loud words. Choose a fixed threshold or continuous tracking deliberately. Return to Level and compare at matched loudness.
- **Simplify** — Apply section 6. Keep all five faces in Full. Trial the revised order in section 3 independently. Retain the three-control Compact layout. No extra manual status label, gate, Max GR, duplicate source profile or threshold drawer.
- **Prove** — Move an inactive filter, audition, release and undo. Repeat with a missing key, silence during Learn and Auto engaged. Compare Colour off then edited. Confirm Auto Release and Auto Threshold never share an ambiguous focus target.

### Gate1 · Keep the quietest wanted hit

“Remove spill in the gaps without cutting off the last note.”

![Gate1](manuals/images/gate1.png)

- **Path** — Starting setup, Threshold, Depth, Ratio and Release. Level shows the opening decision and envelope. Detector narrows what triggers it. Keep the large Threshold and directly accessible Ratio.
- **Simplify** — Keep setup and Key conceptually separate. Setup changes timing, Ratio, Knee, Hysteresis and filtering and switches Lookahead off. Make this consequence visible before choice. Keep Character beside setup. Compare the inset over the quietest trace at minimum size.
- **Prove** — Change Key without resetting the setup. Undo a setup in one step. Try Gate and Duck with a silent send and with the bus removed. Confirm the GR direction. Distinguish the Lookahead setting from the fixed 10 ms host latency when enabled.

### EQ1 · Remove one harsh note

“Cut a harsh resonance only when it jumps out.”

![EQ1](manuals/images/eq1.png)

- **Path** — Create a band, sweep, adjust Q, hold Solo and release. Pull Dynamic Range from neutral and watch the difference between stored range and actual action.
- **Simplify** — Protect the flat first-open graph, per-node colour and per-band source. Identify what the footer percentage scales. Keep the graph range on the axis. The selected band’s controls must move as one unit.
- **Prove** — Cycle adjacent bands near both edges. Test an unsupported filter shape, two overlapping points, Gain Scale at zero, external key, bypass and undo. The band power, top icons, drawer and node card must follow the selected band. Do not restore Gallery diagnostic sliders.

### Delay1 · Place a repeat in the gap

“Make a dotted repeat alternate sides and get out of the way of the vocal.”

![Delay1](manuals/images/delay1.png)

- **Path** — Time, Sync, Feedback, Ping-Pong, Start, Duck and Out → Mix. At 120 BPM verify a dotted eighth at 375 ms with offsets neutral. Feedback at zero still gives the first repeat.
- **Simplify** — Keep style dots on Time. Identify the Time ring’s current role when changing mode. Keep Start only where meaningful. Preserve Time Change as a different decision from Sync.
- **Prove** — Change tempo, drag Trail and compare the typed time. Check four-pass Frequency, low cut and resonance. Switch to mono. Test Gate timing independently of Duck, Freeze and the missing-key fallback.

### Reverb1 · Put the vocal in a room

“Add space while keeping consonants clear and stopping the bass from lingering.”

![Reverb1](manuals/images/reverb1.png)

- **Path** — Space dots, Decay, Pre-delay, Tone and Out → Mix. Compare low cut before the reverb, Post filtering and low-frequency decay time. Use a phrase followed by silence.
- **Simplify** — Preserve the seven-control panel, satellite and dots. Align the Tone ring, Width/Duck, Gate, Key Listen and Freeze with Delay1. Preserve Brightness and decay multipliers as distinct musical quantities.
- **Prove** — Drag short and long tails, coincident points, Room and Field boundaries. Switch Post/Decay without altering either curve. Check the selected node, unit and card against the engine. Compare Freeze with Infinite and test a fully wet return.

### Limiter1 · Raise level and trust the result

“Get a louder master, compare it fairly and confirm the peak and programme loudness.”

![Limiter1](manuals/images/limiter1.png)

- **Path** — Gain first. Set Ceiling on the line or readout. Watch GR and OUT, compare with Unity, clear monitoring and measure a full pass. Keep Timing local. Do not require touching Attack or Release.
- **Simplify** — Preserve DRIVE on the left. It includes Gain before limiting. Keep GR and OUT right. Keep the distinction between sample peaks, true peaks, VU and integrated loudness. Style changes Attack and Release together. State that before selection.
- **Prove** — Switch Level/VU/Loudness and Compact during a measurement. Verify reset, pause, Match eligibility and the displayed ceiling unit. Confirm Meter zoom and Scroll do not affect sound. Compare rendered output with a reference meter after positive output trim, partial Mix and monitor changes.

### Noise1 · Remove noise without removing words

“Remove a steady electrical buzz, then reduce room noise without dulling speech.”

![Noise1](manuals/images/noise1.png)

- **Path** — Start with Frequency at 50 or 60 Hz and Depth for hum. For room noise, choose Monitor or Studio, learn three uninterrupted seconds of room tone, adjust Amount and listen to what was removed. Use Expand only for residual spill.
- **Simplify** — Keep the three processors independent and the seven-knob geometry. Amount stays useful as a preset value before capture. Explain why processing needs a profile. In Live, identify the route back to Learn. Keep Detection and Timing local.
- **Prove** — Test no profile, good profile, interrupted replacement, changed Hum while learning, rate change, Live round trip, A/B and reload. Dismiss must preserve the old measurement. Explicit clearing is separate. The removed signal must be identifiable without the help strip.

## 9. Visual finish and component ownership

**One owner per interaction.** PlugKit owns shared geometry, typography, focus, gesture and menu behaviour. The product owns parameter mapping, routing, defaults and the signal tap. The Gallery owns only the example scenario. Make the shared change once and test the seven consumers. Keep Wheel for satellites, dots and live central values. Keep Knob for simpler controls. Standardize their shared behaviours before considering a code merger.

**Visual hierarchy.** In a one-second glance, find the main gesture, its effect on the signal and any exceptional listening state. At rest let the graph and one main value lead. Use Graphite as the neutral review baseline, then product palettes. Preserve EQ1’s band-driven surfaces. No glass, new ornament, alternating backgrounds or extra explanatory badges.

- **Surface and edges** — Compare the opaque centre curve, subtle edge fades and meter integration with EQ1. Test the crest against the brightest moving trace. No grid bleed, seams or clipped glows.
- **Type and space** — Use shared type roles for the hero value, ordinary numeric value, units, labels and helper. Align signs, decimals and baselines. Reserve the longest value, avoid jitter, and check at actual size before judging Fit. Maintain useful hit areas around small icons.
- **Motion and colour** — Highlight one target. Keep unrelated values quiet. Never convey off, selected, clipping or audition solely by hue. Change surface, accent and icon ink independently. Check dots, outer rings, readouts, selection, focus and disabled states. Preserve red for global off and established warning meanings.
- **Menus** — Keep the shared rounded menu, downward disclosure mark, selected item, keyboard navigation and edge placement. Give view tabs a stable footprint. Name icons for assistive technology. Retain words where a symbol cannot distinguish two actions.

## 10. Delivery order and stopping rules

**Keep scope finite.** Run the Gallery cleanup and the Comp1 footer measurement in parallel. Settle the shared layout and monitor rules before product rollouts. Hold a single review per batch. If the baseline passes a task, preserve it. Optional trials are limited to Comp1 Ratio placement, Duck discoverability and view-specific Scroll. Do not bundle these into one comparison.

| Batch | Scope and owner | Gate to continue |
|---|---|---|
| 0 · Baseline | Gallery maintainer records current editor, kit revision, study source and task captures. Verify pending first-edit work on its own. | Each screenshot identifies the real editor, state and signal. Verify production versus fallback navigation, preserve the existing sessions and capture the baseline before removing duplicate windows. |
| 1 · Prove the footer | PlugKit owner and Comp1 owner implement section 6 together. | Minimum and default Full/Compact pass with keyboard, automation and long values. Compare every other footer before rolling out. |
| 2 · Prevent wrong-signal mistakes | Shared controls owner covers audition, unavailable states, gesture targeting and focus. Product owners reproduce bus, monitoring and capture cases. | Demonstrate recovery with help closed. No stuck audition, accidental toggle, silent destructive action or mislabelled meter. |
| 3 · Finish families in parallel | One owner each for dynamics, time effects, EQ and delivery/cleanup. Use one shared maintainer for code touching multiple products. | Each task in section 8 passes. Limit each family to one comparative layout trial. Keep the original when the benefit is unclear. |
| 4 · Finish the suite | Gallery and documentation maintainer refreshes linked studies, screenshots and manuals. Run the same release matrix on pinned builds. | Every changed interaction has an editor test, a Gallery check and matching instructions. Archive superseded guidance. |

**Decision rule.** Fix wrong sound, lost work and unreachable controls first. Then fix repeat errors or unnecessary steps. Leave cosmetic preferences that survive the task tests for a single final polish review. Do not reopen more than one shared interaction at a time.

**Review packet per batch.** One runnable Gallery, paired before/after captures at the same size, the shortest task that demonstrates the change, failures and remaining uncertainties. Keep one decision log. If a change needs a new component, audio behaviour or parameter migration, separate the decision from layout work.

## 11. Gap review and final release checks

**Second review.** The highest-risk gaps were false consistency, loss of state across transitions and treating a Gallery pass as audio evidence. The following checks are part of the plan.

| Risk in the original direction | Revised decision and check |
|---|---|
| Putting everything in the footer recreates the original Comp1 problem. | Move global setup only. Keep parameter actions, local editing layers and meter gestures next to their targets. LimiterDisplay attaches four controls separately. There is no shared display menu to absorb them. Keep the direct controls. Test the conditional Scroll change in both layouts and restore it everywhere if it causes jumps. |
| Standardizing names hides consequences. | Keep Limiter1 Style’s timing changes explicit. Gate1 Setup resets more settings than Comp1 Character. Run a before/after parameter diff for each, then undo. Never change host parameter IDs for a display label. |
| Moving Ratio and the footer at once makes results impossible to interpret. | Ship the footer trial independently. Keep the knob arrangement stable during it. The optional Ratio comparison happens only if users still hunt for controls across views. |
| Accidental activation can affect a mix. | Test trackpad page scroll with the pointer above an inactive knob, first drag across the power target, a no-op at an end stop, reset, a rejected unit, cancellation and host automation during a gesture. Keep one grouped undo. Preserve the existing Gallery scroll policy. |
| Learn means two tasks. | Comp1 needs active programme audio and pauses on silence. Noise1 needs noise alone. State the required source before capture, what will change and how to cancel. Verify failed replacement retains the usable profile. |
| The footer might be the only path to a frequent control. | Ask a user to set up a 100% wet return without prompting them about Out. If they cannot find Mix, improve the existing Out help and accessible name first. Keep one Mix parameter and one owner. |
| Output and comparisons can mislead. | Measure the actual signal before and after Out, bypass, Auto Gain, Unity and Delta where present. Check Limiter1’s final catch at 0% Mix. Do not assume Mix equals bypass or transport stop equals monitor reset. |
| Screenshots hide interaction failures. | Compare focus order, hit boxes, parameter changes and rendered audio, then capture the resulting state. Repeat in a real host. Keep the current manual accurate until its product change lands. |

### A compact test matrix

Run every product’s default task and recovery path. Apply special cases only to controls that exist. Pair variations rather than exhaustively multiplying every mode by every size.

1. **Layout and access** — Default and smallest supported widths, largest supported scale on a small display, 100% actual size and Fit, help open and closed, Full and Compact where supported. Open a menu, drawer and tray near each edge. Resize while open and return to the original width. Test mouse, trackpad, keyboard alone, screen-reader labels and focus return. Check long preset names, positive and negative extrema, independent colour choices and contrast.
2. **State** — Clean start, factory and user presets, A/B, Copy, Undo/Redo, save and reopen, two instances, view changes and editor rebuild during playback. Verify what is stored per preset, per session and temporarily. A preset may deliberately change Mix. No cross-instance state or stale Gallery study after reload.
3. **Audio and host** — First test one supported AU host and one VST3 host. Smoke-test CLAP and Standalone where built. Include mono and stereo, internal, disconnected and silent external key, transport stop, tempo change, 44.1/48/96 kHz, small and large buffers, latency changes, automation record/playback and offline bounce. Check a second supported OS before declaring cross-platform readiness. Compare UI-only changes with a deterministic baseline render with identical state and latency. Investigate every unexpected difference.
4. **Reliability** — Cycle all Gallery pages repeatedly, reopen cards during playback, switch views while learning, lose focus during a hold, close and reopen the editor and interrupt a gesture with host automation. Verify no stuck capture, orphaned popup, crash, lost value, audio dropout or delay change from a purely visual action.
5. **Parity** — Record editor commit, PlugKit revision, signal and preset. Verify the live editor first, then the linked study in both directions including undo. Label independent examples and fallback builds clearly. Retain one reference per unique interaction. Test Graphite and product colours. Compare installed builds using the pinned kit against the local Gallery before merging downstream releases.

### How we know we are done

**Proposed usability check, not measured results.** Use five musicians or engineers with a mix of experience for each changed workflow. Give each a short task from section 8, without the path. Alternate the order of the paired plugins. Use the Gallery for finding controls and a host with audio for judging the result. Record first action, time to a useful adjustment, wrong targets, recovery, unexpected setting changes and whether the person can say what they are hearing. Exclude required playback and capture time.

- Aim for at least four of five to complete each primary task without coaching and find the equivalent action in the paired plugin. Use the current editor as the baseline. Reject a change that adds an unnecessary action to the primary path.
- Require all participants to identify and exit an active audition before export. A single lost profile, stuck audition, unexpected rendered signal or unreachable essential control blocks that change. Small samples guide iteration and cannot establish population-wide performance.
- If participants are unavailable, mark usability unverified. Internal task walkthroughs and automated checks can justify keeping a working layout, but do not claim user preference.
- Close a batch once the evidence meets its gates. Log lower-priority ideas outside the active batch. Any follow-up must cite a failed task, affected scope and expected improvement.

### Gallery and manual handoff

For every changed product, update the production editor, its linked study, helper text, quick start, troubleshooting, keyboard path and screenshots in one review packet. Check the shared manual, component catalogue, Gallery layouts and power rules as well. Run the existing document checks and native editor verification. Record which interactions were tested with generated input and which were auditioned. Keep the same control names in screenshots, accessibility text and instructions.

**Review in this order** — Comp1 Full and Compact, Gate1’s setup and key, Delay1 then Reverb1 on the same phrase, EQ1 against their node cards, Limiter1 and Noise1 monitoring with help hidden. End with a saved session reopened in a host. If any control is being added, specify which existing decision it removes or which failed task it fixes.

## 12. Evidence and scope

The baseline uses PlugKit 3710ccb, Comp1 4bddcbc, Gate1 6d8937f, Delay1 8c59b88, Reverb1 b871a51, EQ1 cdaeed7, Limiter1 0fd604a and Noise1 07a018e, plus local first-edit changes in PlugKit, Comp1 and Noise1. The Gallery uses production editor code with generated input. This diagnostic is a source, manual and capture review. Listening tests, DAW checks and observed task performance remain to be run.

**Gallery evidence.** The offline review includes expandable captures of the 16 pages. The repository keeps the same page inventory under `docs/gallery`.

**Source map** — PlugKit’s `ui/plugkit/ui/PluginFooter.cpp`, `FooterSelector.cpp`, `LimiterDisplay.cpp`, `DetectionHandles.cpp`, `staple/controls/PowerToggle.cpp`, `gallery/Pages.cpp` and `gallery/NativeEditorChecks.cpp`. Comp1’s `plugin/Footer.cpp`, `Display.h`, `ProcessingModePopover.cpp` and `PluginProcessor.h`. EQ1’s `plugin/FooterBar.cpp` and the other editors’ `plugin/PluginEditor.cpp`. The product guides in `docs/manuals` define the starting workflows. Treat the previous suite reviews as historical context. Earlier recommendations involving Comp1 Max GR, its gate or a standalone source profile no longer apply.
