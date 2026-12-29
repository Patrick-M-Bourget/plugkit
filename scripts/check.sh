#!/usr/bin/env bash
# Runs a plugin's checks, the ones its CI runs (a stage at a time) and the local-only paint time, on macOS or Windows
# (Git Bash). Run it from the plugin repository, which stays the working directory: <plugkit>/scripts/check.sh <stage>.
# The plugin's names, directories and settings come from its plugkit.conf (scripts/config.sh; plugkit's README.md,
# "Per-plugin config"); below, <name> is its PLUGIN_NAME, <product> its PRODUCT_NAME, <prefix> its VAR_PREFIX.
#
#   scripts/check.sh            docs, hooks, build, test, cpu, paint, tsan and validate (not null, which needs a ref)
#   scripts/check.sh docs       every doc section cited in code (docs/<file>.md, "<Section>") exists, GLOSSARY.md is the
#                               only glossary, no two ADRs share a number, CODING_STANDARDS.md shares plugkit's, the lab's
#                               ranges match the plugin's, code cites no closed ticket nor one the branch closes (README.md,
#                               "Ticket citations"), no test reads a saved state as raw bytes, runs timers itself, has a
#                               non-ASCII title, reads a <prefix> environment variable or opens a Graphics on an image
#                               outside the editor harness, and the design checks pass (design, below)
#   scripts/check.sh design     the editor keeps to the suite's one design system: in PLUGIN_DIR outside TOKENS_DIR, no
#                               colour, font, font size or corner radius is hard-coded, no class copies one of
#                               plugkit's UI library's, and no value is written without ValueText
#   scripts/check.sh colours    only the design checks' colours: no colour is hard-coded in PLUGIN_DIR outside TOKENS_DIR
#   scripts/check.sh hooks      the Claude Code worktree hook's, merge-on-green.sh's, the git pre-push hook's, the
#                               colours check's, the CPU A/B verdicts', the ticket-citation rule's, the docs ticket
#                               checks', close-ticket.sh's, the plugin config's, the README's needed keys', the plugkit
#                               pin check's, the install stage's, install-hooks.sh's, code-by-library.py's, tokens.json
#                               generation's and the new-plugin script's tests, against fakes and scratch repos, and
#                               that README.md lists every header (not run by git hooks, which run docs)
#   scripts/check.sh build      configure and build every format (macOS Universal / Windows x64),
#                               without link-time optimisation (<prefix>LTO=OFF; shipping builds keep its default, ON)
#   scripts/check.sh test       the tests (headed TEST_STEP, by default "Engine and Plugin Shell tests")
#   scripts/check.sh focus <re> build the test targets (TEST_TARGETS; configuring BUILD_DIR first if it isn't) and run
#                               the tests whose names match the regex; none matching fails
#   scripts/check.sh screens <dir>  build the tests and render every hidden [.screens] test into <dir> as PNGs, to
#                               compare with the rendered design prototype
#   scripts/check.sh cpu        the Engine's CPU load in every CPU scene against its budget (the plugin's performance
#                               doc, "CPU budget"); on a Mac busy with other work it measures nothing and exits 3
#   scripts/check.sh cpu <ref>  the CPU A/B (the performance doc, "CPU A/B"): builds <ref>'s Engine with this tree's
#                               CPU scenes in a temporary worktree, runs each scene through both builds in turn for 7
#                               rounds, and prints per scene the median after/before load ratio (above 1: this tree
#                               is slower), its min and max, and "slower", "faster" or "no clear change". Runs on a
#                               busy machine too, printing its load; a report: exits 0 whatever the verdicts
#   scripts/check.sh null <ref> the null check (the performance doc, "Null check"): builds <ref>'s render tool in a
#                               temporary worktree (removed on exit) and this tree's, renders every render scene through
#                               both Engines into BUILD_DIR/null, and prints each scene's worst deviation in dBFS, or
#                               "exact"; fails above -120 dBFS, or on a scene <ref> has that this tree hasn't
#   scripts/check.sh paint      the editor's paint time against its ceiling (the performance doc, "Paint time"); local
#                               only, not in CI; on a Mac busy with other work it measures nothing and exits 3
#   scripts/check.sh size       the shipping build's footprint (the performance doc, "Footprint"): each format's
#                               binary per architecture, as built and after strip -x; that the .dSYM beside each
#                               bundle carries the binary's UUIDs and resolves its entry point (fails otherwise);
#                               the VST3's code by library; and the heap one Engine holds, whose test fails above
#                               its ceiling. Not in CI. On Windows, the heap only
#   scripts/check.sh tsan       Engine tests under ThreadSanitizer (macOS only)
#   scripts/check.sh asan       the test targets (TEST_TARGETS) under AddressSanitizer and UndefinedBehaviorSanitizer
#                               (macOS only; not in the default run); where the toolchain's AddressSanitizer
#                               hangs at startup, it says so and runs UndefinedBehaviorSanitizer alone; with
#                               <prefix>REQUIRE_ASAN=1 (for a CI runner whose ASan works) it fails there instead
#   scripts/check.sh rtsan      Engine and Plugin Shell tests under RealtimeSanitizer, built with a clang++ that has it
#                               (LLVM 20 or later: Homebrew's llvm or llvm@<n>, or RTSAN_CXX); a realtime
#                               AllocationGuard's thread fails on any allocation, lock or blocking call (macOS only;
#                               not in the default run)
#   scripts/check.sh validate   pluginval (VST3, AU) at every sample rate the plugin supports (SAMPLE_RATES), auval,
#                               Sidechain routing (VST3, AU), clap-validator, AAX and Standalone built
#   scripts/check.sh install    build the VST3 and AU (Release, Universal) in BUILD_DIR-install, copy them into
#                               ~/Library/Audio/Plug-Ins over any older copy, run auval (AU_ID) and print the installed
#                               paths, the commit and the rm -rf line that uninstalls them, which validate needs first
#                               (macOS only; not in CI or the default run)
#
# BUILD_DIR (default build) and FETCHCONTENT_BASE_DIR (default .deps, or the main checkout's .deps in a linked
# worktree) can be overridden; CMake's
# CMAKE_C_COMPILER_LAUNCHER and CMAKE_CXX_COMPILER_LAUNCHER environment variables (sccache in CI) apply. Validators
# are downloaded into the dependencies folder with gh, which needs to be authenticated (GH_TOKEN in CI), and extracted
# with unzip on macOS and with Windows' own tar.exe on Windows, so Git Bash needs nothing installed.
#
# In a linked worktree sharing the main checkout's .deps, the first CMake run of any stage checks the plugkit it
# builds against: when the config sets PLUGKIT_TAG and .deps/plugkit-src is a git checkout, that checkout must be at
# the commit PLUGKIT_TAG names. Otherwise the stage stops, naming both versions, the folder and the two fixes
# (refresh the checkout, or set FETCHCONTENT_BASE_DIR to the worktree's own .deps). CI isn't checked.
#
# Copied from eq1's scripts/check.sh (eq1 at dbb1127), its names made the plugin's settings; listed in eq1#231.
set -euo pipefail
# Where it was called from, for a path given relative to it (screens <dir>).
CALLER_DIR=$PWD
# plugkit's checkout, for its helper scripts; the plugin repository's root is the working directory.
PLUGKIT_DIR=$(cd "$(dirname "$0")/.." && pwd)
cd "$(git rev-parse --show-toplevel 2> /dev/null || pwd)"
# shellcheck source=config.sh
source "$PLUGKIT_DIR/scripts/config.sh"
need PLUGIN_NAME
# The test executables' CMake targets, which every stage building the tests builds.
read -r -a test_targets <<< "${TEST_TARGETS:-${PLUGIN_NAME}_engine_tests ${PLUGIN_NAME}_plugin_tests}"

BUILD_DIR=${BUILD_DIR:-build}
# A linked worktree shares the main checkout's dependencies rather than fetching its own over a slow link.
common_dir=$(git rev-parse --path-format=absolute --git-common-dir 2> /dev/null || true)
main_checkout=${common_dir%/.git}
if [ -z "${FETCHCONTENT_BASE_DIR:-}" ] && [ -n "$common_dir" ] && [ "$main_checkout" != "$PWD" ] && [ -d "$main_checkout/.deps" ]; then
    DEPS=$main_checkout/.deps
    shared_deps=1
else
    DEPS=${FETCHCONTENT_BASE_DIR:-$PWD/.deps}
fi
PLUGINVAL_VERSION=v1.0.4
CLAP_VALIDATOR_VERSION=0.4.1
ARTEFACTS=$BUILD_DIR/${PLUGIN_DIR:-}/${PLUGIN_NAME}_artefacts/Release
ROUTING_CHECK=$BUILD_DIR/${TESTS_DIR:-}/${PLUGIN_NAME}_sidechain_routing_check_artefacts/Release/${PLUGIN_NAME}_sidechain_routing_check

case "$(uname -s)" in
    Darwin) os=macos ;;
    MINGW* | MSYS* | CYGWIN*) os=windows; DEPS=$(cygpath -m "$DEPS") ;;
    *) echo "$PLUGIN_NAME builds on macOS and Windows only" >&2; exit 1 ;;
esac

step() { printf '\n== %s\n' "$*"; }

