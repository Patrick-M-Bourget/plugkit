#pragma once

// Copied from eq1's plugin/staple/Tokens.h (eq1 at dbb1127), without eq1's own tokens: the Band palette, the window's
// size and its display's, Band panel's and Detection Range bar's layout (the window's padding and gap, the header's,
// footer's and meter rail's sizes and the menus' stay), and the dynamics, handle, dynamicRangeHandle, ghost and
// hoverCard namespaces, which eq1 keeps beside its own components; listed in eq1#231. Of the header namespace, the kit
// has the two tokens plugkit-ui's Preset and A/B widgets read. Of the curve namespace, it has the main curve's stroke
// (eq1's sum) and globalBypassScale, which comp1 shares, kept in motion beside globalBypassFadeMs; eq1's Band curves'
// strokes and alphas and its ghost Bell are here too, as bandCurve and ghostBell, for the eq/ layers. The toggle namespace names the box staple::LookAndFeel::drawToggleButton draws.

// Staple's design tokens: the values in docs/staple-handoff/tokens.json and HANDOFF.md's visual spec,
// kept by hand. The only place in plugkit-ui a colour is written as a number. design-system/ beside this file
// documents the system for eq1 and comp1: its README, tokens.json and the component guidelines.
#include <juce_graphics/juce_graphics.h>

namespace staple::tokens
{
namespace colour
{
    inline const juce::Colour graphite { 0xFF202124 }, greenAccent { 0xFF79D58A };
    inline const juce::Colour bg0 { 0xFF0B0C0F };
    inline const juce::Colour surface1 { 0x09FFFFFF };
    inline const juce::Colour fill1 { 0x0FFFFFFF };
    inline const juce::Colour fill2 { 0x1AFFFFFF };
    inline const juce::Colour fill3 { 0x26FFFFFF };
    inline const juce::Colour raised { 0xD114161A };
    inline const juce::Colour menu { 0xFF16181C };
    // Contrast on bg0: 16.4, 9.1, 5.3 and 2.6 : 1. text4 is below readable contrast: disabled states
    // and decoration only, never text a user must read.
    inline const juce::Colour text1 { 0xFFEEEBE5 };
    inline const juce::Colour text2 { 0xBDEEEBE5 };
    inline const juce::Colour text3 { 0x8AEEEBE5 };
    inline const juce::Colour text4 { 0x52EEEBE5 };
    inline const juce::Colour onLight { 0xFF121316 };
    inline const juce::Colour line1 { 0x0DFFFFFF };
    inline const juce::Colour line2 { 0x1AFFFFFF };
    inline const juce::Colour line3 { 0x2EFFFFFF };
    inline const juce::Colour hoverCardLine { 0x17FFFFFF }; // white at 9 %
    inline const juce::Colour focus { 0xBFFFFFFF };
    inline const juce::Colour curveMain { 0xFFF5B930 };
    inline const juce::Colour curveMainHalo { 0x1AF5B930 };
    inline const juce::Colour curveMainDeep { 0xFF7A4E10 }; // curveMain sunk toward brown: where delay1's echoes fade
    inline const juce::Colour freeze { 0xFF9CD9FF };        // ice blue: a held (frozen) sound, delay1's Freeze
    inline const juce::Colour anSc { 0xFF7FCFC4 };
    inline const juce::Colour dynRange { 0xFFD6455A };
    inline const juce::Colour loudnessLine { 0xFFFF8A3D }; // orange: a loudness drawn over levels (limiter1's peak graph, after Pro-L 2)
    inline const juce::Colour dynLive { 0xFFF5C451 };
    inline const juce::Colour stateOff { 0xFFE5506A };
    inline const juce::Colour stateOffBg { 0x29E5506A };
    inline const juce::Colour placeLeft { 0xFFEEEBE5 };
    inline const juce::Colour placeRight { 0xFFE5604F };
    inline const juce::Colour placeStereo { 0xFFE9B44C };
    inline const juce::Colour placeMid { 0xFF5FCB76 };
    inline const juce::Colour placeSide { 0xFF4FA9E8 };
    inline const juce::Colour meter1 { 0xFF3FC79A };
    inline const juce::Colour meter2 { 0xFFA9D66A };
    inline const juce::Colour meter3 { 0xFFE9B44C };
    inline const juce::Colour meterClip { 0xFFE5604F };
    inline const juce::Colour meterClipOff { 0x14FFFFFF }; // white 8 %, an unlit Clip Light
    inline const juce::Colour meterTrack { 0x59000000 };   // black 35 %, under the Output Meter's bars
    inline const juce::Colour edgeSelectorBase { 0xFF141519 };
    inline const juce::Colour knobFaceTop { 0xFF35373D }, knobFaceMid { 0xFF27282D }, knobFaceEdge { 0xFF1C1D21 };
    inline const juce::Colour knobRim { 0x38FFFFFF };      // white 22 %
    inline const juce::Colour knobRimSmall { 0x33FFFFFF }; // white 20 %, on knobs of 30 px and below
    inline const juce::Colour knobRingLane { 0x0FFFFFFF }; // white 6 %
    inline const juce::Colour dynRangeInner { 0xFF9C3344 }, dynLiveInner { 0xFFC49A34 };
    inline const juce::Colour ringHint { 0xCCFFFFFF };     // the ring's ▲▼ grab hint, white 80 %
    // The Threshold fader: its track, its thumb (a grey gradient with a 1 px top highlight) and the
    // thumb's line, and the Detection Range bar's pill handles.
    inline const juce::Colour faderTrack { 0x59000000 };   // black 35 %
    inline const juce::Colour thumbTop { 0xFF4A4D55 }, thumbBottom { 0xFF34373E };
    inline const juce::Colour thumbHighlight { 0x2EFFFFFF }; // white 18 %
    inline const juce::Colour thumbLine { 0xD9F1EEE8 };      // rgba (241, 238, 232, 0.85)
    inline const juce::Colour pillTop { 0xFF5A5D64 }, pillBottom { 0xFF3A3D44 };
    inline const juce::Colour shadow { 0xFF000000 };
    // The Preset browser's modal: the scrim over the editor, and the dialog's fill and edge.
    inline const juce::Colour scrim { 0x59000000 };      // black 35 %
    inline const juce::Colour dialog { 0xF0131519 };     // rgba (19, 21, 25, 0.94)
    inline const juce::Colour dialogEdge { 0x14FFFFFF }; // white 8 %
    inline const juce::Colour none { 0x00000000 };       // nothing drawn: a widget's own fill or edge turned off
    // The window's three soft neutral highlights over bg0 (HANDOFF.md §4, "Window").
    inline const juce::Colour windowHighlight1 { 0x14E2E6EE }; // rgba (226, 230, 238, 0.08)
    inline const juce::Colour windowHighlight2 { 0x0DAAB2C0 }; // rgba (170, 178, 192, 0.05)
    inline const juce::Colour windowHighlight3 { 0x0F787E8A }; // rgba (120, 126, 138, 0.06)

