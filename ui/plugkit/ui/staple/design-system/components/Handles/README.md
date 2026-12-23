# Handles

The marks you drag on a display or one of its insets to set the values it draws. There are three types, each for one role, so the same job looks and behaves the same in every plugin of the suite (`staple::handles`, `HandlePainting.h`).

| Type | Role | Example | Drawn by |
| --- | --- | --- | --- |
| **Point handle** | One of several points on a display, each with its own colour | eq1's Band handles | `pointStyle`, `paintPoint`, `paintSoloCue` |
| **Range handle** | Drags a range up or down from a point | eq1's Dynamic Range Handle, the Depth Line's handle (gate1's Depth) | `paintRangeHandle`, `rangeHandleArea` |
| **Control handle** | One setting drawn on a graph | comp1's Threshold and Ratio on its Transfer Curve inset, Attack and Release on its Timing Response inset | `paint`, `paintReadout` |

**When to use.** A value that is easiest to set where it is drawn, on a curve or a graph. Pair each handle with a knob or another control that sets the same value, so there is another way to make the edit. Time-effect handles themselves support Tab and screen readers. Both Width arrows share one keyboard stop.

**Show graph values on hover, drag or keyboard focus.** At rest a graph shows its lines and handles alone. A value pill, a caption or a readout card appears while the pointer is on its line or handle, while it is dragged, or while it has keyboard focus, and goes when the pointer leaves (Pat, 2026-12-13, one rule for the suite). The Threshold Line's pill and the Depth Line's caption follow it (`ThresholdLine.h`); a plugin's own inset (gate1's Timing inset) does the same.

## Point handle

**Anatomy.**
- **Dot:** 16 px (`handle.diameter`) in the point's colour from the suite's palette (`band-01` to `band-24`, `tokens::band`), with a soft shadow, a centred white sheen gone at 70 % of its radius, and a 1 px `handle-ring` ring.
- **Hover:** grows x1.15 (`handle.hoverScale`) through the hover fade.
- **Selected:** 22 px (`handle.selectedDiameter`) with a 2 px white ring and a 40 % glow of its colour; x1.15 while dragged.
- **Bypassed:** in its bypassed colour (`tokens::bandBypassed`) at 85 % with no glow, a selected one's ring at 60 % white. Every point handle looks so under Global Bypass, through its fade.
- **Solo cue:** while Soloed, a 2 px ring 5 px outside it and a "Solo" pill above.

**Behaviour.** A press counts within 9 px of its centre (`handle.hitRadius`). The display that owns it turns the drag into its values and shows the readout card.

## Range handle

**Anatomy.** Two 10 x 7 px triangles, ▲ above ▼, 3 px apart (`dynamicRangeHandle`), in the colour of the point it belongs to. It sits at the range's end, or 26 px below its point while the range is 0, kept 14 px inside the display's edges. It rests at 55 % until hovered, and shows at full on the selected point.

**Behaviour.** A press counts in its 18 x 26 px area (`rangeHandleArea`). Dragging sets the range so its end follows the pointer; a double-click sets it to 0; each is one undo step.

## Control handle

**Anatomy.** The point handle's recipe, in `curve-main` (one look for every handle in the suite):
- **Disc:** `curve-main`, at the radius its display gives it, on a soft shadow, with a centred white sheen and a 1 px `handle-ring` ring.
- **Selected:** while focused or dragged, x1.375 with a 2 px white ring and a soft `curve-main` glow.
- **Hover:** the pointer over it grows it x1.15.
- **Off:** while what it sets is off it turns `curve-main-off` (curve-main's bypassed look), with no glow.
- **Room:** a component that draws one keeps `paintedReach` of its centre clear, for the glow and shadow.

**Behaviour.**
- **Hit area:** a press counts only within the handle's hit radius of its centre, so a press beside it reaches what lies under it.
- **Drag:** the display that owns the handle turns the drag into its value. Alt pressed or let go over the handle tells the display, which can show what Alt does there.
- **Keys and screen readers:** none on the handle itself; its display or paired control takes them.

**The consumer supplies** the handle's name, its hit radius, its cursor, where it sits, and how it draws now (radius, selected, hovered and dimmed).

## Range bar

A Frequency range set on a display (plugkit-ui's `RangeBar`, eq1's Detection Range bar), drawn with the handles though it is a control of its own.

**Anatomy.** A `line-3` line across the display, the range as a 3 px segment in its colour between two 12 x 20 px pill handles (`rangeBar`, `pill-top` to `pill-bottom`), their Frequencies 26 px above them in fs-1 `text-3`, and a faint column of its colour (16 %) rising 190 px from it.

**Behaviour.** Dragging a pill sets the low or high limit; dragging the segment moves both by the same Frequency ratio; left and right on a focused pill nudge it 1/6 octave. Each drag, press or held key is one undo step. Each pill is a slider for the keyboard and screen readers, and the segment reads as its two limits ("120 Hz – 4.50 kHz").

## Readout card

Use the shared readout painter for a title above a value. Pass the owning component to `paintReadout` so the surface, accent and ink match the surrounding controls. Its default anchor sits 8 px above the handle and flips below it near the top edge. For a side placement use `readoutBeside`. The EQ display keeps its own diagonal anchor. Keep one value card visible per interaction and leave the handle accessible.

## EQ display layers

The Band curves, Band handles, Dynamic Range Handles and ghost Bell that eq1's EQ display draws are plugkit-ui's `eq/` painters (`CurvesLayer.h`, `HandlesLayer.h`, `GhostLayer.h`), over a Band set of any size. A Band takes its colour from the suite's palette by slot (`band-01` onward), and its bypassed colour when Bypassed. Curves: others 1 px at 50 % over a 10 % fill (1.5 px, 95 % and 26 % on hover); the selected Band 1.5 px, full, with a 30 % fill and a glow (`bandCurve` tokens). The sum is the main curve. The ghost Bell is a white stroke fading out either side (`ghostBell` tokens).