# The editor harness (EDITOR_HARNESS), the one test file allowed what the docs check refuses elsewhere in TESTS_DIR:
# a pathspec leaving it out, and its name for messages.
harness_exclude() {
    [ -z "${EDITOR_HARNESS:-}" ] || printf ':!%s\n' "$EDITOR_HARNESS"
}
harness_name=${EDITOR_HARNESS:-the editor harness}

# A citation in code, docs/<file>.md, "<Section>", must name a doc that exists and a heading or bold
# label (**<Section>** or **<Section>:**) in it; a bare docs/<file>.md must name a doc that exists. A citation of
# another repository's doc names that repository first, <repo>'s docs/<file>.md (eq1's docs/dsp/filter-design.md),
# and isn't checked: only this repository's docs are here. One naming PLUGIN_NAME is this repository's, and is.
docs() {
    need VAR_PREFIX SOURCE_DIRS TESTS_DIR
    step "Doc references"
    local broken=0 ref file section exclude=()
    while IFS= read -r ref; do
        case "$ref" in
            "$PLUGIN_NAME's "*) ref=${ref#"$PLUGIN_NAME's "} ;;
            *"'s "*) continue ;;
        esac
        file=${ref%%,*}
        if [ ! -f "$file" ]; then
            echo "$ref: no such file" >&2
            broken=1
            continue
        fi
        [ "$ref" = "$file" ] && continue
        section=${ref#*, \"}
        section=${section%\"}
        if ! awk -v s="$section" '{ h = $0; sub (/^#+ /, "", h) } ($0 ~ /^#+ / && h == s) || index ($0, "**" s "**") || index ($0, "**" s ":**") { found = 1 } END { exit ! found }' "$file"; then
            echo "$ref: no such section" >&2
            broken=1
        fi
    done < <(git ls-files -z -- ':!*.md' | xargs -0 grep -hoE "([A-Za-z0-9_-]+'s )?docs/[A-Za-z0-9_./-]+\\.md(, \"[^\"]+\")?" | sort -u)
    # One glossary: GLOSSARY.md at the root (or the ones GLOSSARY-MAP.md lists). A copy elsewhere,
    # such as one bundled with a design handoff, goes stale.
    if [ ! -f GLOSSARY-MAP.md ]; then
        while IFS= read -r copy; do
            echo "$copy: a second glossary; GLOSSARY.md at the root is the only one" >&2
            broken=1
        done < <(git ls-files -- '*GLOSSARY.md' ':!GLOSSARY.md')
    fi
    # Each ADR has its own number. Two parallel branches can each take the next one; the second to
    # rebase onto main finds out here.
    local taken
    taken=$(git ls-files -- 'docs/adr/[0-9]*.md' | sed -E 's|docs/adr/([0-9]+)-.*|\1|' | sort | uniq -d)
    if [ -n "$taken" ]; then
        printf '%s\n' "$taken" | sed 's|^|docs/adr/|; s|$|-*: two ADRs share this number; renumber the newer one|' >&2
        broken=1
    fi
    while IFS= read -r ref; do exclude+=("$ref"); done < <(harness_exclude)
    # A saved state starts with a binary header, so its raw bytes never show the XML: a test that
    # searches them passes whatever was saved. Tests decode it with harness::savedState (the editor harness). Flagged:
    # toString on any block a file fills with getStateInformation, whatever the block is called.
    local raw file block
    raw=$(git grep -lE 'get(CurrentProgram)?StateInformation *\(' -- "$TESTS_DIR" | while IFS= read -r file; do
        grep -oE 'get(CurrentProgram)?StateInformation *\( *[A-Za-z_][A-Za-z0-9_]*' "$file" | sed -E 's/.*\( *//' | sort -u |
            while IFS= read -r block; do
                grep -nE "(^|[^A-Za-z0-9_.])$block *\. *toString *\(" "$file" | sed "s|^|$file:|" || true
            done
    done || true)
    if [ -n "$raw" ]; then
        printf '%s\n' "$raw" | sed "s|\$|: a saved state read as raw bytes; decode it with harness::savedState ($harness_name)|" >&2
        broken=1
    fi
    # A test waits for the editor's timers with harness::settle (the editor harness): a loop of
    # its own waits wall-clock time, which ends before the timers run on a loaded CI runner.
    local loops
    loops=$(git grep -n 'callPendingTimersSynchronously' -- "$TESTS_DIR" ${exclude[@]+"${exclude[@]}"} || true)
    if [ -n "$loops" ]; then
        printf '%s\n' "$loops" | sed "s|\$|: runs timers itself; wait with harness::settle ($harness_name)|" >&2
        broken=1
    fi
    # ctest hands a test's name to the test executable in the machine's code page, which on Windows
    # can't hold "…" or "–": a title with them matches no test there. Titles stay ASCII.
    local titles
    titles=$(LC_ALL=C git grep -nE '(TEST_CASE|SECTION) *\("[^"]*[^ -~]' -- "$TESTS_DIR" || true)
    if [ -n "$titles" ]; then
        printf '%s\n' "$titles" | sed 's/$/: a test title outside ASCII; ctest on Windows runs no test by that name/' >&2
        broken=1
    fi
    # Renders go through harness::writeSnapshot, the one reader of its environment variable, so a test
    # doesn't grow plumbing of its own for them again.
    local variables
    variables=$(git grep -nE "(getenv|getEnvironmentVariable) *\\( *\"$VAR_PREFIX" -- "$TESTS_DIR" ${exclude[@]+"${exclude[@]}"} || true)
    if [ -n "$variables" ]; then
        printf '%s\n' "$variables" | sed "s|\$|: reads a $VAR_PREFIX environment variable; write renders with harness::writeSnapshot ($harness_name)|" >&2
        broken=1
    fi
    # A pixel read while an image's Graphics is open sees nothing on Windows (Direct2D draws when the
    # context ends): tests draw on images through harness::paintImage, which closes it first.
    local graphics
    graphics=$(git grep -nE 'Graphics +[A-Za-z_]+ *[({] *[A-Za-z_]' -- "$TESTS_DIR" ${exclude[@]+"${exclude[@]}"} || true)
    if [ -n "$graphics" ]; then
        printf '%s\n' "$graphics" | sed "s|\$|: opens a Graphics on an image; draw with harness::paintImage ($harness_name)|" >&2
        broken=1
    fi
    # The lab measures over the plugin's parameter ranges; a copy that drifts from the plugin's
    # leaves part of the range unmeasured while the lab reports it covered. The plugin's are named once,
    # in the Engine's settings header (LAB_SETTINGS); the lab's in LAB_SCRIPT. LAB_RANGES names the ranges.
    local name lab plugin
    [ -z "${LAB_RANGES:-}" ] || need LAB_SCRIPT LAB_SETTINGS
    for name in ${LAB_RANGES:-}; do
        lab=$(grep -E "^$(printf '%s' "$name" | tr '[:lower:]' '[:upper:]')_RANGE = \(" "$LAB_SCRIPT" |
            sed -E 's/.*\(([^,]+), *([^)]+)\).*/\1 \2/')
        plugin=$(grep -E "^inline constexpr ParameterRange $name \{" "$LAB_SETTINGS" |
            sed -E 's/.*\{ *([^,]+), *([^ }]+) *\}.*/\1 \2/')
        if [ -z "$lab" ] || [ -z "$plugin" ] || ! awk -v a="$lab" -v b="$plugin" 'BEGIN { split (a, x, " "); split (b, y, " "); exit ! (x[1] == y[1] && x[2] == y[2]) }'; then
            echo "$LAB_SCRIPT: ${name}'s range reads '${lab}', $LAB_SETTINGS '${plugin}'; keep them equal" >&2
            broken=1
        fi
    done
    # Code points only at open tickets (the plugin's CODING_STANDARDS.md, "Comments and docs state current behaviour"):
    # a closed one is history, which belongs in commit messages. The tickets the current branch will close count as
    # closed too (scripts/closing-tickets.sh --branch: this repository's that its open PR closes, or the open issue its
    # name's leading number names), since its merge closes them. It asks GitHub, so it is skipped where gh isn't signed in; a repository
    # with no closed issue skips only the closed tickets.
    local closed closing stale= own
    if closed=$(gh issue list --state closed --limit 2000 --json number --jq '.[].number' 2>/dev/null); then
        if [ -n "$closed" ]; then
            # shellcheck disable=SC2086 # one ticket number per word
            stale=$("$PLUGKIT_DIR/scripts/cited-tickets.sh" $closed | sed -E 's/:(#[0-9]+)$/: points at closed ticket \1/' || true)
            if [ -n "$stale" ]; then
                printf '%s\n' "$stale" | sed 's/$/; say what the code does now, or point at an open ticket/' >&2
                broken=1
            fi
        else
            echo "No issue here is closed, so none to check"
        fi
        if ! closing=$("$PLUGKIT_DIR/scripts/closing-tickets.sh" --branch 2>/dev/null); then
            echo "Skipped the closing-ticket check: could not read which tickets this branch closes"
            closing=
        fi
        # shellcheck disable=SC2086 # one ticket number per word
        own=$("$PLUGKIT_DIR/scripts/cited-tickets.sh" $closing |
            sed -E 's/:(#[0-9]+)$/: points at \1, which this branch closes; say what the code does now/' || true)
        if [ -n "$own" ]; then
            printf '%s\n' "$own" >&2
            broken=1
        fi
        if [ -z "$stale$own" ]; then
            if [ -n "$closing" ]; then
                # shellcheck disable=SC2086 # one ticket number per word
                closing=$(printf '#%s, ' $closing)
                echo "Code points at no closed ticket, nor at one this branch closes (${closing%, })"
            else
                echo "Code points at no closed ticket"
            fi
        fi
    else
        echo "Skipped the closed- and closing-ticket checks: gh isn't signed in"
    fi
    coding_standards || broken=1
    [ "$broken" = 0 ] && echo "Every cited doc and section exists, every ADR has its own number, CODING_STANDARDS.md shares plugkit's, no test reads a saved state as raw bytes or a $VAR_PREFIX environment variable or opens a Graphics on an image, tests wait with harness::settle and have ASCII titles, the lab's parameter ranges match the plugin's"
    return "$broken"
}

# The plugin's CODING_STANDARDS.md is plugkit's, the checkout this script runs from (the pinned tag), byte for byte,
# and then, after a blank line, its own rules under the marker heading "## <PLUGIN_NAME>'s own rules"
# (plugkit's README.md, "Coding standards").
coding_standards() {
    local ours=$PLUGKIT_DIR/CODING_STANDARDS.md marker="## $PLUGIN_NAME's own rules" line
    if [ ! -f CODING_STANDARDS.md ]; then
        echo "$PWD has no CODING_STANDARDS.md: copy plugkit's at the pinned tag, cp $ours CODING_STANDARDS.md" >&2
        return 1
    fi
    # Run on plugkit itself, the file is the shared part, which no plugin's section follows.
    if [ CODING_STANDARDS.md -ef "$ours" ]; then
        if grep -nE "^## .+'s own rules$" CODING_STANDARDS.md | sed 's/$/: plugkit'"'"'s CODING_STANDARDS.md is the shared part only; a plugin'"'"'s own rules go in its copy/' >&2; then
            return 1
        fi
        return
    fi
    line=$(grep -nxF -- "$marker" CODING_STANDARDS.md | head -1 | cut -d: -f1)
    if [ -z "$line" ]; then
        cmp -s CODING_STANDARDS.md "$ours" && return
        echo "CODING_STANDARDS.md isn't plugkit's at the pinned tag ($ours), and has no '$marker' section:" \
            "copy plugkit's, cp $ours CODING_STANDARDS.md, and put the plugin's own rules under '$marker'" >&2
        return 1
    fi
    if [ "$line" -gt 2 ] && [ -z "$(sed -n "$((line - 1))p" CODING_STANDARDS.md)" ] &&
        cmp -s <(head -n "$((line - 2))" CODING_STANDARDS.md) "$ours"; then
        return
    fi
    echo "CODING_STANDARDS.md: the part above '$marker' isn't plugkit's at the pinned tag ($ours), then a blank line." \
        "Copy plugkit's, keeping the plugin's own rules:" \
        "{ cat $ours; echo; sed -n \"/^$marker\$/,\\\$p\" CODING_STANDARDS.md; } > CODING_STANDARDS.md.new && mv CODING_STANDARDS.md.new CODING_STANDARDS.md" >&2
    return 1
}

# The worktree hook (.claude/hooks/one-branch-per-worktree.sh), scripts/merge-on-green.sh, the pre-push
# hook (.githooks/pre-push) and the other scripts in plugkit's checkout, against their cases.
hooks() {
    step "Worktree hook"
    "$PLUGKIT_DIR/.claude/hooks/one-branch-per-worktree.test.sh"
    step "Merge on green"
    "$PLUGKIT_DIR/scripts/merge-on-green.test.sh"
    step "Pre-push hook"
    "$PLUGKIT_DIR/scripts/pre-push.test.sh"
    step "Colours check"
    "$PLUGKIT_DIR/scripts/colours.test.sh"
    step "CPU A/B verdicts"
    "$PLUGKIT_DIR/scripts/cpu-ab.test.sh"
    step "Ticket citations"
    "$PLUGKIT_DIR/scripts/cited-tickets.test.sh"
    step "Closed and closing tickets"
    "$PLUGKIT_DIR/scripts/closing-tickets.test.sh"
    step "Close a ticket"
    "$PLUGKIT_DIR/scripts/close-ticket.test.sh"
    step "Plugin config"
    "$PLUGKIT_DIR/scripts/plugin-config.test.sh"
    step "Needed keys"
    "$PLUGKIT_DIR/scripts/needed-by.test.sh"
    step "plugkit pin"
    "$PLUGKIT_DIR/scripts/plugkit-pin.test.sh"
    step "Install stage"
    "$PLUGKIT_DIR/scripts/install.test.sh"
    step "Install hooks"
    "$PLUGKIT_DIR/scripts/install-hooks.test.sh"
    step "Code by library"
    "$PLUGKIT_DIR/scripts/code-by-library.test.sh"
    step "New-plugin script"
    "$PLUGKIT_DIR/scripts/new-plugin.test.sh"
    step "Header index"
    "$PLUGKIT_DIR/scripts/header-index.test.sh"
    step "Shared UI theme colours"
    bash "$PLUGKIT_DIR/scripts/gallery-theme.test.sh"
    step "Shared UI font sizes"
    bash "$PLUGKIT_DIR/scripts/font-audit.test.sh"
    step "Staple tokens JSON"
    "$PLUGKIT_DIR/scripts/tokens-json.test.sh"
}

# The suite's one design system (plugkit's design-system/README.md): every plugin's editor takes its colours, fonts,
# font sizes, corner radii, shared controls and value text from the UI kit, so no plugin drifts from the others. Five checks, each
# over the files git tracks in PLUGIN_DIR outside TOKENS_DIR (the plugin's own tokens header, the one place it may write
# such a value). A library with no Plugin Shell (plugkit itself) leaves PLUGIN_DIR out, and the checks are skipped. The
# spellings caught are in scripts/colours.test.sh.
#
# colours: every colour comes from a token (TOKENS_DIR's Tokens.h, or the kit's): a colour written as a number
# (Colour (0xff..), Colour (255, ..), Colour (0.5f, ..), a named Colour declared from one, any case of 0x), made by a
# Colour:: factory (fromRGB, fromFloatRGBA, fromString, greyLevel, ..), or a named juce::Colours one.
design_files() {
    git ls-files -z -- "$PLUGIN_DIR" ${TOKENS_DIR:+":!$TOKENS_DIR"}
}

design_report() {
    local found=$1 what=$2
    printf '%s\n' "$found" | sed "s|\$|  <- $what|" >&2
}

colours() {
    step "Colours from tokens"
    if [ -z "${PLUGIN_DIR:-}" ]; then
        echo "Skipped the colours check: no PLUGIN_DIR, so no Plugin Shell to check"
        return
    fi
    # shellcheck source=theme-patterns.sh
    source "$PLUGKIT_DIR/scripts/theme-patterns.sh"
    local found tokens=${TOKENS_DIR:+${TOKENS_DIR%/}/}Tokens.h
    found=$(design_files | xargs -0 grep -HnE "$raw_colour" || true)
    if [ -n "$found" ]; then
        design_report "$found" "hard-coded colour: use a token from $tokens or plugkit/ui/staple/Tokens.h"
        return 1
    fi
    found=$(design_files | xargs -0 grep -HnE "$fixed_decoration|$local_style" || true)
    if [ -n "$found" ]; then
        design_report "$found" "fixed UI styling: use LookAndFeel theme roles and shared hover/readout tokens"
        return 1
    fi
    echo "Every colour in $PLUGIN_DIR/ ${TOKENS_DIR:+outside $TOKENS_DIR }comes from a token"
}

# fonts: every font is Staple's (staple::font, staple::labelFont, staple::capsLabelFont, staple::sectionTitleFont) at
# a size token (tokens::size::fs1 to fs5): no juce::Font or FontOptions made in the editor, no typeface loaded, no font
# resized where it is made (labelFont().withHeight, withPointHeight), and no staple::font at a number. A font kept in a
# variable and resized later (f.withHeight, f.setHeight) isn't caught: juce::Rectangle has the same names.
fonts() {
    step "Fonts from Staple"
    if [ -z "${PLUGIN_DIR:-}" ]; then
        echo "Skipped the fonts check: no PLUGIN_DIR, so no Plugin Shell to check"
        return
    fi
    local found
    found=$(design_files |
        xargs -0 grep -HnE '(^|[^A-Za-z0-9_:])(juce::)?Font *[({] *[^)} ]|FontOptions *[({]|Typeface::create|createSystemTypefaceFor|[Ff]ont[A-Za-z]*\(\)\.with(Point)?Height *\(|\.setFont *\( *[0-9.]|staple::font *\( *[0-9.]|(^|[^A-Za-z0-9_])font *\( *[0-9.]+f? *[,)]' || true)
    if [ -n "$found" ]; then
        design_report "$found" "font outside Staple: use staple::font with a tokens::size::fs token"
        return 1
    fi
    echo "Every font in $PLUGIN_DIR/ ${TOKENS_DIR:+outside $TOKENS_DIR }is Staple's at a size token"
}

# radii: every rounded corner's radius is a token (tokens::size::r1 to r3, the plugin's own) or comes from the shape
# (height / 2, a pill): no number as the radius of fillRoundedRectangle, drawRoundedRectangle (its last number, the
# line's thickness, may stay) or Path::addRoundedRectangle.
radii() {
    step "Corner radii from tokens"
    if [ -z "${PLUGIN_DIR:-}" ]; then
        echo "Skipped the radii check: no PLUGIN_DIR, so no Plugin Shell to check"
        return
    fi
    local found
    found=$(design_files |
        xargs -0 grep -HnE '(fill|add)RoundedRectangle *\(.*, *[0-9]+(\.[0-9]*)?f? *\) *;|drawRoundedRectangle *\(.*, *[0-9]+(\.[0-9]*)?f? *, *[^,()]+\) *;' || true)
    if [ -n "$found" ]; then
        design_report "$found" "hard-coded corner radius: use tokens::size::r1, r2 or r3, or a token of the plugin's"
        return 1
    fi
    echo "Every corner radius in $PLUGIN_DIR/ ${TOKENS_DIR:+outside $TOKENS_DIR }comes from a token"
}

# copies: no class or struct at namespace level in PLUGIN_DIR has the name of one at namespace level in plugkit's UI
# library (ui/plugkit/), unless its file uses that very class of the kit's (comp1's GlobalBypassFade, which derives from
# the kit's to bind it to its own parameter, and its LevelRing, which feeds the kit's a reading of comp1's level
# history): a control the kit has is used from the kit, not copied, so the suite keeps one version of it.
copies() {
    step "No copies of the kit's controls"
    if [ -z "${PLUGIN_DIR:-}" ]; then
        echo "Skipped the copies check: no PLUGIN_DIR, so no Plugin Shell to check"
        return
    fi
    local kit=$PLUGKIT_DIR/ui/plugkit kit_names found=""
    kit_names=$(grep -rhoE '^(class|struct) +[A-Z][A-Za-z0-9_]* *(final)? *[:{]?' --include='*.h' "$kit" |
        sed -E 's/^(class|struct) +([A-Za-z0-9_]+).*/\2/' | sort -u)
    local file line name
    while IFS= read -r -d '' file; do
        case $file in *.h | *.cpp) ;; *) continue ;; esac
        while IFS= read -r line; do
            name=$(sed -E 's/^[0-9]+:(class|struct) +([A-Za-z0-9_]+).*/\2/' <<< "$line")
            grep -qxF "$name" <<< "$kit_names" || continue
            grep -qE "(staple|plugkit::ui[A-Za-z0-9_:]*)::$name([^A-Za-z0-9_]|$)" "$file" && continue
            found+="$file:$line"$'\n'
        done < <(grep -nE '^(class|struct) +[A-Z][A-Za-z0-9_]* *(final)? *[:{]?' "$file" | grep -vE '^[0-9]+:(class|struct) +[A-Za-z0-9_]+ *;')
    done < <(design_files)
    if [ -n "$found" ]; then
        design_report "${found%$'\n'}" "a copy of plugkit's own: use the kit's (ui/plugkit/), or move what differs into it"
        return 1
    fi
    echo "No class in $PLUGIN_DIR/ copies one of plugkit's UI library"
}

