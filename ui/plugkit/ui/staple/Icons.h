#pragma once

// Copied from eq1's plugin/staple/Icons.h (eq1 at dbb1127), with plugkit's expand, collapse, lock, pause and restart added; listed
// in eq1#231.

#include <juce_graphics/juce_graphics.h>

#include <array>

namespace staple
{

// Every icon the Staple prototype uses, from its SVG paths (HANDOFF.md §8). Named for what they show;
// one icon serves several controls (headphones for Solo and Detection Audition).
enum class Icon
{
    power, close, more, dropdown, chevronUp, submenu, check, previous, next, undo, redo,
    headphones, detectionSource, track, freeze, dynamicsOpen, phaseInvert, meter, uiScale, search, star,
    peakHold, resizeGrip, dynamicRangeHandleUp, dynamicRangeHandleDown,
    // Shapes
    bell, lowShelf, highShelf, lowCut, highCut, notch, bandPass, tiltShelf, flatTilt, allPass,
    // Stereo Placements: drawn over placementStereo at low opacity for the part not processed
    placementStereo, placementLeft, placementRight, placementMid, placementSide,
    // Detection Range
    detectionRangeBand, detectionRangeFree,
    // A view or window-size switch: plugkit's own, from the design system's Footer preview
    expand, collapse,
    // A padlock: plugkit's own, for a setting a Preset load leaves where it is (Lock Mix)
    lock,
    // A meter's pause and restart: plugkit's own, for the Loudness Panel (limiter1, after FabFilter Pro-L 2)
    pause, restart,
    // Toggles above a main knob (Pat, 2026-12-14: buttons on the panel are icons, above the knobs): plugkit's own, for
    // a time effect's Sync (a metronome) and Tap (a tap's ripple), and an Auto (an A) such as limiter1's Auto Release
    sync, tap, automatic,
    // A toggle above a knob for a setting that turns one side the other way (delay1's Pitch Mirror): plugkit's own, two
    // arrows side by side, the left one up and the right one down
    mirror,
    // Glyphs for a refined knob's face (Knob::setGlyph), on a 16 px grid, after the refined reverb1 artboard: bars
    // stepping in (Pre-delay), a wave (Character), a sparkle (Shimmer), arrows out and back (Distance), a roll-off
    // (Tone), two overlapping circles (Width), a cross (Mix), a line with an arrow down from it (Duck), a fall
    // (Release); and a music note (a tempo Sync, Pat's choice over the metronome for reverb1)
    predelay, character, shimmer, distance, tone, width, mix, duck, release, note,
    lookahead, attack, transients, inflate, clip,
    compactView, fullView, learn
};

inline constexpr int numIcons = static_cast<int> (Icon::learn) + 1;

// Its name in the prototype's terms, for tests and debugging.
const char* nameOf (Icon icon);

// The icon's outline in its own grid, parsed once, and that grid's area.
const juce::Path& pathOf (Icon icon);
juce::Rectangle<float> gridOf (Icon icon);

// Fitted into the area, centred, keeping its proportions: stroked 1.5 px wide with round caps and
// joins whatever its size, or filled (star, Dynamic Range Handles).
void drawIcon (juce::Graphics& g, Icon icon, juce::Rectangle<float> area, juce::Colour colour);
void fillIcon (juce::Graphics& g, Icon icon, juce::Rectangle<float> area, juce::Colour colour);

} // namespace staple
