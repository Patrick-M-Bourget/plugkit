// The refined look's control strip (staple::ControlStrip), with refined knobs, a wheel and section tabs laid out on it
// as tokens::strip says, against plugkit's test editor (TestProcessor.h).

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/ControlStrip.h"
#include "plugkit/ui/staple/controls/ControlSlab.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"
#include "plugkit/ui/staple/controls/SectionTab.h"
#include "plugkit/ui/staple/controls/Wheel.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <memory>
#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::test::TestProcessor;
namespace colour = staple::tokens::colour;
namespace refined = staple::tokens::knob::refined;
namespace strip = staple::tokens::strip;

TEST_CASE ("A control strip spans its area, reaches up over the display by its bulge, and lets clicks through")
{
    const juce::Rectangle<int> window (0, 0, 1200, 812);
    const auto bounds = staple::ControlStrip::bounds (window, 172, refined::wheel);
    const int bulge = staple::ControlStrip::bulgeHeightFor (refined::wheel);
    CHECK (bounds.getWidth() == 1200);
    CHECK (bounds.getBottom() == 812);
    CHECK (bounds.getHeight() == 172 + bulge);
    CHECK (bulge == 66); // the canvas's, at 1200 px
    CHECK (staple::ControlStrip::displayBottom (bounds, refined::wheel) == bounds.getY() + bulge);
    staple::ControlStrip s;
    s.setBounds (bounds);
    s.setBulge (600.0f, refined::wheel);
    CHECK_FALSE (s.hitTest (600, 10));
    bool self = true, children = true;
    s.getInterceptsMouseClicks (self, children);
    CHECK_FALSE (self);
    // The bulge's top at its centre, the line elsewhere.
    const auto edge = s.topEdge().getBounds();
    CHECK_THAT (edge.getY(), WithinAbs (4.0, 0.01));
    CHECK_THAT (edge.getBottom(), WithinAbs (s.bulgeHeight(), 0.5));
    CHECK_THAT (edge.getWidth(), WithinAbs (1200.0, 0.5));
    // No wheel, no bulge.
    s.setBulge (600.0f, 0.0f);
    CHECK (s.bulgeHeight() == 0.0f);
}

TEST_CASE ("A flat control strip fades to an opaque window colour on every edge")
{
    staple::ControlStrip strip;
    strip.setSize (600, 150);
    const auto image = strip.createComponentSnapshot (strip.getLocalBounds());
    CHECK (image.getPixelAt (300, 75) != colour::bg0);
    for (auto point : { juce::Point<int> { 0, 75 }, { 599, 75 }, { 300, 0 }, { 300, 149 } })
    {
        const auto pixel = image.getPixelAt (point.x, point.y);
        CHECK (pixel.isOpaque());
        CHECK (std::abs (pixel.getBlue() - colour::bg0.getBlue()) <= 2);
    }
}

TEST_CASE ("A control strip masks live traces below its crest and leaves the graph above it clear")
{
    staple::ControlStrip panel;
    panel.setSize (960, 240);
    for (const float diameter : { refined::wheelCompact, refined::wheel })
    {
        panel.setBulge (480.0f, diameter);
        for (const float scale : { 0.75f, 1.0f, 1.25f, 2.0f })
        {
            CAPTURE (diameter, scale);
            const auto image = panel.createComponentSnapshot (panel.getLocalBounds(), true, scale);
            const int mid = image.getWidth() / 2;
            CHECK (image.getPixelAt (mid, 0).getAlpha() < 40);
            for (int x = mid - 12; x <= mid + 12; ++x)
            {
                CHECK (image.getPixelAt (x, juce::roundToInt (10 * scale)).isOpaque());
                CHECK (image.getPixelAt (x, juce::roundToInt (120 * scale)).isOpaque());
            }
            CHECK (image.getPixelAt (20, 10).isTransparent());
        }
    }
}

TEST_CASE ("Control slabs mask the analyzer inside their outline")
{
    for (auto shape : { staple::ControlSlab::Shape::bell, staple::ControlSlab::Shape::flat })
    {
        staple::ControlSlab panel (shape);
        panel.setSize (640, 170);
        const auto image = panel.createComponentSnapshot (panel.getLocalBounds());
        CHECK (image.getPixelAt (320, 6).isOpaque());
        CHECK (image.getPixelAt (55, 60).isOpaque());
        CHECK (image.getPixelAt (0, 0).isTransparent());
    }
}

TEST_CASE ("A control strip paints its bulge brighter than the strip beside it")
{
    staple::ControlStrip s;
    s.setSize (1200, 238);
    s.setBulge (600.0f, refined::wheel);
    const auto image = harness::paintImage (1200, 238, [&s] (juce::Graphics& g) {
        g.fillAll (colour::bg0);
        s.paintEntireComponent (g, false);
    });
    // Inside the bulge, under its top; and at the same height away from it, which is the display's ground.
    const auto inBulge = image.getPixelAt (600, 30);
    const auto beside = image.getPixelAt (80, 30);
    CHECK (inBulge.getBlue() > beside.getBlue() + 10);
    CHECK (beside == colour::bg0.withAlpha (1.0f));
}

