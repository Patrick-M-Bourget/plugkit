# Global Bypass lets a tail ring out

Under Global Bypass, a plugin with a tail (a delay's repeats, a reverb's decay, anything that rings on after its input stops) lets the tail ring out: its "trails". The Engine stops feeding the input into whatever holds the tail, with the usual bypass fade so the cut makes no click, and keeps processing what is already in it, mixed over the input. Turning Global Bypass off fades the input back in to the tail as it then stands. The host's own bypass follows the same rule, since the Plugin Shell plays it as Global Bypass.

This is what most delays and reverbs do, and what a user switching an effect off mid-phrase expects: the echo of the last note goes on as the dry part plays, rather than stopping dead. It fits [ADR 0003](0003-global-bypass-dims-never-hides.md): the Engine keeps processing under Global Bypass, so nothing restarts from cold when it is turned off.

A plugin with no tail, such as the new-plugin template's Output Gain alone, has nothing to ring out, so its Global Bypass is the usual glide to the input.

## Consequences

- **The tail and the latency are the host's to know.** The Engine reports its tail and latency from its settings (`tailSecondsFor` and `latencySamplesFor` in the template's Engine), and the Plugin Shell tells the host: the tail through `getTailLengthSeconds()`, and the latency at `prepareToPlay()` and again, from the message thread, whenever a setting changes it (`plugkit::ui::LatencyReporter`). Global Bypass changes neither, so a host keeps calling the plugin while the tail rings out under it.
- **What Global Bypass glides to is delayed by the latency.** The input it plays under Global Bypass is delayed by exactly the Engine's latency, so switching lines up with the processed audio and with the other tracks the host delays to match.
- **The tail's input is faded, not the tail.** Under Global Bypass the fade is on what goes into the delay lines or the reverb, not on what comes out of them. A feedback loop keeps its feedback.
- **A plugin may offer the other choice.** A plugin whose users want Global Bypass to cut the tail can add a setting for it, with trails as its default, and says so in its own `docs/adr/`.

## Considered Options

- **Cutting the tail with the bypass fade.** Rejected as the default: the echo or the reverb stops dead mid-phrase, unlike most delays and reverbs, and turning Global Bypass off brings back an empty tail.
- **Freezing the tail under Global Bypass** (holding what is in it, unheard, until Global Bypass is off). Rejected: turning Global Bypass off would bring back audio from before it was turned on.
