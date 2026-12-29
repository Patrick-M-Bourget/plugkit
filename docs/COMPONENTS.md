# Component index

Where to find a UI piece before building one, with the switch that turns on any opt-in look and the few lines that attach it. Every header is also listed, one line each, in README.md's "Every header" (kept true by `scripts/header-index.test.sh`); this page covers the controls a plugin composes and how to wire them, which that list doesn't. DSP pieces are only in README.md.

**Keep it current:** a PR that adds a component, renames one, or adds or removes an opt-in setter updates this page in the same PR. The weekly drift check fixes what slips through.

## Choosing a control for a product

| Task | Start here | When to use the other example |
| --- | --- | --- |
| Adjust a continuous value | Use a refined `Knob` for a single value or a glyph. Add a `ParameterRing` for an independently editable second value. | Use `Wheel` when the main control needs a persistent readout, satellite or surrounding choices. The partial `ArcSlider` beside Wet is a Gallery study only. |
| Choose a setting or change views | Use `FooterSelector` for a labelled footer choice and `SegmentedSwitch` for adjacent display tabs. Reserve `ViewSwitch` for Full and Compact. | The `ViewSelector` study demonstrates a menu with previous and next arrows. None of the seven editors requires that navigation. |
| Reveal a few secondary controls | Anchor a `SlideOutPanel` to the control it expands. Use `WetGateBinding` for the shared Delay1 and Reverb1 Gate card. | `DisplayTray` remains a fader example on Meters. `FooterAdvanced` is retained for compatibility. The starter and seven product editors use neither. |
| Hear a filtered key | Use the held headphones action in `DetectorActions.h`. Call `syncAudition` for a view-bound detector or `timeEffect::updateKeyListen` for a wet effect. Both use `showAudition` to clear a cancelled press. | A latched comparison such as Limiter1 Delta must remain visibly active until the user exits it. |

For a quick check, follow the [linked example exercises](SUITE-UX-VERIFICATION.md). Run them in the live editor and then in the individual examples. The [layout notes](GALLERY-LAYOUTS.md) identify independent signals and exercises.

## First edits and host updates

Use the existing `KeyboardSlider` first-edit binding for a dormant amount. A stationary press must leave host automation in control. Rebase movement on the latest parameter value and group a real change with activation in one Undo step. Keep explicit power actions separate from dragging a value. Test a host update between press and release on `Knob` and `PowerToggle`. A secondary click must leave power and values alone.

Use `EqDisplay` and `HoverCard` together for detector editing. Selecting a dormant node is safe. The first drag owns the edit. Escape, loss of focus or hiding the view cancels a pending node drag. Check these cases in `EqDisplayTest`, `HoverCardTest` and the production editor checks.

## Designing plugins in the Gallery

The Gallery is the primary place to try a plugin UI before building the plugin. Aim for one playable editor per plugin with its individual components and composite views available separately on the same page. Use the shared controls, keep settings linked, and provide generated input for metering and interaction. Make it possible to evaluate the layout, workflow, themes, tooltips and keyboard controls here. Document any simulation or difference from the shipping plugin. Verify audio processing and host integration in the actual plugin.

## See them: the Gallery

`gallery/` is a small app that shows every piece below live, on pages by category, each with its header and what it is for, and a switch to show them at rest, hovered or disabled. Open it with one command from a plugkit checkout (the first run fetches JUCE and takes a few minutes):

```
scripts/gallery.sh                 # build and open "plugkit Gallery" (a Mac .app)
scripts/gallery.sh render          # rewrite the pictures below (docs/gallery/), headless on Linux
scripts/gallery.sh render-all dir  # every page at rest, hovered and disabled, for a PR's screenshots
```

**Adding a piece** — Add a working specimen in the same PR and refresh the pictures with `scripts/gallery.sh render`. The Gallery and its UI tests share the source list in `gallery/Sources.cmake`. Register new pages in `gallery/Pages.cpp` and declare their builders in `gallery/PageBuilders.h`. The linked pictures are checked-in rest references; in the live Gallery, choose the named page and study, then use State to compare rest, hover and disabled. The hover preview targets the main control, and fixed specimens stay at rest. Drawers may be closed in the rest picture; open Gate or LUFS in the linked studies below to inspect their contents.

| File under `gallery/` | Specimens |
|---|---|
| `ComponentPages.cpp` | Tokens, icons, knobs, rings, switches, tabs and tooltips |
| `DynamicsPages.cpp` | Comp1 and Gate1 |
| `FrequencyPages.cpp` | EQ1 and the Noise1 spectrum |
| `MeterPages.cpp` | Meters, footer comparison and Limiter1 |
| `TimeEffectPages.cpp` | Delay1 and Reverb1 |
| `EditorStudies.cpp` | Shared session, layout and signal bindings for product studies |


| Page | |
|---|---|
| Noise spectrum | ![NoiseView](gallery/noise.png) |
| Tokens: colours, type, radii, spacing | ![Tokens](gallery/tokens.png) |
| Icons and `IconButton` | ![Icons](gallery/icons.png) |
| Knobs and rings | ![Knobs and rings](gallery/knobs.png) |
| Switches and tabs | ![Switches and tabs](gallery/switches.png) |
| Tooltips and bottom help bar | ![Tooltips](gallery/tooltips.png) |
| Meters | ![Meters](gallery/meters.png) |
| Plugin footer and editor shell | ![Plugin footer](gallery/footer.png) |
| eq1 | ![eq1](gallery/eq1.png) |
| reverb1 | ![reverb1](gallery/reverb1.png) |
| limiter1 | ![limiter1](gallery/limiter1.png) |
| gate1 | ![gate1](gallery/gate1.png) |
| comp1 | ![comp1](gallery/comp1.png) |
| delay1 | ![delay1](gallery/delay1.png) |
| noise1 | ![noise1](gallery/noise1.png) |

### Review the production editors

Check out PlugKit alongside any of `comp1`, `delay1`, `eq1`, `gate1`, `limiter1`, `noise1` and `reverb1`. Run these commands from PlugKit to open the Gallery and check each available editor at two widths. CMake lists the live editors it found. Repeat the first command after adding another checkout.

```sh
PLUGKIT_GALLERY_PLUGIN_ROOT="$(cd .. && pwd)" scripts/gallery.sh open
scripts/gallery.sh verify build-gallery/live-editors
scripts/gallery.sh verify build-gallery/noise-review noise1
```

Each available product page starts with **Live editor**. It compiles the corresponding checkout’s editor, processor, engine and factory presets into the Gallery. Change a plugin source and rebuild the Gallery to see the change. No installed audio format, DAW or separate plugin build is needed. The CMake cache remembers the source folder. To return to a standalone build, run `PLUGKIT_GALLERY_PLUGIN_ROOT="" scripts/gallery.sh open`.

**Input format.** Use the Gallery’s Stereo / Mono switch on production editor pages. Mono runs the real processor with a one-channel source and leaves the sidechain separate. Reverb1 expands to stereo before input balance. True mono hides both balance rings and Pan Mode. Switch back to Stereo for linked studies. The setting applies across product pages for this session.

**Sidechain.** The existing FooterSelector above each sidechain-capable live editor controls the Gallery’s generated send. Offbeat is the default. Silent sends zeros while keeping the bus connected. No bus disables the processor’s second input bus. Reconnecting or disconnecting re-prepares playback and can interrupt tails or Learn. The choice stays with each product during the session, across page and main input format changes. Presets and Undo leave it alone. Select External in the plugin to follow the send. EQ1 keeps this choice per dynamic band. Use its live editor to test routing, as the isolated EQ studies have their own signals.

**Monitoring.** Use `MeterLabel::setKeyListen` for the shared OutputMeter and its caption. Changing signals clears the previous peak and retains the clip lights. In Noise1, filter pending peak records by monitor source and reset only the output PeakMeter. Limiter1 retains the OUT maximum across Unity and Delta until reset. Use `timeEffect::bindFreeze` for both time effects. Tap Space or click to latch. Hold from off for 300 ms or longer for a temporary freeze. A hidden owner or focus loss ends a temporary hold.

**Linked studies.** Gate1, Delay1 and Reverb1 each have a single production editor. Use its header for presets, Undo and Bypass and its footer for routing and output. The controls below share edits with that editor. Gate1 separates the graph from the control row. The two time effects add BPM for the simulated host. The standalone Gallery still mounts a preview shell when the corresponding plugin is absent.

Use `Specimen::fitControls` to fit a linked group at the editor’s scale. Supply the logical width and a height function so a drawer can open without clipping. Keep controls attached to the production session where available. Each linked study must be destroyed before the production editor it references.

