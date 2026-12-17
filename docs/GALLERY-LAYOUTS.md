# Playable Gallery layout audit

Compared the six plugin editors with the assembled previews in `gallery/Pages.cpp` and `gallery/EditorPreview.h`. The comparison covers the main controls, visualizers and meters. An isolated study alone does not count as coverage in the editor.

| Plugin and production reference | Present in the playable preview | Remaining differences |
| --- | --- | --- |
| Reverb1 · plugin/Body.cpp | Nine controls on the curved ControlStrip, Decay wheel, Size satellite, continuous Space dots, Shimmer Pitch and Duck rings, Duck & Gate card with key source and synced Hold, four views, shared input and wet spectra, stereo tank, 0–150% wet width and measured stereo output | Silent generated hits and an offbeat sidechain at a fixed 120 BPM. The room drawing follows the nearest space while the DSP blends between spaces. The preview processes 48 kHz samples in 30 Hz batches and simplifies parameter smoothing and Infinite input limiting. |
| Delay1 · plugin/Body.cpp | Trail, Field, Tone, floating bell slab, Time, Feedback and Mix heroes, Duck & Gate slide-out with key source, Tone, Drive, Wow, Diffuse, stereo wet gate and ducker, tap pan, Width, stereo Out and Advanced (Motion, Pitch and Tone) | The compact toolbar retains Gate, threshold and timing. Sidechain uses a generated offbeat signal at 120 BPM. Pitch and glide use simulated repeat envelopes. The 30 Hz delay envelopes drive generated stereo tones for the 48 kHz output stage. |
| Gate1 · plugin/Body.cpp | LevelGraph, timing inset, draggable lines, floating Character, Threshold and Depth row, hysteresis ring, linked stereo gating, GR and stereo Out meters and Advanced (Timing, Key filter and Detection) | Timing edits also work in the inset. Listen displays filtered detector peaks without playing audio. The two generated channels have different levels and phases. Lookahead aligns Key Listen and dry bypass with the processed signal. |
| EQ1 · plugin/PluginEditor.cpp | EqDisplay, band panel, dynamic range controls, range selector and stereo Output Meter toggle in the Output popover | The meter uses three generated analyzer tones through the output stage. Auto Gain estimates compensation from their power. |
| Comp1 · plugin/PluginEditor.h | Quick threshold fader and detector EQ, Detail and Advanced rows, gate threshold and range ring, gate timing, compressor range, detector source and filters, saturation order and drive, stereo placement and link, compact slab and paired meters | Quick is a Gallery prototype. Advanced groups four production sections in one row. External uses a generated kick. Advanced and Detection EQ share both slopes. Hold headphones to route the simulated detector to the output meters without automatic makeup. Colour follows the native character mapping with reduction fixed per 5 ms block. The silent stereo carrier uses the shared saturation shape and output stage. Envelope linking is approximate and the oversampled plugin engine is not running. |
| Limiter1 · plugin/Body.h | Peak history, full and compact LimiterStrip, standing and horizontal metering with shared Target, Match, Pause and Restart | Match uses the loudest short-term reading from the generated loop. A host session may have a different loudness history. |

## Window sizes at 100%

The Gallery uses the default logical sizes in each plugin processor. A narrower card scales the whole window to fit. The footer UI scale still zooms inside the card. The studies adapt their existing content to the available space, so internal layouts can differ from the shipped editors.

| Editor | Expanded | Compact |
| --- | --- | --- |
| EQ1, Reverb1, Gate1, Delay1 | 1200 × 760 | — |
| Comp1 | 1400 × 860 | 960 × 520 |
| Limiter1 | 1060 × 660 | 960 × 520 |

## Checks for future changes

Compare the assembled editor first, then its isolated studies. Exercise the narrow layout, footer scale and full/compact switch where available. Check that edits survive a view change and reach the same controls in the studies. Review rest, hover and disabled renders with independent surface, accent and readout colours. Generated traces and peak values can vary between captures.
