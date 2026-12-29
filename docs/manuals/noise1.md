# Noise1

Use **Hum** for pitched buzz, **Denoise** for steady background noise and **Expand** for spill in pauses. Start with the stage that addresses the sound you hear. Noise1 opens in **Monitor** with Denoise on and Amount at 50%. Hum and Expand start off. On a fresh insert you hear the original signal with 1,024 samples of delay until you learn a profile or turn on another stage.

Click the power symbol on **Depth** for Hum, **Amount** for Denoise or **Threshold** for Expand. Drag the face to adjust a value. Switching a stage off dims its controls and keeps its settings. With the knob focused, press **Space** or **Return** to toggle the stage and **F2** to enter a value. Hum accepts edits while off. Enable Denoise or Expand before editing their settings.

![Noise1 editor](images/noise1.png)

[Shared controls](shared.md) · [All manuals](README.md)

## Quick start

Choose the problem you hear. **Hum** and **Expand** work without a profile in all three Quality modes. For zero latency, set **Quality** to **Live** in the footer. If you also need Denoise, finish adjusting Hum first. Changing Hum later can invalidate the profile.

### Pitched buzz

For a constant buzz, leave Hum in **Static** and move **Frequency** or **Depth** to turn it on. Focus Frequency and press **5** for 50 Hz or **6** for 60 Hz. If the frequency is already correct, click the power symbol on Depth. While the audio plays, tune for the quietest buzz and compare with Hum off. If bass notes lose body, reduce Depth.

### Steady hiss

1. In **Monitor** or **Studio**, set Amount to 35% for a gentle starting point. Find three uninterrupted seconds of room tone without words, breaths, instruments, fades or loop boundaries.
2. Start playback and press the **Learn** sparkle at the beginning of the noise alone. Let the full three seconds play. If speech enters the capture, press **Cancel** and try again. Cancel keeps any earlier profile.
3. When the **Capture** line becomes **Profile**, the measurement is ready. If Denoise is off, click power above the percentage to start processing.
4. Play a phrase and click the headphones above the graph to hear **Listen Removed**. If you recognise words or cymbals, reduce Sensitivity or Amount. Click the lit headphones again to return to the mix.

### Noise in pauses

Turn on **Expand**. Start at 2:1 with 6 dB Range. Raise Threshold until the gaps quieten. If quiet syllables disappear, lower Threshold.

For any route, match the perceived level using Output. Compare with the header power button on a loud phrase and a quiet one.

The Gallery runs the plugin on a generated signal with a 60 Hz hum. With Hum off, focus Frequency and press **5** to turn it on at **50 Hz**. Press **6** for **60 Hz** and watch the harmonic markers move. **Listen Removed** routes the difference to the right meter. The Gallery runs silently. In your DAW, listen for the buzz in the removed signal and check that you can still hear the bass clearly in the mix.

In the Gallery, leave **Source** above the editor on **Example**. Press [Learn](images/noise1-learn-start.png) to record three seconds of background alone. Once **Profile** appears, try Learn again and press [Cancel](images/noise1-cancel.png) before the bar fills. The earlier profile returns.

To try a failed recording, choose **Silence** above the editor. Press Learn again and wait three seconds. [Dismiss](images/noise1-dismiss.png) keeps the saved measurement. Switch back to **Example** to restore the signal. In your DAW, the track supplies the sound. Choose a passage with audible noise and no speech or music.

## Signal flow

Input → Hum → Denoise → Expand → Mix with the time-aligned original → Output.

Learn measures the signal **after Hum**, before Denoise and Expand. Changing Hum can invalidate the measurement. Changing Expand or Output does not require learning again. Monitor and Studio ease spectral reduction on sudden attacks. When Denoise and Expand both reduce a fading sound, a little background may return as the engine preserves the note.

**Listen Removed** auditions the aligned original minus the processed signal, with Output trim. Mix and Auto Gain pause during the audition. Hum filters change phase, so the difference can include musical sound even when a notch is narrow. The headphones light up and the right meter reads **REMOVED**. With the headphones focused, press Return to start or stop listening. Click **Stop Listening** or press Return again to restore normal output and your Mix and Auto Gain settings. Switching between **OUT** and **REMOVED** clears the right meter’s held peak so you can judge each signal separately. The input peak stays in place.

**Before exporting**, check that the right meter reads **OUT**. A host-declared offline render omits Listen Removed. Real-time recording or a bounce without the offline flag can still capture the difference signal. Closing the editor, engaging bypass or loading a session ends audition.

## Controls

### Quality and analysis