**Noise1** appears in Plugin Composites when its checkout is present. The standalone Gallery retains **Noise spectrum** under Shared Components. The independent example uses a rolling average. The live editor runs Noise1's learner, the post-hum capture and the stored profile.

| Noise1 study | Source | What to try |
| --- | --- | --- |
| Live editor | `noise1/plugin/Body.cpp` and `plugkit/ui/NoiseView.h` | On a fresh insert set Amount, press Learn and wait three seconds. The confirmation fades and the Profile trace stays visible. Listen Removed switches the output meter to the removed signal. Cancel and Dismiss keep the saved profile. Clear Profile removes it. |
| Hum, Denoise and Expand | `noise1/plugin/Body.h` · `Controls` | Use the power symbols on Depth, Amount and Threshold for Hum, Denoise and Expand. The centre Wheel displays Amount below its power symbol. Drag the face for Amount. Frequency, Depth, Threshold and Ratio carry Q, Harmonics, Hysteresis and Range respectively. The second instance shares the processor parameters, including the 50/60 Hz shortcuts and gated detector settings. Open Detection or Timing independently in each instance. The Release ring sets Hold. |
| Quality, latency and levels | `noise1/plugin/PluginEditor.h` · `Footer` | Both footers share Quality, latency, Algorithm, Input, Output and scale. Open Out for Mix. |

