# Gallery 457 · Suite verification

[Consolidation plan](SUITE-CONSOLIDATION.md) · [Detailed scenarios](SUITE-UX-PLAN.md) · [Operating guides](manuals/README.md) · [Gallery review procedure](GALLERY-LAYOUTS.md)

The Gallery 407 proposals are the baseline. Use the first live editor on each product page to judge the result. It runs the production processor with generated input. The [study differences](GALLERY-LAYOUTS.md) matter when comparing a setting to its graph. The seven product repositories and PlugKit are separate checkouts. A local Gallery can include work newer than the PlugKit pin in a product release.

## Readout consistency

- Compare the live Delay1 Trail and Field handles with Reverb1 Tail, Room and Field. The same dark card should follow hover, keyboard focus and a drag. In Trail, pressing the first repeat shows both axes in one card. Inspect both Width arrows and try the product palettes.
- On the Tooltips page, edit the knob through its value. One card should track the updated value and disappear on exit. Check the EQ and detector drag cards against the same palette.
- In Comp1 Curve, change the accent with Knee above zero. The transition area should follow the curve. Focus Out with Auto Gain active to hear or read the correction. Global bypass should clear that correction.

## Linked controls and temporary listening

- In EQ1, switch Pre off in the Analyzer example. Open the live footer and check Post alone. Restore Pre there. Both captions should agree and the last audio edit should still be undoable.
- In the EQ display example, select a different band. The pinned card and panel follow it. Use the panel arrows to return. The live editor and the signed range example retain their own selections. In the range example, choose Band 3 and Free, then adjust either limit in the separate Detection range example.
- In the Plugin footer example, enable Unity, then immediately switch it off in the assembled editor. Check both captions after each action.
- In Comp1 or Gate1, hold Key Listen and switch views. In Delay1 or Reverb1, recall a preset while holding Key Listen or Freeze. The temporary state should clear. Keep Space down briefly, release and press again. Only the new press should restart the action.

## What to verify in one pass

| Task | Action and expected result | Repeatable evidence |
| --- | --- | --- |
| [Comp1](manuals/comp1.md) · control a vocal | Raise Ratio next to Threshold. Learn fixes a value while Auto follows the signal. In Detector, press a dim filter, press Escape and release. Only a fresh drag should activate it. Try entering 36 dB for Colour, cancel, then enter 36%. Undo should restore amount and power. | EditorControlsTest, EqDisplayTest, HoverCardTest and live Full and Compact captures |
| [Gate1](manuals/gate1.md) · preserve the quiet hit | Load a drum preset, tune Threshold and Hysteresis, then compare Gate with Duck. With External, Silent, ∞:1 and −24 dB Depth, GR settles at 24 dB in Gate and 0 dB in Duck. Disconnecting the send releases the audition. | SidechainTest covers connected, silent, missing and restored sends. Live checks measure settled GR. |
| [EQ1](manuals/eq1.md) · catch a resonance | Create overlapping Bell and Low Cut bands. Cycle at either end of the axis with Gain Scale at zero. The selected band owns the card. Restoring Gain Scale reveals the original range. | BandPanelTest covers 12 Hz and 19 kHz. Display range and Gain Scale remain separate. |
| [Delay1](manuals/delay1.md) · place a repeat | In Dual select Right. Set a dotted eighth at 120 BPM. Trail and Time should agree on 375 ms and leave Left alone. Reselect the current Style without losing tone edits. | BodyTest and the Dual, tempo and linked study checks |
| [Reverb1](manuals/reverb1.md) · hold a chord | Enter Infinite for Decay. The next chord can still join the tail. Freeze blocks new excitation. Release Freeze to return to Infinite. Use Post EQ for filtering and Decay EQ for frequency-dependent tail length. | BodyTest, EditorTest and live Infinite and Frozen captures |
| [Limiter1](manuals/limiter1.md) · trust OUT | DRIVE includes Gain. OUT measures the delivered signal. In normal playback raise Out with a −3 dB ceiling. Compare 0%, 35% and 100% Mix in both peak modes. Turn off Unity and Delta before printing. | StateTest compares rendered samples and OUT at +12 dB trim. It uses a second instance of the kit meter for true peaks. An independent external meter is still useful. |
| [Noise1](manuals/noise1.md) · separate buzz and hiss | In Live, let automation change the Hum frequency under a stationary press. Hum stays off. Enter a different frequency to enable it, then Undo. Switch to Monitor, learn room tone and cancel a replacement. Verify the saved profile survives. | WorkflowTest and live first-edit, linked Hum and Learn recovery checks |

## Shared decisions and scope

