# Noise1

Use **Hum** for pitched buzz, **Denoise** for steady background noise and **Expand** for spill in pauses. Start with the stage that addresses the sound you hear. Each stage has its own power switch and starts off.

![Noise1 editor](images/noise1.png)

[Shared controls](shared.md) · [All manuals](README.md)

## Quick start

Choose the problem you hear. **Hum** and **Expand** work immediately in Live without a noise profile. If you also need Denoise, finish adjusting Hum first. Changing Hum later can invalidate the profile.

### Pitched buzz

Turn on **Hum**. Focus Frequency and press **5** for 50 Hz or **6** for 60 Hz. Wait for the host to apply any pending Hum changes, then compare with Hum off. If bass notes lose body, reduce Depth.

### Steady hiss

1. Choose **Monitor** under **Quality** in the footer. Wait for the host to apply it. Find three uninterrupted seconds of room tone without words, breaths, instruments, fades or loop boundaries.
2. Start playback and press **Learn** at the beginning of the noise alone. Let the full three seconds play. If speech enters the capture, press **Cancel** and try again.
3. Once the profile is ready, turn on **Denoise** and try Wiener with Amount at 35%. Play a phrase and click **Listen Removed**. If you recognise words or cymbals, reduce Sensitivity or Amount. Click **Stop Listening** to return to the mix.

### Noise in pauses

Turn on **Expand**. Start at 2:1 with 6 dB Range. Raise Threshold until the gaps quieten. If quiet syllables disappear, lower Threshold.

For any route, match the perceived level using Output. Compare with the header power button on a loud phrase and a quiet one.

In the Gallery, the example signal supplies noise alone during capture and restarts processing after changes to Quality or Hum. In a DAW, you supply the recording and the host controls when the pending setup takes effect.

## Signal flow

Input → Hum → Denoise → Expand → Mix with the time-aligned original → Output.

Learn measures the signal **after Hum**, before Denoise and Expand. Changing Hum can invalidate the measurement. Changing Expand or Output does not require learning again. Monitor and Studio ease spectral reduction on sudden attacks. When Denoise and Expand both reduce a fading sound, a little background may return as the engine preserves the note.

**Listen Removed** auditions the aligned original minus the processed signal, with Output trim. It ignores Mix. Hum filters change phase, so the difference can include musical sound even when a notch is narrow. The button changes to **Stop Listening**. Click it to restore normal output and reapply Mix. The meter label returns from REMOVED to OUT. Closing the editor, engaging bypass or loading a session ends audition.

## Controls

### Quality and analysis

| Quality | Processing | Added delay at 48 kHz |
| --- | --- | --- |
| Live | Hum and Expand. Learn and spectral denoising are unavailable. | 0 samples |
| Monitor | All stages, shorter analysis window | 1,024 samples / 21.3 ms |
| Studio | All stages, longer analysis window | 4,096 samples / 85.3 ms |

The footer displays the active latency. A pending selection applies when the host next prepares audio. If the change remains pending, stop playback and restart the host audio engine. Changing the window can require a new profile. A profile is a measurement of the background, separate from the effect settings.

The graph compares Input with the profile. During Learn the capture trace is provisional. Amber markers identify the running Hum bank. Confidence refers to Adaptive tracking. **IN** and **OUT** show peaks in dBFS. During audition, the second meter follows the removed signal.

- **Learn** replaces the stored measurement only after a successful capture. **Cancel** keeps the previous measurement. Bypassing or changing the hum configuration can cancel capture.
- **Clear** removes the saved profile. Undo is available. If you want to compare two recordings, use A/B or save a user preset first.

### Hum

**Static** holds fixed notches at the fundamental and its multiples. **Gated** engages individual notches according to detection. **Adaptive** tracks a drifting fundamental. Start with Static for a constant buzz. Use Adaptive when the peaks wander.

| Control | Range | Default | What to listen for |
| --- | --- | --- | --- |
| Frequency | 40–100 Hz | 60 Hz | Match the lowest hum frequency, even when a higher harmonic sounds louder. |
| Depth | 0–48 dB | 24 dB | Maximum cut per notch. Reduce it if bass notes sound hollow. |
| Harmonics | 1–32 | 8 | Includes the fundamental. Add notches only for audible higher buzz. |
| Q | 2–60 | 12 | Higher values narrow the notches and preserve nearby material. |
| Gate floor | −100 to −20 dB | −60 dB | Gated mode’s detection threshold. Raise it to engage fewer notches. |
| Hum hysteresis | 0–12 dB | 3 dB | Detection margin in Gated and Adaptive modes. Increase if detection flickers. |

[Advanced controls grouped by stage](images/noise1-advanced.png)

Open **Advanced** at the right of the panel. The lower row has two groups. **Hum** on the left contains Q, Gate floor and Hum hysteresis. **Expand** on the right contains Attack, Hold, Release and Hysteresis. Denoise uses only the main row. The six Hum bank settings apply at the next audio preparation and cannot be automated. Hum power and mode can change during playback. Switching Hum or Expand off dims and disables that section’s knobs, including its Advanced settings. Hum mode also follows Hum power. The power switches and Advanced remain accessible. Turning a section back on restores its current settings, including changes made by automation while it was off.