    // The display: grid lines, and the Analyzer's spectra.
    inline const juce::Colour gridMinor { 0x06FFFFFF }; // white 2.5 %
    inline const juce::Colour gridMajor { 0x0FFFFFFF }; // white 6 %
    inline const juce::Colour gridZero { 0x38FFFFFF };  // white 22 %, the 0 dB line
    inline const juce::Colour anFillTop { 0x33C3CCE6 }, anFillMid { 0x12C3CCE6 }; // 20 % at the top, 7 % at 60 % down, then 0
    inline const juce::Colour anLine { 0x6BCBD3EA };    // the post spectrum, 42 %
    inline const juce::Colour anPeak { 0x29DDE3F5 };    // Peak Hold, 16 %
    inline const juce::Colour anPre { 0x33DDE3F5 };     // the pre spectrum beside the post one, 20 %
    inline const juce::Colour anScLine { 0x8C7FCFC4 };  // the Sidechain spectrum, anSc at 55 %

    // Band handles and the ghost Bell.
    inline const juce::Colour handleRing { 0x8C0A0B0E }; // rgba (10, 11, 14, 0.55), around an unselected handle
    inline const juce::Colour handleSelectedRing { 0xFFFFFFFF }; // and a selected one's, white
    inline const juce::Colour sheen { 0xFFFFFFFF };      // white light: a handle's sheen, the ghost Bell's line
    inline const juce::Colour ghostGlow { 0xFFFFC482 };  // rgb (255, 196, 130), at the ghost Bell's peak
    // A control handle while what it sets is off: curveMain's bypassed look, as eq1 greys its amber Band (band[7]).
    inline const juce::Colour curveMainOff { 0xFFB2A385 };

