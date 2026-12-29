// The refined look (after FabFilter Pro-R 2's proportions, measured 2026-12-14): Knob::Look::refined, the hairline
// ParameterRing, the light Knob Readout and a refined Wheel, against plugkit's test editor (TestProcessor.h).

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/Painting.h"
#include "plugkit/ui/staple/LookAndFeel.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"
#include "plugkit/ui/staple/controls/Wheel.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <memory>

using Catch::Matchers::WithinAbs;
using plugkit::test::TestProcessor;
namespace refined = staple::tokens::knob::refined;
namespace colour = staple::tokens::colour;

namespace
{

// How far apart two colours are, the largest of their channel differences.
int distance (juce::Colour a, juce::Colour b)
{
    return std::max ({ std::abs (a.getRed() - b.getRed()), std::abs (a.getGreen() - b.getGreen()), std::abs (a.getBlue() - b.getBlue()) });
}

} // namespace

TEST_CASE ("A refined knob keeps its size, value and parameter; its ideal size holds its end dots and glow")
{
    harness::OpenEditor<TestProcessor> host;
    staple::LabelledKnob knob (host.parameter (TestProcessor::gainId), "Gain", refined::small);
    host.editor->addAndMakeVisible (knob);
    auto& dial = knob.knob();
    const int standardSize = dial.getIdealSize();
    CHECK (dial.getLook() == staple::Knob::Look::standard);
    knob.setLook (staple::Knob::Look::refined, staple::Icon::bell);
    CHECK (dial.getLook() == staple::Knob::Look::refined);
    REQUIRE (dial.getGlyph().has_value());
    CHECK (*dial.getGlyph() == staple::Icon::bell);
    CHECK (dial.getDiameter() == refined::small);
    // The end dots sit endDotGap outside the rim; the glow reaches hoverGlow out.
    const float reach = std::max (refined::small / 2.0f + refined::endDotGap + refined::endDot / 2.0f, refined::small / 2.0f + refined::hoverGlow);
    CHECK (static_cast<float> (dial.getIdealSize()) / 2.0f >= reach);
    host.set (TestProcessor::gainId, 6.0f);
    host.settle();
    CHECK (dial.tooltipValue() == knob.knob().tooltipValue());
    dial.setValue (dial.getMinimum(), juce::sendNotificationSync);
    CHECK_THAT (host.parameter (TestProcessor::gainId).getValue(), WithinAbs (0.0, 1.0e-6));
    // Back to standard: its size is as before.
    knob.setLook (staple::Knob::Look::standard);
    CHECK (dial.getIdealSize() == standardSize);
    host.editor->removeChildComponent (&knob);
}

TEST_CASE ("A refined knob is lit while hovered, and tells its owner as it lights and goes out")
{
    harness::OpenEditor<TestProcessor> host;
    staple::Knob dial (refined::small, "Gain");
    dial.setLook (staple::Knob::Look::refined);
    host.editor->addAndMakeVisible (dial);
    dial.setBounds (40, 40, dial.getIdealSize(), dial.getIdealSize());
    int changes = 0;
    dial.onLitChange = [&changes] { ++changes; };
    CHECK (! dial.isLit());
    const auto at = dial.getFaceCentre().roundToInt();
    auto source = juce::Desktop::getInstance().getMainMouseSource();
    dial.mouseEnter (juce::MouseEvent (source, at.toFloat(), {}, {}, {}, {}, {}, {}, &dial, &dial, juce::Time::getCurrentTime(), at.toFloat(),
                                       juce::Time::getCurrentTime(), 0, false));
    CHECK (dial.isLit());
    CHECK (changes == 1);
    dial.mouseExit (juce::MouseEvent (source, at.toFloat(), {}, {}, {}, {}, {}, {}, &dial, &dial, juce::Time::getCurrentTime(), at.toFloat(),
                                      juce::Time::getCurrentTime(), 0, false));
    CHECK (! dial.isLit());
    CHECK (changes == 2);
    host.editor->removeChildComponent (&dial);
}