# numbers: every value the editor writes is written by plugkit::ui's ValueText (plugkit/ui/ValueText.h), in eq1's style,
# so a readout reads the same in every plugin: no number turned into text with decimals of the plugin's choosing
# (juce::String (value, 2), String::formatted, toDecimalStringWithSignificantFigures, snprintf, std::to_string,
# std::format). The text a host shows for a parameter (a line with withStringFromValueFunction) is the plugin's own.
numbers() {
    step "Values written by ValueText"
    if [ -z "${PLUGIN_DIR:-}" ]; then
        echo "Skipped the numbers check: no PLUGIN_DIR, so no Plugin Shell to check"
        return
    fi
    local found
    found=$(design_files |
        xargs -0 grep -HnE '(^|[^A-Za-z0-9_])String *\( *[^,()"]+(\([^()]*\))?[^,()"]*, *[0-9]+ *(, *(true|false) *)?\)|toDecimalStringWithSignificantFigures|String::formatted|snprintf|std::to_string|std::format *\(' |
        grep -v 'withStringFromValueFunction' || true)
    if [ -n "$found" ]; then
        design_report "$found" "a number written by hand: use plugkit/ui/ValueText.h, or add the format there"
        return 1
    fi
    echo "Every value in $PLUGIN_DIR/ ${TOKENS_DIR:+outside $TOKENS_DIR }is written by ValueText"
}

