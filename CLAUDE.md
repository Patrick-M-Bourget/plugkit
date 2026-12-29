# plugkit

The shared SDK for the suite's seven original plugins (eq1, comp1, gate1, delay1, reverb1, limiter1, noise1). Read this page first; it points to the deeper docs instead of repeating them. Wide1 is a newer consumer with its own distinct PlugKit pin.

**Keep this page and `docs/COMPONENTS.md` current.** A PR that changes what they describe (a component, an opt-in setter, a build step, a convention) updates them in the same PR. A weekly check opens a small PR for any drift it finds.

## Map

- [Start here](README.md#start-here): scaffold a plugin, add a knob and find a shared display.
- `dsp/include/plugkit/` (`plugkit-dsp`, plain C++, no JUCE): filters, glides, delay lines, oversampling, saturation, the dynamics kit (`plugkit::dynamics`), reverb tank, output stage, meters' taps.
- `ui/plugkit/ui/` (`plugkit-ui`, JUCE): the editor shell, footer, session state, meters, displays, time-effect views. `ui/plugkit/ui/staple/` is Staple, the UI kit (tokens, icons, LookAndFeel, `controls/`), with its design system in `staple/design-system/README.md`.
- `test-support/include/plugkit/test/`: measurement helpers and `EditorHarness.h` for plugins' tests.
- `tests/`: `plugkit_dsp_tests` and `plugkit_plugin_tests` (UI). `template/`: what `scripts/new-plugin.sh` copies for a new plugin. `scripts/check.sh`: the check harness every repo runs (its header lists the stages).
- `ui/plugkit/ui/NoiseView.h` uses display-only AnalyzerSpectrum instances. Keep saved bins independent of the optional slow average and temporary capture.
- Session can opt into `Config::presetData` for non-parameter state. ABCompare keeps independent copies. The consumer owns the format and validation.
- `gallery/`: plugkit Gallery, an app showing every UI piece live by category (`scripts/gallery.sh` opens it; `render` writes `docs/gallery/*.png`, which `docs/COMPONENTS.md` embeds).
- `docs/HANDOFF.md`: how a session picks up an issue, branch and PR conventions, build commands, the suite's rules. `docs/adr/`: decisions every plugin shares.
- `docs/noise-reduction.md`: the noise-reduction roadmap as plugkit capabilities (drum-bleed gating, de-hum, broadband spectral denoise and noise profile capture, persistence and prepared updates, impulse removal): what exists, what is new, how each is implemented, and what research is needed first.

GateStage styles and the optional EnvelopeInset rise are described in `docs/GATE-STYLES.md`.

## Finding a piece

1. UI control or layout: `docs/COMPONENTS.md` (purpose, header, opt-in flags, a snippet).
2. Anything else: README.md's "Every header", one line per header. `scripts/header-index.test.sh` fails when a header is missing there, so a new header needs its line.
3. Terms: `GLOSSARY.md`. Use them in code, comments and PRs.

A new UI piece lands here with a header comment, a line in "Every header", a row in `docs/COMPONENTS.md`, a specimen in the Gallery (`gallery/Pages.cpp`, then `scripts/gallery.sh render` to refresh `docs/gallery/`), a test and a design-system entry. A changed look re-renders the Gallery in the same PR. Make it opt-in: extend an existing component with a setter rather than change how it draws for plugins already using it.

## Building and testing on Linux

`check.sh` refuses Linux ("macOS and Windows only"); CI runs it on macOS and Windows and is the gate. In the container you can still build and run the tests:

```
sudo apt-get install -y libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxcomposite-dev libasound2-dev \
  libfontconfig1-dev libgl1-mesa-dev libcurl4-openssl-dev libgtk-3-dev libwebkit2gtk-4.1-dev ninja-build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DFETCHCONTENT_SOURCE_DIR_JUCE=<a plugin>/build/_deps/juce-src -DFETCHCONTENT_SOURCE_DIR_CATCH2=<a plugin>/build/_deps/catch2-src
cmake --build build --target plugkit_plugin_tests plugkit_dsp_tests
env -u DISPLAY PLUGKIT_SCREENS=/tmp/shots ./build/tests/plugkit_plugin_tests "[.screens]"   # snapshots
PLUGKIT_GALLERY_BUILD=build scripts/gallery.sh render          # Gallery pages into docs/gallery/
PLUGKIT_GALLERY_BUILD=build scripts/gallery.sh render-all /tmp/gallery   # with hovered and disabled, for a PR
```

- Run headless with `env -u DISPLAY` (xvfb crashes). About 10 focus and accessibility cases always fail headless; only macOS CI decides those.
- Meter tests that wait on a falling level should fix the tick (`host.fixTickSeconds`), or they flake on slow runners.

## Conventions

- Plugins pin plugkit by tag or full 40-char commit on `main` in their `plugkit.conf` (`PLUGKIT_TAG=`), never a branch (ADR 0002). A plugkit change reaches a plugin only through that plugin's own pin-bump PR.
- Release notes and version tags: `docs/HANDOFF.md`, "Releases and tags"; record merged PRs in `CHANGELOG.md` under `Unreleased`.
- PR bodies follow `docs/HANDOFF.md`: Before, After, How, `Closes #N`. Attach screenshots for anything visible (project files under `plugkit/screenshots/<branch>/`).
- `check.sh docs` fails on code (not Markdown) citing a closed ticket or one the PR closes, and on a non-ASCII `TEST_CASE` title. Drop the `#N` when the ticket closes.
- pluginval picks a new random seed each run; replay with `--random-seed 0x...` (not `--seed`, which is ignored).
- GitHub rejects review requests to Pat (PRs are authored under Pat's account); set Pat as assignee instead.
- Stacked PRs: after the bottom one squash-merges, retarget the next to `main` and merge `main` into it; rebase rather than force-push over others' work.
- Many small draft `cover-...` test PRs exist; they are agents' coverage sweeps, not abandoned work.

## Where work is tracked

Topic trackers such as #499 (drum bleed) and #523 (noise1) exist. See `docs/HANDOFF.md` for the tracker links and pickup instructions. There is no repository-wide tracking issue.
