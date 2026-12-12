# Handles

The discs you drag on a display or one of its insets to set the values it draws: comp1's Threshold and Ratio on its Transfer Curve inset, and Attack and Release on its Timing Response inset.

**When to use.** A value that is easiest to set where it is drawn, on a curve or a graph. Pair each handle with a knob or another control that sets the same value, because a handle is no stop for Tab or a screen reader: the control beside it is.

**Anatomy.**
- **Disc:** `curve-main`, at the radius its display gives it, in a 1.5 px `handle-ring` ring.
- **Selected:** while focused or dragged, the ring turns white.
- **Hover:** the pointer over it lights the disc as hover lights a control.
- **Off:** the whole handle dims while what it sets is off.
- **Readout card:** while dragged, a card with the value's title and value sits 8 px from the handle: above it, or below where above would leave the display's top, kept across inside its width; or beside it, to its right, or to its left where the right would leave the display, kept inside its height. It never covers the handle.

**Behaviour.**
- **Hit area:** a press counts only within the handle's hit radius of its centre, so a press beside it reaches what lies under it.
- **Drag:** the display that owns the handle turns the drag into its value. Alt pressed or let go over the handle tells the display, which can show what Alt does there.
- **Keys and screen readers:** none on the handle itself; its display or paired control takes them.

**The consumer supplies** the handle's name, its hit radius, its cursor, where it sits, and how it draws now (radius, selected, hovered and dimmed).
