# Header

The top bar shared by every plugin in the family: eq1, comp1, gate1, delay1, reverb1 and limiter1. It holds the plugin's name, the Preset, and edit history.

It is `layout::headerHeight` (52 px) tall, with three zones:
- **Left:** the wordmark (`wordmark` style), optionally followed by a short tag in `caption`/`text-3` ("COMP").
- **Centre:** the Loaded Preset name in `body`, centred in the window, with ‹ › to step presets and a Modified dot when it applies. Click it to open the preset browser. A plugin with a Mix adds **Lock Mix** after ›: a padlock icon button, `text-3` while off and lit in `text-1` while on, that keeps Mix where it is when a preset loads.
- **Right:** undo and redo icon buttons, then **A/B** (one text button, the active letter lit; click to switch sides) and **Copy** (copies the active side to the other; its tooltip says which way).

It is plugkit-ui's `HeaderBar`, which every plugin's editor shell holds, and the logic behind it is plugkit-ui's Session (Presets, A/B Compare, EditHistory), shared by every plugin.
