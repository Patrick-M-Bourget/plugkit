# Playable Gallery layout audit

Compared the six plugin editors with the assembled previews in `gallery/Pages.cpp` and `gallery/EditorPreview.h`. The comparison covers the main controls, visualizers and meters. An isolated study alone does not count as coverage in the editor.

| Plugin and production reference | Present in the playable preview | Remaining differences |
| --- | --- | --- |
| Reverb1 · plugin/Body.cpp | Nine controls on the curved ControlStrip, Decay wheel, Size satellite, continuous Space dots, Shimmer Pitch and Duck rings, Duck & Gate card with key source and synced Hold, four display views and output meter | Generated hits at 120 BPM and estimated levels. The room drawing follows the nearest space. Sidechain uses a generated offbeat signal. Hold follows a fixed tempo. |
| Delay1 · plugin/Body.cpp | Trail, Field, Tone, floating bell slab, Time, Feedback and Mix heroes, Duck & Gate slide-out with key source, Tone, Drive, Wow, Diffuse, Out and Advanced (Motion, Pitch and Tone) | The compact toolbar retains Gate, threshold and timing. Sidechain uses a generated offbeat signal at 120 BPM. Pitch and glide use simulated repeat envelopes. The meter mirrors a single simulated peak across both channels. |
| Gate1 · plugin/Body.cpp | LevelGraph, timing inset, draggable lines, floating Character, Threshold and Depth row, hysteresis ring, paired GR and Out meters and Advanced (Timing, Key filter and Detection) | Timing edits also work in the inset. Listen displays filtered detector peaks without playing audio. Both output channels show the same generated source. |
| EQ1 · plugin/PluginEditor.cpp | EqDisplay, band panel, dynamic range controls, range selector and stereo Output Meter toggle in the Output popover | The meter uses three generated analyzer tones through the output stage. Auto Gain estimates compensation from their power. |
| Comp1 · plugin/PluginEditor.h | Quick threshold fader and detector EQ, Detail and Advanced rows, gate threshold and range ring, gate timing, compressor range, detector source and filters, compact slab and paired meters | Quick is a Gallery prototype. Advanced groups four production sections in one row. External uses a generated kick. Detector slopes have dedicated controls in the Detection EQ study. Colour and saturation are UI only. Detail and Compact mirror the same simulated peak across both output channels. |
| Limiter1 · plugin/Body.h | Peak history, full and compact LimiterStrip, standing and horizontal metering, loudness panel | No comparable missing main control group found. Generated signals cannot establish host or audio parity. |

## Checks for future changes

Compare the assembled editor first, then its isolated studies. Exercise the narrow layout, footer scale and full/compact switch where available. Check that edits survive a view change and reach the same controls in the studies. Review rest, hover and disabled renders with independent surface, accent and readout colours. Generated traces and peak values can vary between captures.
