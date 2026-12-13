# Meters

The Output Meter with its Clip Lights, the Gain Reduction meter and the Loudness Meter. They're shared so levels read the same in every plugin, and they sit at the right edge of the display, `layout::meterWidth` (40 px) apart, each with its label under it (`MeterLabel`: uppercase, the label style in `text-3`).

**Output Meter** (`OutputMeter`). One 6 px bar per channel (L, R), 3 px apart, on `meter-track`, from −60 dBFS at the bottom to +6 dBFS at the top. Each bar fills from the bottom with RMS, and from RMS up to the peak at 45 %, in a gradient fixed to the scale: `meter-1` at the bottom, `meter-2` at −16 dBFS, `meter-3` at −6 dBFS and `meter-clip` from 0 dBFS. A 1 px `text-1` tick holds the highest peak for 1 s, then falls. The peak rises at once and falls at 20 dB/s. Above the bars sit the **Clip Lights**, `meter-clip-off` unlit and `meter-clip` lit by a peak above 0 dBFS; a click on either, or Space or Return, puts out both. Left of the bars, a tick every 6 dB, the 0 dBFS one in `text-3` and the rest in `line-3`.

**Gain Reduction meter** (`GainReductionMeter`, from comp1). One bar hanging from the top, in a gradient from `dyn-range` to `dyn-range-inner`, on a scale of 0 to 24 dB unless the plugin sets another (a gate's runs deeper), labelled at even steps. It rises at once and falls at 20 dB/s. comp1 shows one per stage (its Gate, compressor and Limiter); gate1 one for its Gate.

**Loudness Meter** (`LoudnessMeter`, for limiter1). One bar of Short-term loudness, with Momentary drawn over it, and the Target as a tick across the rail. Its tooltip gives the whole reading (Momentary, Short-term, Integrated, Loudness Range and true peak), and a click, Space or Return restarts it.

**Number above.** The Loudness Meter shows its reading as a number above its bar instead of a scale ("−14.2", "−inf" for silence), in fs-1 `text-2` with no unit (`MeterNumber.h`). The Gain Reduction meter and the Output Meter show theirs the same way when the plugin asks (`showNumberAbove`), as a limiter's do; otherwise they keep their scale.

**The consumer supplies** levels from its level taps (`OutputLevelSource`, `LevelHistorySource`, `LoudnessSource`) and the clip state. Ballistics come from plugkit-ui's meter code.
