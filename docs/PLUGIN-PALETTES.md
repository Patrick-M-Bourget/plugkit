# Plugin colour studies

These are Gallery proposals for review. Production editors, DAW state and presets keep their current colours. A fresh Gallery window starts in Graphite. Surface fill colours the controls and supporting surfaces, leaving the main canvas dark.

| Plugin | Surface | Accent | Icons and values | What to listen for and watch |
| --- | --- | --- | --- | --- |
| EQ1 | Active node over a neutral panel | Ivory controls | Ivory | Step between bands. The wash and crest should identify the selected node even with a custom accent. |
| Comp1 | Warm charcoal | Amber | Ivory | Set Threshold and Ratio. Look for the reduction ring without losing the numbers. |
| Gate1 | Warm charcoal | Green | Ivory | Compare the paired dynamics layouts. Check open and closed states with the gate chattering. |
| Delay1 | Navy | Mint | Mint | Set a synced repeat. Mint ties the main time value to the echo controls. Check the value against the satellite. |
| Reverb1 | Plum | Lilac | Ivory | Set Decay and adjust the tail. Keep the duration clear of the coloured curve. |
| Limiter1 | Graphite | Ice | Ivory | Push Gain into reduction. Cool controls leave red and amber available for warnings. |
| Noise1 | Forest | Mint | Ivory | Learn a profile and compare Listen Removed. Check that the profile trace and status remain distinguishable. |

## Try and compare

1. In **Surface fill**, choose **Plugin palette**. Each product opens with the proposed colours. The three menus show the actual choices. Shared component pages keep the shared palette.
2. Change **Surface fill**, **Accent** or **Knob icons & values** on one product. Visit another product and return. Your edits stay with the first one until you close the window. Choose **Follow accent** for linked ink or an explicit ink colour for independent values.
3. Choose **Reset this plugin** under Surface fill to discard that product's experiment. **Shared palette** returns to your common choices for a neutral comparison. Re-enter Plugin palette to recover in-window experiments.
4. Check Fit and 100% sizes. Compare resting, hovered and disabled controls, open a menu and try bypass. Confirm peaks, clipping, power and the selected EQ band can still be identified without relying on colour alone.

## Decision before rollout

Compare the two dynamics plugins side by side, then the time effects. Try Ivory on Delay1 if the mint time value draws too much attention. Try Graphite under Noise1 to see how much the green surface contributes. Record the preferred three names per product. After review, promote only the approved combinations to shared PlugKit defaults, verify the live editors against the installed formats and refresh production screenshots in the manuals.

The preview choices live in `gallery/ProductPalette.h`. Launch with `--plugin-palettes --page reverb1` to start directly in the study. The additional accent and ink choices are Lilac (#C6ADF5) and Ice (#94CBFA).