TEST_CASE ("A hairline ring takes the refined lane, defaults to refinedRing, and still sets its parameter")
{
    harness::OpenEditor<TestProcessor> host;
    staple::Knob dial (refined::small, "Gain");
    dial.setLook (staple::Knob::Look::refined);
    staple::ParameterRing ring (dial, host.parameter (TestProcessor::mixId));
    ring.setVisible (true);
    const int laneSize = dial.getIdealSize();
    CHECK (ring.getStyle() == staple::ParameterRing::Style::lane);
    ring.setStyle (staple::ParameterRing::Style::hairline);
    CHECK (ring.getStyle() == staple::ParameterRing::Style::hairline);
    CHECK (ring.getColour() == colour::refinedRing);
    // The hairline lane sits closer than the standard lane, so the knob needs no more room.
    CHECK (dial.getIdealSize() <= laneSize);
    CHECK (dial.isOnRing (dial.getFaceCentre().translated (0.0f, -(refined::small / 2.0f + refined::ringOffset))));
    CHECK (! dial.isOnRing (dial.getFaceCentre()));
    ring.setValue (ring.getMaximum(), juce::sendNotificationSync);
    CHECK_THAT (host.parameter (TestProcessor::mixId).getValue(), WithinAbs (1.0, 1.0e-6));
    // A colour set before or after the style is kept.
    ring.setColour (colour::text2);
    ring.setStyle (staple::ParameterRing::Style::lane);
    ring.setStyle (staple::ParameterRing::Style::hairline);
    CHECK (ring.getColour() == colour::text2);
    CHECK (dial.getIdealSize() <= laneSize);
}

TEST_CASE ("Themed handle cards use the same surface and border as knob readouts")
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::Component owner;
    const juce::Colour surface { 0xff182e26 };
    owner.setColour (staple::LookAndFeel::fillId, surface);
    owner.setColour (staple::LookAndFeel::accentId, colour::greenAccent);
    const auto paint = [&] (bool handle, juce::Colour accent = {}) {
        return harness::paintImage (150, 70, [&] (juce::Graphics& g) {
            g.fillAll (colour::bg0);
            const juce::Rectangle<float> box { 10, 10, 125, 43 };
            if (handle)
                staple::drawReadoutCard (g, box, "Threshold", "-18 dB", false, &owner);
            else
                staple::drawReadoutCardBackground (g, box, owner, accent);
        });
    };
    const auto handle = paint (true);
    const auto knob = paint (false);
    const auto frozen = paint (false, colour::freeze);
    CHECK (distance (handle.getPixelAt (16, 30), surface) < 2);
    CHECK (distance (handle.getPixelAt (10, 30), knob.getPixelAt (10, 30)) < 2);
    CHECK (distance (frozen.getPixelAt (10, 30), knob.getPixelAt (10, 30)) > 5);
}

TEST_CASE ("The light Knob Readout is a light chip with dark text; the standard one stays dark")
{
    const auto card = [] (bool light) {
        return harness::paintImage (200, 60, [light] (juce::Graphics& g) {
            g.fillAll (colour::bg0);
            staple::drawReadoutCard (g, { 10.0f, 10.0f, 180.0f, 40.0f }, "Decay", "2.40 s", light);
        });
    };
    const auto light = card (true);
    const auto dark = card (false);
    // A corner of the chip, clear of the text.
    CHECK (distance (light.getPixelAt (16, 14), colour::readoutLight) < 8);
    CHECK (distance (dark.getPixelAt (16, 14), colour::readoutLight) > 60);
    // Dark text on the light chip: its darkest pixel is far darker than the chip.
    int darkest = 255;
    for (int y = 10; y < 50; ++y)
        for (int x = 10; x < 190; ++x)
            darkest = std::min (darkest, static_cast<int> (light.getPixelAt (x, y).getRed()));
    CHECK (darkest < 120);
}

