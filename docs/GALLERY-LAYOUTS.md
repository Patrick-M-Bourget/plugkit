# Playable Gallery layout audit

The first card on the Comp1 and Delay1 pages runs the actual product when built with [the sibling checkouts](COMPONENTS.md#review-the-comp1-and-delay1-production-editors). The comparison below distinguishes those cards from the standalone studies. The Gallery supplies deterministic signals and a playhead. Host automation, real sidechain routing and device playback still need host testing.

| Plugin and production reference | Present in the playable preview | Remaining differences |
| --- | --- | --- |
| Reverb1 · plugin/Body.cpp | Nine controls on the curved ControlStrip, Decay wheel, Size satellite, continuous Space dots, Shimmer Pitch and Duck rings, Duck & Gate card with key source and synced Hold, four views, shared input and wet spectra, stereo tank, 0–150% wet width and measured stereo output | Silent generated hits and an offbeat sidechain at a fixed 120 BPM. The room drawing follows the nearest space while the DSP blends between spaces. The preview processes 48 kHz samples in 30 Hz batches and simplifies parameter smoothing and Infinite input limiting. |
| Delay1 · plugin/Body.cpp | Live editor with Trail, Field, Tone, Tap, Sync, Freeze, Taps, stereo routing, Duck & Gate, Advanced and the output meter | The visualizer study has an alternate toolbar and a simplified repeat envelope. The live card uses the native delay engine. |
| Gate1 · plugin/Body.cpp | LevelGraph, timing inset, draggable lines, shared Character, Threshold and Depth row, hysteresis ring linked to the closing guide, Source and Key selectors, linked stereo gating, 90 dB GR and stereo Out meters and Advanced (Timing, Key filter and Detection) | The preview generates stereo input and an offbeat mono external key. Key Listen displays the filtered detector signal. The Gallery stores timing in milliseconds and recreates the relative trims when Character moves. The Advanced row still has its own layout. |
| EQ1 · plugin/PluginEditor.cpp | EqDisplay, shared BandPanel with live Frequency, Gain and Q faces, dynamic range controls, range selector and stereo Output Meter toggle in the Output popover | The meter uses three generated analyzer tones through the output stage. Auto Gain estimates compensation from their power. |
| Comp1 · plugin/PluginEditor.cpp | Live editor with Level, Curve and Spectrum, compressor slide-out, Advanced, detection, saturation, stereo controls, metering and Compact | Quick and its alternate Detail view are Gallery prototypes. The live editor uses the native processor and style changes. |
| Limiter1 · plugin/Body.h | Peak history, full and compact LimiterStrip, standing and horizontal metering with shared Target, Match, Pause and Restart | Match uses the loudest short-term reading from the generated loop. A host session may have a different loudness history. |

## Checking a shared interaction

Compare the Gallery and production editor at the same logical size, palette, parameter values and mode. Use Graphite with Match fill for both colour choices first. Then change the surface, accent and knob ink separately in the Gallery. Verify the assembled editor and isolated study respond together.

- **Comp1** starts with Level. Open the Comp slide-out, change Ratio and Knee, and check that adjusting Threshold switches Follow off. Advanced should keep the main row visible. In Compact, check the detection meter and the Comp value or Manual state. Try a different Style and return to Full.
- **Delay1** starts in Tape and Single. Switch Sync to compare milliseconds and note values. Try each stereo mode and open Duck & Gate beside Mix. In Advanced, Mirror and In Loop should clear the Pitch caption. Check that Freeze follows changes in either the live editor or the study.
- **Gate1** opens on Drums with Internal key. Set Threshold to −40 dB and hysteresis to 6 dB. The dashed guide should read −46 dB on ring hover. Dragging either the ring or dashed guide should leave Threshold unchanged. Double-click the ring to reset it. Hover the depth handle and check that Depth alone lights. Switch Key to External and use Listen to compare the key with the main input.
- **EQ1** uses the selected band for all three faces. Switch bands, sweep Frequency and Q, then drag Dynamic Range. The Gain face should keep the static gain while the outer ring and response reflect dynamics. Check that each editable readout clears the dynamics icons and footer.

The Gallery starts with example bands, a generated signal and sample presets. A native session can open with different bands, metering options and audio. Use the native editor to check host automation, preset recall and real sidechain routing.

## Window sizes at 100%

The Gallery uses the default logical sizes in each plugin processor. A narrower card scales the whole window to fit. The footer UI scale still zooms inside the card. The studies adapt their existing content to the available space, so internal layouts can differ from the shipped editors.

| Editor | Expanded | Compact |
| --- | --- | --- |
| EQ1, Reverb1, Gate1, Delay1 | 1200 × 760 | — |
| Comp1 | 1400 × 860 | 960 × 520 |
| Limiter1 | 1060 × 660 | 960 × 520 |

## Checks for future changes

Compare the assembled editor first, then its isolated studies. Exercise the narrow layout, footer scale and full/compact switch where available. Check that edits survive a view change and reach the same controls in the studies. Review rest, hover and disabled renders with independent surface, accent and readout colours. Generated traces and peak values can vary between captures.