The Gallery’s Source selector uses the shared FooterSelector above the editor. Example feeds seeded hiss, 60 Hz hum and short tonal bursts. Learn temporarily excludes the bursts. Silence sends zeros so you can try a failed replacement. This source belongs to the Gallery and never changes product parameters or history. Hum parameters feed the running processor. Check that Listen Removed stays active while changing Frequency, Q, Depth, Harmonics, Gate floor and Hum hysteresis. Only Quality requires the Gallery to model a host restart between blocks because it changes latency. Listen Removed changes the signal reaching the meter. The Gallery opens no audio device. [Track the remaining Noise1 studies](https://github.com/Patrick-M-Bourget/plugkit/issues/549).

Each processor runs a generated 48 kHz loop with no audio device. Processors with a sidechain bus start with a separate offbeat key. Gate1 gets short hits with gaps and Limiter1 gets alternating peaks. Delay1 uses the BPM in the visualizer study. Gallery settings and presets live under the platform’s application data folder in `PlugKit Gallery/<product>`. Verification and screenshot runs use temporary folders. Larger UI scales scroll inside the card.

Resize the Gallery while editing to compare widths. The live card and wide studies fit the available width without rebuilding the controls. Opening a taller panel or switching between Full and Compact resizes the live card. UI Scale above 100% deliberately zooms within it.

Each visited plugin keeps its processor until the Gallery window closes. Only the visible page runs its editor and signal. Switching pages or preview states reconnects mapped studies to that processor. Unmapped study settings, held auditions, Freeze and signal history can reset on return. Render runs still start with isolated defaults.

On live pages, the Gallery builds directly linked study controls from the production parameter ranges, intervals, menu choices and reset values. Numeric controls use the product’s text formatter and parser. The shared Output section uses the same PlugKit parameter definitions in both places. The editor check compares travel and defaults on every direct binding. Product-specific mappings such as Gate1’s ratio conversion have separate checks. Unlinked examples and standalone builds retain their illustrative settings.

Edits to linked study parameters forward their gesture boundaries to the live processor. Use Undo or Redo in the live header to move both displays together. A drag counts as one edit. Passive refreshes, meter animation and the generated signal do not create history entries. The prototype headers retain their own histories.

The shared `wheelTargetsValue` check in `WheelInput.h` reserves ordinary scrolling for a scrollable parent, including one outside a fitted editor. Ignore horizontal movement, inertia and button-held gestures before editing a value or activating a node.

Home resets the focused value to its double-click default without opening or closing a panel. A vertical wheel step on a knob, editable ring or draggable footer readout uses its arrow step. Hold Shift for the fine step. Alt over a knob with an editable ring targets the ring. Meter rings never change the knob. In a scrolling container, including a long Gallery page, an unmodified wheel scrolls the page. Hold Shift to adjust a value in place. Horizontal swipes and trackpad momentum never edit these controls.

Tab to a knob or an editable ring. Return or F2 opens its value field with the current text selected. On a knob that also switches power, Return and Space still toggle power and F2 edits the amount. Return applies the edit and Escape cancels it. Both return focus to the control. Moving focus elsewhere discards the edit. Accepting untouched text leaves the underlying value at its original precision. Arrow adjustments on icon knobs briefly show their value.

Click Output once to toggle its panel. Adjust gain on the face and pan on the outer ring. Tab moves from each gain control to its pan ring. Pan steps by 5% with an arrow or 1% with Shift. The ring shows its value briefly after an arrow adjustment. The helper follows the face or ring under the pointer, including when moving to the editable readout.

Double-click the pan readout to type a signed percentage, a direction such as `40 L` or `25 R`, or `Centre`. In Mid/Side mode use `40 M` or `25 S` for Output. Input always uses left and right. An invalid direction leaves the value and undo history alone. The readout selects the rejected text and shows the directions for the current mode.

Enter a signed number with an optional dB suffix in the Output gain field. A malformed number or unrelated unit leaves the level unchanged. Type over the selection and press Return to make one edit, or press Escape to return to the knob. For controls with a strict `parseTypedValue` parser, supply `typedValueHint` to show the expected unit or direction inside the existing readout. Drag to change gain or Shift-drag for finer steps. The footer and the gain knobs in the panel step by 1 dB with an arrow key or 0.1 dB with Shift. A double-click resets to unity and restores the panel state from before the first click. The open readout picks up the accent and the panel follows it when the footer moves.

Use the live card to evaluate the shipping layout and gestures. Use the isolated studies below it to investigate a specific interaction. EQ1 opens flat. Add a band in the live editor or try the preconfigured examples below. Mapped controls exchange values in both directions, using each parameter’s units and range. The studies retain their own signal models, undo histories and view state. The studies remain available when a product checkout is absent. See [the layout audit](GALLERY-LAYOUTS.md) for the differences and interaction checks.

Use `LabelledKnob::alignInColumn` to line up faces and captions alongside a `HeroRow`. A ring changes the space a control reserves, so align to the face centre and top of the label instead of the outer bounds. Gate1 uses this in the product and Gallery. The smaller `SlideOutPanel` dials use the refined look. Set their glyphs when binding the controls, including the wet gate’s Release dial.

### Slide-out panels

Use an inline drawer when the user needs to fine-tune the setting on the adjacent knob. EQ1 opens the selected band’s dynamics next to Gain. Comp1 keeps Ratio and Knee on its main row. The live study uses the production MainPanel with the same processor and detector history.

For two existing dials, construct `SlideOutPanel (leftDial, rightDial, optionalRightAction)` with two `LabelledKnob` controls. The caller owns the dials and their attachments. The panel aligns their captions, places the optional action at the upper right of the second dial, and keeps both dials at full size throughout the reveal. For Noise1 Timing, attach a `ParameterRing` to Release and call `addSecondRing (hold)`. The ring follows the right dial through resizing and follows it in keyboard order. Cards on the same parent close one another. Opening from the keyboard selects the first enabled dial, so Adaptive Hum skips Gate Floor. This layout has no fader. Only call `threshold()` on panels where `hasThreshold()` is true.

Use a card anchored to the section tab for a separate process with its own power state, such as Gate. Keep the threshold meter and fader on the left. A lone power switch shares the selector row above two dials. For one ringed dial, centre the actions over the selector and use setLower for an optional readout. Let the panel lay out every row. Keep plugin-wide choices in the footer.

Check the drawer at actual size and fitted into a narrow Gallery window. Verify that the ring stays reachable, captions clear the end dots, and disabling Gate leaves independent Duck controls available.

### Meter captions and layout

Use [MeterLabel::place](../ui/plugkit/ui/MeterLabel.h) to position a vertical meter and its caption in the same parent. The caption gets the bottom 14 px and ignores clicks. The meter owns focus and announces its reading. Reserve room for the longest caption so switching Noise1 from OUT to REMOVED leaves the bars in place. EQ1 keeps its optional, unlabelled meter next to the graph.

[LimiterMeterLayout](../ui/plugkit/ui/LimiterMeterLayout.h) shares the meter scales, channel names, live ceiling colour and positioning between the Limiter1 editor and its Gallery study. Level, VU and Loudness occupy the same area between stationary meters. Compact moves Gain beside the display and reuses the same vertical meters, preserving their holds and zoom.

### Duck and the wet gate

For the Comp1 and Gate1 detectors, use `detector::layOutToolbar` for the view tabs and held headphones. Configure the graph with `detector::configureDisplay` and select the filtered spectrum with `detector::filteredKey`. Pass false for a study without an analysis source.

Delay1 and Reverb1 share [WetGateBinding](../ui/plugkit/ui/WetGateBinding.h) in production and in the Gallery. Use `widthCaption` for the shared WIDTH / DUCK label and `configureWidth` for the Width face and Duck ring. Feed `ParameterRing::setLiveAmount` the actual ducker reduction divided by the maximum depth of 24 dB. The end dot stays at the parameter value. Leave Width and Duck editable when Gate is off.

Use `keyConfig` for the Key footer selector and `helpKey` on its chip. Internal and External map to the existing input and sidechain choices. In studies identify the simulated key. Set `threshold().readLevel` from the selected source. The Gate tab opens the shared one-dial slide-out above Width. Destroy the binding before the controls and the rings before their knobs.

- Pass Gate power, Threshold, Release, Auto, Hold time, note length and Sync parameters to `WetGateBinding`. The binding owns both Hold rings and the Sync action. Auto dims Threshold and Release and leaves Hold editable. When a legacy Reverb1 session bypasses both processors, the existing power button restores their stored values.

- Place Key Listen at `TimeEffectView::keyListenTarget()` beside Freeze. Use `timeEffect::bindKeyListen` for mouse and Space holds. Pass the unsummed key buses to `plugkit::KeyListen` after Mix and before Output. Keep the delay loop and reverb tail running throughout audition. A disconnected external key monitors as silence.

### Importing a plugin composite

1. Show the working combination in the plugin’s page builder listed above. Connect related controls to the same parameters. Mark new plugin pages with `PageInfo::plugin` so the palette test includes them. Keep reusable parts on their category pages.
2. Resolve colours through `staple::LookAndFeel` at paint time or refresh them in `lookAndFeelChanged()`. Use `surface (*this, fallback)` for faces and panels, `accent` for rims, rings, handles, highlights and their fades, and `ink` for knob icons and values. Pass resolved colours to standalone painters. Check overlays as well as their openers.
3. Preserve meaningful signal, warning and band identity tokens. Avoid hardcoded colours or using a default decorative token directly in a painter.
4. Run `bash scripts/gallery-theme.test.sh` and `scripts/check.sh focus 'Gallery composites'`. The render test checks page-level palette changes and leftover default colours. Inspect the new control at rest, hovered and disabled for contrast and spacing. Include a targeted test for any special colour behaviour.

EQ1 and Gate1 use the same knob faces in the Gallery and in their editors. EQ1’s `BandPanel` draws a moving peak for Frequency and a narrowing curve for Q. Gain and Gate1 Threshold use `Knob::setDecibelFace`. The primary value stays on the face during a ring drag. Hover reveals the editable readout over the name. The Delay1 Time prototype uses `Knob::setNumericFace` and follows Sync and the selected channel in Dual mode.

Use `plugkit/ui/GateControls.h` to configure the Ratio, Attack, Threshold, Release and Depth row, connect its graph guides and map envelope times to handle positions. Threshold’s outer ring changes hysteresis below the opening level. Hover the ring to see the resulting closing level on the dashed line. Hover a graph handle to identify the corresponding knob or ring. These highlights leave keyboard focus and parameter ownership alone.

Build with the product checkout for a playable production editor. The live editor appears first when its checkout is available. The studies use simulated signals. Bundled examples change only the settings they demonstrate. Presets recall Mix and available Auto Gain settings while preserving input and output trims, pan, pan mode and polarity. Bypass, Comp1 view, Delay1 time channel and simulated host tempo stay independent of presets. They exercise the header, undo, A/B, output controls, scaling and help. EQ band editing has its own history. Its example presets change Gain Scale. The Delay1 study uses the production Trail, Field and Frequency views. Choose Single, Dual or Ping-pong and a style in the footer. In Dual, choose which channel the Time knob edits above the dial. Sync switches both between notes and milliseconds. Use Tap beside Time to set a tempo for both channels. The bars beside Freeze open Taps on Trail for up to eight early echoes. The study supplies synthetic key levels and calculates the four passes at 48 kHz with the current Resonance. The live editor adds the actual input and wet spectra and uses the host sample rate.

On Limiter1, drag the OUT marker or the Ceiling value below the meters in any view or click to type. Level also has a draggable line. Use VU to judge average output. Both layouts offer Level, VU and Loudness above the display and OUT zoom in the footer. The Quality study and control strip share undo history.

To compare two complete sets of scale-1 captures, run `python3 scripts/gallery-review.py before after review.html`. The portable report shows all three interaction states side by side. The script rejects missing or damaged captures. Use `--strict-size` to reject dimension changes too. Animated signal differences need visual inspection.

The eq1 footer names Gain Scale beside Out and adjusts it without rewriting stored gains. Its analyzer and output meter fill the editor behind the band panel. A generated signal drives them automatically. The gate1 graph feeds generated drum hits, vocal bursts, guitar plucks or sustained bass through GateStage. Output trim shifts the processed trace. Key Listen monitors the filtered detector on both channels. Bypass plays the dry signal and clears the reduction reading. With lookahead on, bypass retains the 10 ms production latency. On reverb1, switch between Post EQ and Decay EQ to compare filter edits with the tail length at each frequency. The shelves share their multipliers with Space and the tail follows the Decay wheel.

Place IN to the left of the analyzer and OUT on the right. Noise1 changes OUT to REMOVED during audition. In Limiter1, DRIVE measures the signal after Gain and sits left of Level, VU or Loudness. GR and OUT sit right. Display changes Level history speed and zooms the output meter without resetting the held peak. Delta sits beside In. Unity lives in Out with an active indicator beside the trim. Choose Loudness beside Level and VU in either layout. Integrated is the primary value. Dragging the reference edits Target while preserving the pass and Gain. Unity, Delta and bypass hold programme measurement. The isolated FaderColumn and DisplayTray examples show alternative control arrangements with a simulated signal.

[TimeEffectActions.h](../ui/plugkit/ui/TimeEffectActions.h) aligns seven controls around the central wheel. [DelayControls.h](../ui/plugkit/ui/DelayControls.h) places Pitch, Diffuse and Feel left of Time. Tone, Drive with Wow, and Width with Duck sit to the right. In [ReverbControls.h](../ui/plugkit/ui/ReverbControls.h) the same positions hold Pre-delay, Shimmer with Pitch, Distance, Decay, Tone, Character and Width with Duck. Both Tone rings control Low Cut.

- `delay::configureWheel` adds the Feedback satellite, Style dots and lower corner actions. Bind Style directly to the wheel dots. Filter settings are independent. For continuous Space stops, the initial press and drag form one gesture. A click snaps a blend to the exact stop.
- `delay::attachTime` connects the active channel’s milliseconds or note value. `delay::selectRing` gives Time a Spread ring in Single and a Cross ring in Ping-Pong. Dual disables the ring and shows the channel switch above Feel.
- `delay::layOut` positions the strip, wheel, controls and tab, then returns the display bounds with room for the output meter.

Gate1 uses a curved `ControlStrip` with a `HeroRow`. The timing inset sits on the Level graph and Detector has its own tab. Drag a timing handle to edit the corresponding time in milliseconds. Both studies share edits with the corresponding live editor.

- In Delay1, adjust Feel, choose Auto, Glide or Jump, and set the starting side for Ping-pong. Time Change stays in the footer. Start appears there only in Ping-Pong. Mirror shifts the right repeat in the opposite direction. In Loop applies Pitch on successive passes. The silent preview tracks a representative frequency per repeat through the filter. In Frequency, lower Tone from Off, drag it vertically for Resonance and inspect the loop response. With Sync on, the helper shows the base note duration at the current tempo for Time and Reverb1 Pre-delay.
- In Comp1 and Gate1, `eq::BandParameters::setDetector` lets a fixed node activate on a deliberate edit. Its `HoverCard` provides power and editable values. Comp1’s Free Band also offers Bell and two shelves. Both displays use the filtered key spectrum. Comp1 has independent slopes, Gate1 a shared slope. EQ1 retains explicit bypass.
- In Gate1, adjust Attack, Hold and Release alongside the timing inset. Power each key filter independently and choose their shared slope. The headphones show the filtered detector peaks on the output trace and meter. Turn Ratio to its upper limit for a hard gate, use its ring for Knee and enable Lookahead to set the detector lead.

The gate1 and comp1 pages demonstrate `HeroRow` with different ring and label sizes. The row aligns the faces and names. The outer rings on Ratio and Release edit Knee and Hold. The Depth face and readout share `gate::depthText` so the stored attenuation of 12 dB appears as −12.0 dB.

Paths are under `ui/plugkit/ui/` and namespaces are `staple` (in `staple/`) or `plugkit::ui`. The design system (`staple/design-system/README.md`, its `components/`) says when to use each. Everything opt-in draws exactly as before until a plugin calls the setter.

## Browsing presets

Use the existing `PresetBar` and `PresetBrowser` in the standard header. Factory lists every bundled entry, and its count includes the category folders below it. The User hierarchy keeps its on-disk folders. For new products, supply the group in `PresetLibrary::FactoryPresetInfo`. For older ungrouped factory names such as `Drums – Kick`, the browser treats the prefix before the spaced en dash as a category. The entry passed to the session still carries the original name and folder so A/B, Undo and stepping preserve the same identity.

Typing filters by name or folder. Up and Down move the highlight, Return loads the highlighted preset, and Escape closes the browser. The Save as field keeps its own Return and Escape actions. The active folder and highlighted result follow the accent, while a dot marks the loaded preset independently of the highlight.

## Tooltips and bottom help bar

Open **Tooltips** to try a readout and the help strip on the same knob. Tab to the help chevron and press Return to close or reopen the strip. The Gallery viewport has no global helper.

- Use `staple::setHelp (control, description, title)` for explanations in the plugin's `HelpStrip`. Child controls inherit the nearest parent's help. Tab and keyboard adjustments show help for the focused control. Moving the pointer resumes hover help. Keep explanations out of floating hover overlays.
- For a `LabelledKnob`, use `setHint` for the explanation. Its `KnobTooltip` shows the current value and supports double-click editing.

## Knobs

Open **Shared Components → Knobs and rings** to compare the same rotary interaction in different layouts. The old `wheel` Gallery link opens this page too.

- Choose `Knob` for one parameter. Add a label with `LabelledKnob` or an independent outer control with `ParameterRing`.
- Choose `Wheel` when the value should stay in the face or nearby settings belong together. The main dial is a `Knob`. Reverb1 adds Size on a satellite and Space on the perimeter. Its live Space dots support continuous blends, while the discrete example demonstrates named choices.
- For a switchable stage, call `staple::attachPowerToggle (wheel.knob(), parameter)` and keep the attachment alive. The power symbol replaces the caption above the value. See **Wheel / Face power** and Noise1’s Amount.
- Use `Wheel::cornerBounds` for a nearby action on an existing knob. A single action sits at the upper right. On Threshold, place Auto Threshold at upper left and Learn at upper right. Use the sparkle for Learn and keep the magnifier for search. Comp1 and Limiter1 use it for Auto Release. Comp1 keeps Hold on the Release ring and puts Colour power on the face. Reverb1 places Sync at the upper right of Pre-delay. Delay1 uses `Wheel::setCornerIcon` for Tap at lower left and Sync at lower right, leaving the upper corners free for Style and Feedback. The four-corner study demonstrates the available positions.

| Piece | Header | Purpose | Opt-in |
|---|---|---|---|
| `Knob` | `staple/controls/Knob.h` | The one rotary every control is built on (a `KeyboardSlider`). | `setLook (Knob::Look::refined)`, `setGlyph (Icon)`, `setBipolar`, `setArcOrigin`, `setArcColour` |
| `LabelledKnob` | `staple/controls/LabelledKnob.h` | Small knob with its name under it; value in the Knob Readout, hint in the help strip. | `setLook (Look::refined, glyph)` |
| `HeroControl` | `staple/controls/HeroControl.h` | A main row's large knob. | `setTopIcons ({…})` for a single action or a pair at the upper corners, `addRing`, `setEnds` |
| `Wheel` | `staple/controls/Wheel.h` | The centre dial in Delay1 and Reverb1 combines a value, satellite knob, dots, optional ring and corner actions. | `setSatellite`, `addRing`, `setCornerIcon`, `setChoiceDots`, `setStopDots` (a float parameter with named stops, dragged between: a stepless Space), `setFaceCaption` (caption over the value, for the large tier `knob::refined::large`), `setParameter` (swap parameter, as delay1's Time/Note), `setLook (refined)` |
| `ParameterRing` | `staple/controls/ParameterRing.h` | The multi-function knob: a second parameter in a knob's outer ring. | `Fill::fromStart / fromCentre / band` (`setBandScale`), `setStyle (Style::hairline)`, `setColour` |
| `RangeRing` | `staple/controls/RangeRing.h` | A range set from a knob's value in its ring (eq1's Dynamic Range). | `setPlacement`, `setLane`, `setActive` |
| `LevelRing` | `staple/controls/LevelRing.h` | A live level drawn in a knob's ring. | |

```cpp
// A hero knob with a second parameter on its ring and an icon toggle above it (gate1, reverb1).
staple::HeroControl hero { "Threshold", "When it opens", staple::tokens::knob::hero };
juce::SliderParameterAttachment attach { parameter (ids::thresholdId), hero.knob() };
auto ring = std::make_unique<staple::ParameterRing> (hero.knob(), parameter (ids::hysteresisId),
                                                     staple::ParameterRing::Fill::fromStart);
hero.addRing (*ring);
hero.setTopIcons ({ &syncIcon });
staple::setHelp (*ring, "Hysteresis, on Threshold's ring: ...", "Hysteresis");

// The refined look (Pro-R 2 proportions); sizes in tokens::knob::refined: small, medium, large, wheelCompact, wheel.
knob.setLook (staple::Knob::Look::refined, staple::Icon::tone);
ring->setStyle (staple::ParameterRing::Style::hairline);

// A centre Wheel with its own name below the face.
staple::Wheel gain { parameter (ids::gainId), "Gain", staple::tokens::knob::refined::wheelCompact };
gain.setLook (staple::Knob::Look::refined);

```

Placement rules (Pat, Dec 2026): pair a centre value with a ring value where it fits; toggles such as Sync or Auto are icons above the knob, never text pills on the panel.

### Outer ring interaction and metering

Use `Knob::isLit()` for the face and `Knob::isRingLit()` for the editable ring. Hover and drag should highlight only the target being edited. Keep the wider hit area even when drawing a hairline.

- Use `ParameterRing` for an independent second parameter. The track brightens and the end dot grows when the pointer enters the lane.
- Give each ring its own helper text describing the result of the adjustment. The helper already prints the parameter name. Set the unit on the parameter itself. `ParameterRing` uses the label to validate dB, %, ms, s and Hz. For a unitless number, call `staple::useUnitEntry (ring, {})`. For a semitone choice, call `staple::useSemitoneEntry (ring)` after configuring the signed interval names. The entered interval selects the corresponding choice.
- Tab to a ring and press Return or F2 to type. Wrong units leave the text selected. After a successful keyboard edit, the readout briefly shows the applied value on the ring. A mouse edit immediately returns to the target under the pointer. Keep meter-only arcs passive.
- Use `RangeRing` for a span relative to the knob. Supply the current absolute value through `liveValue`, or return `std::nullopt` when there is no signal. A refined ring with at least the standard refined offset draws live movement inside the editable range. The eq1 Gallery page demonstrates signed cuts and boosts with a swept or manually adjusted input level. Each band responds to its own detector settings. The Gallery uses generated tones and approximates detector filtering. Active bands shape the post-EQ spectrum.
- Use `LevelRing` for a read-only meter. Create it before adding the knob to the editor, call `knob.setRing (&meter, width, offset)`, and detach it before destruction if the knob outlives it. The meter ignores pointer input. In the comp1 Gallery example, the threshold ring reads input level and the ratio ring reads positive gain reduction from the top of a 24 dB scale. Both follow the same simulated signal as the transfer curve.

## Sections, panels and switches

| Piece | Header | Purpose | Opt-in |
|---|---|---|---|
| `SlideOutPanel`, `ThresholdFader`, `ThresholdAttachment` | `staple/controls/SlideOutPanel.h` | Two labelled dials with an optional corner action, or EQ1’s detector with a fader, action slots and knobs. Open Gate in [Delay1’s Visualizer study](gallery/delay1.png) or [Reverb1’s Space study](gallery/reverb1.png) to see the panel. | `setKnobs (Knobs::oneWithRing)`, `addRing`, `setKnobIcon` (an icon at the upper right of the ringed knob), `showAsCard (above, within, toggle)` |
| `SectionIcons` | `staple/controls/SectionIcons.h` | X, power and » over the knob heading a section, fading in while it does something; » opens a `SlideOutPanel` card. | `attachBypass`, `setCard` |
| `SectionTab` | `staple/controls/SectionTab.h` | Refined look's tab over a group of knobs: a toggle, or a section with power and ». | `setToggle (param)`, `setIcon`, `setOpener`, `setPower (bypass)`, `setCard` |
| `CyclingRow` | `staple/controls/CyclingRow.h` | Label and value row from eq1. Add choices in descending order. Click, Space or Return steps to the next larger choice and wraps. |
| `ViewSelector` | `staple/controls/ViewSelector.h` | Dropdown with optional previous and next arrows via `setNavigationEnabled` for the editor's own display views, or a choice parameter. | `setChoices`, `setCurrent`; `attach (AudioParameterChoice&)`, `setCaption`, `setChoiceHelp` |
| `PillButton` | `staple/controls/PillButton.h` | Text pill toggle. | `setCompact (Icon)` for an icon-only pill on a display's top bar |
| `SegmentedSwitch` | `staple/controls/SegmentedSwitch.h` | Callback choices use underlined navigation. Parameter choices share a recessed track. | Use `setNavigation (true)` for a view stored as a parameter, or `false` for a callback setting. |
| `ChoiceChip`, `TextChip`, `IconButton`, `EdgeSelector`, `Popover` | `staple/controls/*.h` | Small controls and floating cards. | |
| `LinkedDrag` | `staple/controls/LinkedDrag.h` | Alt-drag one slider to move another by -ratio x its change, ends kept, one undo step (limiter1's Gain against Ceiling, as Pro-L 2's Gain against Output). | `LinkedDrag (lead, follow, followParameter, ratio)` |
| `TypeIn`, `parseValue`, `parseNoteValue` | `staple/controls/TypeIn.h`, `ParseValue.h` | Typing a value ("1.2k", "3/16", "1/8t", "2 bars"). | |

```cpp
// The Gate tab opens the card. Gate power lives inside it.
staple::SectionTab tab { "Gate" };
plugkit::ui::WetGateBinding::attachTab (tab, panel, picture);
```

## Rows and layout

| Piece | Header | Purpose |
|---|---|---|
| `ControlStrip` | `staple/controls/ControlStrip.h` | Paint the window background inside the panel outline before adding surface washes. Keep the full stroke and glow inside the panel bounds. |
| `ControlSlab` | `staple/controls/ControlSlab.h` | Opaque raised panel with a flat or curved top. Graphs stay visible only outside the outline. |
| `HeroRow` | `staple/controls/HeroRow.h` | Main knobs, each with its slide-out panel beside it (`add (hero, &panel, openerName, help)`). See [Comp1 → Main controls](gallery/comp1.png). |
| `mainPanel::layOut` | `staple/controls/MainPanelRow.h` | Main panel row geometry; hero column 92 px (`heroColumn`). Long end words can clip there. |
| `compactRow::layOut` | `staple/controls/CompactRow.h` | Compact view's hero row and meters; column 160 px. Hero-size knobs need this, not `heroColumn`. |
| `ControlGroups` | `staple/controls/ControlGroups.h` | Captioned groups with hairlines, for a tray or Compact strip; keep cells about 64 px. |
| `DisplayTray` | `staple/controls/DisplayTray.h` | A « tab at the bottom left of a display reveals a card of controls. Open LUFS in [Meters → Faders and loudness meters](gallery/meters.png). |
| `FaderColumn` | `staple/controls/FaderColumn.h` | Edge fader at a display's left; `setValueRides` puts the value on a tag beside the thumb. See [Meters → Faders and loudness meters](gallery/meters.png). |
| `EnvelopeInset` | `staple/controls/EnvelopeInset.h` | An envelope's rise/hold/fall in a display corner with a handle per part. Set `riseAt` for an optional normalised first rise without changing handle travel. |
| `Layout.h` | `staple/Layout.h` | A control row's groups spread evenly. |

## Display handles and lines

### Display choices

Open **EQ1 → Display range** to try the editor’s menu. **Limiter1 → Loudness** uses the same measurement source, target parameters and undo history as the production editor. The Meters page supplies an independent simulated signal.

| Choice | What changes | What stays fixed |
| --- | --- | --- |
| EQ1 Display range | The vertical axis spans ±6, ±12 or ±30 dB. The right edge stays anchored as the value changes. Live gain edits can zoom out automatically. | Band gains and the EQ response |
| Limiter1 Loudness | Target compares Integrated with a reference. Display can add the Momentary trace. | Gain, Ceiling and the measured programme |

Use `ChoiceChip` directly on the display. Use `FooterSelector` to pair it with a label in a footer.

| Piece | Header | Purpose |
|---|---|---|
| `NoiseView` | `NoiseView.h` | Feed `advance` from the editor tick with a live TapRing. Use `showRolling` for a slow average or `setProfile` for measured dB bins. `beginCapture` and `endCapture` switch a separate provisional tap. `setHum` adds harmonics and optional detector confidence. |
| `DragHandle`, `handles::` | `staple/controls/DragHandle.h`, `HandlePainting.h` | Point, range and control handles on a display. |
| `RangeBar` | `staple/controls/RangeBar.h` | A Frequency range between two pill handles (eq1's Detection Range). |
| `ThresholdLine`, `DepthLine`, `CloseLine` | `ThresholdLine.h` | Lines dragged on the Level Graph: Threshold, Gate Range, Hysteresis. |
| `CeilingLine` | `PeakHistoryGraph.h` | Limiter1’s graph line, OUT marker and editable meter readout. The value accepts a vertical drag, Shift for fine adjustment and click or Return to type in any display. |
| `DisplayRangeChip` | `staple/controls/DisplayRangeChip.h` | ±6/12/30 dB chip. |

## EQ display (lifted from eq1)

| Piece | Header | Purpose |
|---|---|---|
| `EqFrame`, `DisplayBand` | `eq/EqFrame.h` | What an EQ display draws this frame, over a Band set of any size (eq1's 24, reverb1's 6): each Band as plugkit's `BandSettings` plus optional dynamics, the selection, hover and Global Bypass. `bandColour (slot)` from the suite's palette. |
| `CurveCache`, `bandAreaAt` | `eq/CurvesLayer.h` | Each Band's curve and fill, the selected Dynamic Band's wash, and the sum, from the Bands' own filter design (`BandResponse.h`); rebuilt only where something changed. |
| `paintHandles`, `dynamicRangeHandles`, `dragReadout` | `eq/HandlesLayer.h` | Band handles (selected on top, Solo cue), Dynamic Range Handles, drag readouts, the marquee and the full message. |
| `ghostBell`, `paintGhostCurve`, `paintGhostMarker` | `eq/GhostLayer.h` | The ghost Bell over empty space, where a double-click would add a Bell. |
| `BandParameters` | `eq/BandParameters.h` | The plugin's own parameters behind the Bands, found by field name (`eq1Ids()` for eq1's `bandN_field`). `setFixed (slot, settings)`: a control shown as a Band (reverb1's Low Cut), never deleted or given another Shape. `ExtraField`s for eq1's other dynamics settings (opt-in `setOnAdd = false` keeps the slot's value when a Band is added there, as eq1's Detection settings). `gainScale`. Opt-in `setGainMapping (slot, {toDb, fromDb})` for a Gain parameter that isn't in dB (reverb1's decay multipliers as shelves). |
| `BandEditing` | `eq/BandEditing.h` | Every edit the display makes, as host gestures and one undo step each: add, grab, delete, drag, nudge, Q, Shape, Slope, Placement, Split, Paste. |
| `BandMenu`, `slopeMenu` | `eq/BandMenu.h` | The right-click Band menu; fixed Bands get no Shape, Placement, Cut or Delete. |
| `ClipboardFormat`, `copiedText`, `clipboardBands` | `eq/BandClipboard.h` | Bands on the clipboard as XML by field; `alsoReads` takes another plugin's Bands. |

| `EqHost` | `eq/EqHost.h` | What the display asks its plugin beyond the Band parameters. Required: `editHistory()`, `sampleRate()`. Optional (defaults in brackets): `displayRangeDb` (12), `fitDisplayRangeToHeardGains`, `liveGainDb` (0), `soloSlot`/`holdSolo`/`releaseSolo` (none), `globalBypass` (none), `analyzerSettings` and the `readAnalysis` taps (no spectrum), `clipboardFormat`. |
| `EqDisplay` | `eq/EqDisplay.h` | eq1's EQ display over any Band set: every mouse and key gesture, the Band menu, Hover Card, Dynamic Range Handles, Analyzer and screen reader elements. Opt-in `paintUnder` / `paintOver` draw a plugin's own curves under and over the Bands' (reverb1's decay per Frequency). Opt-in `setDisplayHelp (text, title)`: the help strip's line over empty space (eq1's), kept as the pointer moves. `onSelectionChanged` feeds a Band panel. Needs an `EditorTick::Host` above it. |
| `setBandGlyph` | `eq/ShapeIcon.h` | EQ and detector knobs share moving frequency and Q indicators. Use `setDecibelFace()` for band gain. |
| `HoverCard`, `shapeIcon` | `eq/HoverCard.h`, `eq/ShapeIcon.h` | Editable frequency, gain, Q and slope where supported. Use `BandParameters::setFixedName` and `GainMapping::format` for fixed nodes with native values and no band actions. Delay1 and Reverb1 set `EqDisplay::cardDuringDrag` to keep one readout during node drags. |

