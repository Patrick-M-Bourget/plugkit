# Shared controls

[All manuals](README.md)

## Compare a change without losing your starting point

1. Click the preset name in the header to browse presets. Use search to narrow the list and Return to load the highlighted result. Escape closes the browser. The arrows beside the name step through presets.
2. With your starting sound on A, use **Copy** to put it on B. Copy overwrites the other side. If B already holds a sound you want to keep, save it first.
3. Switch to B, make one change, and match Output to A by ear. Click **A/B** to compare the two. Copy always goes from the current side to the other side.
4. Use the curved arrows for Undo and Redo. With the editor receiving keystrokes, try Cmd+Z on macOS or Ctrl+Z on Windows. Add Shift to redo. Some hosts intercept shortcuts.
5. Save a user preset from the preset browser if you want to recall the result in another session. A DAW session can remember more than an individual preset, such as the comparison state.

## Set input level and blend the effect

[Open the Input tray in Gate1](images/gate1-input.png) · [Open the Output tray in Limiter1](images/limiter1-output.png)

The footer reads from **In** to **Out**. Click the setting name, its value or the down arrow to open the same menu or panel. The arrow always points down, even when the choices appear above it. Tab visits each setting once. Press Return to open and Escape to dismiss. A value without an arrow may be directly adjustable, like EQ1’s Gain Scale, or informational, like Noise1’s delay.

1. Drag **In** at the far left of the footer to set the level feeding the effect. Turning it up can trigger more compression or open a gate sooner. An external sidechain keeps its own level.
2. Click **In** for the gain knob and its stereo balance ring. Input Gain covers ±24 dB. Input adjustments affect both the dry and processed signal.
3. Click **Out** or focus it and press **Return**. Set **Mix** to blend the processed signal with the original. In Delay1 and Reverb1, the rightmost knob controls Width and its outer ring controls Duck. In mono, Delay1 puts Duck directly on the face. Limiter1 still protects peaks at 0% Mix during normal playback.
4. Use **A** for automatic gain compensation where available. In Limiter1, [choose **=** to monitor at a similar level](images/limiter1-unity.png). Listen again, then drag **Out** to match levels by ear. The method used by each effect is described in its guide.
5. The Output ring balances left and right in **L/R**, or centre and sides in **M/S**. Click the mode to switch. **Ø** flips polarity. On a [mono signal path](images/gate1-mono-output.png), both balance rings and Pan Mode disappear. Their values return in stereo. [Reverb1 expands mono input to stereo](images/reverb1-mono-input.png) before applying balance, so both rings remain available.

**For a dedicated effects return**, open [Out](images/gate1-help.png) and set [Mix to 100% wet](images/delay1-wet.png). With the keyboard, Tab to **Out** and press Return. Tab to **Mix**, press Return, type **100%** and press Return again. Press Escape to close the tray. The original track supplies the dry sound. Use the send to control how much goes to the effect.

**Out** shows the manual trim, just like the Output knob. Hover over Out or focus it with Tab to see any Auto Gain adjustment in the helper strip. For example, with +1 dB of trim and +3 dB of compensation, Out still reads +1 dB. Watch the output meter for the signal level. In Limiter1, open Out and use **=** (Unity) for a listening comparison. An **=** beside Out means Unity is still active.

Double-click a gain face or footer value for 0 dB. Pressing Home on **In** or **Out** also resets that trim. Resetting Out leaves Auto Gain on if it was enabled. Double-click a ring to centre it. Press Return on a focused knob or ring to enter a value. Press Escape to dismiss the tray.

**Preset changes** recall Mix and, where available, Auto Gain. Unity is a temporary listening choice. Check Mix after changing presets on an effects return. Both trims, both pans, Pan Mode and polarity stay in place. A/B comparison and saved DAW sessions include these settings.

## Try a different sound and switch back

To compare a different starting point, make one choice while a passage loops. Use Undo to hear your previous settings and Redo to return to the new ones. Each choice takes one step, even when several controls change.

Choosing the current **Delay1 Style** or **Limiter1 Style** again keeps your edits and any pending Redo. To start over, use the preset browser.

| Choice | What to listen for |
| --- | --- |
| Comp1 Stereo Placement | Choose Stereo, Mid, Side or Dual Mono under **Mode** beside **Style** in the footer. Output Pan Mode adjusts the final balance independently. |
| [Comp1 Style (Character)](images/comp1-character-choice.png) | Changes the response while keeping Threshold, Ratio, timing and Colour. Use the preset browser for complete starting points. |
| [Delay1 Style](images/delay1-style-choice.png) | Choose a dot around Time to change the delay response. Low Cut and Tone stay where you set them. Use a header preset for a complete sound. |
| [Limiter1 Style](images/limiter1-style-choice.png) | Changing Style sets Attack and Release together. Check transients and recovery. |
| [Reverb1 Space](images/reverb1-space-blend.png) | Drag from a dot to blend spaces. One Undo restores the starting blend, even if you began on a different dot. Clicking a dot selects that exact space. |