- Header power, a single footer and its helper, In and Out trays, keyboard entry, preset recall and monitoring follow the [shared guide](manuals/shared.md). Compact remains available on Comp1 and Limiter1. Review default, narrow, Fit and actual-size layouts before revisiting geometry.
- [Power rules](POWER-CONTROLS.md) distinguish explicit power, activation on first change and settings protected by another mode. Right-clicks and a held pointer should never create a first edit. A host change during a press must survive release.
- Keep separate [Knob and Wheel roles](COMPONENTS.md), meter-only arcs and editable ranges. The live processor owns product state. Colour experiments remain optional. The review baseline uses Graphite with independent accent and readout settings.
- Run `--verify-editors <folder> --page footer` on a Gallery with all seven products. Check shared state, independent history, switching pages with a tray open, mono, 100% and Fit. Compare with the [footer checklist](FOOTER-HARMONIZATION.md).
- Run the production Gallery with `--verify-editors <folder>`. Each product writes a JSON parameter inventory alongside its captures. Check IDs, factory text, host automation flags, labels and exact study mappings. Some shared controls have no isolated binding. Momentary actions and keyboard commands need separate review. The parameter list alone cannot prove help text, hit targets, or focus order.
- Run `python3 scripts/gallery-inventory.py <folder> <output-stem>` to generate a searchable HTML index and CSV. Add `--compare <second-folder>` to require the same parameter list and bindings from a second capture. A blank study field can indicate a direct processor control or a separate example.
- Test every CLAP using the pinned UTF-8 and state-recall patches. A local dependency override can skip both. Check that Gate1’s ∞ ratio and Delay1’s negative tap levels survive a host text round trip.

## Host listening sequence

Generate ten-second 48 kHz, 16-bit PCM examples with `python3 scripts/review-audio.py <new-folder>`. These are synthetic probes. Use real performances for musical judgement. Import at unity with warping and normalization off. Keep monitoring levels low.

1. Use **voiced-hum.wav** for Noise1. The first three seconds contain only noise and 50/100 Hz hum. Compare the remainder with **voiced.wav**. Check that the removed signal contains little of the pitched phrase. In Comp1 try Learn across the quiet opening.
2. Use **ghost-notes.wav** in Gate1. Each pair starts with a louder hit and a quiet hit follows 250 ms later. Find the lowest threshold that preserves both. Send this track as the external key for both time effects at 100% wet. Compare Duck, silent send and removal of the send.
3. Use **bass-stereo.wav** for detector Low Cut and Mid-only compression. The 60 Hz component is common to both channels and the pitched notes are in opposite polarity. Compare at matched level and return to stereo before Limiter1. Check the complete pass after resetting loudness.
4. Use **impulses.wav** for routing and time alignment. A left impulse at 1 s and right impulse at 2 s make channel swaps, delay offsets, held tails and bypass recovery visible. Record the host sample rate, buffer, quality, latency and actual rendered offset.

## Automated VST3 session check

With PlugKit configured as the top-level project and tests enabled, run the following from the repository root. Use a new directory for generated audio. Point the final command at a locally built suite VST3. Multi-configuration generators place the executable under the configuration directory.

```sh
python3 scripts/review-audio.py review-wav
cmake --build build --config Release --target plugkit_vst3_recall_check
build/test-support/plugkit_vst3_recall_check /path/to/comp1.vst3 review-wav/bass-stereo.wav
```

The optional host opens two independent instances. It transfers a state with −6 dB output gain and Mix at 0% or 100%, compares offline stereo samples at 48 kHz in 128- and 512-sample blocks, changes trim to −12 dB and activates global bypass. After the fade it sends silence to the second instance. Subtracting the two outputs isolates the dry input at the reported latency. Delay1 and Reverb1 must leave a decaying wet tail on the silent instance. The other products should settle to silence. Any non-finite sample, state mismatch or peak sample difference above 0.0001 fails the check. This compares recall within one build. A release-to-release comparison is separate.

## Remaining release evidence

The native checks exercise production code, generated signals and offline format hosts. Installed DAW projects still need transport and automation writing, two instances, save/reopen, mono and stereo routing, delay compensation, format-specific bypass, loop transitions and offline exports. Compare before and after with matched latency and equivalent state. Include AU, VST3 and CLAP where supported, Windows and macOS, trackpad and screen reader navigation, and narrow high-density displays. Keep a record of the exact build, palette and host.

Run the vocal chain, effects returns and mix-bus tasks with five representative users. Record unprompted completion, time, unintended edits and whether everyone can identify the monitored signal before export. The target is at least four of five unassisted completions per primary task. A lost profile, wrong-signal render, stuck audition or inaccessible primary control blocks sign-off. These are release criteria, not measured user results.
