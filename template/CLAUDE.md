# @PRODUCT@

- Read `CODING_STANDARDS.md` (plugkit's, copied byte for byte; `check.sh docs` holds it equal) and `GLOSSARY.md` before changing code.
- The Engine (`engine/`) stays plain C++ with no JUCE. The Plugin Shell (`plugin/`) reads the host parameters into `Settings` once a block and hands them to the Engine.
- Shared code lives in plugkit. Change it there, release a tag, and bump `PLUGKIT_TAG` in `plugkit.conf`.
- Check with plugkit's harness from this folder: `<plugkit>/scripts/check.sh build`, then `test`, `validate` and `docs`.
