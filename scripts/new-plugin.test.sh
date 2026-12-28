#!/usr/bin/env bash
# Tests scripts/new-plugin.sh, the new-plugin template's script, without building: what it refuses, and that the repo
# it makes has every placeholder filled, its paths renamed, plugkit's CODING_STANDARDS.md, a config the check harness
# reads, its first commit and its hooks path. Building and checking what it makes is the template workflow's
# (.github/workflows/template.yml), which runs this first.
# Run: scripts/new-plugin.test.sh
set -uo pipefail
unset $(git rev-parse --local-env-vars)
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
export GIT_AUTHOR_NAME=test GIT_AUTHOR_EMAIL=test@example.com GIT_COMMITTER_NAME=test GIT_COMMITTER_EMAIL=test@example.com
here=$(cd "$(dirname "$0")" && pwd)
script=$here/new-plugin.sh
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
failures=0

fail() {
    echo "FAIL: $*" >&2
    failures=$((failures + 1))
}

# Each call must stop with a non-zero code, saying why, and leave no repo behind.
refuses() {
    local why=$1 dir=$tmp/refused
    shift
    rm -rf "$dir"
    if out=$("$script" "$dir" "$@" 2>&1); then
        fail "$why: exited 0"
    elif [ -z "$out" ]; then
        fail "$why: said nothing"
    fi
    [ ! -d "$dir/.git" ] || fail "$why: left a repo behind"
}
refuses "no name" --plugin-code Abcd
refuses "no plugin code" --name ok
refuses "a capital in the name" --name Bad --plugin-code Abcd
refuses "a name starting with a digit" --name 1bad --plugin-code Abcd
refuses "a hyphen in the name" --name no-good --plugin-code Abcd
refuses "a three-character plugin code" --name ok --plugin-code Abc
refuses "a lowercase first letter in the plugin code" --name ok --plugin-code abcd
refuses "a bad manufacturer code" --name ok --plugin-code Abcd --manufacturer-code xy
refuses "a branch for the plugkit tag" --name ok --plugin-code Abcd --plugkit-tag main
refuses "a short commit hash for the plugkit tag" --name ok --plugin-code Abcd --plugkit-tag eb8c8c2
refuses "a | in the product" --name ok --plugin-code Abcd --product "a|b"
refuses "an unknown option" --name ok --plugin-code Abcd --sidechain
mkdir -p "$tmp/full" && touch "$tmp/full/keep"
"$script" "$tmp/full" --name ok --plugin-code Abcd > /dev/null 2>&1 && fail "a folder that isn't empty: exited 0"
[ "$(ls -A "$tmp/full")" = keep ] || fail "a folder that isn't empty: changed it"

repo="$tmp/made/two words"
if ! out=$("$script" "$repo" --name demo7 --plugin-code Dm07 --product "Demo Seven" --plugkit-tag v1.2.3 2>&1); then
    fail "the script failed:"
    sed 's/^/    /' <<< "$out" >&2
    echo "1 failure (the rest need the repo it makes)" >&2
    exit 1
fi
left=$(grep -rlE '@[A-Z_]+@' "$repo" --exclude-dir=.git || true)
[ -z "$left" ] || fail "placeholders left in: $left"
named=$(cd "$repo" && find . -path ./.git -prune -o -name '*__NAME__*' -print)
[ -z "$named" ] || fail "paths not renamed: $named"
suffixed=$(cd "$repo" && find . -path ./.git -prune -o -name '*.template' -print)
[ -z "$suffixed" ] || fail ".template suffixes left: $suffixed"
for file in engine/include/demo7/Engine.h engine/include/demo7/Settings.h presets/factory/Default.demo7preset \
    plugin/PluginProcessor.cpp plugin/Sources.cmake tests/host/LayoutCheck.cpp .github/workflows/ci.yml .gitignore README.md GLOSSARY.md; do
    [ -f "$repo/$file" ] || fail "no $file"
done
cmp -s "$here/../CODING_STANDARDS.md" "$repo/CODING_STANDARDS.md" || fail "CODING_STANDARDS.md isn't plugkit's"
# The check harness sources plugkit.conf: the product's space must survive.
conf=$(cd "$repo" && bash -c 'source plugkit.conf && printf "%s|%s|%s|%s|%s" "$PLUGKIT_TAG" "$PLUGIN_NAME" "$PRODUCT_NAME" "$VAR_PREFIX" "$AU_ID"')
[ "$conf" = "v1.2.3|demo7|Demo Seven|DEMO7_|aufx Dm07 Pmbg" ] || fail "plugkit.conf reads '$conf'"
grep -q '^plugkit_add_effect(demo7$' "$repo/plugin/CMakeLists.txt" || fail "missing shared effect declaration"
grep -q 'PLUGIN_CODE Dm07' "$repo/plugin/CMakeLists.txt" || fail "plugin/CMakeLists.txt doesn't set PLUGIN_CODE Dm07"
grep -q 'BUNDLE_ID "com.pbourget.demo7"' "$repo/plugin/CMakeLists.txt" || fail "plugin/CMakeLists.txt doesn't default the bundle ID"
[ "$(git -C "$repo" rev-list --count HEAD 2> /dev/null)" = 1 ] || fail "not one commit"
[ -z "$(git -C "$repo" status --porcelain)" ] || fail "files left uncommitted: $(git -C "$repo" status --porcelain)"
[ "$(git -C "$repo" symbolic-ref --short HEAD)" = main ] || fail "the branch isn't main"
[ "$(git -C "$repo" config core.hooksPath)" = "$(git -C "$repo" rev-parse --show-toplevel)/.deps/plugkit-src/.githooks" ] ||
    fail "core.hooksPath is '$(git -C "$repo" config core.hooksPath)'"

# A full commit hash pins too, until a release has what the plugin needs.
hash=0123456789abcdef0123456789abcdef01234567
"$script" "$tmp/hashed" --name hp --plugin-code Hpxx --no-commit --plugkit-tag $hash > /dev/null 2>&1 ||
    fail "a full commit hash for the plugkit tag: refused"
grep -qx "PLUGKIT_TAG=$hash" "$tmp/hashed/plugkit.conf" 2> /dev/null || fail "a full commit hash: plugkit.conf doesn't pin it"

# A default project must fetch a kit with header bypass even before the next release.
"$script" "$tmp/default" --name df --plugin-code Dfxx --no-commit > /dev/null 2>&1 || fail "default generation"
pin=$(sed -n 's/^PLUGKIT_TAG=//p' "$tmp/default/plugkit.conf")
git -C "$here" cat-file -e "$pin:ui/plugkit/ui/HeaderBypass.h" 2>/dev/null || fail "default pin lacks header bypass"
grep -q 'editor.header().globalBypass()' "$tmp/default/tests/plugin/EditorTest.cpp" || fail "missing header bypass test"

nocommit=$tmp/nocommit
"$script" "$nocommit" --name nc --plugin-code Ncxx --no-commit --plugkit-tag v1.0.0 > /dev/null 2>&1 || fail "--no-commit failed"
git -C "$nocommit" rev-parse -q --verify HEAD > /dev/null && fail "--no-commit committed"

if [ "$failures" = 0 ]; then
    echo "new-plugin.sh refuses bad names, codes, tags and folders, and makes a filled-in, committed repo"
else
    echo "$failures failure(s)" >&2
    exit 1
fi
