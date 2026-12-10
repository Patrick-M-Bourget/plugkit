#!/usr/bin/env bash
# Tests scripts/code-by-library.py's three pure functions: what an object path is put in, what a demangled
# symbol name is put in, and what a name in the symbol index is put in. It never touches a binary or a build.
# Run: scripts/check.sh hooks (by hand, or in a full check; never from a git hook).
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)

HERE="$here" python3 -I - <<'EOF'
import importlib.util
import os
import sys

here = os.environ["HERE"]
spec = importlib.util.spec_from_file_location("code_by_library", os.path.join(here, "code-by-library.py"))
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)
mod.PLUGIN = "demo"

failures = 0

def check(function, input_, want, got):
    global failures
    if got != want:
        print(f"FAIL: {function}({input_!r}): expected {want}, got {got}", file=sys.stderr)
        failures += 1

objects = [
    ("/b/CMakeFiles/demo_engine.dir/engine/src/Engine.cpp.o", "demo Engine"),
    ("/b/_deps/clap-juce-extensions-build/CMakeFiles/x.dir/a.cpp.o", "CLAP (clap-juce-extensions)"),
    ("/b/CMakeFiles/demo_plugin.dir/plugin/Editor.cpp.o", "demo Plugin Shell"),
    ("/b/x/modules/juce_dsp/juce_dsp.cpp.o", "juce_dsp"),
    ("/b/x/modules/juce_graphics/juce_graphics_Harfbuzz.cpp.o", "harfbuzz"),
    ("/b/x/modules/juce_audio_formats/juce_audio_formats_flac.cpp.o", "codec: flac"),
    ("C:\\b\\CMakeFiles\\demo_engine.dir\\engine\\Engine.cpp.obj", "demo Engine"),
]
for path, want in objects:
    check("bucket_of_object", path, want, mod.bucket_of_object(path))

names = [
    ("demo::Engine::process(float*)", "demo templates (by namespace)"),
    ("staple::Knob::paint(juce::Graphics&)", "demo templates (by namespace)"),
    ("juce::Array<int>::add(int)", "JUCE templates (by namespace)"),
    ("non-virtual thunk to juce::Component::~Component()", "JUCE templates (by namespace)"),
    ("___cxx_global_var_init.12", "static initialisers"),
    ("_GLOBAL__sub_I_Engine.cpp", "static initialisers"),
    ("void std::sort<juce::String*>(juce::String*, juce::String*)", "libc++ templates"),
    ("bool demo::Engine::isQuiet() const", "demo templates (by namespace)"),
    ("hb_font_create", "harfbuzz"),
    ("-[NSView foo]", "Objective-C"),
    ("mystery", "other"),
    ("demofoo::x()", "other"),
]
for name, want in names:
    check("bucket_by_name", name, want, mod.bucket_by_name(name))

index = {"_foo": {"juce_core"}, "_two": {"a", "b"}}
lookups = [
    ("_foo", "juce_core"),
    ("_foo.123", "juce_core"),
    ("_foo.1.2", "juce_core"),
    ("_bar", None),
    ("_two", None),
    ("_two.5", None),
    ("_foo.x", None),
]
for name, want in lookups:
    check("lookup", name, want, mod.lookup(index, name))

if failures:
    sys.exit(1)
print("code-by-library.py puts objects and symbols in the buckets it documents")
EOF