```cpp
struct MyEq : plugkit::ui::eq::EqHost { /* editHistory(), sampleRate(), and what else the plugin has */ };
plugkit::ui::eq::BandParameters parameters { state, 6, idOf };   // idOf (slot, field) -> parameter ID, "" for none
parameters.setFixed (1, { .shape = plugkit::Shape::LowCut, .frequency = 20.0, .q = 0.7, .slope = 12.0 });
plugkit::ui::eq::BandEditing editing { parameters, history };
plugkit::ui::eq::EqDisplay display { myEq, editing };
display.paintUnder = [] (juce::Graphics& g, const plugkit::ui::eq::DisplayGeometry& geometry) { /* own curve */ };
```

| `BandPanel`, `BandDynamicsSection` | `eq/BandPanel.h` | eq1's Band panel for one Band (`show (slot)`, 492 x 137 with its bell; `setAnchor (bottomCentre)` docks it under a display or floats it over one as a card). Controls without a parameter in the Band set are disabled (a fixed Band shows only what it has); Solo needs `EqHost::hasSolo`. `onSelectBand` for ‹ ›, so the display selects. Opt-in `setDynamicsSection` adds a plugin's section between Gain and Q, opened by » on a Dynamic Band. |
| `DynamicRangeRing` | `eq/DynamicRangeRing.h` | The panel's Dynamic Range ring round Gain, shown only on a Band with a `dynamic_range` parameter. |