# The five design checks together; each runs, and the stage fails if any did.
design() {
    local failed=0
    colours || failed=1
    fonts || failed=1
    radii || failed=1
    copies || failed=1
    numbers || failed=1
    return $failed
}

# A CMake build folder keeps the generator it was made with, and refuses another. The dependencies'
# own build folders (FetchContent subbuilds, juceaide) are caches: one made with another generator
# (a restored CI cache, or a switch between Ninja and Visual Studio) is deleted and rebuilt. The main
# build folder isn't deleted unasked.
match_generator() {
    local generator=$1 cache made
    for cache in "$DEPS"/*/CMakeCache.txt "$DEPS"/*/*/CMakeCache.txt; do
        [ -f "$cache" ] || continue
        made=$(sed -n 's/^CMAKE_GENERATOR:INTERNAL=//p' "$cache")
        if [ -n "$made" ] && [ "${made#"$generator"}" = "$made" ]; then
            echo "$(dirname "$cache") was made with $made, not $generator: deleting it to rebuild"
            rm -rf "$(dirname "$cache")"
        fi
    done
    if [ -f "$BUILD_DIR/CMakeCache.txt" ]; then
        made=$(sed -n 's/^CMAKE_GENERATOR:INTERNAL=//p' "$BUILD_DIR/CMakeCache.txt")
        if [ "${made#"$generator"}" = "$made" ]; then
            echo "$BUILD_DIR was made with $made, not $generator: delete it, or set BUILD_DIR, and run again" >&2
            exit 1
        fi
    fi
}

# The plugkit a build compiles against is the dependencies folder's checkout, DEPS/plugkit-src. A linked worktree
# shares the main checkout's, which CMake configured for the main checkout and doesn't fetch again when the
# worktree's PLUGKIT_TAG moves on: the build then fails on whatever plugkit changed since. So there, before CMake
# first runs, the checkout must be at the commit PLUGKIT_TAG names. Elsewhere (the main checkout, an explicit
# FETCHCONTENT_BASE_DIR, CI) a changed pin reconfigures and CMake fetches it. Nothing is checked without a
# PLUGKIT_TAG (plugkit's own repository) or without a git checkout there (before CMake has fetched one). Its
# messages go to the script's own stderr (fd 3): a stage may send CMake's output to a log.
exec 3>&2
pinned_plugkit() {
    local tag=${PLUGKIT_TAG:-} src=$DEPS/plugkit-src at pinned version fetch
    [ -n "${shared_deps:-}" ] && [ -z "${GITHUB_ACTIONS:-}" ] && [ -n "$tag" ] && [ -e "$src/.git" ] || return 0
    at=$(git -C "$src" rev-parse --verify --quiet HEAD) || return 0
    pinned=$(git -C "$src" rev-parse --verify --quiet "$tag^{commit}" || true)
    [ "$at" = "$pinned" ] && return
    version=$(git -C "$src" describe --tags --always HEAD)
    if [ -n "$pinned" ]; then
        echo "$src isn't at $tag, which $plugkit_config pins: it is at $version ($at)." >&3
    else
        echo "$src has no $tag, which $plugkit_config pins: it is at $version ($at)." >&3
    fi
    # A pin is a release tag, fetched as a tag so that it names the commit here, or a full commit hash.
    if [[ $tag =~ ^[0-9a-f]{40}$ ]]; then fetch="origin '$tag'"; else fetch="origin tag '$tag'"; fi
    echo "This worktree shares the main checkout's dependencies, which CMake doesn't fetch again here. Either:" >&3
    echo "  refresh it: git -C '$src' fetch --quiet --depth 1 $fetch && git -C '$src' checkout --quiet '$tag'" >&3
    echo "  or build with the worktree's own dependencies: FETCHCONTENT_BASE_DIR=$PWD/.deps $0 $stage" >&3
    exit 1
}

# Every stage runs CMake through here, so each checks the plugkit it builds against before CMake first runs.
cmake() {
    if [ -z "${plugkit_pin_checked:-}" ]; then
        pinned_plugkit
        plugkit_pin_checked=1
    fi
    command cmake "$@"
}

# Configures a source tree into a build folder the way CI builds: Release, without link-time
# optimisation or stripping (its binaries keep their symbols), sharing the dependencies. The main build
# is build(); the null check configures <ref>'s.
configure() {
    need VAR_PREFIX
    local source=$1 build=$2
    shift 2
    if [ "$os" = macos ]; then
        match_generator Ninja
        cmake -S "$source" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" \
            "-D${VAR_PREFIX}LTO=OFF" "-D${VAR_PREFIX}STRIP=OFF" "-DFETCHCONTENT_BASE_DIR=$DEPS" "$@"
    elif command -v cl > /dev/null; then
        # In an MSVC developer environment (CI sets one up), Ninja compiles every file in parallel.
        match_generator Ninja
        cmake -S "$source" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release "-D${VAR_PREFIX}LTO=OFF" "-D${VAR_PREFIX}STRIP=OFF" \
            "-DFETCHCONTENT_BASE_DIR=$DEPS" "$@"
    else
        # Without one, Visual Studio finds the compiler itself.
        match_generator "Visual Studio"
        cmake -S "$source" -B "$build" -A x64 "-D${VAR_PREFIX}LTO=OFF" "-D${VAR_PREFIX}STRIP=OFF" "-DFETCHCONTENT_BASE_DIR=$DEPS" "$@"
    fi
}

