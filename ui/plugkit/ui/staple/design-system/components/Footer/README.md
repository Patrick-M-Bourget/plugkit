# Footer

The bottom bar shared by every plugin, holding the global settings.

Use one radial highlight across the 44 px footer slot and the helper strip. Fade the highlight to transparent at every edge. Keep the controls and help text crisp over the window. Set the hint under the first setting with a shallow shadow that fades out at both ends. Align the collapse chevron with UI Scale. The icon targets remain 28 px square.
- **Left** starts with In. Place product selectors and readouts between In and Out.
- **Right** holds Out, the optional view switch and UI Scale. Input Gain, Output Gain and Mix share the 56 px refined knob. Gain controls have a pan ring. The Output tray also includes Pan Mode, Phase Invert and Auto Gain. Comp1 can show extra controls for older sessions.
- **View icon.** A session with a Compact view automatically gets one `ViewSwitch` button between Output and UI Scale. Show the small window to enter Compact and the large window to return to Full. The tooltip and accessible title describe the destination. Session restore and the View menu keep the icon in sync.
- **Far right.** Reserve the diagonal arrows for UI Scale.

## Selectors

Every footer selector has eq1's look, as its Analyzer selector, "Analyzer [Pre + Post]", shows. plugkit-ui's `FooterSelector` draws it, from a choice parameter and its label, with its sizes from `staple::tokens::footer`:
- **Label:** the setting's name in `text-2`, fs-3, as plain text. It is no stop for a screen reader: the box carries the setting's name.
- **Value:** 8 px after the label, the value in a filled box: `fill-1` with `r-2` corners, 28 px tall, its text in `text-1`, lit on hover. Numbers keep their width (tabular figures).
- **Chevron:** after the value. Selectors keep the chevron pointing down, including when the menu or popover opens above the control. Show an open panel through the highlight.

## Readouts

A **footer readout** (plugkit-ui's `FooterReadout`) shows a setting set once rather than ridden, as text: "SAT +6.0 dB". It is a plain text button in `text-1`, with `fill-1` behind it on hover. It is drawn in `text-4` while its setting is not applied, and on `fill-2` while its popover is open. Given less than its full width, it shows only its short label ("SAT"); it is never hidden, and a screen reader still reads its whole text.

The **In** and **Out** readouts show manual trim in dB to one decimal place. Report Auto Gain separately through contextual help and accessibility descriptions. Double-click or Home resets the selected trim.

Use `FooterPopoverFrame::attachTo` for a readout that opens a panel. Its chevron stays down when closed and open, matching Advanced. Leave the chevron off values with no panel. Reserve `OutputReadout::preferredWidth()` so the neighbouring controls stay still during gain changes.

A click on a readout opens its popover (the Output readout's is the **Output popover**) above it, `space-popover-above` away, its right edge on the readout's. A second click, Escape or a click outside closes it. The popover's frame is shared (`FooterPopoverFrame`); the Output popover is shared whole (`OutputPopover`), the others' contents are each plugin's own. Its toggles (`OutputToggle`) show an icon, or a letter (Auto Gain's "A"), on `fill-2` in `text-1` while on, else in `text-3`.
