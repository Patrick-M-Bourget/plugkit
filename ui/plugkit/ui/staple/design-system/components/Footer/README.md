# Footer

The bottom bar shared by every plugin, holding the global settings.

It is `layout::footerHeight` (44 px) tall, in every plugin: eq1, comp1, gate1, delay1, reverb1 and limiter1.
- **Far left: Global Bypass.** Every footer starts with plugkit-ui's `FooterBypass`: the power button, 28 px square, attached to the Global Bypass parameter, with the tooltip "Global Bypass (Cmd/Ctrl+B)". While Global Bypass is on, the button shows its Off look (`state-off` on `state-off-bg`) and "Bypassed" fades in 8 px to its right in `state-off`, over 180 ms.
- **Left: the selectors.** The plugin's selectors follow Global Bypass, 18 px after it, or after "Bypassed" while it shows, so they move over to make room for it.
- **Right: Advanced, then the readouts.** A plugin with advanced controls starts its right-hand side with plugkit-ui's `FooterAdvanced`: "Advanced" as a plain text button in `text-2` (`text-1` on hover), padded as a selector is, with eq1's 10 px chevron 8 px after it, pointing up while closed and down while open, and its text in `text-1` on `fill-2` while open. It opens and closes the advanced row above the control row, as editor state, not a parameter; a screen reader reads it as the toggle "Advanced controls". `footer::gap` after it come the plugin's readouts, among them the **Output readout**, which opens the Output popover, then the **UI Scale** menu. eq1 has the Gain Scale (100%) before its Output readout. Every plugin's Output popover is plugkit-ui's `OutputPopover`, eq1's: Output Gain with Pan Mode, Output Pan, then Phase Invert and Auto Gain; a plugin whose output has them adds its optional pieces (`OutputExtras`), a Ceiling knob beside Output Gain with the limiter's Gain Reduction in its ring, Dry and Wet sliders under Output Pan, and the Limiter's "L" after Auto Gain, as comp1 does.
- **Right, before the UI Scale menu: the Full | Compact switch.** A plugin with a Compact view (`Session::View`) puts plugkit-ui's `ViewSwitch` here: a segmented switch "Full | Compact", the shown view lit, which sets the session's view as the UI Scale menu's View section does and follows it (Pat, Dec 13: in the bottom bar, not the header).
- **Far right:** a plugin with a window-size switch of another kind (comp1's) puts it here: `Icon::expand` to grow the window or open the larger view, `Icon::collapse` to go back.

## Selectors

Every footer selector has eq1's look, as its Analyzer selector, "Analyzer [Pre + Post]", shows. plugkit-ui's `FooterSelector` draws it, from a choice parameter and its label, with its sizes from `staple::tokens::footer`:
- **Label:** the setting's name in `text-2`, fs-3, as plain text. It is no stop for a screen reader: the box carries the setting's name.
- **Value:** 8 px after the label, the value in a filled box: `fill-1` with `r-2` corners, 28 px tall, its text in `text-1`, lit on hover. Numbers keep their width (tabular figures).
- **Chevron:** after the value. A selector that opens a popover shows a chevron pointing up and opens the popover above it, `space-popover-above` away.

## Readouts

A **footer readout** (plugkit-ui's `FooterReadout`) shows a setting set once rather than ridden, as text: "SAT +6.0 dB". It is a plain text button in `text-1`, with `fill-1` behind it on hover. It is drawn in `text-4` while its setting is not applied, and on `fill-2` while its popover is open. Given less than its full width, it shows only its short label ("SAT"); it is never hidden, and a screen reader still reads its whole text.

The **Output readout** is one, shared by every plugin (`OutputReadout`). It shows Output Gain, plus Auto Gain's estimate while Auto Gain is on, as a signed level to one decimal (`+0.0 dB`), or `−inf dB` at Output Gain's silent bottom; it is not applied while Global Bypass is on. Its label is "OUT".

A click on a readout opens its popover (the Output readout's is the **Output popover**) above it, `space-popover-above` away, its right edge on the readout's. A second click, Escape or a click outside closes it. The popover's frame is shared (`FooterPopoverFrame`); the Output popover is shared whole (`OutputPopover`), the others' contents are each plugin's own. Its toggles (`OutputToggle`) show an icon, or a letter (Auto Gain's "A"), on `fill-2` in `text-1` while on, else in `text-3`.