TEST_CASE ("A refined wheel's satellite is the refined satellite's size, sunk less into the rim, with refined dots")
{
    harness::OpenEditor<TestProcessor> host;
    staple::Wheel wheel (host.parameter (TestProcessor::gainId), "Gain", refined::wheel);
    wheel.setSatellite (host.parameter (TestProcessor::mixId), "Mix");
    wheel.setChoiceDots (host.parameter (TestProcessor::placementId));
    CHECK (wheel.satellite()->getDiameter() == staple::tokens::knob::small);
    wheel.setLook (staple::Knob::Look::refined);
    CHECK (wheel.getLook() == staple::Knob::Look::refined);
    CHECK (wheel.knob().getLook() == staple::Knob::Look::refined);
    REQUIRE (wheel.satellite() != nullptr);
    CHECK (wheel.satellite()->getLook() == staple::Knob::Look::refined);
    CHECK (wheel.satellite()->getDiameter() == refined::satellite);
    host.editor->addAndMakeVisible (wheel);
    wheel.setBounds (40, 200, wheel.idealWidth(), wheel.idealHeight());
    host.settle();
    const float at = wheel.satellite()->getBounds().toFloat().getCentre().getDistanceFrom (wheel.faceCentre());
    CHECK_THAT (at, WithinAbs (refined::wheel / 2.0f + refined::satellite * (0.5f - refined::satelliteSink), 1.0));
    CHECK (wheel.getLocalBounds().contains (wheel.satellite()->getBounds()));
    // The satellite still sets its parameter.
    wheel.satellite()->setValue (wheel.satellite()->getMaximum(), juce::sendNotificationSync);
    CHECK_THAT (host.parameter (TestProcessor::mixId).getValue(), WithinAbs (1.0, 1.0e-6));
    // A satellite set after the look is refined too.
    wheel.setSatellite (host.parameter (TestProcessor::mixId), "Mix");
    CHECK (wheel.satellite()->getDiameter() == refined::satellite);
    host.editor->removeChildComponent (&wheel);
}

TEST_CASE ("A large refined wheel holds just its knob and name, and its caption shows only without choice dots")
{
    harness::OpenEditor<TestProcessor> host;
    staple::Wheel wheel (host.parameter (TestProcessor::gainId), "Gain", refined::large);
    wheel.setLook (staple::Knob::Look::refined);
    CHECK (wheel.faceCaption().isEmpty());
    wheel.setFaceCaption ("Gain");
    CHECK (wheel.faceCaption() == "Gain");
    CHECK (wheel.knob().getDiameter() == refined::large);
    CHECK (refined::medium < refined::largeCompact);
    CHECK (refined::largeCompact <= refined::large);
    CHECK (refined::large < refined::wheel);
    host.editor->addAndMakeVisible (wheel);
    wheel.setBounds (40, 200, wheel.idealWidth(), wheel.idealHeight());
    host.settle();
    // No satellite or dots: the wheel is about its knob wide, its name's line under it.
    CHECK (wheel.idealWidth() < static_cast<int> (refined::large) + 40);
    CHECK (wheel.labelTop() > static_cast<int> (refined::large) - 4);
    // The caption draws in the face: the face's upper middle holds lighter pixels than an uncaptioned wheel's.
    auto lit = [&] {
        const auto image = wheel.createComponentSnapshot (wheel.getLocalBounds(), true, 1.0f);
        const auto c = wheel.faceCentre().toInt();
        int count = 0;
        for (int y = c.y - 26; y < c.y - 12; ++y)
            for (int x = c.x - 24; x < c.x + 24; ++x)
                count += image.getPixelAt (x, y).getBrightness() > 0.45f ? 1 : 0;
        return count;
    };
    const int captioned = lit();
    wheel.setFaceCaption ({});
    host.settle();
    CHECK (captioned > lit());
    // Still sets its parameter.
    wheel.knob().setValue (wheel.knob().getMaximum(), juce::sendNotificationSync);
    CHECK_THAT (host.parameter (TestProcessor::gainId).getValue(), WithinAbs (1.0, 1.0e-6));
    host.editor->removeChildComponent (&wheel);
}

