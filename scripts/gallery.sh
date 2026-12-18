#!/usr/bin/env bash
# plugkit Gallery: builds the gallery app (gallery/) and opens it, or renders its pages as PNGs.
#
#   scripts/gallery.sh                 build and open the gallery window (macOS: the .app; Linux: the binary)
#   scripts/gallery.sh render [dir]    write each page at rest as <dir>/<page>.png (default docs/gallery/, which
#                                      docs/COMPONENTS.md embeds); headless on Linux
#   scripts/gallery.sh verify dir [slug]  check all available editors or one product, e.g. noise1
#   scripts/gallery.sh render-all dir  every page at rest, hovered and disabled, for a PR's screenshots
#
# Builds into build-gallery/ (PLUGKIT_GALLERY_BUILD to change it), without the tests, so the first run only fetches
# JUCE. Needs CMake 3.28+ and a C++ compiler (Xcode's command line tools on a Mac); Ninja if installed.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
build="${PLUGKIT_GALLERY_BUILD:-$root/build-gallery}"
mode="${1:-open}"

generator=()
if command -v ninja > /dev/null; then
    generator=(-G Ninja)
fi
if [[ -n "${PLUGKIT_GALLERY_PLUGIN_ROOT+x}" ]]; then
    cmake -S "$root" -B "$build" "${generator[@]}" -DCMAKE_BUILD_TYPE=Release -DPLUGKIT_BUILD_TESTS=OFF \
        -DPLUGKIT_GALLERY_PLUGIN_ROOT:PATH="$PLUGKIT_GALLERY_PLUGIN_ROOT"
elif [[ ! -f "$build/CMakeCache.txt" ]]; then
    cmake -S "$root" -B "$build" "${generator[@]}" -DCMAKE_BUILD_TYPE=Release -DPLUGKIT_BUILD_TESTS=OFF
fi
cmake --build "$build" --config Release --target plugkit_gallery --parallel

artefacts="$build/gallery/plugkit_gallery_artefacts"
if [[ "$(uname)" == "Darwin" ]]; then
    app="$(find "$artefacts" -maxdepth 2 -name 'plugkit Gallery.app' -print -quit)"
    binary="$app/Contents/MacOS/plugkit Gallery"
else
    app=""
    binary="$(find "$artefacts" -maxdepth 2 -type f -name 'plugkit Gallery*' -print -quit)"
fi

case "$mode" in
    open)
        if [[ -n "$app" ]]; then
            open "$app"
        else
            "$binary"
        fi
        ;;
    verify)
        if ! grep -q '^PLUGKIT_GALLERY_PLUGIN_ROOT:PATH=.' "$build/CMakeCache.txt"; then
            echo "Set PLUGKIT_GALLERY_PLUGIN_ROOT to the directory containing your plugin checkouts." >&2
            exit 1
        fi
        flags=(--verify-editors "${2:-$build/live-editors}")
        [[ -n "${3:-}" ]] && flags+=(--page "$3")
        "$binary" "${flags[@]}"
        ;;
    render | render-all)
        out="${2:-$root/docs/gallery}"
        flags=(--render "$out" --scale 2)
        [[ "$mode" == "render" ]] && flags+=(--rest-only)
        # Headless on Linux: JUCE draws without a display (xvfb crashes it).
        if [[ "$(uname)" == "Linux" ]]; then
            env -u DISPLAY "$binary" "${flags[@]}"
        else
            "$binary" "${flags[@]}"
        fi
        ;;
    *)
        sed -n '2,10p' "$0"
        exit 1
        ;;
esac