    // The refined look (after FabFilter Pro-R 2's proportions, Pat 2026-12-14): navy draws the
    // structure (rims, end dots, tabs' underlines, the strip's edge) and curveMain marks values only.
    inline const juce::Colour structure { 0xFF2C4664 };      // a knob's rim and end dots
    inline const juce::Colour structureLit { 0xFF4F86C6 };   // the rim and glow while hovered or dragged, a tab's underline
    inline const juce::Colour structureLine { 0xFF3F6D99 };  // a hairline ring's track, the strip's edge
    inline const juce::Colour refinedFaceTop { 0xFF2A2D3D }, refinedFaceMid { 0xFF1D1F2B }, refinedFaceEdge { 0xFF16171F };
    inline const juce::Colour refinedLabel { 0xFF9A9CA6 };   // a knob's UPPERCASE name
    inline const juce::Colour refinedRing { 0xFFF3C085 };    // a hairline ring's value: band-14, a paler curveMain
    inline const juce::Colour readoutLight { 0xFFD4D6DC };   // the light Knob Readout's chip
    inline const juce::Colour readoutLightValue { 0xFF2A2C33 };
    inline const juce::Colour tabFill { 0xFF121318 };        // a section tab's pill
    inline const juce::Colour stripTop { 0xFF121116 }, stripBottom { 0xFF08080A }; // a ControlStrip's ground
    inline const juce::Colour stripEdge { 0xFF2F5578 };      // a ControlStrip's top line, at strip::edgeAlpha
    inline const juce::Colour bulgeFill { 0xFF13253A };      // a ControlStrip's bulge and the pool under it
} // namespace colour

namespace size
{
    constexpr float fs1 = 10.0f;
    constexpr float fs2 = 11.0f;
    constexpr float fs3 = 12.0f;
    constexpr float fs4 = 13.0f;
    constexpr float fs5 = 16.0f;
    // Roles outside the body text scale, in logical units at 100% UI scale.
    constexpr float arcEndpoint = 9.0f;
    constexpr float selectorValue = 14.0f;
    constexpr float dialValue = 15.0f;
    constexpr float galleryTitle = 20.0f;
    constexpr float loudnessValue = 24.0f;
    constexpr float loudnessValueWide = 33.6f;
    // Uppercase text's letter-spacing, 0.08 em (design-system/tokens.json, the "section" style's letterSpacing), as a
    // juce::Font extra kerning factor. Mixed-case text has none.
    constexpr float capsTracking = 0.08f;
    constexpr float r1 = 4.0f;
    constexpr float r2 = 6.0f;
    constexpr float r3 = 10.0f;
    constexpr float iconStroke = 1.5f;
    constexpr float iconGrid = 16.0f;
    constexpr float focusWidth = 2.0f, focusOffset = 2.0f;
} // namespace size

// The window's areas and menus, at 100 % UI scale (HANDOFF.md §2, §4, §9; §4 "Menus / popovers / cards"): the
// window's padding and the gap between its rows, the header's and footer's height and the Output Meter rail's width.
namespace layout
{
    // Default full editors in logical pixels at 100% UI scale. Session retains each plugin's resize limits and saved size.
    constexpr int editorSmallWidth = 960, editorSmallHeight = 640;
    constexpr int editorMediumWidth = 1100, editorMediumHeight = 700;
    constexpr int editorLargeWidth = 1200, editorLargeHeight = 760;
    constexpr int outerPadding = 14, gap = 12;
    constexpr int headerHeight = 52, footerHeight = 44, meterWidth = 40;
    // A plugin's body under the control row (gate1, delay1, reverb1): a meter's column (Output, Gain Reduction, Key,
    // each meterWidth, with its MeterLabel under it), and the control row's columns, the gap between its groups, the
    // advanced row's gap above it and the caption line over a control.
    constexpr int controlColumn = 80, sideColumn = 168, groupGap = 30, advancedGap = 18, captionHeight = 18;
    constexpr int menuItemHeight = 30, menuPadding = 6, menuSeparatorMargin = 5;
} // namespace layout

// Knobs and the Dynamic Range ring around the Gain knob.
namespace knob
{
    constexpr float frequency = 50.0f, gain = 66.0f, q = 50.0f, small = 30.0f;
    // The family's one-knob size: a view's one-knob control, centred, with smaller controls beside it (comp1's
    // Compact View Comp). Beyond Staple's Frequency, Gain, Q and small sizes, approved for that view alone.
    constexpr float hero = 120.0f;
    // A strip's centre wheel (staple::Wheel, reverb1's Decay, as Pro-R 2's Space wheel): its value always in its face,
    // a satellite knob (the small size) on its rim at wheelSatelliteAngle radians clockwise from 12 o'clock, sunk
    // wheelSatelliteSink of its diameter into the rim, and a dot per choice wheelDotGap outside the rim, from
    // wheelDotsFrom to wheelDotsTo radians (its upper left), wheelDot across and wheelDotChosen for the chosen one.
    constexpr float wheel = 86.0f;
    constexpr float wheelSatelliteAngle = 0.8f, wheelSatelliteSink = 0.4f;
    constexpr float wheelDotGap = 9.0f, wheelDotsFrom = -1.45f, wheelDotsTo = -0.25f;
    constexpr float wheelDot = 4.0f, wheelDotChosen = 7.0f, wheelDotHit = 14.0f;
    constexpr float rim = 2.0f, rimSmall = 1.5f;           // rimSmall at 30 px and below
    constexpr float arc = 3.0f, arcSmall = 2.0f;           // arcSmall below arcSmallBelow
    constexpr float arcSmallBelow = 40.0f;
    constexpr float arcInset = 4.5f, arcInsetProportion = 0.1f; // the arc's radius is r - max (arcInset, d x arcInsetProportion)
    constexpr float sweepDegrees = 270.0f;
    constexpr float arcGlow = 1.5f, arcGlowAlpha = 0.3f;   // a wider translucent stroke under the arc
    // Above this diameter, the rim, arc and glow widths grow in proportion to it (staple::knobStrokes), so a hero knob
    // reads as the same recipe; at and below it they are the widths above.
    constexpr float strokesScaleAbove = gain;
    constexpr float originStubDegrees = 0.5f;              // what the arc shows at its origin
    constexpr float dragPixels = 200.0f, fineDragPixels = 800.0f; // the full range, and with Shift
    constexpr float ringLane = 12.0f, ringOffset = 10.0f;
    constexpr float ringHitWidth = 16.0f;      // the band a ring takes presses on, centred on its lane (wider than a thin lane)
    constexpr float ringStubDegrees = 4.0f;    // what a ring draws at its value where its arc is empty, so it reads as a ring
    constexpr float ringRangeAlpha = 0.85f, ringRangeBypassedAlpha = 0.3f; // the range arc, and under Dynamics Bypass
    constexpr float liveGainMinimum = 0.05f; // dB: the Live Gain arc hides below this movement
    constexpr float ringDbPerDrag = 60.0f;   // dB per dragPixels (fineDragPixels with Shift)