| Quality | Processing | Added delay at 48 kHz |
| --- | --- | --- |
| Live | Hum and Expand. Learn and spectral denoising are unavailable. | 0 samples |
| Monitor (default) | All stages, shorter analysis window | 1,024 samples / 21.3 ms |
| Studio | All stages, longer analysis window | 4,096 samples / 85.3 ms |

Find **Algorithm** followed by **Quality** and the active delay beside **Out**. The delay is a readout only. Quality shows your requested mode. While the host switches, the delay readout names the mode you still hear. For example, **Using Live 0.0 ms** means the audio still runs in Live. Wait for the host to prepare audio again before judging the change or starting Learn. If the change remains pending, stop playback and restart the host audio engine. Changing the window can require a new profile. A profile is a measurement of the background, separate from the effect settings.

**Quality** dims during Learn because restarting the audio engine would interrupt recording. Wait for Learn to finish or press **Cancel** to keep the previous profile and change Quality. With Denoise on, you can still switch **Algorithm** without interrupting Learn or replacing the measurement.

The graph compares Input with the profile. During Learn the **Capture** trace is provisional. **Stored** identifies a saved measurement that is pending or no longer matches the current settings. You can restore the original setup without recording again. The harmonic markers identify the running Hum bank. Confidence refers to Adaptive tracking. **IN** on the left shows the input peak in dBFS. On the right, **OUT** shows the output peak and changes to **REMOVED** during audition.

- **Learn** replaces the stored measurement only after a successful capture. **Cancel** keeps the previous measurement. Bypassing or changing the hum configuration can cancel capture.
- **Dismiss** closes a failed capture without clearing a saved profile or adding an Undo step. You can also press **Learn** directly to retry.
- **Profile kept** means a replacement failed. Press **Dismiss** to keep using the previous measurement. **Clear Profile** becomes available again after a short delay so a second click cannot erase the profile.
- **Clear Profile** removes the saved measurement. Undo restores it. To compare two measurements, use A/B or save a user preset first.

### Hum

Changing Frequency, Depth, either outer ring or Hum mode turns Hum on. One Undo restores both the previous value and the off state. Clicking the power symbol on Depth lets you compare without retuning. If you are learning a profile, finish the capture before changing Hum.

With the Harmonics ring focused, press Return and type a count such as **6**. If you enter **6 Hz**, the field stays open for correction. Press Escape to cancel. Cancelling, confirming an unchanged value or trying to turn past a limit leaves Hum off and keeps Redo available.

**Static** holds fixed notches at the fundamental and its multiples. **Gated** engages individual notches according to detection. **Adaptive** tracks a drifting fundamental. Start with Static for a constant buzz. Use Adaptive when the peaks wander.

| Control | Range | Default | What to listen for |
| --- | --- | --- | --- |
| Frequency | 40–100 Hz | 60 Hz | Match the lowest hum frequency, even when a higher harmonic sounds louder. |
| Depth | 0–48 dB | 24 dB | Maximum cut per notch. Reduce it if bass notes sound hollow. |
| Harmonics | 1–32 | 8 | Includes the fundamental. Add notches only for audible higher buzz. |
| Q | 2–60 | 12 | Higher values narrow the notches and preserve nearby material. |
| Gate floor | −100 to −20 dB | −60 dB | Gated mode’s detection threshold. Raise it to engage fewer notches. |
| Hum hysteresis | 0–12 dB | 3 dB | Detection margin in Gated and Adaptive modes. Increase if detection flickers. |

Turn the face of **Frequency** to tune the fundamental. Use its outer ring for **Q**. The **Depth** face sets the cut per notch. Drag its outer ring to change **Harmonics**. Open **Detection** for **Gate floor** and **Hum hysteresis** in Gated mode. Adaptive uses only Hum hysteresis. Static has no detector to adjust.

[Gated detection](images/noise1-detection.png) · [Adaptive detection](images/noise1-adaptive.png)

You can adjust and automate **Frequency**, **Q**, **Depth**, **Harmonics**, **Gate floor** and **Hum hysteresis** during playback. Changing Hum keeps the same latency. In Adaptive mode Frequency sets the starting point and the display follows the tracked pitch.

[Retuning Hum during Listen Removed](images/noise1-live-hum.png) · [First edit at 50 Hz](images/noise1-hum-edit.png)

Finish tuning before you press Learn. A Hum change during capture cancels that measurement and keeps the previous profile. If you see **Hum changed. Restore or relearn**, restore the Hum settings used for that profile or learn again once the controls have settled.

### Denoise

[Lit headphones and the REMOVED meter](images/noise1-removed.png) · [Silent difference before processing](images/noise1-removed-silent.png)

