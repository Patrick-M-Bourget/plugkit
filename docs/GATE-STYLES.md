# Gate response styles

Set `GateSettings::style` and reserve at least `maxStyleHoldMs` in the third argument of `GateStage::prepare` when offering all styles. The sliding maximum is capped at prepared capacity. Default Classic, Duck and automatic gates preserve the existing one-pole response and caller-supplied peak memory. Other styles use the greater of that memory and the floor below. This is detector history and adds no audio delay.

| Style | Minimum memory | Full opening, fraction of dB reduction remaining |
|---|---:|---|
| Classic | caller | one pole |
| Clean | 18 ms | r²(3 − 2r) |
| Drums | caller | r³ |
| Vocal | 35 ms | r² |
| Guitar | caller | r² |
| Bass | 25 ms | one pole |

For finite openings, r starts at 1 and decreases by one sample divided by current Attack until zero. Multiply the current cut by the ratio of consecutive residuals. A retrigger therefore starts from the reduction actually applied. Changes of style restart progress from that same gain. Repeating the same settings leaves progress alone. A nonzero expansion target retains the normal pole. Release, Hold, Threshold, Knee, gain linking, Lookahead and transfer remain shared. Longer memory can pass extra bleed in short gaps. At very short Attack any envelope can cause audible clicks.

Use `1 - openingResidual (style, 1 - t)` for `EnvelopeInset::riseAt` on finite styles and repaint when the selection changes. It depicts a fully opening dB step. The live gain trace remains the authority for partial openings.

Run `build/tests/plugkit_dsp_tests "*Gate*,Drums*"` and `build/tests/plugkit_plugin_tests "*envelope*"` after building the targets. Tests cover stereo linking and external keys, curve midpoints, memory, Duck/automatic equivalence, mid-hit changes, allocation and inset rendering. The gate1 repository has the paired VST3 measurements under `tools/gate-lab`.
