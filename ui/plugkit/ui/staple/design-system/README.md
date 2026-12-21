# Staple

Staple is the shared interface system for the plugin family: **eq1** (the EQ), **comp1** (the compressor), **gate1** (the gate), **delay1** (the delay), **reverb1** (the reverb) and **limiter1** (the limiter). It exists so a producer who knows one plugin already knows the others. Same ground, same knobs, same header and footer, same words for the same things.

This folder is the system's written form, beside `Tokens.h`, which is its shipping source. The Gallery (`scripts/gallery.sh`, rendered in `docs/gallery/`) is the visual reference because it draws the real components. The linked "Staple design system" artifact (https://claude.ai/artifact/AApLC9jminUtzVHNofpF3y) and anything under `design-system/components/` are illustrative previews only; where they differ, `Tokens.h` and the Gallery win.

Staple was designed for eq1 (`eq1/docs/staple-handoff`: `tokens.json`, `tokens.css`, `HANDOFF.md`, the prototype) and is built into the shared library as **plugkit-ui** (`ui/plugkit/ui/staple/Tokens.h`). **The C++ in plugkit-ui is the shipping source of truth.** A change to Staple is made there first, and each plugin picks it up from the plugkit version it pins.

## Principles

1. **One family, one feel.** A control that exists in more than one plugin looks and behaves the same in each: Global Bypass, Processing Mode, Presets, A/B, undo, UI Scale, Output Gain, meters, knobs. A plugin may add controls; it does not restyle shared ones.
2. **The signal is the picture.** The display is the largest thing in the window, edge to edge, its grid and fills dissolving into the ground. Controls float over it on `raised` slabs instead of sitting in a separate strip.
3. **Quiet chrome, loud signal.** Chrome is neutral (`bg-0`, `fill-*`, `text-*`, `line-*`). Colour is spent on what the audio is doing: `curve-main` amber for the main trace and every value arc, `dyn-range` red for reduction, `an-sc` teal for the sidechain and detection.
4. **Values in view.** A knob in a plugin's control row carries its readout: its name over it and its value under it, with an optional line under that saying what it does (see Knobs). Hovering or dragging a knob also shows its Knob Readout card with its name and value, and a double-click on the card types a value in.
5. **Numbers never jitter.** Every figure uses tabular figures.

## Content fundamentals

- **Vocabulary comes from each plugin's GLOSSARY.md** and stays the same across the family: *Output Gain*, *Global Bypass*, *Processing Mode* (*Zero Latency*, *High Quality*), *Preset*, *A/B Compare*, *Stereo Placement* (*Stereo*, *Mid*, *Side*, *Left*, *Right*), *Gain Reduction*, *Sidechain*. For the sidechain key, *Key Source* (what a stage listens to: the input or the Sidechain) and *Key Listen* (hearing that key). Never "SC" or "makeup".
- **Labels are nouns in Title Case** ("Threshold", "Auto Release"); section titles are uppercase with letter-spacing ("COMPRESSOR"). Toggle prefixes such as AUTO light up in `curve-main` when on and sit in `text-4` when off.
- **Readouts are written in eq1's style, by plugkit-ui's ValueText**, and a plugin writes no number formatter of its own (`scripts/check.sh design` flags one). A unit follows the value after a space, and a percent sign follows it directly: `2.5 ms`, `150 ms`, `1.20 s`, `−40.0 dB`, `120 Hz`, `1.00 kHz`, `4:1`, `∞:1`, `×1.5`, `100%`, `1/8 dotted`. Times show 1 decimal below 10 ms, whole ms up to 1 s, then seconds to 2 decimals, 1 from 10 s; Frequencies show whole Hz, then kHz to 2 decimals, 1 from 10 kHz. Use the true minus sign (−), `∞` for an infinite Ratio, and `−inf dB` for silence.
- **Tooltips name the thing and its owner** on line one ("Band 4 Gain", "Gate Threshold"), and the value on line two.

## Visual foundations