```cpp
plugkit::ui::eq::BandPanel panel { myEq, editing };
display.onSelectionChanged = [&panel] (int slot) { panel.show (slot); };
panel.onSelectBand = [&display] (int slot) { display.selectBand (slot); };
panel.setAnchor ({ getWidth() / 2, getHeight() - 36 });
```

## Compressor studies

With Comp1 checked out, the page runs the production engine and editor. The five-knob study instantiates the same `MainPanel` with the live processor and level history. Without the checkout, the page shows isolated controls and diagrams only.

- Use `compressor::populateRow` for both the production panel and the isolated fallback. Ratio, Threshold and Release keep their order in Full and Compact. Full adds Attack on the far left and Colour on the far right. Attack and Release set timing. Hold surrounds Release and Knee surrounds Ratio. Threshold shows dB and carries a passive gain reduction ring. Auto Threshold sits on the left and Learn on the right.
- Colour uses `attachPowerToggle`. Click the centre or press Space to compare at the stored amount. Drag to adjust, double-click the rim to reset or double-click the readout to enter a number. Changing the stored amount activates Colour in the same undo step. Use `PowerToggleAttachment::activateOnEdit` for the dial. Noise1 also uses this for Hum Frequency, Depth and their rings.
- Both views keep Key Listen above the graph and Key beside Input. The right side of the footer holds Style, Mode on stereo tracks, Quality, then Output. Open Quality for the actual host delay.
- The separate Transfer curve and Detection EQ studies use a generated sweep. Their parameter edits reach the live editor. The sweep and the timing study's envelopes are illustrations. For actual detector levels, gain reduction and timing response use the editor.

