# Buttons

The family's small controls: icon buttons, text buttons, toggle chips, the power button, choice chips, pill buttons and segmented switches.

- **Icon button.** Prefer a 24 px target and a 14–16 px glyph. Provide an accessible name and a short helper line. The shared `IconSurface` paints a rounded 6 px surface and eases hover over `dur-1` (120 ms). Pressing insets the surface without moving the icon or changing the hit area. Keyboard focus uses the shared outline. Disabled controls ignore hover.
- **Action or disclosure.** Undo, Redo and drawer chevrons reveal their surface on hover. Keep an arrow attached to its selector inside the selector surface.
- **Icon toggle.** Keep a faint fill and edge visible at rest. Use a tinted surface with an accent glyph when active. Preserve the specific colour for a band, audition or Freeze when supplied. A held audition lights only during the press.
- **Text button.** Use the 28 px target for text actions. [Footer selectors](../Footer/README.md) keep the setting name, value and down arrow inside a single transparent button.
- **Toggle chip.** 20–24 px tall, `r-1`, `label` or 11 px at 600. Off: a `fill-1` fill and `text-2`. On: `curve-main` text on a 14 % `curve-main` fill. Uses `aria-pressed`. Examples: comp1's Comp Follow, Saturation, Limiter.
- **Power button.** Use the toggle treatment for local power. The red `state-off` icon on `state-off-bg` belongs only to global bypass.
- **Choice chip.** A plain text button that shows a choice parameter's choice, with the 8 px dropdown chevron after it. A click, Space or Return opens a menu of the choices offered, the one shown ticked; a pick is one undo step. Up and down step to the previous or next choice offered, a held key with its repeats one undo step. It is as wide as its widest choice needs, so it keeps one width whichever it shows. A screen reader reads it by the parameter's name, with the choice as its value. Example: comp1's Style chip and its Processing Mode popover's Oversampling. In the footer, a selector takes the footer selector's look (see the Footer component).
- **Pill button.** Keep labelled switches for settings such as True Peak and DC Filter inside Quality. Use the shared icon button for Freeze.
- **Segmented switch.** Use adjacent choices when it helps to see every view at once, as in Level and Detector. The selected segment and focus ring are independent. Use a footer selector for Gate Mode and Delay Time Change.

Other filled controls use `brightness(1.18)` on hover and 1.3 when pressed. Focus shows the 2 px `focus` ring.
## Listening controls

Use `detector::configureAudition` for Key Listen. A primary press or focused Space starts listening. Release stops it. Escape cancels a Space hold and key repeat cannot restart it. Connect processor-driven changes through `showAudition` so linked studies show the same state.

For a toggle like Delta, explain both how to stop and whether the setting survives closing the window. For Freeze, use `TimeEffectView::configureFreeze` for tap and hold. Use `staple::setLiveHelp` to keep the helper and accessible description in sync while focus stays put. Compare all three gestures in Gallery → Icons.
