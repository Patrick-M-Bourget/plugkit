# Footer and dropdown implementation plan

**Implemented in Gallery 467 · Gallery 466 baseline**

Open **Shared components → Plugin footer** in the Gallery. The first card contains the seven production footers with their own settings and Undo history. Try a change in a row, visit its plugin page and undo the change there. The comparison keeps audio idle. The smaller limiter studies below it share a separate simulation. See the [manuals](manuals/README.md) for product workflows.

## 1. What users will see

One quiet strip sits above the helper. Read each row from **In** through the two groups to **Out**, optional **View**, then **UI Scale**. The middle stretches. No empty slots, dividers, extra toolbars or overflow menus. Examples illustrate settings, not new defaults. A dot between controls below denotes spacing.

| Editor | After In | Before Out, in order | Product behaviour to preserve |
| --- | --- | --- | --- |
| Delay1 | Key **Internal** | Mode **Single** · Time Change **Auto** | Single, Dual and Ping-Pong stay distinct. In Ping-Pong add Start **Left** immediately before Mode. In mono remove Mode and Start. Keep Style on the Time wheel and Dual channel selection there. |
| Reverb1 | Key **Internal** | — | Keep Space on Decay. Leave the remaining space open. Preserve mono-in/stereo-out routing. |
| Gate1 | Key **Internal** | Mode **Gate** · Lookahead **Off** | Mode offers Gate and Duck. When enabled show the actual advance, e.g. 5 ms. The existing panel explains the separate 10 ms host latency. |
| Comp1 | Key **Internal** | Style **Clean** · Mode **Stereo** · Quality **Zero Latency** | Style maps to Character. Mode maps to Stereo Placement, separate from output balance. Hide on mono, retain the selection. Quality opens Processing Mode and reports effective oversampling and latency. |
| Limiter1 | Δ · Display | Style **Transparent** · Quality **TP · 4×** | Style still loads Attack and Release as one edit. Quality keeps Lookahead, latency and export settings. Preserve Δ, Unity in Out and the active = indicator. |
| Noise1 | — | Algorithm **Wiener** · Quality **Monitor** · 21.3 ms | Latency is passive. Show the actual prepared path while a request is pending. Keep Learn restrictions and disabled Algorithm help. |
| EQ1 | Analyzer **Pre + Post** | Gain Scale **100%** | Click anywhere on Analyzer to open settings. Gain Scale stays directly editable without a chevron. Keep ±dB on the graph and the key per band. |

**Delay1 decisions.** Auto is the visible name for By Style in the menu and readout. Explain that Tape and Analog glide while Clean and Lo-Fi jump. Preserve the stored value, host name, text and index. Keep Time Change last. Start appears immediately before Mode. The right group grows into the flexible space, keeping Mode still when routing changes. Tab follows the visible order. When Start disappears focus returns to Mode, or Time Change if routing disappears too.

**Comp1 decisions.** Show Style and Mode without the hand-painted placement glyph on the closed control. Keep the four existing choices in each menu. Explain the host aliases in help and the manual. Style preserves tuned values. Mode changes processing channels, never pan. Preserve the effective sample-rate cap for HQ.

**Limiter1 decisions.** Display always reads Display. Check Off inside the Level history-speed menu and expose the stopped state through the graph’s existing helper and accessible description. Preserve the speed across tabs. VU reference, Loudness target and OUT scale remain independent. Display opens a collection of settings, so there is no fabricated current value.

## 2. Shared interaction contract

| Behaviour | Example | Required interaction |
| --- | --- | --- |
| One choice | Key **External** ⌄ | One hit target, one Tab stop, one menu. The label, value and arrow all open it. Keep existing arrow stepping for simple choices. |
| Settings panel | Quality **TP · 4×** ⌄ | One anchor and open highlight. Reclick, outside click or Escape closes. Restore focus on keyboard dismissal. |
| Adjustable readout | Out **+0.0 dB** ⌄ | Drag or scroll to trim. Shift for fine edits. Click or Return opens the tray. Home or double-click resets trim only. No tray from a completed drag. |
| Independent action | Δ | Existing icon feedback, accessible name and persistent active state for toggles. Preserve hold semantics elsewhere. |