## Shared icon feedback

Use `IconButton` for actions and toggles. Its shared `IconSurface` paints hover, press, latch and disabled feedback inside the existing hit bounds. Keep action surfaces quiet at rest. Use a named button and helper entry for every symbol. Retain the header power control’s red bypass indication.

For Limiter1, supply `OutputParameterIds::withoutAutoGain()` and attach the processor’s Unity toggle through `OutputPopover::setMonitorToggle`. The footer mirrors the live state beside Out. Keep monitoring outside automation, presets and undo. In the Gallery, compare the shared icon study to the live footer in Full and Compact.

## Compressor timing

`TimingResponseInset.h` draws attack and release on separate logarithmic axes. Call `setResponse (rise, recovery, holdMs)` on the message thread with two vectors of `TimingResponseInset::Sample`. Each sample is a positive time in milliseconds and a nonnegative reduction in dB. Order each vector by increasing time, measured from the corresponding burst edge. Both curves use the same peak scale. Include the hold portion in the recovery samples. The optional `holdMs` defaults to zero and offsets the Release handle by the hold time. Dragging the handle changes Release alone.

Bind `attack` and `release` with `juce::SliderParameterAttachment`, or set their ranges and use `onDragStart`, `onValueChange` and `onDragEnd`. Destroy attachments before the inset. The Gallery supplies deterministic exponential curves. The plugin owns its response worker and sends completed samples to the inset.

## Time-effect views (delay1, reverb1)

Delay1 and Reverb1 use the snowflake beside the view selector for Freeze. Loading a preset releases Freeze. Presets recall Mix. On a dedicated return, check the wet percentage after changing presets.

In Reverb1, set Mix to 100% to isolate the wet field. Drag the Field handles or turn Width. At 0% the wet signal is mono, at 100% the stereo image is unchanged and at 150% the side component is amplified by half. The centre stays unchanged. Size covers 50–200%. Drag between Space dots to blend reflection patterns, tank lengths and modulation.

The Gallery sends a generated hit into a silent 48 kHz stereo tank every three seconds. Decay sets the time for the mid band to fall by 60 dB. Low and High Decay change the slopes at the shelf frequencies, and Brightness also shortens the treble decay. Freeze holds the current field and stops new sends. At the 20 s Infinite endpoint, hits keep entering until the energy ceiling is reached. Bypass plays the dry signal at unity while the tail rings out at the selected wet level.

The Frequency view and its isolated study share the input and post-EQ wet spectra before Width, Duck, Gate and Mix. Both EQ layers show the held decay curve at the top during Freeze or Infinite. The output meter follows the mixed signal through measured Auto Gain, output trim and pan, with independent stereo peak, RMS and clip readings.

In the Gallery, open Gate on Delay1 or Reverb1 and switch the footer Key from Internal to External. With Sidechain set to Offbeat, the threshold meter follows a key at 120 BPM. On either plugin, enable Gate and use the note above Release to switch the Hold ring between milliseconds and note lengths. Each setting keeps its own value.

EQ1 keeps the output meter visible. Comp1 uses IN, GR and OUT in Level. Detector replaces IN with KEY.

On Delay1 and Reverb1, the music note toggles Sync. In Delay1, open Gate above Width to adjust Gate and its threshold. Drag the tempo when synced. Tap Tempo averages up to four intervals and starts a new count after two seconds of inactivity. With Sync on, it picks the nearest note. With Sync off, it sets both times in milliseconds. Turn on Gate to drag its threshold. Style changes the delay response and leaves both filters untouched. Clean disables both filters, Tape uses 80 Hz and 6 kHz, Analog uses 120 Hz and 3.5 kHz, and Lo-Fi uses 300 Hz and 3 kHz.

Delay1 and Reverb1 use `TimeEffectView::readoutHandle` to prioritize an active drag, then hover, then keyboard focus. `paintReadout` places one card inside the visible graph and avoids the other handles. Supply the second axis for Trail’s two-way drag. `FieldFloor::paintWidth` draws arrows and channel hints only. Its old text argument has been removed. The shared view anchors the card to the active arrow.

Use `staple::drawReadoutCardBackground` for the surface and border, with the owner’s theme and the shared label and value fonts. The accent marks the axis and border. The ink colour controls the value. Use the footer helper for explanations. Check `scripts/gallery-theme.test.sh` and run `scripts/check.sh design` in each plugin after changing a painter.

In Single, use the Time ring for Spread. Its 25 ms maximum shifts each side by 25 ms in opposite directions. In Ping-pong, choose the first side with Start. The Time ring sets Cross. At 100% the echoes alternate, at 50% each repeat splits equally and at 0% they stay on the starting side. Switching modes preserves these settings. In all modes the Tone ring sets Low Cut, the Width ring sets Duck and the Drive ring sets Wow. Feedback goes up to 200%. The loop applies PlugKit’s soft limiter to the feedback path.

In delay1, set Mix and Width to 100%, select Ping-pong and change Start to see which channel leads on the output meter. Cross sets the portion sent to the opposite channel. Width at 0% collapses the wet signal to mono. Dual separates the repeat times. Early taps use the left delay time and their own level and pan. Freeze recirculates stored peaks. Bypass stops new sends and lets existing repeats play over the dry input. Duck and Gate affect only the wet signal, leaving feedback intact.