**Theme.** Staple is dark only. The window is `bg-0` with three soft neutral radial highlights (`window-highlight-1…3`), no hue, and `space-window` (14 px) padding.

**Surfaces.** From flat to floating: `surface-1` → `fill-1` → `fill-2` → `fill-3` for controls; `raised` for slabs over the display; `menu` (opaque) for menus, popovers and tooltips; `dialog` over a `scrim` for modals.

**Text.** `text-1` for values and primary text, `text-2` for labels, `text-3` for quiet text and idle icons, and `text-4` for disabled states and decoration only. `text-4` fails contrast by design: never use it for text a user must read.

**Lines.** `line-1` hairlines inside groups, `line-2` for menu and popover edges, `line-3` for a stronger edge. Section titles sit over a 1 px divider in `line-1`.

**Radii.** `r-1` (4 px) for chips and icon buttons, `r-2` (6 px) for buttons and tooltips, `r-3` (10 px) for panels, menus and the window.

**Elevation.** `shadow-1` for menus, popovers, tooltips and raised panels; `shadow-2` for modals. Knobs carry their own soft drop shadow, with no outer black ring.

**Motion.** 120 ms (hover, press), 180 ms (popover pop-in: 3 px translate and 0.985 → 1 scale), 240 ms (sections sliding in), all on `cubic-bezier(.2,.7,.2,1)`. Animate translate and scale, never `transform`.

