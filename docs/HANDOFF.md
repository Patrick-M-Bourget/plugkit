# Picking up work in the suite

How any session, a Claude Code session or the local model on the Mac mini, takes the next piece of work on plugkit or one of the six plugins, does it, and hands it back. The work lives in GitHub issues, so a session that stops halfway leaves nothing behind that the next one can't find.

## Where the work is

Each repository has one tracking issue that lists its open work in order. Read it first. If one has been replaced, the repository's open issues with "tracking" in the title have the new one.

| Repository | Tracking issue |
|---|---|
| plugkit | [#96](https://github.com/Patrick-M-Bourget/plugkit/issues/96) |
| eq1 | [eq1#287](https://github.com/Patrick-M-Bourget/eq1/issues/287) |
| comp1 | none open (comp1#302 done) |
| gate1 | none open (gate1#27 done) |
| delay1 | [delay1#51](https://github.com/Patrick-M-Bourget/delay1/issues/51) |
| reverb1 | [reverb1#34](https://github.com/Patrick-M-Bourget/reverb1/issues/34) |
| limiter1 | none open (limiter1#11 done) |

Each item on a tracking issue is its own issue, written to be done alone: what to build, why, acceptance criteria, what it needs first, the files and plugkit pieces, the steps, the build and test command and what not to touch.

## Picking the next issue

1. Open the tracking issue and take the **first unticked item** whose "Needs" have all merged. plugkit and reverb1 also label them: `ready` can start now, `blocked` waits on another issue.
2. Check its comments. If another session has said it started in the last day and no PR is open, pick the next item instead.
3. Comment on the issue that you are starting, so two sessions don't take the same one.
4. Read the repository's `CLAUDE.md` (its map: layout, parameters, plugkit pieces, Linux build), `CODING_STANDARDS.md` and `GLOSSARY.md`, then the issue again. For a UI piece, plugkit's `docs/COMPONENTS.md`.

If an issue turns out unclear, too big or wrong about the code, write what you found on it and stop. Don't guess, and don't widen it. Claude or Pat will split or fix it.

## Doing the work

- **One issue, one branch, one PR.** Branch from `origin/main` with a short kebab-case name for the change: `help-strip`, `duck-gate-slide-out`, `pin-plugkit-d8a9ef5`. In eq1 work in a worktree: `git worktree add ../eq1-<issue> -b <branch> origin/main`; the main checkout stays on `main`.
- **Commits** say what changed in a plain sentence ("Add help lines to the Band panel").
- **The PR title** is a plain sentence, the same kind as the issue's title. The description opens with a "Before:" paragraph and an "After:" paragraph, then "How", and ends with `Closes #<issue>` (and `Part of #<umbrella>` where the issue names one). Attach screenshots for anything you can see.
- **Tests first** where the change can be tested: write the test, see it fail, then make it pass.
- **New work you find** goes into a new issue in the same repository, written the same way, and onto the tracking issue in the right place. Don't fold it into the PR you're on.

## Building and testing

Every plugin builds and checks with plugkit's harness, run from the plugin's folder, with plugkit cloned beside it. On the Mac (or Windows, in Git Bash), the first time:

```
git clone https://github.com/Patrick-M-Bourget/plugkit ../plugkit
```

Then, from the plugin's folder, in one command:

```
../plugkit/scripts/check.sh build && ../plugkit/scripts/check.sh test && ../plugkit/scripts/check.sh docs && ../plugkit/scripts/check.sh design
```

- Only some tests: `../plugkit/scripts/check.sh focus "<part of the test names>"`
- Screenshots: `../plugkit/scripts/check.sh screens ~/Desktop/<plugin>-screens` renders the hidden `[.screens]` tests. Render `main` too and compare. `../plugkit/scripts/pr-images.sh` attaches them to the PR.
- A change to the audio that should leave it unchanged: `../plugkit/scripts/check.sh null origin/main` must say **exact**.
- Speed: `../plugkit/scripts/check.sh cpu origin/main`.
- The plugin in a host's validator: `../plugkit/scripts/check.sh validate`.

The header of `scripts/check.sh` lists every stage. After the first build, the plugkit a plugin actually uses (the commit `PLUGKIT_TAG` in its `plugkit.conf` names) is in `.deps/plugkit-src/`: read the pieces there, not in `../plugkit`, which may be newer.

For plugkit itself, from the plugkit folder: `scripts/check.sh build && scripts/check.sh test && scripts/check.sh docs`.

## The suite's rules

- **eq1 is the reference look.** Every plugin should feel like eq1: calm, reveals information as it's needed, the same control in the same place. When a plugkit piece draws differently from eq1, the fix goes into plugkit.
- **UI comes from plugkit.** Plugins use plugkit's Staple components and tokens (`ui/plugkit/ui/`, its design system in `ui/plugkit/ui/staple/design-system/README.md`). No local copies of a control, colour, font, size or radius: `check.sh design` fails on them.
- **New UI pieces go into plugkit** as reusable components with a header comment, a line in the README's "Every header", a test and a design-system entry, then the plugin uses them at a new pin. A plugin never grows its own version of something another plugin also needs.
- **Pins** are a plugkit tag or a full commit hash on plugkit's `main`, never a branch.
- **Parameter IDs, ranges and defaults** don't change unless the issue says so: saved sessions, presets and automation depend on them.
- **Stay in your repository.** Change another plugin, or plugkit, only through an issue there.

## Releases and tags

- Plugkit tags use `vMAJOR.MINOR.PATCH`.
- When a PR merges, add one short, user-facing line under `Unreleased` in `CHANGELOG.md`, in `Added`, `Changed` or `Fixed`, and include its PR number.
- When Pat prepares a release, the current `Unreleased` entries become that release's notes. Move them under a `vMAJOR.MINOR.PATCH` heading with the release date, then start a fresh `Unreleased` section with the three headings.
- The commit Pat tags updates `CMakeLists.txt`'s `project(plugkit VERSION ...)` to that tag's version. Do not bump the project version in a feature PR or create a tag yourself.
- Plugins pin a plugkit tag. If a plugin needs a merged change before it is tagged, it may pin that full commit on `main`; move the pin to the next plugkit tag when it is available. Never pin a branch (ADR 0002).

## Handing back

- Leave the PR green and say on the issue that it's ready, with what you checked and anything you couldn't.
- **Merges and tags are Pat's.** Don't merge your own PR and don't tag. Pat may tell a session it can merge green PRs in some repositories; that comes from Pat, not from this file.
- Once a PR has merged, tick its box on the tracking issue, and move any `blocked` issue that only waited on it to `ready`.
- If you stop before the PR is ready, push the branch and write on the issue where you got to and what's next, so the next session starts from there.
