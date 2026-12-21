# Typography audit

Run the full audit from the PlugKit checkout when the seven plugin repositories are siblings.

```sh
python3 scripts/font-audit.py ../{eq1,reverb1,delay1,comp1,gate1,limiter1,noise1}/plugin
```

The consolidation pass found 11 lines in the shared UI and six in the Gallery with local sizes or offsets. The revised scan found none in 448 source files, including 133 plugin files and six starter template files. The seven editors already used shared font roles. Comp1's centre readout used the small dial style at a wheel diameter. Both wheels and wheel-sized numeric knobs now use `wheelValueFont` at 15% of diameter, giving 21.6 logical units on a 144-unit face.

Use the text scale or named roles in [Tokens.h](../ui/plugkit/ui/staple/Tokens.h) and the helpers in [Fonts.h](../ui/plugkit/ui/staple/Fonts.h). Check the result at 100% in the Gallery, including long values and narrow layouts. A token can still be inappropriate for the control.

`scripts/check.sh hooks` checks PlugKit UI, Gallery and template sources without requiring sibling repositories. Pass editor source directories explicitly to include additional plugins. The check detects direct numeric font arguments, token offsets, common named sizes and simple local constants. It skips the shared token definitions. It is a source scan and cannot follow arbitrary C++ expressions or verify the rendered result.