// Renders the refined look for checking by hand (harness::writeSnapshot): refined-strip, a small knob with a glyph, a
// small knob with a hairline ring, a medium knob and a wheel with its satellite and dots, at 2x on the window's ground;
// refined-readout, the light Knob Readout beside the dark one.
TEST_CASE ("Refined look snapshots: knobs, a hairline ring, a wheel and the light readout", "[.screens]")
{
    harness::OpenEditor<TestProcessor> host;
    host.set (TestProcessor::gainId, 4.5f);
    host.set (TestProcessor::mixId, 60.0f);
    host.set (TestProcessor::placementId, 2.0f);
    staple::LabelledKnob glyphed (host.parameter (TestProcessor::gainId), "Pre-delay", refined::small);
    glyphed.setLook (staple::Knob::Look::refined, staple::Icon::sync);
    staple::LabelledKnob ringed (host.parameter (TestProcessor::mixId), "Mix", refined::small);
    ringed.setLook (staple::Knob::Look::refined, staple::Icon::placementStereo);
    staple::ParameterRing ring (ringed.knob(), host.parameter (TestProcessor::depthId));
    ring.setStyle (staple::ParameterRing::Style::hairline);
    staple::LabelledKnob medium (host.parameter (TestProcessor::gainId), "Distance", refined::medium);
    medium.setLook (staple::Knob::Look::refined, staple::Icon::meter);
    staple::Wheel wheel (host.parameter (TestProcessor::gainId), "Decay", refined::wheel,
                         [] (double plain) { return juce::String (plain, 1) + " dB"; });
    wheel.setSatellite (host.parameter (TestProcessor::mixId), "Size",
                        [] (double plain) { return juce::String (juce::roundToInt (plain)) + "%"; });
    wheel.setChoiceDots (host.parameter (TestProcessor::placementId));
    wheel.setLook (staple::Knob::Look::refined);
    staple::Wheel large (host.parameter (TestProcessor::gainId), "Gain", refined::large,
                         [] (double plain) { return juce::String (plain, 1) + " dB"; });
    large.setLook (staple::Knob::Look::refined);
    large.setFaceCaption ("Gain");

    juce::Component strip;
    strip.setSize (800, wheel.idealHeight() + 20);
    int x = 10;
    const int base = strip.getHeight() - 10;
    for (auto* k : { &glyphed, &ringed, &medium })
    {
        strip.addAndMakeVisible (*k);
        const int w = std::max (k->knob().getIdealSize(), 76), h = k->idealHeight();
        k->setBounds (x, base - h, w, h);
        x += w + 20;
    }
    strip.addAndMakeVisible (wheel);
    wheel.setBounds (x, base - wheel.idealHeight(), wheel.idealWidth(), wheel.idealHeight());
    x += wheel.idealWidth() + 20;
    strip.addAndMakeVisible (large);
    large.setBounds (x, base - large.idealHeight(), large.idealWidth(), large.idealHeight());
    host.editor->addAndMakeVisible (strip);
    host.settle (200);
    const auto image = harness::paintImage (strip.getWidth() * 2, strip.getHeight() * 2, [&] (juce::Graphics& g) {
        g.fillAll (colour::bg0);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        strip.paintEntireComponent (g, false);
    });
    harness::writeSnapshot (image, "refined-strip");
    const auto readouts = harness::paintImage (400, 120, [] (juce::Graphics& g) {
        g.fillAll (colour::bg0);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        staple::drawReadoutCard (g, { 10.0f, 10.0f, 80.0f, 36.0f }, "Decay", "2.40 s", true);
        staple::drawReadoutCard (g, { 110.0f, 10.0f, 80.0f, 36.0f }, "Decay", "2.40 s", false);
    });
    harness::writeSnapshot (readouts, "refined-readout");
    host.editor->removeChildComponent (&strip);
}