build() {
    step "Build ($os)"
    configure . "$BUILD_DIR"
    cmake --build "$BUILD_DIR" --config Release --parallel
}

# In parallel, as the pre-commit hook runs them: the CPU budget, which needs the machine to itself,
# is its own step.
run_tests() {
    step "${TEST_STEP:-Engine and Plugin Shell tests}"
    ctest --test-dir "$BUILD_DIR" -C Release -j 8 --output-on-failure
}

# A test filter that matches nothing is an error here, not a silent pass. Its output goes to a log, as
# the hooks' does: the summary on success; CMake's or the compiler's errors, or the failing tests' output, on failure.
# It builds TEST_TARGETS, configuring BUILD_DIR first, as build does, when nothing has yet.
focus() {
    # Here, not only in configure, whose messages go to the log.
    need VAR_PREFIX
    step "Tests matching $1"
    local log=$BUILD_DIR/focus.log
    mkdir -p "$BUILD_DIR"
    : > "$log"
    if [ ! -f "$BUILD_DIR/CMakeCache.txt" ] && ! configure . "$BUILD_DIR" >> "$log" 2>&1; then
        grep -E 'Error|error' "$log" >&2
        echo "Configure failed; log in $log" >&2
        return 1
    fi
    if ! cmake --build "$BUILD_DIR" --config Release --parallel --target "${test_targets[@]}" >> "$log" 2>&1; then
        grep -E 'error|FAILED:' "$log" >&2
        echo "Build failed; log in $log" >&2
        return 1
    fi
    if ! ctest --test-dir "$BUILD_DIR" -C Release -R "$1" --no-tests=error -j 8 --output-on-failure >> "$log" 2>&1; then
        sed -n '/^Test project/,$p' "$log" | grep -vE '^ +Start +[0-9]+:|Test +#[0-9]+: .* Passed' >&2
        echo "Log in $log" >&2
        return 1
    fi
    grep -E '^[0-9]+% tests passed' "$log"
}