### Denoise

[Audition with Stop Listening and the REMOVED meter](images/noise1-removed.png)

[Learned profile](images/noise1-profile.png)

Denoise power stays available in every quality mode. The algorithm selector and three knobs become active once Denoise is on and a compatible profile is processing in Monitor or Studio. You can Learn with Denoise off. If a quality change is pending, the current processing continues and a new Learn must wait until the host applies the change.

**Wiener** and **Subtraction** use the same measured profile. Compare them on sustained vowels and quiet tails with the same settings. Choose the one that leaves less grain or warbling.

| Control | Range | Default | Use |
| --- | --- | --- | --- |
| Sensitivity | −12 to +12 dB | 0 dB | Raises or lowers the profile level used to identify noise. Reduce it if consonants disappear. |
| Amount | 0–100% | 50% | Blends the denoised sound with the input to this stage. |
| Floor | 0–30 dB | 12 dB | Sets the residual depth below the measured noise profile. Try a shallower floor if the background sounds unnatural. |

### Expand

Expand turns down sounds below Threshold. Open **Advanced** for the timing and Hysteresis controls in the lower **Expand** group. A moderate Range leaves a natural room sound between phrases.

| Control | Range | Default | Use |
| --- | --- | --- | --- |
| Ratio | 1:1–10:1 | 2:1 | Higher ratios attenuate quiet sounds faster. At 1:1 levels stay unchanged. |
| Threshold | −90 to −10 dB | −55 dB | Set below the quietest sound to preserve. |
| Range | 0–60 dB | 12 dB | Caps attenuation. Set 0 dB for no reduction. |
| Attack | 0.1–50 ms | 2 ms | Shorten if the first syllable is lost. |
| Hold | 0–250 ms | 40 ms | Keeps the expander open across short gaps. |
| Release | 10–1,000 ms | 180 ms | Lengthen if the room drops away abruptly. |
| Hysteresis | 0–12 dB | 3 dB | Separates opening and closing thresholds to reduce chatter. |

### Mix and Output

Drag **In** at the far left of the footer to trim the input by up to ±24 dB. Click it for the Input knob and stereo balance ring. The trim affects the dry and processed paths. Double-click a gain readout to return to 0 dB. Presets recall Mix and Auto Gain while preserving input and output levels, pan, pan mode and polarity. Global bypass restores the original input.

Set Input before learning a noise profile. If the input changes, learn again. Click **Out** to adjust Output Gain and Mix. The outer ring balances left and right or, in M/S mode, mid and side. Double-click the ring to centre it. Pan and Pan Mode are disabled on mono tracks. **Ø** reverses polarity. **A** applies measured loudness compensation up to ±6 dB. Listen Removed ignores Auto Gain and Mix.

**Mix** blends the whole chain from dry to fully processed. Double-click to restore 100%. **Output** trims the result from −24 to +24 dB, initially 0 dB. If Hum is the only effect you need, start fully wet so the dry signal does not reintroduce the buzz.

## Workflows

### Dialogue recorded near a fan

Load **Dialogue Hiss**, choose Monitor and learn the fan alone. Start with its 35% Amount and 9 dB Floor. Compare with Denoise off on sibilants and breaths. If the fan remains obvious between lines, add Expand at 1.5:1 with 6 dB Range. Raise Threshold until the gaps settle, then check the quietest words.

### Guitar with mains buzz

Try **Guitar Hum** in Live. Match Frequency to the recording and check the markers after the bank takes effect. Reduce Harmonics until the higher buzz returns, then add one back. If sustained notes lose body, raise Q or reduce Depth. For noisy rests, try the **Gentle Expansion** preset on the other A/B side.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Learn unavailable | Confirm Monitor or Studio is active, the plugin is processing and no setup change is pending. |
| Too quiet, clipped or incomplete | Use three continuous seconds of audible, unclipped background. Avoid silence, seeks and loop boundaries. |
| Denoise controls are dim | Check section power, select Monitor or Studio and play audio so a compatible profile can take effect. Learn or load a profile if needed. |
| Profile ready. Turn on Denoise | The profile exists. Switch Denoise on and check Amount. |
| Hum changed. Relearn | Wait for Hum to settle, then capture the new background. |
| Sample rate, channel or window mismatch | Restore the original configuration or learn again. An incompatible profile stays stored but cannot process the current signal. |
| The whole mix sounds strange | Exit Listen Removed. Check Output, compare each stage alone, then restore Mix. |

## Reference

Noise1 supports mono and stereo at 44.1–192 kHz. Quality and the Learn, Clear and audition commands are outside the automation parameter list. A/B stores separate requested quality settings and profiles. A user `.noise1preset` includes its profile and can replace the current measurement, including with an empty one. The four factory starting points keep your existing measurement. Mix defaults to 100%. The input and output trims start at 0 dB with pan centred, L/R balance selected, polarity unchanged and Auto Gain off.