TEST_CASE ("Outer ring hover highlights the hairline without changing the knob face or its glow")
{
    harness::OpenEditor<TestProcessor> host;
    staple::Knob dial (refined::small, "Gain");
    dial.setLook (staple::Knob::Look::refined);
    staple::ParameterRing ring (dial, host.parameter (TestProcessor::mixId));
    ring.setVisible (true);
    ring.setStyle (staple::ParameterRing::Style::hairline);
    dial.setSize (dial.getIdealSize(), dial.getIdealSize());
    const auto centre = dial.getFaceCentre();
    const auto edge = centre.translated (0.0f, -dial.getFaceRadius() - refined::ringOffset);
    const auto before = dial.createComponentSnapshot (dial.getLocalBounds());
    dial.mouseEnter (harness::mouseEvent (dial, edge, {}, edge));
    const auto after = dial.createComponentSnapshot (dial.getLocalBounds());
    int changedFace = 0, changedLane = 0;
    for (int y = 0; y < after.getHeight(); ++y)
        for (int x = 0; x < after.getWidth(); ++x)
            if (before.getPixelAt (x, y) != after.getPixelAt (x, y))
            {
                if (centre.getDistanceFrom (juce::Point<int> (x, y).toFloat().translated (0.5f, 0.5f)) < dial.getFaceRadius() + 3.0f)
                    ++changedFace;
                else
                    ++changedLane;
            }
    CHECK (changedFace == 0);
    CHECK (changedLane > 20);
}

TEST_CASE ("Dropdowns keep a transparent window around the themed surface")
{
    harness::OpenEditor<TestProcessor> host;
    auto& look = host.editor->getLookAndFeel();
    // JUCE pre-fills the whole menu white if this colour is opaque.
    CHECK_FALSE (look.findColour (juce::PopupMenu::backgroundColourId).isOpaque());
    for (auto fill : { colour::graphite, colour::refinedFaceMid })
    {
        look.setColour (staple::LookAndFeel::fillId, fill);
        const auto image = harness::paintImage (144, 96, [&look] (juce::Graphics& g) { look.drawPopupMenuBackground (g, 144, 96); });
        if (juce::Desktop::canUseSemiTransparentWindows())
            for (int x : { 0, 143 })
                for (int y : { 0, 95 })
                    CHECK (image.getPixelAt (x, y).isTransparent());
        CHECK (image.getPixelAt (72, 88).isOpaque());
        const auto tinted = colour::graphite.interpolatedWith (fill, 0.55f);
        CHECK (distance (image.getPixelAt (72, 88), tinted) < 4);
    }
}