# Every hidden [.screens] test's renders, written into one folder by harness::writeSnapshot.
# A tag matching no test fails rather than writing nothing.
screens() {
    need VAR_PREFIX TESTS_DIR
    local dir=$1
    case "$dir" in
        /* | [A-Za-z]:*) ;;
        *) dir=$CALLER_DIR/$dir ;;
    esac
    step "Renders into $dir"
    mkdir -p "$dir"
    dir=$(cd "$dir" && pwd)
    tagged "[.screens]"
    local exe
    for exe in "${tagged_exes[@]}"; do
        env "${VAR_PREFIX}SCREENS=$dir" "$exe" --warn UnmatchedTestSpec "[.screens]"
    done
    ls "$dir"
}

# Builds the test targets and lists, in tagged_exes, the executables holding tests that match a Catch2 test spec
# (a tag); none holding one fails, rather than running nothing.
tagged() {
    local target exe
    tagged_exes=()
    cmake --build "$BUILD_DIR" --config Release --parallel --target "${test_targets[@]}" || return
    for target in "${test_targets[@]}"; do
        exe=$(test_exe "$target")
        [ -z "$("$exe" --list-tests --verbosity quiet "$1")" ] || tagged_exes+=("$exe")
    done
    if [ "${#tagged_exes[@]}" = 0 ]; then
        echo "No test in ${test_targets[*]} matches $1" >&2
        return 1
    fi
}

# Timings taken while the machine is busy (other builds, other agents) measure the machine, not the plugin:
# a timing stage refuses, saying why, rather than report a false overrun. GitHub's own runners are quiet, so
# CI there always measures; a self-hosted runner (README.md, "A plugin's CI") shares its Mac, so it checks.
busy() {
    [ "$os" = macos ] || return 1
    [ -z "${GITHUB_ACTIONS:-}" ] || [ "${RUNNER_ENVIRONMENT:-}" = self-hosted ] || return 1
    local load cores
    load=$(sysctl -n vm.loadavg | awk '{ print $2 }')
    cores=$(sysctl -n hw.ncpu)
    awk -v l="$load" -v c="$cores" 'BEGIN { exit ! (l > c / 2) }' || return 1
    echo "Machine busy (load $load on $cores cores): $1" >&2
}

# A test executable built in BUILD_DIR/TESTS_DIR (in its Release folder with Visual Studio).
test_exe() {
    need TESTS_DIR
    local exe=$BUILD_DIR/$TESTS_DIR/$1
    [ "$os" = windows ] && [ ! -f "$exe.exe" ] && exe=$BUILD_DIR/$TESTS_DIR/Release/$1
    printf '%s\n' "$exe"
}

# On its own, after the tests: timings taken while anything else runs are meaningless.
cpu() {
    step "CPU budget"
    busy "CPU budget not measured; CI measures it on every PR" && return 3
    # `all` calls cpu under ||, where set -e is off: return a failed build rather than time a stale exe.
    cmake --build "$BUILD_DIR" --config Release --parallel --target "${PLUGIN_NAME}_cpu_budget" || return
    local exe out status=0
    exe=$(test_exe "${PLUGIN_NAME}_cpu_budget")
    out=$("$exe") || status=$?
    printf '%s\n' "$out"
    # In CI the numbers also go to the job summary and as annotations: once the job ends, one API call
    # (check-runs/<job>/annotations) reads them without downloading the log.
    if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
        printf '### CPU budget (%s)\n\n```\n%s\n```\n' "$os" "$out" >> "$GITHUB_STEP_SUMMARY"
    fi
    if [ -n "${GITHUB_ACTIONS:-}" ]; then
        grep 'kHz' <<< "$out" | while IFS= read -r line; do echo "::notice title=CPU budget ($os)::$line"; done
    fi
    return "$status"
}

# <ref> checked out in a temporary worktree, work/src, and configured into work/build the way this tree is
# built (same compiler and flags) with the Engine and the test tools only, no Plugin Shell, so a difference
# between the two builds is the source's. Called in a subshell (null, cpu_ab): it sets an EXIT trap that
# removes the worktree and its build. With a function name as third argument, that function is called
# with the worktree's path before configuring, to change its sources.
ref_tree() {
    local ref=$1 work=$2 prepare=${3:-}
    if ! git rev-parse --verify --quiet "$ref^{commit}" > /dev/null; then
        echo "no such ref: $ref" >&2
        exit 1
    fi
    git worktree remove --force "$work/src" 2> /dev/null || rm -rf "$work/src"
    # shellcheck disable=SC2064 # work is expanded now, on purpose
    trap "git worktree remove --force '$work/src' 2> /dev/null || true; rm -rf '$work/src' '$work/build'" EXIT
    git worktree add --quiet --detach "$work/src" "$ref"
    [ -z "$prepare" ] || "$prepare" "$work/src"
    configure "$work/src" "$work/build" "-D${VAR_PREFIX}BUILD_PLUGIN=OFF" > "$work/configure.log" 2>&1 || { cat "$work/configure.log" >&2; exit 1; }
}

# Both trees' render tools (TESTS_DIR/render/RenderTool.cpp) render the same scenes; this tree's compares
# them. <ref> is built by ref_tree under BUILD_DIR/null.
null() (
    local ref=$1 work=$BUILD_DIR/null
    need VAR_PREFIX TESTS_DIR
    step "Null check against $ref"
    mkdir -p "$work"
    work=$(cd "$work" && pwd)
    rm -rf "$work/current" "$work/ref"
    ref_tree "$ref" "$work" null_needs_render_tool
    cmake --build "$work/build" --config Release --parallel --target "${PLUGIN_NAME}_render"
    cmake --build "$BUILD_DIR" --config Release --parallel --target "${PLUGIN_NAME}_render"
    "$(BUILD_DIR=$work/build test_exe "${PLUGIN_NAME}_render")" render "$work/ref"
    "$(test_exe "${PLUGIN_NAME}_render")" render "$work/current"
    "$(test_exe "${PLUGIN_NAME}_render")" compare "$work/current" "$work/ref"
)

null_needs_render_tool() {
    if [ ! -f "$1/$TESTS_DIR/render/RenderTool.cpp" ]; then
        echo "null: the ref has no render tool ($TESTS_DIR/render/RenderTool.cpp); compare against a ref that has one" >&2
        exit 1
    fi
}

# The CPU A/B (the performance doc, "CPU A/B"): this tree's CPU budget executable against <ref>'s, scene by
# scene, the two alternating so that a busy machine's load hits both alike. A report, not a gate: it runs
# whatever the load and exits 0 whatever the verdicts.
cpu_ab_rounds=7          # rounds; each runs every scene once on each side, the side going first swapped every round
cpu_ab_seconds=1         # wall-clock seconds each run is timed for
cpu_ab_rate=48000        # sample rate, Hz
cpu_ab_min_change=0.03   # a verdict needs the median after/before ratio at least this far from 1 ...
cpu_ab_min_agree=6       # ... and at least this many rounds going the same way

# <ref> is built by ref_tree under BUILD_DIR/cpu-ab with this tree's CPU scenes (TESTS_DIR/cpu/ and
# TESTS_DIR/engine/Measure.h copied over its own), so both sides run the same scenes and only the Engine differs.
cpu_ab() (
    local ref=$1 work=$BUILD_DIR/cpu-ab
    need VAR_PREFIX TESTS_DIR
    step "CPU A/B against $ref"
    mkdir -p "$work"
    work=$(cd "$work" && pwd)
    ref_tree "$ref" "$work" cpu_ab_scenes
    cmake --build "$work/build" --config Release --parallel --target "${PLUGIN_NAME}_cpu_budget" > "$work/build.log" 2>&1 || {
        grep -E 'error|FAILED:' "$work/build.log" >&2
        echo "cpu: this tree's CPU scenes don't build against $ref's Engine; log in $work/build.log" >&2
        exit 1
    }
    cmake --build "$BUILD_DIR" --config Release --parallel --target "${PLUGIN_NAME}_cpu_budget"
    local after before scenes round scene name first second a b
    after=$(test_exe "${PLUGIN_NAME}_cpu_budget")
    before=$(BUILD_DIR=$work/build test_exe "${PLUGIN_NAME}_cpu_budget")
    scenes=$("$after" scenes | tr -d '\r')
    echo "Load before: $(load_average)"
    : > "$work/loads.tsv"
    for round in $(seq "$cpu_ab_rounds"); do
        scene=0
        while IFS= read -r name; do
            if [ $((round % 2)) = 1 ]; then first=$after second=$before; else first=$before second=$after; fi
            a=$("$first" run "$scene" "$cpu_ab_rate" "$cpu_ab_seconds" | tr -d '\r')
            b=$("$second" run "$scene" "$cpu_ab_rate" "$cpu_ab_seconds" | tr -d '\r')
            [ "$first" = "$after" ] || { local t=$a; a=$b; b=$t; }
            printf '%s\t%s\t%s\n' "$name" "$a" "$b" >> "$work/loads.tsv"
            scene=$((scene + 1))
        done <<< "$scenes"
        echo "Round $round of $cpu_ab_rounds done"
    done
    echo "Load after: $(load_average)"
    printf '\nAfter/before CPU load ratio per scene, %s rounds of %s s at %s Hz (above 1: slower than %s)\n' \
        "$cpu_ab_rounds" "$cpu_ab_seconds" "$cpu_ab_rate" "$ref"
    awk -F '\t' -v min_change="$cpu_ab_min_change" -v min_agree="$cpu_ab_min_agree" -f "$PLUGKIT_DIR/scripts/cpu-ab.awk" "$work/loads.tsv"
    echo "Each run's loads: $work/loads.tsv (scene, after, before)"
)

cpu_ab_scenes() {
    rm -rf "$1/$TESTS_DIR/cpu"
    cp -R "$TESTS_DIR/cpu" "$1/$TESTS_DIR/cpu"
    cp "$TESTS_DIR/engine/Measure.h" "$1/$TESTS_DIR/engine/Measure.h"
}

# The 1-minute load average and the core count, where the system reports them.
load_average() {
    if [ "$os" = macos ]; then
        echo "$(sysctl -n vm.loadavg | awk '{ print $2 }') on $(sysctl -n hw.ncpu) cores"
    else
        echo "not reported on $os"
    fi
}

# The editor drawing a busy frame at 2x, from the hidden [paint] test, which fails above its ceiling.
# Local only: CI has no step for it.
paint() {
    step "Paint time"
    busy "paint time not measured" && return 3
    # `all` calls paint under ||, where set -e is off: return a failed build rather than time a stale exe.
    tagged "[paint]" || return
    local exe
    for exe in "${tagged_exes[@]}"; do
        "$exe" "[paint]" || return
    done
}

# A sanitizer build compiles the dependencies with its own flags, so it builds them in its own folder,
# <dependencies>/<sanitizer>: a dependency build folder that builds with two sets of flags (Catch2's,
# shared by every worktree) leaves the other builds' links failing. The sources already fetched stay
# shared. A sanitizer stage configures with "${sanitizer_deps[@]}" in place of -DFETCHCONTENT_BASE_DIR.
sanitizer_deps() {
    local src name
    sanitizer_deps=(--no-warn-unused-cli "-DFETCHCONTENT_BASE_DIR=$DEPS/$1")
    for src in "$DEPS"/*-src; do
        [ -d "$src" ] || continue
        name=$(basename "$src" -src | tr '[:lower:]' '[:upper:]')
        sanitizer_deps+=("-DFETCHCONTENT_SOURCE_DIR_$name=$src")
    done
}

# The heap one stereo Engine holds after prepare(), at 48 and 192 kHz, from the [footprint] tests
# (TESTS_DIR/engine/FootprintTest.cpp), which fail above their ceilings.
engine_heap() {
    step "Engine heap"
    tagged "[footprint]"
    local exe out status
    for exe in "${tagged_exes[@]}"; do
        status=0
        out=$("$exe" "[footprint]") || status=$?
        if [ "$status" != 0 ]; then
            printf '%s\n' "$out"
            return "$status"
        fi
        grep -E 'Engine heap|Analyzer FIFOs' <<< "$out"
    done
}

# The binary of one format in the shipping build.
shipping_binary() {
    local bundle
    case "$1" in
        VST3) bundle=$PRODUCT_NAME.vst3 ;;
        AU) bundle=$PRODUCT_NAME.component ;;
        AAX) bundle=$PRODUCT_NAME.aaxplugin ;;
        CLAP) bundle=$PRODUCT_NAME.clap ;;
        Standalone) bundle=$PRODUCT_NAME.app ;;
    esac
    printf '%s\n' "$BUILD_DIR-size/$PLUGIN_DIR/${PLUGIN_NAME}_artefacts/Release/$1/$bundle/Contents/MacOS/$PRODUCT_NAME"
}

# The debug information of each shipping bundle is a .dSYM beside it, which must carry the binary's UUID
# for each architecture and resolve the binary's entry function to a source line (what symbolicating a
# crash log needs): a plugin's factory (the CLAP's is the init function its exported entry table points
# at), the Standalone's main. The stripped binary keeps its exported symbols only; the .dSYM keeps them
# all, at the binary's addresses, so the function's address comes from there.
shipping_symbols() {
    step "Debug symbols: the .dSYM beside each bundle has the binary's UUIDs and resolves its entry function"
    local format arch binary dsym dwarf entry name address resolved
    for format in VST3 AU AAX CLAP Standalone; do
        binary=$(shipping_binary "$format")
        dsym=${binary%/Contents/MacOS/"$PRODUCT_NAME"}.dSYM
        dwarf=$dsym/Contents/Resources/DWARF/$PRODUCT_NAME
        if [ ! -f "$dwarf" ]; then
            echo "$format: no debug symbols at $dsym" >&2
            return 1
        fi
        # Stripping after the link invalidates the linker's ad hoc signature, without which macOS loads no
        # arm64 code; the build signs the stripped binary again.
        codesign --verify "$binary" || { echo "$format: the stripped binary's signature is invalid" >&2; return 1; }
        # The symbol as the symbol table spells it, and as atos prints it (demangled).
        case "$format" in
            VST3) entry=_GetPluginFactory name=GetPluginFactory ;;
            AU) entry=_JuceAUFactory name=JuceAUFactory ;;
            AAX) entry=_ACFRegisterPlugin name=ACFRegisterPlugin ;;
            CLAP) entry=__ZN11ClapAdapterL9clap_initEPKc name='ClapAdapter::clap_init(char const*)' ;;
            Standalone) entry=_main name=main ;;
        esac
        for arch in arm64 x86_64; do
            if [ "$(dwarfdump --uuid --arch="$arch" "$binary" | cut -d' ' -f2)" != "$(dwarfdump --uuid --arch="$arch" "$dwarf" | cut -d' ' -f2)" ]; then
                echo "$format $arch: the .dSYM's UUID is not the binary's" >&2
                return 1
            fi
            address=0x$(nm -arch "$arch" --defined-only "$dwarf" | awk -v s="$entry" '$3 == s { print $1 }')
            resolved=$(atos -arch "$arch" -o "$dwarf" "$address")
            # With the DWARF, atos adds the source line: "GetPluginFactory (in <product>) (juce_VST3_Wrapper.cpp:123)".
            case "$resolved" in
                "$name (in $PRODUCT_NAME) ("*:[0-9]*")") printf '%-11s %-7s %s\n' "$format" "$arch" "$resolved" ;;
                *) echo "$format $arch: $address resolves to '$resolved', not $name with a source line" >&2; return 1 ;;
            esac
        done
    done
}

# What ships, measured (the performance doc, "Footprint"): a report, not a check, except the heap and the
# debug symbols.
# The shipping configuration (Release, <prefix>LTO=ON, Universal) is built in its own folder, BUILD_DIR-size,
# without the tests. Code is attributed by scripts/code-by-library.py from the normal build's objects, so
# BUILD_DIR is built first if it isn't. lipo, strip and nm make the binary reports macOS-only.
size() {
    need PRODUCT_NAME VAR_PREFIX PLUGIN_DIR ENGINE_DIR TESTS_DIR
    if [ "$os" != macos ]; then
        step "Footprint"
        echo "Binary size and code by library are measured on macOS only; the Engine heap follows"
        engine_heap
        return
    fi
    [ -f "$BUILD_DIR/CMakeCache.txt" ] || build
    step "Shipping build (Release, ${VAR_PREFIX}LTO=ON, Universal) in $BUILD_DIR-size"
    match_generator Ninja
    cmake -S . -B "$BUILD_DIR-size" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" \
        "-D${VAR_PREFIX}LTO=ON" "-D${VAR_PREFIX}BUILD_TESTS=OFF" "-DFETCHCONTENT_BASE_DIR=$DEPS"
    cmake --build "$BUILD_DIR-size" --config Release --parallel

    step "Binary size (bytes): as built, and as strip -x leaves it (the same once the build strips)"
    local scratch=$BUILD_DIR-size/size-report format arch binary thin
    mkdir -p "$scratch"
    printf '%-11s %-10s %12s %12s\n' Format Arch "As built" Stripped
    for format in VST3 AU AAX CLAP Standalone; do
        binary=$(shipping_binary "$format")
        for arch in arm64 x86_64; do
            thin=$scratch/$format-$arch
            lipo -thin "$arch" -output "$thin" "$binary"
            cp "$thin" "$thin-stripped"
            strip -x -no_code_signature_warning "$thin-stripped"
            printf '%-11s %-10s %12s %12s\n' "$format" "$arch" "$(stat -f %z "$thin")" "$(stat -f %z "$thin-stripped")"
        done
        printf '%-11s %-10s %12s\n' "$format" universal "$(stat -f %z "$binary")"
    done

    shipping_symbols

    # The stripped binary keeps its exported symbols only; its .dSYM carries the whole symbol table at the
    # binary's addresses.
    step "Code by library (bytes of the VST3's __text)"
    for arch in arm64 x86_64; do
        echo "-- $arch"
        python3 "$PLUGKIT_DIR/scripts/code-by-library.py" "$PLUGIN_NAME" \
            "$(shipping_binary VST3 | sed "s|/Contents/MacOS/$PRODUCT_NAME\$|.dSYM/Contents/Resources/DWARF/$PRODUCT_NAME|")" "$arch" \
            "$BUILD_DIR/$PLUGIN_DIR/CMakeFiles/$PLUGIN_NAME.dir" "$BUILD_DIR/$PLUGIN_DIR/CMakeFiles/${PLUGIN_NAME}_VST3.dir" \
            "$BUILD_DIR/$ENGINE_DIR/CMakeFiles/${PLUGIN_NAME}_engine.dir" "$DEPS/clap-juce-extensions-build/libclap_juce_extensions.a"
    done

    engine_heap
}

tsan() {
    if [ "$os" != macos ]; then
        echo "ThreadSanitizer runs on macOS only; skipped"
        return
    fi
    need VAR_PREFIX
    # Catches data races in the lock-free settings handoff and the analysis taps. The frequency
    # response grids ([response]) and the sweeps across sample rates and settings ([sweep]) run
    # single-threaded, so they are left to the normal run.
    step "Engine tests under ThreadSanitizer"
    sanitizer_deps tsan
    cmake -S . -B "$BUILD_DIR-tsan" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo "-D${VAR_PREFIX}BUILD_PLUGIN=OFF" \
        "${sanitizer_deps[@]}" -DCMAKE_CXX_FLAGS=-fsanitize=thread -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=thread
    cmake --build "$BUILD_DIR-tsan" --parallel
    TSAN_OPTIONS=halt_on_error=1 ctest --test-dir "$BUILD_DIR-tsan" --output-on-failure -LE 'response|sweep'
}

# A clang++ with RealtimeSanitizer (LLVM 20 or later; Apple's clang has none): RTSAN_CXX if set, else Homebrew's
# llvm, else its newest versioned llvm@<n> that has one. The first whose empty program links with -fsanitize=realtime.
rtsan_cxx() {
    local candidates=() prefix cxx dir
    if [ -n "${RTSAN_CXX:-}" ]; then
        candidates=("$RTSAN_CXX")
    elif command -v brew > /dev/null; then
        prefix=$(brew --prefix)
        candidates=("$prefix/opt/llvm/bin/clang++")
        while IFS= read -r cxx; do candidates+=("$cxx"); done < <(ls -d "$prefix"/opt/llvm@*/bin/clang++ 2> /dev/null | sort -t@ -k2 -rn)
    fi
    dir=$(mktemp -d)
    echo 'int main() { return 0; }' > "$dir/empty.cpp"
    for cxx in "${candidates[@]}"; do
        if [ -x "$cxx" ] && "$cxx" -fsanitize=realtime "$dir/empty.cpp" -o "$dir/empty" 2> /dev/null; then
            rm -rf "$dir"
            echo "$cxx"
            return
        fi
    done
    rm -rf "$dir"
    echo "No clang++ with RealtimeSanitizer: install LLVM 20 or later (brew install llvm) or set RTSAN_CXX" >&2
    return 1
}