Direct edits with no panel have no arrow. Passive text has no hover surface, cursor change or extra stop. Only genuine disclosure controls get a down chevron, including panels that open upwards. Use a stable setting title, the full current value, role and expanded or checked state for assistive technology. Keep disabled reasons in help. A preset-like choice must not change on incidental scroll or reselection.

- Use the existing footer text size, regular secondary label and medium primary value on a common baseline. Keep numbers tabular. Use the existing 28 px target, 6 px visible label gap, 8 px value-to-chevron gap and 12 px normal inter-item gap. Count padding once. Keep the chevron adjacent to the displayed value inside a stable target.
- Rest transparent, hover one subtle rounded surface, open one accent tint, disabled dimmed consistently, keyboard one outline. Preserve Graphite, independent accent and readout colours, global bypass and the existing helper.
- Horizontal choices use integrated labels. Vertical settings such as Dither and Oversampling keep aligned columns. Preserve the contextual short label of an attached graph range or drawer choice when the owner already identifies it. Keep EQ1 bands, per-layer menus and knob-attached actions in place.
- Use the same text metrics and states for VU calibration, Loudness Target, Analyzer options, Comp1 processing options and the time-effect gate drawers. Preserve editable Custom Target and the difference between menu selection and numeric entry. Do not give an entire graph or drawer a footer layout.

## 3. Implementation

- `TextChip` measures and paints the label inside its button. `FooterSelector` fills the target with a single `ChoiceChip`. `FooterReadout` uses the same typography and arrow. Keep the visible value separate from the host name and expose open state through the accessibility handler.
- `PluginFooter` sizes the anchors and measures both groups together. Sidechain availability belongs to the choice configuration. The external choice keeps its space when the bus disappears. `alignLabelsWith` aligns values in stacked settings panels.
- At small logical widths Comp1 first tightens spacing. If the shortest Quality summary still crowds Key, the editor uses Dual and Zero. The full names stay in menus and accessibility. The width sweep covered 680 through 960 px with a minimum 4 px separation. At 760 px the full choices fit.
- `FooterPopoverFrame` anchors EQ1 Analyzer and Comp1 Quality. Limiter1 uses the shared selector for VU reference. Loudness Target retains separate Custom entry. The starter template inherits the shared footer.
- `gallery/NativeEditors.cpp` keeps each processor in its product session. The comparison crops the editor to its footer and help strip. Each tray opens on its row’s overlay layer. Focus traversal skips clipped controls. Escape clears tray help and navigation closes open panels. A missing checkout is identified in the Gallery.

## 4. Reproducing the checks

Run the native Gallery with `--verify-editors <folder> --page footer`. This checks all seven rows in a complete build, including isolation, undo in both directions, navigating with a tray open, help, mono recall, scale and view changes. Use the individual product pages for signal-dependent checks.

## 5. Acceptance and evidence

| Editor | Full default / minimum | Compact default / minimum | Stress case |
| --- | --- | --- | --- |
| Comp1 | 1100×700 / 1060×680 | 760×584 / 680×560 | External, Clean, Dual Mono, Zero Latency and maximum HQ, both signed trims. At minimum, only 652 px remain before footer insets. |
| Gate1 | 960×640 / 960×600 | — | Duck, missing bus, Lookahead Off, 0 and 10 ms. |
| Delay1 | 1200×760 / 960×600 | — | Ping-Pong, Start Right, Time Change Auto, mono and both Dual sides. |
| Reverb1 | 1200×760 / 960×600 | — | Internal, External, missing bus, mono input and stereo return. |
| EQ1 | 1200×760 / 960×600 | — | Longest analyzer combination, off, sidechain, scale extremes, panel open while resizing. |
| Limiter1 | 1100×700 / 960×640 | 960×520 fixed | Transparent, Sample Peak · No OS · 24 bit, Unity and Delta, speed Off, VU and Loudness. |
| Noise1 | 1200×760 / 960×600 | — | Subtraction, disabled Denoise, Learn, Awaiting prepare, Using Monitor plus live latency. |

Use the logical editor size when checking fit. A screenshot scaled to a narrow Gallery viewport does not establish the minimum size.

The native checks cover the production editor builds, menus, input and output trays and mono routing. Check the standalone component studies separately in a build without product checkouts. DAW automation, host keyboard interception, bus negotiation and screen-reader announcements need separate host or device testing.
