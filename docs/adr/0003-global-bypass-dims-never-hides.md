# Global Bypass quiets the editor

The same behaviour applies to all six products, Gallery previews and generated editors. This supersedes the earlier practice of leaving live traces moving at reduced opacity.

## What stays visible

The top-right power icon uses its red off state. Its size and position stay fixed. The header and help stay legible. The editor draws a themed shade over the body and footer at 35% opacity with soft edges. Controls, handles, static curves and grid lines remain available for editing. There is no status label or input-blocking layer.

## What settles

Over the shared 150 ms fade, live traces disappear and meter bars and holds return to rest. History displays discard bypassed history so re-enabling starts from the current signal. Time effects retain the configured repeat pattern or decay envelope while flashes and live histories settle. Existing clip latches remain in the source. A window opened with Global Bypass on starts quiet.

Use `EditorShell::signalActivity` for live readings and `EditorShell::paintSignal` for live drawing. Draw the configured shape and editing handles separately. Standalone controls outside an editor keep their usual behaviour. A new signal display should be checked with an active signal through bypass and re-enable.

## Audio and state

Global Bypass remains separate from presets and A/B. The engine continues processing and the UI drains its taps. The visual transition never resets audio state, changes a saved setting or clears a clip latch. Delay and reverb tails follow [ADR 0005](0005-global-bypass-lets-a-tail-ring-out.md).