    // The refined look (Knob::Look::refined), measured from FabFilter Pro-R 2 and scaled to a 1200 px
    // window: three tiers of knob (small, medium, wheel, about 1 : 1.6 : 3) and a wheel's satellite; a flat navy face
    // with a rim rim wide in colour::structure; the value arc arcInset in from the rim's outer edge, arc wide on a small
    // knob, arcMedium from medium and arcWheel from wheel, with no glow and no track; a glyph (Knob::setGlyph) glyph of
    // the diameter across at glyphAlpha; an end dot endDot across endDotGap outside the rim (or the ring) at
    // +/- endDotDegrees; and while hovered or dragged the rim in structureLit with a glow hoverGlow wide.
    namespace refined
    {
        constexpr float small = 56.0f, medium = 92.0f, wheel = 168.0f, satellite = 50.0f;
        // The large tier (plugkit#393, after Pro-L 2's Gain and Output): a Wheel with no satellite or dots, its value
        // and a caption in its face, at the ends of a strip (limiter1's Gain and Ceiling); largeCompact in a 960 wide
        // Compact view.
        constexpr float large = 120.0f, largeCompact = 116.0f;
        // Intermediate wheel for a centre control with a full-size satellite and Space dots.
        constexpr float wheelCompact = 144.0f;
        constexpr float rim = 1.2f, arcInset = 3.5f;
        constexpr float arc = 2.0f, arcMedium = 2.5f, arcWheel = 4.0f;
        constexpr float glyph = 0.34f, glyphAlpha = 0.92f, glyphStroke = 1.6f;
        constexpr float endDot = 3.6f, endDotGap = 6.0f, endDotDegrees = 140.0f;
        constexpr float hoverGlow = 4.0f, hoverGlowAlpha = 0.20f;
        // A hairline ring (ParameterRing::Style::hairline): its lane ringLane wide at ringOffset outside
        // the face, a 1 px track in structureLine at ringTrackAlpha (ringTrackHoverAlpha while hovered or dragged), the
        // value as an arc ringLane wide in refinedRing, and a dot ringDot across at the value.
        constexpr float ringLane = 2.0f, ringOffset = 7.0f, ringTrack = 1.0f, ringDot = 4.4f;
        constexpr float ringTrackAlpha = 0.45f, ringTrackHoverAlpha = 0.9f;
        // A knob's name: UPPERCASE, labelSize, bold, tracked labelTracking.
        constexpr float labelSize = 11.0f, labelTracking = 0.07f;
        // A refined Wheel: its satellite sunk satelliteSink of its diameter into the wheel's rim, the value in its face
        // wheelValue of the wheel's diameter tall, and the satellite's value in its face.
        constexpr float satelliteSink = 0.2f, wheelValue = 0.15f, satelliteValue = 11.0f;
    } // namespace refined
} // namespace knob

// A section tab (staple::SectionTab) and the view selector (staple::ViewSelector), the refined look's (after FabFilter
// Pro-R 2's Modern / Auto Gate tabs and its Vintage selector), in px: a section tab is a pill height tall with radius
// corners, an icon-only tab iconOnly wide and side icons sideIcon wide. The bottom inset
// keeps existing control strip layouts stable. The view selector is selectorWidth by selectorHeight with selectorRadius
// corners, clear at rest (fill2 while hovered or open), its menu menuWidth wide, its underline at selectorRestGlow.
namespace tab
{
    constexpr float height = 22.0f, radius = 6.0f, iconOnly = 40.0f, sideIcon = 26.0f, iconSize = 14.0f;
    constexpr float glowWidth = 1.5f, glowCorner = 19.0f, glowDip = 2.0f, restGlow = 0.45f;
    constexpr float selectorWidth = 132.0f, selectorHeight = 30.0f, selectorRadius = 8.0f, selectorRestGlow = 0.3f;
    constexpr int menuWidth = 168;
} // namespace tab

// A refined control strip (staple::ControlStrip), after FabFilter Pro-R 2's, in px: a top line edgeAlpha strong; a bulge
// round the wheel bulgeHalf wheel diameters each side of its centre and bulgeHeight wheel diameters tall, its edge
// bulgeEdge wide in structureLine with a glow in structureLit, reaching edgeReach wheel diameters each side; and the
// knobs' spacing: small knob centres smallPitch apart, toMedium from a small knob to a medium one, mediumToWheel from a
// medium knob to the wheel's centre.
namespace strip
{
    constexpr float bulgeHalf = 1.85f, bulgeHeight = 0.39f, bulgeEdge = 1.4f, edgeReach = 2.4f, edgeAlpha = 0.35f;
    constexpr int smallPitch = 104, toMedium = 120, mediumToWheel = 180;
} // namespace strip

// Popovers (HANDOFF.md §4 "Menus / popovers / cards"), in px: the gap to their opener, by the side they
// open on (the footer's popovers end 38 px above the bottom of a 28 px button), and their edge, inside
// the card as a border-box border is.
namespace popover
{
    constexpr int gapAbove = 10, gapBelow = 6;
    constexpr int edge = 1;
} // namespace popover

// The main curve on a display (HANDOFF.md §4 "Curves"): a line in curveMain over its halo in curveMainHalo, and a wider,
// fainter halo in place of a blur; widths in px, the alpha 0 to 1. Copied from eq1's plugin/staple/Tokens.h, curve::sum,
// sumHalo, sumOuterHalo and sumOuterHaloAlpha (eq1 at 33fee16).
namespace curve
{
    constexpr float mainLine = 2.0f, mainHalo = 4.0f, mainOuterHalo = 8.0f, mainOuterHaloAlpha = 0.5f;
} // namespace curve

// A stock toggle (staple::LookAndFeel::drawToggleButton), in px: its box, inset from the left and centred down it, and
// the gap between the box and the label. staple::LookAndFeel::idealToggleWidth adds the label's width.
namespace toggle
{
    constexpr float inset = 2.0f, box = 14.0f, labelGap = 6.0f;
} // namespace toggle

// The suite's control row (staple/controls/LabelledKnob.h, HeroControl.h, PillButton.h, SegmentedSwitch.h and
// ControlSlab.h, lifted from gate1), in px: a Segmented Switch's track height, its segments' text padding and the
// corner of a focused segment's ring; a Pill Button's height and its text's padding; and the slab's wash from the top
// centre and its hairline along the top, as alphas of curveMain.
namespace controls
{
    constexpr int switchHeight = 26, segmentPadding = 14;
    constexpr float segmentFocusRadius = 5.0f;
    constexpr int pillHeight = 30, pillPadding = 20;
    // A Pill Button with momentary hold (PillButton::setMomentaryHold): pressed this long, in ms, it lets go on release.
    constexpr int momentaryHoldMs = 300;
    constexpr float slabWashTop = 0.09f, slabWashMid = 0.025f, slabHairline = 0.45f;
} // namespace controls

// The readouts' colours, in eq1's look (its knob names and its Knob Readout): a control's name and its hint line in
// text3, its value in text1. A control's own colour is on its knob's arc, not its value. A control switched off or
// disabled draws both dimmed, offAlpha of text3.
namespace readout
{
    inline const juce::Colour label = colour::text3;
    inline const juce::Colour value = colour::text1;
    inline const juce::Colour hint = colour::text3;
    constexpr float offAlpha = 0.6f;
} // namespace readout

// Shadows: CSS blur radius and offset, as juce::DropShadow takes them.
namespace shadow
{
    inline const juce::DropShadow shadow1 { colour::shadow.withAlpha (0.45f), 24, { 0, 8 } };  // menus, popovers, tooltips
    inline const juce::DropShadow shadow2 { colour::shadow.withAlpha (0.55f), 48, { 0, 18 } }; // the context menu, dialogs
    inline const juce::DropShadow knob { colour::shadow.withAlpha (0.4f), 14, { 0, 6 } };
    inline const juce::DropShadow knobSmall { colour::shadow.withAlpha (0.35f), 8, { 0, 3 } }; // 30 px and below
    inline const juce::DropShadow handle { colour::shadow.withAlpha (0.45f), 5, { 0, 0 } };
    inline const juce::DropShadow thumb { colour::shadow.withAlpha (0.5f), 5, { 0, 2 } }; // the fader's thumb, the bar's pills
    inline const juce::DropShadow panThumb { colour::shadow.withAlpha (0.5f), 3, { 0, 1 } }; // a PopoverSlider's small thumb (eq1's Output Pan's)
    inline const juce::DropShadow selectedHandle { colour::shadow.withAlpha (0.45f), 8, { 0, 0 } };
} // namespace shadow

namespace motion
{
    constexpr int dur1Ms = 120, dur2Ms = 180, dur3Ms = 240; // hover/press, menus/cards, panels
    constexpr int hoverFadeMs = 220;                        // a Band curve's hover fade, and the Hover Card's hide delay
    constexpr int globalBypassFadeMs = 150;                 // the display's curves fading into and out of Global Bypass
    constexpr float globalBypassScale = 0.45f;              // what shows the plugin's work, of its usual alphas, under Global Bypass
    // The one easing curve: cubic-bezier (0.2, 0.7, 0.2, 1).
    constexpr float easeX1 = 0.2f, easeY1 = 0.7f, easeX2 = 0.2f, easeY2 = 1.0f;
    // Menus, popovers and cards pop in from 3 px lower at 98.5 % scale.
    constexpr float popInOffset = 3.0f, popInScale = 0.985f;
    constexpr float hoverBrightness = 1.18f, pressedBrightness = 1.3f, disabledAlpha = 0.35f;
    constexpr float bypassedAlpha = 0.38f; // a Bypassed Band's Band panel and Hover Card values
} // namespace motion

// The header (HANDOFF.md §5.6), in px: the padding either side of its text buttons' text (A/B Compare,
// Copy), and the gap between the Preset name and its Modified dot (the button's 8 px gap and the dot's
// 6 px margin).
namespace header
{
    constexpr int chipPadding = 10;
    constexpr float modifiedDotGap = 14.0f;
} // namespace header

// The footer, in px, from eq1's (FooterBar): its row's left inset, the height of everything on it (a selector's box, a readout, UI Scale), the gap between its pieces, the gap between a selector's label and
// its box, a selector box's padding either side of its text, and the Output readout's least width.
namespace footer
{
    constexpr int inset = 10, itemHeight = 28, surfaceHeight = 30, gap = 12, labelGap = 6, outputWidth = 70;
    constexpr float selectorPaddingLeft = 12.0f, selectorPaddingRight = 10.0f;
} // namespace footer
// The slide-out panel (SlideOutPanel), lifted from eq1's dynamics section (eq1's DynamicsSection, between its Band
// panel's Gain and Q), in px: its size, padding and the gap after its Threshold fader, its column, the icons at the
// column's top and the button under them; and the Threshold fader's (ThresholdFader) size, track and thumb. The meter
// gradient behind the fader's track: its stops at 55 % and 78 % up, and how faint it shows where the level hasn't
// reached.
// A section's icons over the small knob that heads it (staple::SectionIcons, eq1's X, power and » over a dynamic
// Band's Gain): each icon's side, the gap between them, and the icons' drawn sizes (eq1's 10, 12 and 11 px).
namespace sectionIcons
{
    constexpr int icon = 22, gap = 6;
    constexpr float clearSize = 10.0f, powerSize = 12.0f, openSize = 11.0f;
} // namespace sectionIcons

namespace slideOut
{
    constexpr int width = 134, height = 108, paddingX = 10, paddingY = 6, gap = 10, columnWidth = 78;
    constexpr int icon = 22, iconGap = 4, buttonHeight = 24, knobLabelGap = 1, knobLabelHeight = 12, knobGap = 10;
    constexpr int faderWidth = 26, faderTrack = 80, faderTrackWidth = 7, faderThumbHeight = 16;
    constexpr float faderThumbLineRadius = 1.0f;
    constexpr float meterBehindAlpha = 0.16f, meterStop2 = 0.55f, meterStop3 = 0.78f;
    // Opened as a card (SlideOutPanel::showAsCard): the gap over the control it opens from.
    constexpr int cardGap = 10;
} // namespace slideOut

// The suite's palette for anything that follows one of several things on a display: 24 colours, and their desaturated
// variants for one that is Bypassed (design-system/tokens.json, band-01 to band-24). eq1's Bands take them by slot,
// 1 to 24. Copied from eq1's plugin/staple/Tokens.h (eq1 at 9f171ae), listed in eq1#231.
inline const juce::Colour band[24] = {
    juce::Colour (0xFF58C0F8), juce::Colour (0xFFF19E63), juce::Colour (0xFF7FC982), juce::Colour (0xFFDC98E0), juce::Colour (0xFF28CBDA), juce::Colour (0xFFFA938C), juce::Colour (0xFFBAA4FB), juce::Colour (0xFFD9AD4C), juce::Colour (0xFF8DB2FF), juce::Colour (0xFFB2BE5A), juce::Colour (0xFFF291B8), juce::Colour (0xFF46CEB0),
    juce::Colour (0xFF9BD0FF), juce::Colour (0xFFF3C085), juce::Colour (0xFF92DEB5), juce::Colour (0xFFF5B3DE), juce::Colour (0xFF7FD9F5), juce::Colour (0xFFFFB69C), juce::Colour (0xFFDEBAF9), juce::Colour (0xFFD9CC83), juce::Colour (0xFFBEC4FF), juce::Colour (0xFFB6D795), juce::Colour (0xFFFFB1BC), juce::Colour (0xFF7ADFD8)
};
inline const juce::Colour bandBypassed[24] = {
    juce::Colour (0xFF8AAABD), juce::Colour (0xFFBC9E8A), juce::Colour (0xFF94AD94), juce::Colour (0xFFB49BB4), juce::Colour (0xFF84ADB2), juce::Colour (0xFFBF9A96), juce::Colour (0xFFA6A0BE), juce::Colour (0xFFB2A385), juce::Colour (0xFF97A5C2), juce::Colour (0xFFA3A888), juce::Colour (0xFFBD99A6), juce::Colour (0xFF88AEA3),
    juce::Colour (0xFF90A7C0), juce::Colour (0xFFB7A087), juce::Colour (0xFF8DAE9B), juce::Colour (0xFFB99AAE), juce::Colour (0xFF86ACB8), juce::Colour (0xFFBE9C90), juce::Colour (0xFFAD9DBA), juce::Colour (0xFFABA686), juce::Colour (0xFF9EA2C1), juce::Colour (0xFF9BAB8D), juce::Colour (0xFFBF999E), juce::Colour (0xFF85AEAB)
};

// An EQ display's Band curves (plugkit::ui::eq::CurveCache), beside the main curve, which is the sum: widths in px,
// alphas 0 to 1. Copied from eq1's plugin/staple/Tokens.h (eq1 at d715e43, its curve namespace), listed in eq1#231.
namespace bandCurve
{
    constexpr float line = 1.0f, lineAlpha = 0.5f, fillAlpha = 0.1f;                  // other Bands
    constexpr float hoverLine = 1.5f, hoverLineAlpha = 0.95f, hoverFillAlpha = 0.26f; // other Bands on hover
    constexpr float selectedLine = 1.5f, selectedFillAlpha = 0.3f;
    constexpr float glow = 2.0f, glowAlpha = 0.3f; // around the selected Band's line, as stacked strokes
    constexpr float bypassedSelectedLineAlpha = 0.5f, bypassedSelectedFillAlpha = 0.14f;
    constexpr float bypassedScale = 0.6f; // other Bypassed Bands, of their usual alphas
    constexpr float washAlpha = 0.2f, bypassedWashAlpha = 0.1f; // the Dynamic Range wash, in dynRange
    constexpr float globalBypassSumAlpha = 0.3f; // the sum under Global Bypass (motion::globalBypassScale scales the rest)
} // namespace bandCurve

// The ghost Bell over an EQ display's empty space (plugkit::ui::eq::GhostLayer). Copied from eq1's
// plugin/staple/Tokens.h (eq1 at d715e43, its ghost namespace), listed in eq1#231.
namespace ghostBell
{
    constexpr double q = 1.0, minimumGainProportion = 0.12; // of the Display Range, away from 0 dB
    constexpr float peakClearance = 60.0f, span = 190.0f;   // the peak from the top and bottom; the Bell either side
    constexpr float stroke = 1.75f, strokeAlpha = 0.38f;
    constexpr float lineTopAlpha = 0.03f, lineMiddleAlpha = 0.16f, lineBottomAlpha = 0.1f;
    constexpr float glowDiameter = 90.0f, glowAlpha = 0.16f, glowMiddleAlpha = 0.05f;
    constexpr float readoutAboveBottom = 10.0f, labelClearance = 46.0f, fadedLabelAlpha = 0.12f;
    constexpr int fadeInMs = 600;
} // namespace ghostBell

// The Hover Card over a Band's handle on an EQ display (plugkit::ui::eq::HoverCard), in px. Copied from eq1's
// plugin/staple/Tokens.h (eq1 at d715e43, its hoverCard namespace), listed in eq1#231.
namespace bandHoverCard
{
    constexpr int width = 172, height = 70, padding = 8;
    constexpr int gap = 18;       // between the card and its handle's centre
    constexpr int inset = 6;      // from the display's left and right
    constexpr int roomAbove = 100; // above its handle when the handle is further than this from the display's top
    constexpr float tip = 9.0f;   // the arrow tip's square, turned 45 degrees and half showing
    constexpr int restMs = 300;   // the pointer's rest on a handle before the card shows
} // namespace bandHoverCard

// eq1's Band panel (plugkit::ui::eq::BandPanel): a slab with a bell rising bell px from its top edge, its content
// paddingTop below the slab's top, the Shape and Stereo Placement Edge selectors flush with its sides, the dynamics
// icons above Gain, and the slab's growth upwards while the dynamics section is open. Copied from eq1's
// plugin/staple/Tokens.h layout (eq1 at d715e43), named apart from it until eq1 uses this one.
namespace bandPanel
{
    constexpr int bell = 22, paddingTop = 22, paddingBottom = 10;
    constexpr float bellSigma = 0.14f, washTop = 0.14f, washMid = 0.035f, hairlineAlpha = 0.45f;
    constexpr int columnGap = 10, knobGap = 8, frequencyColumn = 64;
    constexpr int edgeSelectorWidth = 104, edgeSelectorHeight = 34, slopeButtonWidth = 90;
    constexpr int iconButton = 24;
    constexpr int dynamicsIcon = 22, dynamicsIconsAbove = 42, dynamicsIconGap = 6;
    constexpr int openGrowth = 11;
} // namespace bandPanel

// The point handle (staple::handles::pointStyle and paintPoint): a dot that marks a point on a display in its own colour,
// as eq1's Band handles do (HANDOFF.md §4 "Band handles"), sizes in px, alphas 0 to 1; and the range handle
// (handles::paintRangeHandle), the ▲▼ that drags a range from a point, as eq1's Dynamic Range Handle does. Copied from
// eq1's plugin/staple/Tokens.h (eq1 at 9f171ae), listed in eq1#231.
namespace handle
{
    constexpr float diameter = 16.0f, hoverScale = 1.15f, selectedDiameter = 22.0f;
    constexpr float selectedRing = 2.0f, glow = 10.0f, glowAlpha = 0.4f, sheenAlpha = 0.16f;
    constexpr float sheenReach = 0.7f;                            // of the radius, where the sheen reaches 0
    constexpr float ring = 1.0f;                                  // handleRing, around an unselected handle
    constexpr float bypassedAlpha = 0.85f, bypassedRingAlpha = 0.6f; // a Bypassed handle, and its selected ring
    constexpr float hitRadius = 9.0f;                             // at least, from the centre
    constexpr float soloRing = 2.0f, soloRingOffset = 5.0f;       // the Solo cue's ring, outside the handle
} // namespace handle

namespace dynamicRangeHandle
{
    constexpr float triangleWidth = 10.0f, triangleHeight = 7.0f, gap = 3.0f;
    constexpr float width = 18.0f, height = 26.0f;
    constexpr float belowHandle = 26.0f, edgeInset = 14.0f; // with no Dynamic Range; kept inside the top and bottom
    constexpr float restingAlpha = 0.55f;                   // other Dynamic Bands' handles, until hovered
} // namespace dynamicRangeHandle

// The range bar (staple::RangeBar): a Frequency range as a segment between two pill handles on a display's Frequency
// axis, their Frequencies above them and a faint column of its colour rising from it, as eq1's Detection Range bar
// draws it (HANDOFF.md §5.5), in px; the column's alpha 0 to 1. Copied from eq1's layout and dynamics tokens (eq1 at
// 9f171ae), listed in eq1#231.
namespace rangeBar
{
    constexpr int pillWidth = 12, pillHeight = 20, segmentHitHeight = 12, segmentHeight = 3;
    constexpr float segmentRadius = 2.0f; // the segment's corners
    constexpr int labelAbove = 26, columnHeight = 190;
    constexpr float columnAlpha = 0.16f;
} // namespace rangeBar
} // namespace staple::tokens