TEST_CASE ("Only a refined knob notifies its owner on face hover and ring input lights the ring separately")
{
    harness::OpenEditor<TestProcessor> host;
    staple::Knob dial (refined::small, "Gain");
    host.editor->addAndMakeVisible (dial);
    dial.setBounds (40, 40, dial.getIdealSize(), dial.getIdealSize());
    int changes = 0;
    dial.onLitChange = [&changes] { ++changes; };
    auto source = juce::Desktop::getInstance().getMainMouseSource();
    auto mouseEvent = [&] (juce::Point<float> at, juce::ModifierKeys mods) {
        return juce::MouseEvent (source, at, mods, {}, {}, {}, {}, {}, &dial, &dial, juce::Time::getCurrentTime(), at,
                                 juce::Time::getCurrentTime(), 0, false);
    };

    // Standard: the pointer over the face lights it, but the owner hears nothing.
    auto face = dial.getFaceCentre();
    dial.mouseEnter (mouseEvent (face, {}));
    CHECK (dial.isLit());
    CHECK (changes == 0);
    dial.mouseExit (mouseEvent (face, {}));
    CHECK (! dial.isLit());
    CHECK (changes == 0);

    // Refined: it tells the owner as it lights and as it goes out, and only on that change.
    dial.setLook (staple::Knob::Look::refined);
    dial.setBounds (40, 40, dial.getIdealSize(), dial.getIdealSize());
    face = dial.getFaceCentre();
    dial.mouseEnter (mouseEvent (face, {}));
    CHECK (dial.isLit());
    CHECK (changes == 1);
    dial.mouseEnter (mouseEvent (face, {}));
    CHECK (changes == 1);
    dial.mouseExit (mouseEvent (face, {}));
    CHECK (! dial.isLit());
    CHECK (changes == 2);
    dial.mouseExit (mouseEvent (face, {}));
    CHECK (changes == 2);

    // Ring and face are separate targets.
    staple::ParameterRing ring (dial, host.parameter (TestProcessor::mixId));
    ring.setVisible (true);
    ring.setStyle (staple::ParameterRing::Style::hairline);
    dial.setBounds (40, 40, dial.getIdealSize(), dial.getIdealSize());
    face = dial.getFaceCentre();
    const auto onRing = face.translated (0.0f, -(refined::small / 2.0f + refined::ringOffset));
    REQUIRE (dial.isOnRing (onRing));
    dial.mouseDown (mouseEvent (onRing, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier)));
    CHECK (dial.isRingLit());
    CHECK_FALSE (dial.isLit());
    dial.mouseUp (mouseEvent (onRing, {}));
    dial.mouseExit (mouseEvent (onRing, {}));
    CHECK_FALSE (dial.isRingLit());
    CHECK_FALSE (dial.isLit());
    const auto afterRelease = changes;
    dial.mouseEnter (mouseEvent (face, {}));
    CHECK (dial.isLit());
    CHECK (changes == afterRelease + 1);
    dial.setLook (staple::Knob::Look::standard);
    dial.mouseExit (mouseEvent (face, {}));
    CHECK_FALSE (dial.isLit());
    CHECK (changes == afterRelease + 1);
    host.editor->removeChildComponent (&dial);
}

TEST_CASE ("Popup menu selection is quieter than hover and inactive rows stay clear")
{
    harness::OpenEditor<TestProcessor> host;
    auto& look = host.editor->getLookAndFeel();
    const auto rowAlpha = [&] (bool active, bool hovered, bool selected) {
        return harness::paintImage (160, 30, [&] (juce::Graphics& g) {
            look.drawPopupMenuItem (g, { 0, 0, 160, 30 }, false, active, hovered, selected, false, "Clean", {}, nullptr, nullptr);
        }).getPixelAt (125, 15).getAlpha();
    };
    CHECK (rowAlpha (true, false, false) == 0);
    CHECK (rowAlpha (true, false, true) > 0);
    CHECK (rowAlpha (true, false, true) < rowAlpha (true, true, false));
    CHECK (rowAlpha (false, true, true) == 0);
}

TEST_CASE ("A refined knob has an exact ideal size round its end dots, outside a hairline or lane ring, and a ring's colour follows its style until set")
{
    harness::OpenEditor<TestProcessor> host;
    staple::Knob standard (refined::small, "Gain");
    CHECK (standard.getIdealSize() == 96);
    staple::Knob dial (refined::small, "Gain");
    dial.setLook (staple::Knob::Look::refined);
    CHECK (dial.getIdealSize() == 72);
    staple::Knob medium (refined::medium, "Gain");
    medium.setLook (staple::Knob::Look::refined);
    CHECK (medium.getIdealSize() == 108);
    staple::Knob wheel (refined::wheel, "Gain");
    wheel.setLook (staple::Knob::Look::refined);
    CHECK (wheel.getIdealSize() == 184);
    {
        staple::ParameterRing ring (dial, host.parameter (TestProcessor::mixId));
        CHECK (dial.getIdealSize() == 96);
        CHECK (ring.getColour() == colour::text2);
        ring.setStyle (staple::ParameterRing::Style::hairline);
        CHECK (dial.getIdealSize() == 88);
        CHECK (ring.getColour() == colour::refinedRing);
        ring.setStyle (staple::ParameterRing::Style::lane);
        CHECK (dial.getIdealSize() == 96);
        CHECK (ring.getColour() == colour::text2);
    }
    CHECK (dial.getIdealSize() == 72);
}
