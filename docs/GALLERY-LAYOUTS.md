# Playable Gallery layout audit

Compared the six plugin editors with the assembled previews in `gallery/Pages.cpp` and `gallery/EditorPreview.h`. The comparison covers the main controls, visualizers and meters. An isolated study alone does not count as coverage in the editor.

| Plugin and production reference | Present in the playable preview | Remaining differences |
| --- | --- | --- |
| Reverb1 · plugin/Body.cpp | Nine controls on the curved ControlStrip, Decay wheel, Size satellite, continuous Space dots, Shimmer Pitch and Duck rings, Duck & Gate card, four display views and output meter | Generated hits at 120 BPM and estimated levels. The room drawing follows the nearest space. Host sidechain routing and synced gate hold remain outside the preview. |
| Delay1 · plugin/Body.cpp | Trail, Field, Tone, floating bell slab, Time, Feedback and Mix heroes, Duck & Gate slide-out, Tone, Drive, Wow, Diffuse, Out and Advanced (Motion, Pitch and Tone) | The compact toolbar retains Gate, threshold and timing. Host key selection is unavailable. Pitch and glide use simulated repeat envelopes. The meter mirrors a single simulated peak across both channels. |
| Gate1 · plugin/Body.cpp | LevelGraph, timing inset, draggable lines, floating Character, Threshold and Depth row, hysteresis ring, paired GR and Out meters and Advanced (Timing, Key filter and Detection) | Timing edits also work in the inset. Listen displays filtered detector peaks without playing audio. Both output channels show the same generated source. |
| EQ1 · plugin/PluginEditor.cpp | EqDisplay, band panel, dynamic range controls and range selector | The production right-hand output meter is absent. Preserve band changes and panel alignment when allocating its space. |
| Comp1 · plugin/PluginEditor.h | Quick threshold fader and detector EQ, full control row, compact slab and meters | Quick is a Gallery prototype. The production Gate, Compressor Detail, Gate Detail and Detection sections do not have an exact one-to-one layout here. Keep Quick while comparing the expanded views. |
| Limiter1 · plugin/Body.h | Peak history, full and compact LimiterStrip, standing and horizontal metering, loudness panel | No comparable missing main control group found. Generated signals cannot establish host or audio parity. |

## Checks for future changes

Compare the assembled editor first, then its isolated studies. Exercise the narrow layout, footer scale and full/compact switch where available. Check that edits survive a view change and reach the same controls in the studies. Review rest, hover and disabled renders with independent surface, accent and readout colours. Generated traces and peak values can vary between captures.
