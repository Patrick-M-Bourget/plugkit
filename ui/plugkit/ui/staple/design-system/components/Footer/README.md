# Footer

The bottom bar shared by every plugin, holding the global settings.

Use one radial highlight across the 44 px footer slot and the helper strip. Fade the highlight to transparent at every edge. Keep the controls and help text crisp over the window. Set the hint under the first setting with a shallow shadow that fades out at both ends. Align the collapse chevron with UI Scale. The icon targets remain 28 px square.
- **Left** starts with In. Place product selectors and readouts between In and Out.
- **Right** holds Out, the optional view switch and UI Scale. Input Gain, Output Gain and Mix share the 56 px refined knob. Gain controls have a pan ring. The Output tray also includes Pan Mode, Phase Invert and Auto Gain. Limiter1 uses the compensation slot for Unity (=), a listening control. Delta (Δ) stays in its footer.
- **View icon.** A session with a Compact view automatically gets one `ViewSwitch` button between Output and UI Scale. Show the small window to enter Compact and the large window to return to Full. The tooltip and accessible title describe the destination. Session restore and the View menu keep the icon in sync.
- **Far right.** Reserve the diagonal arrows for UI Scale.

## Selectors

Use one transparent, 28 px tall target and one keyboard stop per setting. The regular secondary label and medium primary value share a baseline. Leave 6 px between them and 8 px before the down chevron. Highlight the whole setting on hover. Keep the arrow pointing down while open and indicate selection with tint. Use tabular figures.

Use `FooterSelector` for a single choice. Its chip owns the label, accessible name, value and menu. Use `setInlineLabel` on a readout that opens a panel. Reserve width for all available values. Direct edits like Gain Scale have no arrow. Leave passive latency text out of keyboard navigation.

## Readouts

A **footer readout** shows a current value and opens a panel of related settings. Keep the full value accessible. When width is limited, use explicit short forms that still identify the active choice. For example, Comp1 can show HQ and its oversampling factor.

The **In** and **Out** readouts show manual trim in dB to one decimal place. Report Auto Gain separately through contextual help and accessibility descriptions. Double-click or Home resets the selected trim.

Use `FooterPopoverFrame::attachTo` for a readout that opens a panel. Its chevron stays down when closed and open. Leave the chevron off values with no panel. Reserve `OutputReadout::preferredWidth()` so the neighbouring controls stay still during gain changes.

A click on a readout opens its popover (the Output readout's is the **Output popover**) above it, `space-popover-above` away, its right edge on the readout's. A second click, Escape or a click outside closes it. The popover's frame is shared (`FooterPopoverFrame`); the Output popover is shared whole (`OutputPopover`), the others' contents are each plugin's own. Pan Mode and the other toggles use the [shared icon surface](../Buttons/README.md) for both symbols and text.