In Noise1, [finish Learn or press Cancel](images/noise1-quality-capture.png) before changing Quality. Changing quality can cause the host to restart processing and interrupt a recording.

## Adjust a control

A small outlined button holds a setting. Its accent colour means it is on. Hover or Tab to a symbol for its name and instructions in the helper strip. Actions such as Undo show their button surface on hover. Hold a detector headphone control to audition and release to return. Limiter1’s **Δ** stays on until switched off or reset by a preset or session load.

| Action | How |
| --- | --- |
| Discover a control | Hover or focus it. Read the help strip below the footer. Click the chevron or Tab to Show help and press Return to reopen it. |
| Turn a knob | Drag vertically, up to increase and down to decrease. Hold Shift for finer moves. |
| Adjust the outer ring | Start on the arc outside the face. On editable parameter rings, Alt or Option-drag on the knob also targets the ring. Keep dragging across the face to continue editing the ring. Moving meter arcs can be display-only. |
| Enter a number | Focus an editable knob and press Return or F2. Confirm with Return or cancel with Escape. A knob with a built-in power action may use Return to switch instead. |
| Step a value | With a slider focused, use Up or Right to increase, Down or Left to decrease. Hold Shift for finer steps. |
| Reset | On controls with a default reset, double-click or press Home while focused. Check the individual manual for graph-specific actions. |
| Navigate | Tab moves forward, Shift+Tab moves back. Return or Space operates a focused button. Escape closes an open panel or menu. |

**Edit an EQ node with the keyboard.** In EQ1, the Comp1 and Gate1 detectors, and the Delay1 and Reverb1 Frequency views, focus a node and press Return or F2. Tab through its card. Use the arrow keys to adjust a value or press Return or F2 to type. Return confirms. Escape cancels typing, then Escape returns focus to the node. Opening the card leaves the sound unchanged.

**Scrolling in the Gallery.** When a page can scroll, a normal wheel gesture moves the page. Hold Shift to adjust a knob, ring or EQ node under the pointer. Let the scroll finish before you start a new edit. If a control changes its target during a drag, release it and start a fresh drag.

The outer control can have a different purpose from the centre. In Comp1 the ring around Threshold meters gain reduction. The rings on Ratio and Release adjust Knee and Hold. In EQ1, a moving gain indication shows what the detector is doing. A meter reading and the stored range can differ.

## Listen to a detector

In Comp1, Gate1, Delay1 and Reverb1, the **Key** menu beside **In** selects the trigger source. EQ1 keeps this choice on each dynamic band.

In Comp1 and Gate1, open **Detector** and drag a dimmed node to activate its filter. Hovering or selecting alone leaves it off. If you press the node and change your mind, press Escape before moving the pointer. Release and start a fresh drag when ready. Click again to cycle through overlapping nodes. Tab to a node and use the arrow keys to adjust it, Space to toggle power or Return or F2 to reach its card. Escape closes the card. In EQ1, bypassed bands stay off when you move the other bands.

Hold **Detection Audition** in EQ1 or **Key Listen** in Comp1, Gate1, Delay1 and Reverb1 to hear the signal driving the effect. On Delay1 and Reverb1, the headphones beside Freeze monitor the key for Duck and Gate. Press and hold the primary mouse button, or Tab to the headphones and hold Space. Release to return to the mix. You can also press **Escape** while holding Space. Release Space before pressing it again to listen. The helper describes the current listening state while the pointer stays still. Moving the pointer over the button while holding Space keeps the audition running. Moving keyboard focus away, hiding the control or losing the selected input ends the hold. Press again to listen. If your host uses Space for playback, use the mouse.

**No bus** in the Key selector means External is selected and your DAW has disabled the sidechain input. Key Listen releases and the headphones dim until you enable the input in your DAW or choose Internal. In EQ1, check the Detection Source helper. With the bus disabled, Comp1 and EQ1 have no external trigger. Gate1, Delay1 and Reverb1 leave Gate open and Duck inactive.

**External** means the bus is enabled. Check the send from the other track if you hear silence. A routed, silent signal can still close a gate.