Delay1 and Gate1 run silent stereo samples at 48 kHz through PlugKit’s measured Auto Gain and output stage. Each output channel measures peak, 300 ms RMS and clipping independently. Click a clip light to clear both. The Delay1 loop still advances at 30 Hz. Its generated waveforms approximate repeat energy and cannot reproduce the audio phase or character of each delay style. In a live build, Frequency shows all four filter passes. The standalone build also includes the isolated loop painter.

| Piece | Header | Purpose |
|---|---|---|
| `TimeEffectView` | `TimeEffectView.h` | Shares the view selector, Freeze tint, handles and value cards. Use `addControl` for child input and `hintAlpha()` for hints. See [Delay1 → Visualizer study](gallery/delay1.png) and [Reverb1 → Space study](gallery/reverb1.png). |
| `DelayVisualizer` | `DelayVisualizer.h` | Trail, Field and Frequency. Frequency uses `eq::EqDisplay` with two fixed cutoffs and four passes. Drag Tone vertically for Resonance. Supply `DelayVisualizer::Bindings` with the parameter state, edit history, Resonance, bypass, optional input and wet MeanTaps, a snapshot reader, a loop gain callback, tap parameters and the note, time, feedback, width and cutoff parameters. Use `DelayVisualizer::notes()` for the 24 note values. For Dual, bind `noteRight` and `millisecondsRight` and call `setTimeChannel` with the wheel’s selected side. Trail and Field follow that side. An active drag keeps its original target until release. Taps use the left interval. Call `update (levels, elapsedSeconds)` on the editor tick. |
| `TapLane` | `TapLane.h` | Delay Taps as bars on the Trail: drag, Alt pan, double-click add/remove, right-click Pattern menu. |
| `FieldFloor`, `InputHistory`, `DuckBand`, `KeyMeter` | same-named headers | The Field's floor, recent input levels, the Duck band, the Key Meter. |
| `LoopFilterResponse` | `LoopFilterResponse.h` | A feedback-loop filter drawn after each pass. |

## Plugin footer

Open **Shared Components → Plugin footer**. Style, Unity, both trays, view and scale share state with the editor below.

### Shared Input and Output

Every product and the starter template use the same footer. Drag **In** at the far left or **Out** before the window controls. Hold Shift for fine adjustments. Double-click the readout to reset gain. Click to open its tray, then press Escape to close. One tray can be open at a time.

- **In** adjusts gain by ±24 dB. Its ring balances left and right before processing. External sidechains keep their own level.
- **Out** adjusts final gain. Its ring balances L/R or M/S. The Mix knob controls dry/wet balance. The row below selects Pan Mode, inverts polarity and enables Auto Gain or, in Limiter1, Unity. Pan and mode require stereo.
- **Presets** recall Mix and available Auto Gain settings while preserving both trims and pans, output mode and polarity. Session and A/B recall restore the complete signal settings. Check Mix on effects returns after browsing presets.
- **Mix** lives in Out across all seven plugins. Expose the keyboard route in the helper and accessible help on Out. Keep live gain compensation in the description. Limiter1 blends before the final peak catch.

| Use | Shared control | Behaviour |
| --- | --- | --- |
| One choice, such as Gate/Duck, Quality or Style | `FooterSelector` with `ChoiceChip` | Reserve the widest choice. Click or press Return for the menu. Up and Down step through ordinary choices. Use `FooterSelector::presetChoice()` to require a menu pick when a choice recalls several settings. Use the parameter constructor for automated choices. Pass names and read/write callbacks for editor preferences or session state. Supply edit history for undoable settings such as Noise1 Quality. |
| Icon toggle | `staple::IconButton` or `OutputToggle` inside the Output panel | Use a persistent accent for an active toggle. Limiter1 uses Δ in the footer and = in Out. |
| Continuous value | `FooterReadout::makeDraggable` | Attach the slider returned by `setting()`. Double-click resets the value. |
| EQ Gain Scale | `GainScaleReadout` in `FooterReadout.h` | Drag 1% per pixel or 0.25% with Shift. Arrows step 5% or 1% with Shift. Double-click resets to 100%. |
| Multiple related settings | `FooterReadout` and a popover | Summarize the current settings. Limiter1 opens `QualityPopover` from the true peak and oversampling summary. |
| Output and window controls | `OutputReadout`, optional `ViewSwitch`, `UiScaleMenu` | `PluginFooter` places these in order on the right. Enable the view switch for editors with Full and Compact layouts. |

Use one chip for the entire setting. `FooterSelector` integrates the label into its `ChoiceChip`. For a tray use `FooterReadout::setInlineLabel` and keep the current value in the button text. Let the chip measure the label, value and down arrow. Use `alignLabelsWith` in stacked forms. Preserve the complete accessible name when shortening visible text. The [footer comparison](FOOTER-HARMONIZATION.md) follows the production editors. Test both directions between a row and its product page.

Use the preset browser for starting points that recall a collection of settings. Keep a selector when it changes how the signal is processed, such as Gate/Duck or Noise1’s Algorithm. Keep continuous changes on a control, such as Comp1 Colour or Reverb1’s Space blend. Display preferences belong with their view and must leave audio unchanged.

For listening controls, test the transition from live playback to a host-declared offline render and back without reinitializing the processor. Exclude audition audio from the first offline sample, preserve the selection and keep processing the real sidechain. Use `plugkit::test::checkOfflineAudition` for external key listening. A real-time recorder can capture the audition.

Before applying a grouped choice, compare the requested index with the current parameter value. A menu can stay open across automation or Undo. Reselecting Limiter1 Style or Delay1 Style must preserve custom settings, Undo and Redo. Explain what changes in the existing helper. For Noise1 Quality, disable the selector during Learn and check capture state again when the menu action arrives.

Gate1 groups Lookahead power, advance and host latency in one popover. The footer shows Off or the active time beside the Mode selector. Keep Key beside In. Limiter1 groups history speed and OUT scale under Display. Only show history speed in Level.

Use `PluginFooter::Config::standardOutput` for the Output popover and optional measured Auto Gain. It reads the same parameter IDs as the popover and keeps silence at the bottom of the gain range. The presence of `input_gain` and `input_pan` adds the input tray. A `mix` parameter in percent adds the blend knob. EQ1 and Comp1 supply their own `read` callbacks for the EQ estimate and parallel signal.

`PluginFooter` applies UI Scale and Full/Compact selections to the containing `EditorShell` immediately. Only override `onPicked` for extra product behaviour. An override must also apply the new size.

Register product options with `PluginFooter::addLeft` or `addRight`. The footer supplies spacing, tab order and the quiet inline treatment. Put help in the strip below. For an isolated Gallery study, call `staple::TextChip::markFooter` on the parent so the control paints as it does inside the bar.

## Meters, graphs, footer and shell

Every plugin keeps the 44 px footer layout slot. EditorShell draws one soft radial highlight across the footer and HelpStrip, fading into the window on every edge. HelpStrip draws its content directly over that background. Its text eases in when entering or leaving a control and updates immediately between controls. A soft inset shadow gives help text depth. Start the text under the first setting and keep the collapse chevron under UI Scale. A session with a Compact view gets one `ViewSwitch` icon between Output and UI Scale. Its glyph, tooltip and accessible title describe the destination. The same button remains focused after a change. Keep Global Bypass at the far right of HeaderBar after Copy. Input stays at the far left. Output and UI Scale stay on the right of the footer. Use `PluginFooter::addLeft` and `addRight` for plugin-specific settings. Use a down chevron for dropdowns and section openers, even when a menu opens above the control. Show open state through the highlight. Keep the footer label and value together. They share the row background until hovered, like the Output readout. Standalone footer studies reuse `EditorShell::paintFooterBackground`.