rtsan() {
    if [ "$os" != macos ]; then
        echo "RealtimeSanitizer runs on macOS only here; skipped"
        return
    fi
    need VAR_PREFIX
    # A realtime AllocationGuard marks its thread as the audio thread (plugkit/test/AllocationGuard.h): under
    # RealtimeSanitizer, any allocation (malloc and the rest, not only operator new), lock, condition-variable wait or
    # blocking system call there stops the test with a report. The frequency response grids and the sweeps are
    # left to the normal run, as tsan does.
    local cxx cc
    cxx=$(rtsan_cxx) || return
    cc=${cxx%++}
    step "Engine and Plugin Shell tests under RealtimeSanitizer ($("$cxx" --version | head -1))"
    # The macOS 27 SDK's math.h includes float.h asking for INFINITY and NAN only, after which LLVM 20's float.h
    # gives nothing more (DBL_MAX_10_EXP missing): every file includes all of float.h first, and the INFINITY and NAN
    # math.h asked for, which float.h leaves out in strict C++.
    local flags="-fsanitize=realtime -include float.h -include __float_infinity_nan.h"
    sanitizer_deps rtsan
    # Homebrew's clang finds the SDK only when told, and its module scanner would scan without it: plugkit has no
    # C++ modules to scan for.
    cmake -S . -B "$BUILD_DIR-rtsan" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo "-D${VAR_PREFIX}BUILD_PLUGIN=OFF" \
        "-D${VAR_PREFIX}LTO=OFF" "${sanitizer_deps[@]}" "-DCMAKE_C_COMPILER=$cc" "-DCMAKE_CXX_COMPILER=$cxx" \
        "-DCMAKE_OSX_SYSROOT=$(xcrun --show-sdk-path)" -DCMAKE_CXX_SCAN_FOR_MODULES=OFF \
        "-DCMAKE_C_FLAGS=$flags" "-DCMAKE_CXX_FLAGS=$flags" -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=realtime
    cmake --build "$BUILD_DIR-rtsan" --parallel
    RTSAN_OPTIONS=halt_on_error=1 ctest --test-dir "$BUILD_DIR-rtsan" -j 8 --output-on-failure -LE 'response|sweep'
}

# Some toolchains' AddressSanitizer runtime never finishes starting (Apple clang 17 on macOS 27 spins in
# its own initialisation), which would hang the build at test discovery: an empty program built with it
# must exit within 30 seconds.
asan_starts() {
    local dir pid
    dir=$(mktemp -d)
    echo 'int main() { return 0; }' > "$dir/empty.cpp"
    c++ -fsanitize=address "$dir/empty.cpp" -o "$dir/empty"
    "$dir/empty" &
    pid=$!
    for _ in $(seq 30); do
        kill -0 "$pid" 2> /dev/null || { rm -rf "$dir"; return 0; }
        sleep 1
    done
    kill -9 "$pid"; wait "$pid" 2> /dev/null || true
    rm -rf "$dir"
    echo "This toolchain's AddressSanitizer runtime hangs starting an empty program ($(c++ --version | head -1))" >&2
    return 1
}

