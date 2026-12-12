#!/usr/bin/env bash
# Starts a new plugin repo from plugkit's template (template/): the Engine (Output Gain and Global Bypass, plain C++),
# the Plugin Shell (host parameters, Session, Factory Presets) and an editor on plugkit's Editor Shell, the tests, the
# host check the validate stage runs, CI and the hooks, all building and passing as they stand. It writes the new repo
# locally and commits it; it creates nothing on GitHub.
#
#   scripts/new-plugin.sh <directory> --name <id> --plugin-code <Xxxx> [options]
#
#   --name               the plugin's lowercase ID: targets, namespace, Preset extension (.<id>preset), saved state
#                        type. Letters and digits, starting with a letter. Permanent once released.
#   --plugin-code        the four-character plugin code (one capital, then letters or digits). Permanent once released.
#   --manufacturer-code  the four-character manufacturer code (default Pmbg, as eq1's and comp1's).
#   --product            the name hosts and the header show (default: the ID).
#   --company            the company hosts show (default Patrick Bourget).
#   --bundle-id          the bundle ID, also the CLAP ID (default com.pbourget.<id>).
#   --plugkit-tag        the plugkit release the plugin pins (default: the tag at this checkout's HEAD, else its
#                        newest v* tag, else v<the version in plugkit's CMakeLists.txt>), or a full commit hash on
#                        plugkit's main, until a release has what the plugin needs (then move PLUGKIT_TAG to it).
#   --no-commit          leave the files uncommitted (the repo is still git-initialised).
#
# Then, from the new repo's root, on macOS or Windows, run plugkit's check harness as eq1 and comp1 do:
#   <plugkit>/scripts/check.sh build, then test, validate and docs (plugkit's README.md). The first build fetches
#   plugkit into .deps/, and from then on the git hooks set up here run before each commit. Push the repo to a GitHub
#   repo of its own and its CI (.github/workflows/ci.yml) runs the same stages.
set -euo pipefail

plugkit=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
template=$plugkit/template

usage() {
    sed -n '2,/^set -euo/p' "${BASH_SOURCE[0]}" | sed '$d' | sed 's/^# \{0,1\}//' >&2
    exit 2
}

die() {
    echo "new-plugin: $*" >&2
    exit 1
}

dir= name= plugin_code= manufacturer_code=Pmbg product= company="Patrick Bourget" bundle_id= plugkit_tag= commit=1
while [ $# -gt 0 ]; do
    case $1 in
        --name) name=${2-}; shift 2 ;;
        --plugin-code) plugin_code=${2-}; shift 2 ;;
        --manufacturer-code) manufacturer_code=${2-}; shift 2 ;;
        --product) product=${2-}; shift 2 ;;
        --company) company=${2-}; shift 2 ;;
        --bundle-id) bundle_id=${2-}; shift 2 ;;
        --plugkit-tag) plugkit_tag=${2-}; shift 2 ;;
        --no-commit) commit=; shift ;;
        -h | --help) usage ;;
        -*) die "unknown option $1 (--help lists them)" ;;
        *) [ -z "$dir" ] || die "one directory only, got '$dir' and '$1'"; dir=$1; shift ;;
    esac
done