[Learning a profile](images/noise1-learn.png) · [Learned profile](images/noise1-profile.png)

The centre wheel always displays **Amount**. Click the power symbol above the percentage to toggle Denoise. While it’s on, adjust Amount, Sensitivity, Floor and the footer **Algorithm** even before learning. These settings apply to the sound once a compatible profile is active in Monitor or Studio. Live skips Denoise, so you can choose an algorithm in advance without changing what you hear. While a Quality change is pending, the Algorithm helper describes the mode still running. Turning off Denoise dims Algorithm and keeps your selection.

Watch the prompt above the graph. In Live, choose Monitor or Studio to use Learn. If a Quality change is pending, wait for the host to apply it. You can learn with Denoise off and switch it on later. Clearing the profile leaves your settings in place.

**Wiener** and **Subtraction** use the same measured profile. Compare them on sustained vowels and quiet tails with the same settings. Choose the one that leaves less grain or warbling.

| Control | Range | Default | Use |
| --- | --- | --- | --- |
| Sensitivity | −12 to +12 dB | 0 dB | Raises or lowers the profile level used to identify noise. Reduce it if consonants disappear. |
| Amount | 0–100% | 50% | Blends the denoised sound with the input to this stage. |
| Floor | 0–30 dB | 12 dB | Sets the residual depth below the measured noise profile. Try a shallower floor if the background sounds unnatural. |

### Expand

Expand turns down sounds below **Threshold**. Turn the Threshold knob’s outer ring for **Hysteresis** if the expander opens and closes repeatedly on a soft note. Drag the **Ratio** face to set how strongly quiet sounds are reduced. Its outer ring sets **Range**, the most attenuation Expand can apply. A moderate Range leaves a natural room sound between phrases.

Turn on Expand and open **Timing** for **Attack** and **Release**. Opening Timing closes Hum’s Detection drawer. The outer ring of Release sets **Hold**. If the room tone drops between syllables, lengthen Hold. If the fade still sounds abrupt, slow down Release.

[Expand timing and the Hold ring](images/noise1-timing.png)

| Control | Range | Default | Use |
| --- | --- | --- | --- |
| Ratio | 1:1–10:1 | 2:1 | Higher ratios attenuate quiet sounds faster. At 1:1 levels stay unchanged. Type `3` or `3:1` for the same setting. The maximum is 10:1. |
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

Try **Guitar Hum** in Live. Match Frequency to the recording and watch the markers while you tune. Reduce Harmonics until the higher buzz returns, then add one back. If sustained notes lose body, raise Q on the Frequency ring or reduce Depth. Compare with Hum off while the loop plays. For noisy rests, try the **Gentle Expansion** preset on the other A/B side.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Learn unavailable | Turn off global bypass. Confirm Monitor or Studio is active and no Quality change is pending. Let Hum settle after editing. |
| Play noise alone, progress at zero | Start playback on room tone. Learn needs three seconds of incoming audio. Digital silence gives a **Too quiet to learn** message. |
| Too quiet, clipped or incomplete | Use three continuous seconds of audible, unclipped background. Avoid silence, seeks and loop boundaries. |
| Denoise controls are dim | Click power above the percentage on Amount to switch Denoise on. |
| Amount moves but the hiss stays | Use Monitor or Studio, learn a profile and check that Mix is above 0%. |
| Turn on Denoise at Amount | The profile exists. Switch Denoise on and check Amount. |
| Hum changed. Restore or relearn | The previous profile can still be active. Restore the original Hum settings or learn the background again. |
| Return to Monitor or Studio | Use the suggested Quality setting to restore the measurement, or learn a new one in the current mode. |
| Rate or channels changed | Restore the original sample rate and channel layout or learn again. An incompatible profile stays stored but cannot process the current signal. |
| The whole mix sounds strange | Exit Listen Removed. Check Output, compare each stage alone, then restore Mix. |

## Reference

On a mono track, both balance rings and Pan Mode are hidden. The [mono output tray](images/noise1-mono-output.png) keeps Output Gain, Mix, polarity and Auto Gain available. Stereo restores your saved balance settings.

Noise1 supports mono and stereo at 44.1–192 kHz. Quality and the Learn, Clear Profile and audition commands are outside the automation parameter list. A/B stores separate requested quality settings and profiles. A user `.noise1preset` includes its profile and can replace the current measurement, including with an empty one. The four factory starting points keep your existing measurement. Mix defaults to 100%. The input and output trims start at 0 dB with pan centred, L/R balance selected, polarity unchanged and Auto Gain off.