asan() {
    if [ "$os" != macos ]; then
        echo "AddressSanitizer and UndefinedBehaviorSanitizer run on macOS only; skipped"
        return
    fi
    need VAR_PREFIX
    # Catches out-of-bounds and use-after-free accesses, leaks aside (Apple's clang has no LeakSanitizer),
    # and undefined behaviour such as signed overflow, each halting the test with a stack
    # trace. Only the test executables are built, not the plugin formats; the frequency response grids
    # and the sweeps are left to the normal run, as tsan does. Where the toolchain's AddressSanitizer
    # hangs, it says so and runs UndefinedBehaviorSanitizer alone, in its own build and dependency folders,
    # unless <prefix>REQUIRE_ASAN=1 asks for AddressSanitizer: then it fails.
    local sanitizers=address,undefined name=asan require=${VAR_PREFIX}REQUIRE_ASAN
    if ! asan_starts; then
        if [ "${!require:-}" = 1 ]; then
            echo "AddressSanitizer is required ($require=1) but hangs on this toolchain: failing rather than running UndefinedBehaviorSanitizer alone" >&2
            return 1
        fi
        echo "AddressSanitizer skipped: running the tests under UndefinedBehaviorSanitizer only" >&2
        sanitizers=undefined name=ubsan
    fi
    step "Engine and Plugin Shell tests under sanitizers: $sanitizers"
    local flags="-fsanitize=$sanitizers -fno-sanitize-recover=undefined -fno-omit-frame-pointer"
    sanitizer_deps "$name"
    cmake -S . -B "$BUILD_DIR-$name" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo "-D${VAR_PREFIX}LTO=OFF" "-D${VAR_PREFIX}STRIP=OFF" \
        "${sanitizer_deps[@]}" "-DCMAKE_C_FLAGS=$flags" "-DCMAKE_CXX_FLAGS=$flags" \
        "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=$sanitizers"
    cmake --build "$BUILD_DIR-$name" --parallel --target "${test_targets[@]}"
    ASAN_OPTIONS=halt_on_error=1:abort_on_error=1:detect_stack_use_after_return=1 \
        UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
        ctest --test-dir "$BUILD_DIR-$name" -j 8 --output-on-failure -LE 'response|sweep'
}

# A downloaded zip, extracted into the working directory. Git Bash has no unzip, and its own tar (GNU) reads no zip;
# Windows' tar.exe (bsdtar, in System32 since Windows 10 1803) does.
unzip_here() {
    if [ "$os" = windows ]; then
        "$(cygpath -u "${SYSTEMROOT:-C:\\Windows}")/System32/tar.exe" -xf "$1"
    else
        unzip -q "$1"
    fi
}

fetch_validators() {
    local dir="$DEPS/validators/$os-$PLUGINVAL_VERSION-$CLAP_VALIDATOR_VERSION"
    if [ ! -d "$dir" ]; then
        mkdir -p "$dir.partial"
        (
            cd "$dir.partial"
            if [ "$os" = macos ]; then
                gh release download "$PLUGINVAL_VERSION" -R Tracktion/pluginval -p pluginval_macOS.zip
                gh release download "$CLAP_VALIDATOR_VERSION" -R free-audio/clap-validator -p '*macos-universal.zip'
                unzip_here pluginval_macOS.zip
                unzip_here ./*macos-universal.zip && tar xzf ./*.tar.gz
            else
                gh release download "$PLUGINVAL_VERSION" -R Tracktion/pluginval -p pluginval_Windows.zip
                gh release download "$CLAP_VALIDATOR_VERSION" -R free-audio/clap-validator -p '*windows.zip'
                unzip_here pluginval_Windows.zip
                unzip_here ./*windows.zip
            fi
        )
        mv "$dir.partial" "$dir"
    fi
    if [ "$os" = macos ]; then
        PLUGINVAL="$dir/pluginval.app/Contents/MacOS/pluginval"
        CLAP_VALIDATOR="$dir/binaries/clap-validator"
    else
        PLUGINVAL="$dir/pluginval.exe"
        CLAP_VALIDATOR="$dir/clap-validator.exe"
    fi
}

# Every sample rate the plugin supports (SAMPLE_RATES), and block sizes from a sample at a time to larger than most
# hosts use.
pluginval() {
    "$PLUGINVAL" --strictness-level 10 --sample-rates "$SAMPLE_RATES" \
        --block-sizes 1,7,64,128,256,512,1024,4096 --validate-in-process --validate "$1"
}

# macOS only finds an AU once it is installed and registered: install it for the check, and remove
# it on the way out whether or not the check passes (a subshell, so the EXIT trap stays local).
validate_au() (
    components="$HOME/Library/Audio/Plug-Ins/Components"
    if [ -e "$components/$PRODUCT_NAME.component" ]; then
        echo "$components/$PRODUCT_NAME.component already exists; remove it to validate the AU" >&2
        exit 1
    fi
    mkdir -p "$components"
    trap 'rm -rf "$components/$PRODUCT_NAME.component"; killall -9 AudioComponentRegistrar 2>/dev/null || true' EXIT
    cp -R "$ARTEFACTS/AU/$PRODUCT_NAME.component" "$components/"
    killall -9 AudioComponentRegistrar 2>/dev/null || true
    # shellcheck disable=SC2086 # AU_ID is the AU's type, subtype and manufacturer, one word each
    auval -v $AU_ID
    pluginval "$components/$PRODUCT_NAME.component"
    "$ROUTING_CHECK" AU
)

# A host test's install: the VST3 and the AU, built Universal (Release, as configure builds) in BUILD_DIR-install, a
# folder of their own, and copied into ~/Library/Audio/Plug-Ins over any older copy; then auval on the installed AU.
# validate refuses to run while the AU is installed, so the line that uninstalls both is printed last, whether auval
# passes or fails.
install_plugin() {
    if [ "$os" != macos ]; then
        echo "install puts the plugin into ~/Library/Audio/Plug-Ins and runs auval: macOS only; skipped"
        return
    fi
    need PRODUCT_NAME PLUGIN_DIR AU_ID VAR_PREFIX
    local build=$BUILD_DIR-install plugins=$HOME/Library/Audio/Plug-Ins artefacts vst3 component commit
    step "Build the VST3 and AU (Release, Universal) in $build"
    configure . "$build" "-D${VAR_PREFIX}BUILD_TESTS=OFF"
    cmake --build "$build" --config Release --parallel --target "${PLUGIN_NAME}_VST3" "${PLUGIN_NAME}_AU"
    artefacts=$build/$PLUGIN_DIR/${PLUGIN_NAME}_artefacts/Release
    vst3=$plugins/VST3/$PRODUCT_NAME.vst3
    component=$plugins/Components/$PRODUCT_NAME.component

    step "Install into $plugins"
    mkdir -p "$plugins/VST3" "$plugins/Components"
    rm -rf "$vst3" "$component"
    cp -R "$artefacts/VST3/$PRODUCT_NAME.vst3" "$vst3"
    cp -R "$artefacts/AU/$PRODUCT_NAME.component" "$component"

    step "auval $AU_ID"
    # The registrar caches the components it has seen: restarted, it finds the new copy.
    killall -9 AudioComponentRegistrar 2> /dev/null || true
    # shellcheck disable=SC2086 # AU_ID is the AU's type, subtype and manufacturer, one word each
    if ! auval -v $AU_ID; then
        echo "auval failed on the installed $component ($AU_ID); both stay installed:" >&2
        installed_paths >&2
        return 1
    fi

    commit=$(git describe --always --dirty 2> /dev/null || echo "no commit")
    step "Installed $PRODUCT_NAME at $commit"
    installed_paths
}

# The installed VST3 and AU (install_plugin's vst3 and component), and the line that uninstalls both.
installed_paths() {
    printf '%s\n%s\n' "$vst3" "$component"
    echo "validate refuses to run while the AU is installed. To uninstall both:"
    printf '  rm -rf "%s" "%s"\n' "$vst3" "$component"
}

validate() {
    need PRODUCT_NAME PLUGIN_DIR TESTS_DIR SAMPLE_RATES
    [ "$os" != macos ] || need AU_ID
    fetch_validators
    step "pluginval VST3"
    pluginval "$ARTEFACTS/VST3/$PRODUCT_NAME.vst3"
    "$ROUTING_CHECK" "$ARTEFACTS/VST3/$PRODUCT_NAME.vst3"
    if [ "$os" = macos ]; then
        step "auval and pluginval AU"
        validate_au
    fi
    step "clap-validator CLAP"
    "$CLAP_VALIDATOR" validate --only-failed "$ARTEFACTS/CLAP/$PRODUCT_NAME.clap"
    # AAX can only be hosted by Pro Tools, and Avid's validator needs a developer account,
    # so the unsigned AAX build is only checked to exist.
    step "AAX and Standalone built"
    test -d "$ARTEFACTS/AAX/$PRODUCT_NAME.aaxplugin"
    if [ "$os" = macos ]; then test -d "$ARTEFACTS/Standalone/$PRODUCT_NAME.app"; else test -f "$ARTEFACTS/Standalone/$PRODUCT_NAME.exe"; fi
    echo "AAX and Standalone present"
}

# The stage as called, which the pin check's message repeats.
stage=${*:-all}

case "${1:-all}" in
    build) build ;;
    test) run_tests ;;
    cpu) if [ -n "${2:-}" ]; then cpu_ab "$2"; else cpu; fi ;;
    paint) paint ;;
    null) null "${2:?usage: scripts/check.sh null <ref>}" ;;
    size) size ;;
    focus) focus "${2:?usage: scripts/check.sh focus <regex>}" ;;
    screens) screens "${2:?usage: scripts/check.sh screens <dir>}" ;;
    tsan) tsan ;;
    asan) asan ;;
    rtsan) rtsan ;;
    validate) validate ;;
    install) install_plugin ;;
    docs) docs; design ;;
    design) design ;;
    colours) colours ;;
    hooks) hooks ;;
    # A busy machine skips the CPU budget and the paint time (exit 3) but not the stages after them.
    all) docs; design; hooks; build; run_tests; cpu || [ $? -eq 3 ]; paint || [ $? -eq 3 ]; tsan; validate ;;
    *) sed -n '2,60p' "$0" >&2; exit 2 ;;
esac