**Try it in the Gallery.** Select External in the plugin, then use [Sidechain above the editor](images/comp1-sidechain.png). **Offbeat** sends pulses. **Silent** keeps the bus connected and sends silence. Hold the headphones in either state and check the right meter in Comp1, Gate1, Delay1 or Reverb1. It reads **KEY** during the hold and **OUT** on release. **No bus** disconnects the input. Reconnect and press again to monitor. The Gallery shows the meter response without playing audio.

**Listen Removed** in Noise1 and **Delta** in Limiter1 let you hear the difference signal. Click or focus the button and press Return. Repeat to return to the mix. Closing Noise1 ends Listen Removed. Closing Limiter1 leaves Unity and Delta as you set them.

**Compare the gestures in the Gallery.** Open **Icons** and find **Icon button states**. Try a click on Delta, a hold on Key Listen, then a tap and a longer hold on Freeze. Restart resets the examples. This study shows the button states silently.

### Before recording or exporting

Release the headphones and any EQ solo. Turn off Listen Removed, Unity and Delta. Check the normal output before recording. A real-time bounce can capture exactly what you hear, including a solo, a key signal or the difference signal.

When the host marks a block as offline, the plugins render the processed signal without those listening controls from the first sample. An external key still drives processing. Mix, Auto Gain, Freeze and bypass keep their normal effect. A listening control left active can become audible again when live playback resumes. Hosts that render without sending the offline flag follow the live path.

## Power and bypass

The power symbol at the far right of the **header** bypasses the whole plugin. A red power icon and dimmed editor indicate bypass. Live displays settle. You can still edit settings, so check levels before turning processing back on. Host bypass can behave differently if the DAW stops sending audio to the plugin.

A power icon on a knob, beside it or in a section controls that local process. In Noise1, click the symbol on the knob face or focus the knob and press Space. Drag the value to adjust it, or press F2 to type. Settings are retained when switching it off. An active local power icon uses the product accent. Inactive sections dim their controls. Tab skips unavailable settings and still reaches power switches and controls that activate on edit. Some controls are shared. Turning off Gate in a delay leaves Duck available. In Comp1, changing the Colour amount turns it back on. In Noise1, changing Hum mode, Frequency, Depth, Q or Harmonics turns Hum on. One Undo restores the previous setting and power state. If a control stays dim after you switch on, check the mode, routing or profile required in the product guide. Automatic timing, sync, solo, audition and freeze change how the plugin operates. They do not all switch a process off.

**When automation moves a knob.** In Noise1, a host change can leave Frequency at [50 Hz with Hum off](images/noise1-hum-automated.png). Holding the pointer still keeps that value. The next drag starts there. For comparison, start with Hum off at 60 Hz and enter [50 Hz yourself](images/noise1-hum-edit.png). The harmonic lines appear. One Undo returns to 60 Hz with Hum off.

## Read the meters

**IN** and **OUT** identify the input and output. **GR** is gain reduction. A larger reduction means more gain is being taken away. Peak readings in dBFS, true peak in dBTP and loudness in LUFS answer different questions. Use the reading named by the meter. A held maximum can remain after the signal drops.

When **OUT** changes to **KEY** or **REMOVED**, the right meter starts a fresh peak reading. Returning to **OUT** starts another. The input meter keeps its own history. Key Listen leaves clip warnings intact. In Limiter1, click **OUT** to clear the held maximum after comparing with Unity or Delta.

For a fair comparison, adjust Output until the two versions sound equally loud. Listen through a loud passage and a quiet one. If a peak light comes on, reduce the relevant gain before resetting the light.

## Views and settings

The underline above a graph marks the view you are looking at. Select another tab to inspect the same sound from a different angle. In Reverb1’s Frequency view, the layer tabs choose which EQ you edit.

A down chevron beside a value opens its menu. The checkmark shows the current choice. Press Escape to close without choosing. A grouped switch shows several settings at once. For example, Delay1’s channel switch selects which delay time you edit.

## Window and Gallery scale

Use the footer’s **UI Scale** menu for the plugin itself. Where available, the small view icon beside Output switches between Full and Compact. Its help names the destination. A compact layout exposes fewer controls and retains the other settings.

The Gallery has a second, independent scale. Choose **Size → 100%** and set plugin UI Scale to **100%** for a one-to-one view. Scroll if the editor is larger than the page. **Fit** applies a common zoom across the standard window sizes. A smaller plugin will occupy less space.

The Gallery starts in Graphite. Choose **Plugin palette** under Surface fill to try the proposed colours. Adjust each product’s surface, accent and knob values independently. **Reset this plugin** restores its proposal. **Shared palette** restores your common settings. Experiments last until the Gallery closes and leave your plugin presets unchanged.
