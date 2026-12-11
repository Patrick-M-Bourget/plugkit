#!/usr/bin/env bash
# Tests scripts/install-hooks.sh, the script a plugin repo runs to point its core.hooksPath at plugkit's
# .githooks (resolved from the script's own folder), in a scratch plugin repo, and that it stops outside a git repo.
# Run: scripts/check.sh hooks (by hand, or in a full check; never from a git hook).
set -uo pipefail
unset $(git rev-parse --local-env-vars)
unset GITHUB_ACTIONS FETCHCONTENT_BASE_DIR BUILD_DIR
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
here=$(cd "$(dirname "$0")" && pwd)
script=$here/install-hooks.sh
hooks=$(cd "$here/../.githooks" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
failures=0

before=$(git -C "$here/.." config core.hooksPath 2> /dev/null || true)
repo=$tmp/plugin
mkdir -p "$repo/sub"
git -C "$repo" init -q

out=$(cd "$repo/sub" && "$script" 2>&1)
code=$?
if [ "$code" != 0 ]; then
    echo "FAIL: from a subfolder, exits $code:" >&2
    sed 's/^/    /' <<< "$out" >&2
    failures=$((failures + 1))
fi
got=$(git -C "$repo" config core.hooksPath 2> /dev/null || true)
if [ "$got" != "$hooks" ]; then
    echo "FAIL: core.hooksPath is '$got', not plugkit's .githooks ($hooks)" >&2
    failures=$((failures + 1))
fi
if [ "$out" != "git hooks: $hooks" ]; then
    echo "FAIL: output is '$out', not 'git hooks: $hooks'" >&2
    failures=$((failures + 1))
fi
after=$(git -C "$here/.." config core.hooksPath 2> /dev/null || true)
if [ "$after" != "$before" ]; then
    echo "FAIL: plugkit's core.hooksPath changed from '$before' to '$after'" >&2
    failures=$((failures + 1))
fi

notrepo=$tmp/notrepo
mkdir "$notrepo"
out=$(cd "$notrepo" && "$script" 2>&1)
code=$?
if [ "$code" = 0 ]; then
    echo "FAIL: outside a git repo, exits 0" >&2
    sed 's/^/    /' <<< "$out" >&2
    failures=$((failures + 1))
fi
if grep -q 'git hooks:' <<< "$out"; then
    echo "FAIL: outside a git repo, printed a 'git hooks:' line:" >&2
    sed 's/^/    /' <<< "$out" >&2
    failures=$((failures + 1))
fi

if [ "$failures" = 0 ]; then
    echo "install-hooks.sh points the plugin repository's hooks at plugkit's .githooks"
else
    exit 1
fi