Meters (`OutputMeter`, `GainReductionMeter`, `PeakMeter` with opt-in `setScale` from `standardScales()` (-48/-32/-16 dB, K-14, Loudness), `LoudnessPanel` ([Meters → Faders and loudness meters](gallery/meters.png), open LUFS), `LevelGraph` ([Gate1 → Trigger and timing](gallery/gate1.png), or Gate and Duck study without a live editor), `TransferCurveGraph` ([Comp1 → Transfer curve](gallery/comp1.png)), `PeakHistoryGraph` ([Meters → Faders and loudness meters](gallery/meters.png)) with opt-in `setSpeed` (fast, medium, slow, off; a `FooterSelector` picks it)), the footer (`PluginFooter`, the whole row: a plugin adds its items with `addLeft`/`addRight` and configures the output popover in its `Config`; then its pieces `FooterSelector`, `FooterReadout`, `OutputReadout`, `OutputPopover` with numeric gain faces and optional hairline pan rings via `OutputPopoverOptions::panRing`), the shell (`EditorShell`, `HeaderBar`, `HelpStrip`, `ViewSwitch`, `UiScaleMenu`) and session state (`Session`, `ParameterTable`, `SetTogether`): see README.md's "Every header" and its sections "The editor shell", "The footer's readouts" and "Session state". Build a footer with `PluginFooter.h` rather than laying out the pieces by hand. Declare host parameters with `ParameterTable.h`; write values with `ValueText.h`; give each control a help line with `staple::setHelp`, and check none is missing in a test with `CHECK (staple::controlsWithoutHelp (editor).empty())` (`describeControlsWithoutHelp` names them for the failure; pass `true` to include hidden panels). A plain component the pointer works (a painted handle area) counts when it shows its own cursor or is marked `staple::setPointedAt`.

## Preset data

Set both `Session::Config::presetData` callbacks to include non-parameter settings in A/B Compare, Copy, undo and redo, Modified and preset files. Leave them unset to retain the parameter-only format.

- `capture()` returns an independent `juce::ValueTree` named `PresetData`. Keep it inexpensive because Modified can check it on every editor tick. Cache large immutable encodings in the consumer.
- `apply(tree)` validates and restores the consumer's data. An absent child in a full session or an old inactive side means reset. A settings-only preset instead keeps the current snapshot and records that as the loaded baseline. To explicitly clear data, save an empty `PresetData` child.
- User presets store the child beside their parameters. Host sessions store it under `ABCompare` for the active side, under `Side` for the other side, and in each `LoadedPreset`. Migrate old formats in the consumer before restore.
- Host save and restore can call the callbacks off the message thread. Synchronize with control-side writers. Never touch components, retain a mutable input tree, or access the audio thread's live buffers. Neither callback runs under the A/B spin lock.

## Not on main yet

None: every piece above is on main (2026-12-15). Add a row here for a piece in an open PR, and move it up when it merges.

## Analyzer footer

Pair `plugkit::ui::AnalyzerButton` with `AnalyzerPopover` from `AnalyzerPopover.h`. Supply a reader returning the session's `AnalyzerSettings` and a writer accepting the updated settings. Call `button.updateSources (settings)` and refresh the footer layout when it returns true. Sidechain alone reads Sidechain, all three sources read All and only an empty selection reads Off. Call `attachTo (footer, button, label)` to share the label, button sizing and popover alignment with EQ1. The popover follows restored settings on the editor tick without writing them back or creating undo gestures. Keep the settings and opener alive until the popover is destroyed. The EQ1 Gallery page reads the processor’s settings on the existing preview tick. The example writes through the same setter as the live footer and adds no automation parameters.

## EQ detector controls

Install `eq::DynamicsSection` with `BandPanel::setDynamicsSection` before showing a band. Pass the panel's `BandParameters`, edit history and detector callbacks. The level reader takes a slot and returns dB. The audition callback receives the held slot and zero on release. The section binds attack and release (percent), threshold (-60 to 0 dB), threshold_auto, detection_source and detection_range through the band's field mapping. Fixed bands without those fields have no controls.

Add `eq::DetectionRangeBar` as a sibling of the panel, pass the same parameters and panel, and call `setDisplayBounds` in their parent's coordinates on resize. Destroy the bar before the panel. It follows detection_low and detection_high in Hz while the selected dynamic band is active in Free mode. The Gallery's eq1 page simulates level and audition without audio.

## Reverb time and space views

The [playable layout audit](GALLERY-LAYOUTS.md) tracks the seven editors. Reverb1 uses the 144 px `wheelCompact` size with the same 50 px satellite as the 168 px wheel. Turn Decay on the curved strip, adjust Size on its satellite or drag between the four Space dots. The isolated Decay study shares all three parameters. Shimmer’s ring selects pitch and the Width ring sets Duck. Open Gate for the threshold and timing controls. The output meter estimates the mix from the generated hit and tail.

`plugkit::ui::ReverbVisualizer` in `ReverbVisualizer.h` takes nine parameter references. Pass pre-delay in milliseconds, decay in seconds (0.2–20, with 20 held indefinitely), tone in Hz, Character, Size, Distance and Width as percentages, then Low and High Decay as multipliers. The editor owns the parameters. Use `setOptions` for space, Freeze, gate, shimmer and duck. Select `View::room` with `Space::plate` for the plate geometry. Use `update ({ inputDb, keyDb, tailDb }, elapsedSeconds)` on the editor tick. The handles write to the same parameters as the knobs. For synced pre-delay pass the host-owned note choice in `Options::preDelayNote` and refresh `Options::bpm` with the host tempo. Note indices follow `plugkit/NoteValue.h`. The handle snaps to the closest duration on a logarithmic scale. The display caps pre-delay at two seconds. Clear the pointer to resume milliseconds. The Gallery uses 120 BPM and generates a hit every three seconds. Pre-delay sets the onset of the simulated tail. Decay sets the time to fall by 60 dB. Freeze holds the current tail level and bypass clears it. Hosts that own a frequency EQ can pass `true` as the second constructor argument and implement `layoutFrequency` to position their two EQ layers under the fourth tab.

[ReverbControls.h](../ui/plugkit/ui/ReverbControls.h) lays out the production strip and the Gallery Space study. Attach the standard hairline ParameterRing to the Tone LabelledKnob before measuring the row. The face edits Brightness and the ring edits Low Cut with `Fill::fromStart`. Low Cut has its own 20 Hz to 1 kHz scale, with Off at the minimum. Drag right or up to increase it. Keep the existing `tone` and `low_cut` host IDs.

Tail, Room (including Plate) and Field share one handle layout and one readout pass in ReverbVisualizer. Leave the nodes visible at rest. Fade in their names over the plot and show one value with its drag direction, giving a drag priority over hover and keyboard focus. Reserve the hit areas before placing text. In Tail, the hollow Brightness ring moves vertically and the other five nodes move horizontally. In Field, Pre-delay and Decay move vertically. The hint and arrow follow the drag axis. FieldFloor supplies both Width arrows and their hit areas. An empty floor readout lets the shared pass show the value at the active arrow. Use the visualizer’s point methods for hit testing because two controls may share a time on the curve. The editor and Space study use the same frequency, multiplier and Gate formatting.

## Limiter controls

- `QualityPopover.h` supplies `QualityPopover` and `qualityText`. Pass the True Peak, oversampling, depth, shaping and DC parameters with the editor's `EditHistory`. Supply Lookahead for an editable PopoverSlider and a sample rate callback to display the limiter’s latency in samples and milliseconds. Use the prepared rate in the plugin and 48 kHz in the Gallery study. Depth choices must be Off, 16, 24 and shaping choices Flat, Light, Strong. A menu pick writes depth and shaping as one edit. Off leaves shaping untouched. Use `limiterFooter::mountSettings` in the footer. The standalone study uses the same `card.readout()`. The card observes peak mode, oversampling and depth even while closed.
- `LimiterDisplay.h` takes the editor's PeakHistoryGraph, Ceiling parameter and monitoring callbacks. Pass measured GR in each history record. Use `setLoudness` for accessible readings and hold status. Pause and monitoring holds appear in the display. A change in processing during a pass adds restart advice only in the helper. Use `LoudnessPanel` with the processor’s `LoudnessSource` and `LoudnessTargetBinding` for the choice, numeric field and drag gesture. The processor owns the 300-point history. All three views share the editable Ceiling readout.
- `LimiterStrip.h` uses Link (Release Link) · Attack · **Gain** (Clip) · Release (Auto) · Inflate (Curve). Both layouts use the Gain wheel’s Clip satellite. Call `setCompact (true)` to hide the four supporting knobs and show active Inflate below Gain. Pass the display’s Ceiling slider to the strip in both layouts. Auto Release changes recovery relative to the editable Release time. Option-drag Gain to move Ceiling inversely. Style belongs in a FooterSelector and applies both timing values with one edit.

- [VuMeter](../ui/plugkit/ui/VuMeter.h) takes linear envelope levels from [VuDetector](../dsp/include/plugkit/VuDetector.h). Call `prepare` with the sample rate, process final output samples, then publish `levels()` to the editor safely. Use `setLevels(levels, mono)` on the UI thread. Stereo and mono use the same sine-peak reference. The reference changes the scale only.

In **Meters → Stereo VU**, two simulated 440 Hz tones change level independently. In **Limiter1 → VU**, the same component follows the production processor running the Gallery loop. Change the 0 VU reference and verify that OUT, GR and Gain stay unchanged.