// Renders a refined strip as reverb1 lays it out, for checking by hand (harness::writeSnapshot): refined-control-strip,
// 1200 px wide at 1x, small knobs 104 apart, a medium knob 120 on, the wheel 180 on, with Sync and Duck & Gate tabs.
TEST_CASE ("Control strip snapshot: a refined strip with its knobs, wheel and tabs", "[.screens]")
{
    harness::OpenEditor<TestProcessor> host;
    host.set (TestProcessor::gainId, 4.5f);
    host.set (TestProcessor::mixId, 30.0f);
    host.set (TestProcessor::depthId, 40.0f);
    const int height = 150;
    juce::Component window;
    window.setSize (1200, 300);
    staple::ControlStrip ground;
    ground.setBounds (staple::ControlStrip::bounds (window.getLocalBounds(), height, refined::wheel));
    ground.setBulge (600.0f, refined::wheel);
    window.addAndMakeVisible (ground);

    struct Spec
    {
        const char* name;
        float diameter;
        staple::Icon glyph;
        int centre;
        bool ring;
    };
    const std::vector<Spec> specs { { "Pre-delay", refined::small, staple::Icon::predelay, 92, false },
                                    { "Character", refined::small, staple::Icon::character, 196, false },
                                    { "Shimmer", refined::small, staple::Icon::shimmer, 300, true },
                                    { "Distance", refined::medium, staple::Icon::distance, 420, false },
                                    { "Tone", refined::medium, staple::Icon::tone, 780, false },
                                    { "Low Cut", refined::small, staple::Icon::lowCut, 900, false },
                                    { "Width", refined::small, staple::Icon::width, 1004, false },
                                    { "Mix", refined::small, staple::Icon::mix, 1108, true } };
    const int baseline = window.getHeight() - 26; // the names' line
    std::vector<std::unique_ptr<staple::LabelledKnob>> knobs;
    std::vector<std::unique_ptr<staple::ParameterRing>> rings;
    for (const auto& spec : specs)
    {
        auto k = std::make_unique<staple::LabelledKnob> (host.parameter (TestProcessor::gainId), spec.name, spec.diameter);
        k->setLook (staple::Knob::Look::refined, spec.glyph);
        if (spec.ring)
        {
            rings.push_back (std::make_unique<staple::ParameterRing> (k->knob(), host.parameter (TestProcessor::depthId)));
            rings.back()->setStyle (staple::ParameterRing::Style::hairline);
        }
        const int w = k->knob().getIdealSize() + 30;
        k->setBounds (spec.centre - w / 2, baseline - k->labelTop(), w, k->idealHeight());
        window.addAndMakeVisible (*k);
        knobs.push_back (std::move (k));
    }
    staple::Wheel wheel (host.parameter (TestProcessor::gainId), "Decay", refined::wheel,
                         [] (double plain) { return juce::String (plain, 1) + " s"; });
    wheel.setSatellite (host.parameter (TestProcessor::mixId), "Size",
                        [] (double plain) { return juce::String (juce::roundToInt (plain)) + "%"; });
    wheel.setChoiceDots (host.parameter (TestProcessor::placementId));
    wheel.setLook (staple::Knob::Look::refined);
    wheel.setBounds (600 - wheel.idealWidth() / 2, baseline - wheel.labelTop(), wheel.idealWidth(), wheel.idealHeight());
    window.addAndMakeVisible (wheel);

    staple::SectionTab sync ("Sync"), duck ("Duck & Gate");
    sync.setIcon (staple::Icon::note);
    sync.setToggle (host.parameter (TestProcessor::invertId));
    duck.setPower (host.parameter (TestProcessor::bypassId));
    duck.setOpener ([] (bool) {});
    const int tabTop = knobs.front()->getY() - staple::SectionTab::idealHeight();
    sync.setBounds (92 - sync.idealWidth() / 2, tabTop, sync.idealWidth(), staple::SectionTab::idealHeight());
    duck.setBounds (1108 - duck.idealWidth() / 2 - 20, tabTop, duck.idealWidth(), staple::SectionTab::idealHeight());
    window.addAndMakeVisible (sync);
    window.addAndMakeVisible (duck);

    host.editor->addAndMakeVisible (window);
    host.settle (200);
    const auto image = harness::paintImage (window.getWidth(), window.getHeight(), [&] (juce::Graphics& g) {
        g.fillAll (colour::bg0);
        window.paintEntireComponent (g, false);
    });
    harness::writeSnapshot (image, "refined-control-strip");
    host.editor->removeChildComponent (&window);
}
