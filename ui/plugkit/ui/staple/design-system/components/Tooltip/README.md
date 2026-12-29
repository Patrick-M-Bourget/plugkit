# Value readouts

Hover or drag a knob to see its name and current value. Moving onto an editable outer ring changes the same card to the ring’s name and value. A meter ring only reports activity. A wheel can also show its value directly on the face. Explanations belong in the help strip below the footer.

Use the knob’s own `KnobTooltip` on the editor overlay. Keep the path from the control to the readout clear so the pointer can reach the value. The card covers the label or sits beneath the face. It can move above the control to stay visible or to clear a popover.

Double-click the readout or press F2 on the focused control to type. Return confirms a valid value. Escape cancels. An invalid value keeps the field open and shows a correction. A double-click on the knob itself resets it.

Refined knobs and graph handles share `drawReadoutCardBackground`. The owner supplies the surface colour and a fine accent edge. A specific signal state can supply its own accent. The value uses the selected ink colour. The shared card uses a 6 px corner radius. The knob keeps a minimum width of 86 px and a compact two-line layout. Graphs choose their own anchor to keep the handle clear.

The Gallery’s Tooltips page uses the live knob and help strip. A second preview card would hide edits and stay behind when the pointer moved.