**Type.** One family, **Manrope** (Google Fonts, 400–700), tabular figures everywhere. The interface scale runs from fs-1 to fs-5 (10, 11, 12, 13, 16 logical units). The wordmark uses fs-5 at 600. The readouts have their own fonts (`staple::readoutLabelFont`, `readoutValueFont`, `readoutHeroValueFont`) and colours (`Tokens.h`'s `readout`): a control's name in fs-2 at 400, `text-3`; its value in fs-4 at 400, `text-1`; a hero control's name in fs-4, `text-2`, and its value a step up, fs-5. A control switched off or disabled draws both in `text-3` at 60 %. A group's caption over its readouts ("DELAY", "TONE") is fs-2 at 700, uppercase and letter-spaced 0.08 em, in `curve-main` (`staple::captionFont`).

**Wheel readouts.** Use `paintWheelReadout` for a value with an optional caption above it. The value uses Manrope SemiBold at 15% of the face diameter. A 144-unit face uses 21.6 units for the value and fs-1 for its caption. Smaller numeric knobs use `numericFaceFont`. See the [typography audit](../../../../../docs/TYPOGRAPHY-AUDIT.md) for the source check.

**The display.**
- Grid: minor lines at `grid-minor`, major at `grid-major`, the 0 dB line at `grid-zero`.
- Edges dissolve over 18 px at the top, 84 px at the bottom, 36 px on the left and 56 px on the right. Handles and panels are not faded. The Peak History Graph's plot dissolves too, over 40 px at its oldest end and 8 to 10 px elsewhere, so its peaks near 0 dB and the newest stay clear; its labels round it stay crisp.
- NoiseView draws input in `anLine`, a profile or provisional capture in `anSc` and detected hum in `curveMain`. Label the overlay and dBFS reference in the host. Omit confidence when unavailable. Keep the logarithmic axis from 20 Hz to 20 kHz.
- Analyzer: a fill from `an-fill-top` through `an-fill-mid` to nothing, a 1 px `an-line`, Peak Hold in `an-peak`, and the Sidechain in `an-sc-line`.
- Main curve: 2 px `curve-main` over a 4 px `curve-main-halo`.
- Handles: the three types in the Handles component. A point takes its colour from the suite's 24-colour palette (`band-01…24`, `tokens::band`), and its Bypassed colour from `tokens::bandBypassed`.
- Range bar (`RangeBar`): a Frequency range set on the display, a 3 px segment in its colour between two `pill-top`/`pill-bottom` pill handles, their Frequencies above them in fs-1 `text-3`, and a faint column of its colour rising from it (eq1's Detection Range bar).
- Hover Card (`plugkit::ui::eq::HoverCard`, eq1's): a `raised` card 172 x 70 px (`tokens::bandHoverCard`) 18 px above a handle the pointer has rested on for 300 ms, kept 6 px inside the display: the Band's Shape icon, Bypass, Delete and menu along the top, its Frequency, Gain and Q below, each dragged or double-clicked to type. A value with no parameter behind it (a fixed Band's Gain or Q) shows in `text-3`, read-only.
- Band panel (`plugkit::ui::eq::BandPanel`, eq1's): a `raised` slab 492 x 137 px with a 22 px bell rising from its top edge (`tokens::bandPanel`), washed with the Band's colour from the top centre and a hairline of it along the edge. Top row: Bypass, Solo, ‹ n › and Delete; Shape and Stereo Placement as Edge selectors flush with its sides, Slope under Shape, and Frequency, Gain and Q knobs between dividers, Gain with its Dynamic Range ring. Unavailable controls dim to `disabledAlpha`; a Bypassed Band's panel fades to 38 % but Bypass and Delete. A plugin's dynamics section opens between Gain and Q, widening the panel about its centre.
- Display Range chip (`DisplayRangeChip`): at the display's top right, reading "±12 dB" with a chevron; its menu offers ±6, 12 and 30 dB. The display zooms out by itself when a gain goes beyond the range, and never back in.

**Knobs** (`knob-large` 66 px, `knob-medium` 50 px, `knob-small` 30 px; `knob-hero` 120 px for a view's one-knob control, centred, with smaller controls beside it, comp1's Compact View Comp).
- **Face:** a radial gradient from `knob-face-top` through `knob-face-mid` to `knob-face-edge`, lit from the top, with a `knob-rim` rim (2 px, or 1.5 px at 30 px).
- **Value arc:** 3 px (2 px below 40 px), radius r − max(4.5, d × 0.1), sweeping 270°. Above 66 px, the rim, arc and glow grow by d / 66. Bipolar knobs start at 12 o'clock. **No background track.** The arc is `curve-main`, or the Band colour in eq1's Band panel.
- **Ring:** an optional 12 px lane in `knob-ring-lane`, 10 px outside the knob.
  - eq1 fills it with Dynamic Range: a `dyn-range` gradient, with live reduction in `dyn-live`.
  - comp1 fills it with the Detection Level on Threshold, in `an-sc`, and with Gain Reduction on Ceiling, in `dyn-range`.
  - plugkit-ui's `RangeRing` is eq1's Dynamic Range ring for any plugin: a range set from the knob's value, dragged on the lane. `LevelRing` shows a level there instead, and sets nothing.
- **Readout:** a knob in a plugin's control row shows only its name, centred under it, as eq1's Band panel does. Its value shows in its Knob Readout while the pointer is over it or it is dragged (a double-click there types a value; a double-click on the knob resets it), and what it does shows in the help strip under the footer (`HelpStrip`, `staple::setHelp`), not as a line under the knob or a hover tooltip. A small knob is plugkit-ui's `LabelledKnob`; a main row's large knob is `HeroControl`, which can also name the knob's two ends (gate1's "Tight" and "Natural"). A knob attached its own way draws the same name with `staple::paintKnobName`. While its setting is off, a small knob's name is dimmed and its Readout reads "Off".
- **Handling:** drag vertically, 200 px for the full range (800 px with Shift). Arrow keys step 1 %. Double-click resets to the default.

**Meters.**
- **Output Meter:** two bars on `meter-track`, graded from `meter-1` through `meter-2` to `meter-3`, with a Clip Light above them (`meter-clip` lit, `meter-clip-off` unlit).
- **Gain Reduction meter:** one bar hanging from the top in a gradient from `dyn-range` to `dyn-range-inner`.

**The control row.** One version for every plugin, in plugkit-ui's `staple` controls, sized by `Tokens.h`'s `controls`:
- **Control slab** (`ControlSlab`): what a plugin's controls sit on, filled in `dialog`, with a `curve-main` wash from the top centre (9 %, 2.5 % halfway down) and a `curve-main` hairline along the top, brightest (45 %) at the centre and gone at the ends, and `fill-2` hairlines between its groups. The standard is eq1's floating shape: a bell rising from the centre of its top edge into the display, the slab centred on the body's bottom, as wide as its controls and never the window's width (`ControlSlab::floatingBounds`), with the display running on behind the bell for `underBell` px (`displayBottom`) and dissolving at its edges. Only the display's picture runs on behind the bell: its labels, readouts and the front of a Field floor stay in the open area above the slab, which the display is told by `ControlSlab::coveredDisplay` (`TimeEffectView::setCoveredBottom`). An advanced row makes it taller, growing up over the display, and only as much wider as that row needs. The flat card (`r-3` corners, a `line-1` edge) is delay1's older look, not for new work. It only paints: clicks go through to the controls on it and the display around it.
- **Tap lane** (`plugkit::ui::TapLane`, on the Time-effect View's Trail): a multi-tap delay's taps between two main echoes, each a 2 px bar in `an-sc` (80 %) rising from the Trail's floor to its level, capped by a 3.5 px dot; the lit tap (hovered or dragged) is 3 px wide at full strength, its dot larger and ringed in `text-1` while dragged, with its Value Pill ("Tap 2 · 50% · −6.0 dB · C"). The taps after later echoes repeat fainter (`paintTapsIn`). The main echoes keep `curve-main`. A drag moves a tap's time sideways and its level up and down as one undo step (Alt: pan; Shift: fine); a double-click adds a tap on an empty spot or removes one; a right-click opens the Pattern menu (Even, Ramp, Random), setting every tap in one undo step. It leaves presses at its ends to the main echoes' handles.
- **Envelope inset** (`EnvelopeInset`, gate1's Timing inset): a small `raised` card (90 %, `r-3` corners, no outline) in a display's corner, drawing an envelope's timed parts (a rise, a hold, a fall) as one `curve-main` shape over equal parts, dashed `line-3` guides between them. Each part has a handle (Handles) placed along its part by its time, its name under it in the readout label font and its time under that while its handle is hovered or dragged. A handle drags left and right as one undo step (Shift for fine), a double-click returns its default, and only the handles take the mouse. `EnvelopeInset ({ Part { "Attack", &attack, Part::Kind::rise, toPosition, fromPosition }, Part { "Release", &release, Part::Kind::fall, toPosition, fromPosition } })`, `idealWidth()` by `height`.
- **Knobs** with their readouts (`LabelledKnob`, `HeroControl`): see Knobs.
- **Slide-out panel** (`SlideOutPanel`): eq1's dynamics section, one version for every plugin. A » icon button beside a main knob (rotating half a turn, `text-1` while open) slides open a `surface-1` card with `r-3` corners, 134 × 108 (`slideOut`): the Threshold fader at its left (`ThresholdFader`: a 7 px `fader-track` with the meter's colours faint behind it and the detected level filling it, a pill thumb with a line, or the automatic step's letter at the top step above the range), and a column of up to two icon buttons, one control and two small bipolar knobs labelled in `fs-1` `text-3` under their faces. The plugin chooses what each holds and attaches it, as eq1's own dynamics section holds a Band's detection. A pair that is one multi-function knob (comp1's Ratio with Knee on its ring) takes the one-knob layout (`SlideOutPanel::Knobs::oneWithRing`): the second knob goes, and the first sits in a 64 px column of its own right of the icons and the control, which centre down theirs, so the card is 208 px wide; eq1's two-knob layout stays the default. A choice the section needs (delay1's Key: Input or Sidechain) is a compact `ChoiceChip` in the middle row, under the icons and across the column. A panel that holds a whole section, working whether the panel is open or not (delay1's Duck & Gate, on its Mix), lights its » in the section's colour while the section is on, open or closed, and the » reads "On" to a screen reader (`HeroRow::setSectionOn`): with the panel closed, that is the only sign the section is at work.
- **Pill button** shows an independent toggle.
- **Segmented switch** groups mutually exclusive choices on a recessed track. A shaded face, semibold label and tapered accent line mark the active choice. Hover gently brightens an unselected choice. Reserve the outline for keyboard focus.
- **Main panel row** (`staple::mainPanel`, `MainPanelRow.h`): how a plugin's up-front controls sit on its slab, as eq1's Band panel lays out a band. The main knobs together in the middle (92 px columns, 6 px apart, an open slide-out panel taking its room beside its knob), with an optional side control at the left and at the right, each as tall as a footer item and centred on the knobs' faces, with a `fill-2` hairline in the middle of the 18 px between each side and the knobs. The slab is as wide as the row plus its padding and no wider, so no dead space sits between the controls (limiter1 first, comp1 next). A mode or type choice (limiter1's Style and Target, eq1's Analyzer) is never a side control: it is a dropdown in the bottom bar (`FooterSelector`, after Global Bypass), the same place in every plugin (Pat, Dec 13). A side is for a control that belongs with the knobs themselves, as eq1's band type chip does. Its main knobs are always a `HeroRow` (`HeroRow.h`), the one component for the middle of the row, never knobs laid out by hand: each `HeroControl` takes a 92 px column, 6 px from the next; beside any of them a slide-out panel opens from the » just right of its name, centred on its face, the knobs after it moving aside as it slides over `dur-3` and the » turning to «. Its ideal width follows the slide frame by frame (`onWidthChange`), so the slab widens with it, and it says when a panel opens or closes (`onPanelShown`). limiter1's Ceiling and Inflate and comp1's Comp open their panels with it.

**The State Light.** Use `staple::paintStateLight` for a distinct warning or mode. Comp1 already shows compression on the graph and gain reduction meter, so its top row only adds the limiter light when enabled.

**Detector EQ.** Gate1 uses `eq::EqDisplay` with two fixed cuts and the live key spectrum. Place the view selector and listen icon at the left, with the shared slope and Low Cut and High Cut `SectionTab` toggles at the right. The Gallery and editor both use `gate::DetectorControls`.

**State.** An off or bypassed control turns its power icon `state-off` on a `state-off-bg` fill. When on, the icon sits neutral in `text-3`.

## Iconography

16 px grid, 1.5 px strokes, round caps and joins, `currentColor`, no fills. The set is shared across the family: power (bypass), headphones (solo or audition), chevrons (‹ › stepping, ⌄ menus), close ×, undo and redo arrows, the expand/collapse arrows for view and window size (expand points out to the corners, collapse in to the centre), and a padlock for Lock Mix. plugkit-ui's `staple::Icon` (`Icons.h`) draws each one, among them `Icon::expand`, `Icon::collapse` and `Icon::lock`. An icon-only button always carries an `aria-label`.

## The window, in every plugin

The header is `Tokens.h`'s `layout::headerHeight` (52 px) tall and the footer `layout::footerHeight` (44 px). The window's padding is `space-window` (`layout::outerPadding`, 14 px), and its rows are `layout::gap` (12 px) apart.

- **Header:** the wordmark on the left; the preset name centred, stepped with ‹ ›, with a Modified dot when it applies; undo, redo, **A/B** (the active letter lit) and **Copy** on the right.
- **Display:** the full width, with the meters at the right edge.
- **Panels:** controls float over the lower part of the display on `raised` slabs, in eq1's floating shape (Control slab, above): never a strip across the window.
- **No outlines on a display:** a display or visualizer has no well and no rectangular edge; it lies on the window's ground and its edges dissolve into it (`DisplayFades`; the Time-effect View's own `edgeFades`). What must stay crisp at an edge (handles, value pills, labels) is painted over the fades.
- **Loop-filter Response** (`LoopFilterResponse`, a Time-effect View's third view): Frequency 20 Hz to 20 kHz on the Grid Layer's lines and labels, +6 dB at the top to -36 dB at the bottom with Gain lines every 12 dB. The wet spectrum lies behind in `text-1` at 6 % (fill) and 16 % (line). The filter after one pass is a 1.8 px line in the view's accent over a faint accent fill, and each further pass a 1.2 px line, fainter each time (60 %, 30 %, 20 %). Cutoff handles sit on the one-pass curve, their pills shown only while lit.
- Every editor uses the shared `HeaderBypass` power button after Copy at the far right of the header. The 28 px button stays fixed and turns red. The body and footer dim without a label. Live traces and meters settle while the controls stay editable. Cmd/Ctrl+B and host automation control the same parameter.
- The footer starts with the plugin’s selectors. Output, the optional view switch and UI Scale sit at the right.
- **Panels show what's needed, and more on request.** A control row shows the controls a producer reaches for first. The rest wait in an advanced row above it, opened and closed by plugkit-ui's `FooterAdvanced`, "Advanced" with a chevron, the first piece of the footer's right-hand side, in every plugin that has one. It never sits on a group's caption line or in a column of its own, and it stays put while the row opens.
- **A control row keeps its knobs close.** A group's knobs keep their column width, and the row's spare width goes equally into the spaces between groups and at its two ends (`staple::spreadEvenly`), so the row sits centred with its groups evenly apart, never with its knobs pulled wide.
- **A control's helpers sit on its caption line,** as small pill buttons either side of its name: delay1's Tap at Time's left and Sync at its right, reverb1's Sync at Pre-delay's right.
- **A display's toggles sit on its top bar.** Freeze is a compact pill (`PillButton::setCompact`, with the freeze icon) after the View Switch and the State Light, in delay1 and reverb1 alike.
- **Full and Compact views** (`Session::View`, Pat, Dec 13, after FabFilter Pro-L 2): every plugin has its Full view, the whole editor, and opens in it. A plugin may also offer a Compact view (`Session::Config::compactWindow`): its main controls and meters alone, no display, for when it should take little of the screen. The switch is always in the same two places, so whoever has switched one plugin knows where it is in the others: one view icon in the footer (`ViewSwitch.h`, Pat, Dec 13: "bottom bar not in the header"), at the right just before the UI Scale menu, and the UI Scale menu's "View" section (Full, Compact) after the UI Scales. Each view keeps its own size; the UI Scale applies to both; the view is saved with the session.
- **The Compact view's body** (`staple::compactRow`, `CompactRow.h`): the main controls as hero knobs (120 px) on 160 px columns, 8 px apart, on the floating bell slab, centred in what the meters leave; the meters at the right as in the Full view, 24 px from the slab. Nothing else: no slide-out panels, no advanced row (the footer's Advanced hides), no display toggles. The header, the bottom bar and the help strip stay.
- **The edge fader and its tray** (`staple::FaderColumn`, `FaderColumn.h`): a plugin whose one control matters most (limiter1's Gain, as Pro-L 2's) may put it in the Full view as a tall `ThresholdFader` down the display's left edge, 84 px wide, its value over it in `readoutValueFont`, its name under it as a hero's, and the level it is set against beside the thumb. At its foot, a compact pill (limiter1's "Limiter") opens a tray: the floating slab with the plugin's other main controls and their slide-out panels, closed until asked for, so the display has the window. A plugin with several equal controls keeps them on its slab instead.
- **The edge fader's riding tag** (`FaderColumn::setValueRides`, limiter1's Gain, as Pro-L 2's): the value moves off the line over the fader onto a small menu-coloured pill beside the thumb, following it, and the fader moves to the column's left to give it room.
- **A display's tray** (`staple::DisplayTray`, `DisplayTray.h`, after Pro-L 2's advanced panel): the controls tuned now and then, docked at the display's bottom-left. Closed, a small « tab; open, eq1's floating shape (a raised card, a soft shadow, no outline) slides out from the left over the display's foot, with » at its top right to close it. It remembers whether it was open with the session, not in a Preset or an undo step. Its controls sit in captioned groups.
- **Captioned control groups** (`staple::ControlGroups`, `ControlGroups.h`): a row of controls under group captions (`captionFont`, upper-cased, curveMain: "TIMING", "CHANNEL LINKING") with a hairline between groups, each control in an equal cell centred under its caption. The same groups in a tray and in a Compact strip, so a control has the same caption in both views.
- **Footer selectors:** every footer selector takes eq1's look: its label in `text-2` (fs-3), then, 8 px after it, its value in a filled box (`fill-1`, `r-2`, 28 px tall) in `text-1`, with a chevron after the value, as eq1's "Analyzer [Pre + Post]". See the Footer component.

## Per-plugin vocabulary on the shared system

| Need | eq1 | comp1 |
| --- | --- | --- |
| Main trace | summed EQ curve, `curve-main` | Output level trace, `curve-main`; Input level, `an-line` |
| Reduction | Dynamic Range ring, `dyn-range`/`dyn-live` | Gain Reduction graph, meter and Ceiling ring, `dyn-range` |
| Sidechain | Sidechain spectrum, `an-sc-line` | Detection Level ring on Threshold, Detection EQ spectrum, `an-sc` |
| Per-item colour | Band colours `band-01…24` | Detection EQ band handles reuse `band-01…03` |
| Primary knob | Gain, `knob-large` | Threshold and Comp, `knob-large` |

comp1 adds **no new colours**. Every comp1 element maps onto an existing Staple token.

gate1 shows its Gain Reduction on plugkit-ui's Level and Gain Reduction Graph, with its shading and meter in `dyn-range`, and sets Threshold and Gate Range by dragging the Threshold Line and Depth Line on the graph. delay1 and reverb1 draw their echoes or tail in plugkit-ui's Time-effect View: in `curve-main`, sinking toward `Tokens.h`'s `curveMainDeep` where delay1's echoes fade, in its ice blue `freeze` while Freeze holds the sound, with the Duck band in `dyn-range` and the Key Meter beside the view. For limiter1, plugkit-ui draws a limiter's history on the Peak History Graph: the output peaks in `curve-main` and what the limiter removed in `dyn-range`, with the Ceiling Line dragged on it. Combined (`PeakHistoryGraph::Layout::combined`, Pro-L 2's look), it is one waveform of the louder channel: the input faint behind, the output in `curve-main`, what was removed hanging from the top in `dyn-range` with a menu-coloured tag ("−2.4") on the deepest reduction each half second, and the short-term loudness as a thin orange line (`Tokens.h`'s `loudnessLine`). Its Loudness Meter shows its number above its bar, in fs-1 `text-2`, and the Gain Reduction meter and Output Meter can show theirs the same way (`showNumberAbove`).

gate1, delay1 and reverb1 keep no colour tokens of their own: every colour they draw is the kit's.

## Accessibility

- Every control is a real button or input, keyboard-reachable, with a visible 2 px `focus` ring at a 2 px offset.
- Text meets 4.5:1 on its ground: `text-1`, `text-2` and `text-3` pass on `bg-0` and `raised`, and `text-4` never carries information.
- Colours that must be told apart also differ in lightness. For example, `dyn-range` red against `curve-main` amber.
- Screen-reader names follow the tooltip text ("Band 4 Gain, −11.4 dB").

## Window scaling

The window is resizable, with eq1's UI Scale choices; a Compact view held to one size is not (limiter1's). Everything is drawn from these tokens at 100 % and scaled, so sizes here are 100 % values.

## Source and previews

`tokens.json`'s code token groups are generated from `Tokens.h`. After changing the header, run `scripts/tokens-json.py`; `scripts/tokens-json.test.sh` checks that the committed JSON is current. The existing semantic groups keep their authored usage text; plugin-only spacing values absent from the shared header and the typography examples remain authored there.

The knob tooltip, Band panel bell shape and edge selectors are described in eq1's `HANDOFF.md` §4. The component cards are static, hand-written illustrations from eq1's prototype (`docs/staple-handoff/prototype/Main.dc.html`) and `HANDOFF.md`; the shipping components are C++ in plugkit-ui.