[ -n "$dir" ] && [ -n "$name" ] && [ -n "$plugin_code" ] || usage
[[ $name =~ ^[a-z][a-z0-9]*$ ]] || die "--name '$name' must be lowercase letters and digits, starting with a letter"
[[ $plugin_code =~ ^[A-Z][A-Za-z0-9]{3}$ ]] || die "--plugin-code '$plugin_code' must be four characters, the first a capital (AU needs one)"
[[ $manufacturer_code =~ ^[A-Z][A-Za-z0-9]{3}$ ]] || die "--manufacturer-code '$manufacturer_code' must be four characters, the first a capital"
product=${product:-$name}
bundle_id=${bundle_id:-com.pbourget.$name}
[[ $bundle_id =~ ^[A-Za-z0-9.-]+$ ]] || die "--bundle-id '$bundle_id' may hold letters, digits, dots and hyphens only"
for value in "$product" "$company"; do
    case $value in *[\|\"\\]*) die "'$value' may not hold |, \" or \\" ;; esac
done
prefix=$(printf '%s' "$name" | tr '[:lower:]' '[:upper:]')_

if [ -z "$plugkit_tag" ]; then
    if plugkit_tag=$(git -C "$plugkit" describe --tags --exact-match --match 'v*' HEAD 2>/dev/null); then
        :
    elif plugkit_tag=$(git -C "$plugkit" describe --tags --abbrev=0 --match 'v*' 2>/dev/null); then
        echo "new-plugin: HEAD isn't a release; pinning the newest one before it, $plugkit_tag (--plugkit-tag to choose)" >&2
    else
        version=$(sed -n 's/^project(plugkit VERSION \([0-9.]*\).*/\1/p' "$plugkit/CMakeLists.txt")
        [ -n "$version" ] || die "no v* tag here and no version in plugkit's CMakeLists.txt: pass --plugkit-tag"
        plugkit_tag=v$version
        echo "new-plugin: no v* tag in this checkout; pinning $plugkit_tag from plugkit's CMakeLists.txt (--plugkit-tag to choose)" >&2
    fi
fi
[[ $plugkit_tag =~ ^(v[0-9]+\.[0-9]+\.[0-9]+|[0-9a-f]{40})$ ]] ||
    die "--plugkit-tag '$plugkit_tag' must be a release tag, vMAJOR.MINOR.PATCH, or a full 40-character commit hash"

if [ -e "$dir" ] && [ -n "$(ls -A "$dir" 2>/dev/null)" ]; then
    die "$dir exists and isn't empty"
fi
mkdir -p "$dir"
dir=$(cd "$dir" && pwd)

# Every template file, its path's __NAME__ renamed, a .template suffix dropped (it keeps plugkit's own checks off a file
# such as GLOSSARY.md, which plugkit may hold only at its root), and its @PLACEHOLDERS@ filled in.
substitute() {
    sed -e "s|@NAME@|$name|g" \
        -e "s|@PREFIX@|$prefix|g" \
        -e "s|@PRODUCT@|$product|g" \
        -e "s|@COMPANY@|$company|g" \
        -e "s|@BUNDLE_ID@|$bundle_id|g" \
        -e "s|@PLUGIN_CODE@|$plugin_code|g" \
        -e "s|@MANUFACTURER_CODE@|$manufacturer_code|g" \
        -e "s|@PLUGKIT_TAG@|$plugkit_tag|g" \
        "$1"
}
(cd "$template" && find . -type f) | while IFS= read -r file; do
    file=${file#./}
    target=$dir/${file//__NAME__/$name}
    target=${target%.template}
    mkdir -p "$(dirname "$target")"
    substitute "$template/$file" >"$target"
    [ ! -x "$template/$file" ] || chmod +x "$target"
done
if left=$(grep -rlE '@(NAME|PREFIX|PRODUCT|COMPANY|BUNDLE_ID|PLUGIN_CODE|MANUFACTURER_CODE|PLUGKIT_TAG)@' "$dir"); then
    die "placeholders left unfilled in: $left"
fi
# check.sh docs holds a plugin's coding standards to plugkit's, byte for byte.
cp "$plugkit/CODING_STANDARDS.md" "$dir/CODING_STANDARDS.md"

git -C "$dir" init -q -b main
if [ -n "$commit" ]; then
    git -C "$dir" add -A
    git -C "$dir" commit -q -m "Start $product from plugkit's new-plugin template (plugkit $plugkit_tag)"
fi
# plugkit's hooks (scripts/install-hooks.sh), from the plugkit the first build fetches into .deps/.
git -C "$dir" config core.hooksPath "$(git -C "$dir" rev-parse --show-toplevel)/.deps/plugkit-src/.githooks"

cat <<EOF
Made $product in $dir, pinned to plugkit $plugkit_tag.
Next, from $dir, on macOS or Windows:
  $plugkit/scripts/check.sh build && $plugkit/scripts/check.sh test
EOF
