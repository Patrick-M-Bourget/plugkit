// The suite's control row, lifted from gate1 and delay1 (gate1 at bb30112, delay1 at 7ada278): the labelled knob, the
// hero control, the pill button, the segmented switch and the control slab, against plugkit's test editor
// (TestProcessor.h), its Gain standing in for a knob's parameter and its Stereo Placement for a switch's choices. Their
// cases in each plugin's editor (gate1's Gate Mode, delay1's Trail and Field) stay in the plugin.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/ControlSlab.h"
#include "plugkit/ui/staple/controls/HeroControl.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/PillButton.h"
#include "plugkit/ui/staple/controls/SegmentedSwitch.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>

using plugkit::test::TestProcessor;

namespace
{

// The test editor with the control under test added to it.
struct Editor : harness::OpenEditor<TestProcessor>
{
    template <typename T>
    T& add (std::unique_ptr<T> made, juce::Rectangle<int> bounds)
    {
        auto& component = *made;
        editor->addAndMakeVisible (component);
        component.setBounds (bounds);
        owned.push_back (std::move (made));
        return component;
    }

    ~Editor()
    {
        for (auto& c : owned)
            editor->removeChildComponent (c.get());
        owned.clear();
    }

    std::vector<std::unique_ptr<juce::Component>> owned;
};

} // namespace

TEST_CASE ("A labelled knob is named for its parameter, reads its value as told, and reads Off, dimmed, while off says so")
{
    Editor host;
    auto& knob = host.add (std::make_unique<staple::LabelledKnob> (host.parameter (TestProcessor::gainId), "Gain", 36.0f,
                                                                   [] (double plain) { return juce::String (plain, 1) + " dB"; }),
                           { 10, 10, 90, 100 });
    CHECK (knob.getName() == "Gain");
    CHECK (knob.knob().getTitle() == "Gain");
    host.set (TestProcessor::gainId, 6.0f);
    host.settle();
    CHECK (knob.valueText() == "6.0 dB");

    bool off = true;
    knob.off = [&off] { return off; };
    CHECK (knob.valueText() == "Off");
    off = false;
    knob.text = [] { return juce::String ("Custom"); };
    CHECK (knob.valueText() == "Custom");
}

TEST_CASE ("A labelled knob makes room for its hint's line only when it has one, and reads its parameter's own text unless given a reading")
{
    Editor host;
    auto& plain = host.add (std::make_unique<staple::LabelledKnob> (host.parameter (TestProcessor::gainId), "Gain", 36.0f),
                            { 10, 10, 90, 100 });
    auto& hinted = host.add (std::make_unique<staple::LabelledKnob> (host.parameter (TestProcessor::gainId), "Gain", 36.0f,
                                                                     staple::LabelledKnob::Reading {}, "How loud"),
                             { 110, 10, 90, 100 });
    CHECK (hinted.idealHeight() == plain.idealHeight() + staple::LabelledKnob::hintHeight);
    CHECK (hinted.hintText() == "How loud");
    auto& gain = host.parameter (TestProcessor::gainId);
    CHECK (plain.valueText() == gain.getText (gain.getValue(), 64));
}

// The labelled knob's edges, pinned on a label that differs from the parameter's name: the name, title and tooltip
// come from the parameter, Off outranks the knob's own text, a hint given later keeps its line, the accent is settable.
TEST_CASE ("A labelled knob takes its name from its parameter, puts Off over its own text, keeps a hint's line once given one, and takes an accent")
{
    Editor host;
    auto& knob = host.add (std::make_unique<staple::LabelledKnob> (host.parameter (TestProcessor::gainId), "Level", 36.0f,
                                                                   [] (double plain) { return juce::String (plain, 1) + " dB"; }),
                           { 10, 10, 90, 100 });
    CHECK (knob.getName() == "Gain");
    CHECK (knob.knob().getTitle() == "Gain");
    CHECK (knob.knob().getTooltip() == "Gain");

    CHECK (knob.knob().getArcColour() == staple::tokens::colour::curveMain);
    knob.setAccent (staple::tokens::colour::freeze);
    CHECK (knob.knob().getArcColour() == staple::tokens::colour::freeze);

    bool off = true;
    knob.off = [&off] { return off; };
    knob.text = [] { return juce::String ("Custom"); };
    CHECK (knob.valueText() == "Off");
    off = false;
    CHECK (knob.valueText() == "Custom");

    const int bare = knob.idealHeight();
    knob.setHint ("Later");
    CHECK (knob.hintText() == "Later");
    CHECK (knob.idealHeight() == bare + staple::LabelledKnob::hintHeight);
    knob.setHint ("");
    CHECK (knob.hintText().isEmpty());
    CHECK (knob.idealHeight() == bare + staple::LabelledKnob::hintHeight);
}

TEST_CASE ("A hero control shows its title, value and hint, its value's line under the knob")
{
    Editor host;
    auto& hero = host.add (std::make_unique<staple::HeroControl> ("Threshold", "Where it opens", 72.0f), { 10, 10, 156, 160 });
    hero.setValueText ("-40 dB");
    hero.setEnds ("Tight", "Natural");
    CHECK (hero.valueText() == "-40 dB");
    CHECK (hero.hintText() == "Where it opens");
    CHECK (hero.valueTop() == staple::HeroControl::titleHeight + staple::HeroControl::gap + hero.knob().getIdealSize() + staple::HeroControl::gap);
    CHECK (hero.idealHeight() == hero.valueTop() + staple::HeroControl::valueHeight + staple::HeroControl::hintHeight);
}

TEST_CASE ("A pill button is titled with its name, takes focus, and is as wide as its text and its padding")
{
    Editor host;
    auto& pill = host.add (std::make_unique<staple::PillButton> ("Freeze", staple::tokens::colour::freeze),
                           { 10, 10, 100, staple::PillButton::height });
    CHECK (pill.getTitle() == "Freeze");
    CHECK (pill.getWantsKeyboardFocus());
    CHECK (pill.idealWidth() > 2 * staple::tokens::controls::pillPadding);
}

TEST_CASE ("A segmented switch on a choice parameter writes a pick as one undo step and follows the host")
{
    Editor host;
    auto& history = host.processor.editHistory();
    auto& sw = host.add (std::make_unique<staple::SegmentedSwitch> (host.parameter (TestProcessor::placementId)),
                         { 10, 10, 400, staple::SegmentedSwitch::height });
    CHECK (sw.getTitle() == "Stereo Placement");
    CHECK (sw.segment (2).getTitle() == TestProcessor::placementNames()[2]);
    const int steps = history.undoSteps();

    sw.segment (2).onClick();
    host.settle();
    CHECK (juce::roundToInt (host.value (TestProcessor::placementId)) == 2);
    CHECK (sw.chosen() == 2);
    CHECK (sw.segment (2).getToggleState());
    CHECK (history.undoSteps() == steps + 1);

    host.set (TestProcessor::placementId, 4.0f);
    CHECK (host.settleUntil ([&] { return sw.chosen() == 4; }));
}

TEST_CASE ("A segmented switch on plain choices calls picked and shows what its owner sets")
{
    Editor host;
    int picked = -1;
    auto& sw = host.add (std::make_unique<staple::SegmentedSwitch> ("View", juce::StringArray { "Trail", "Field" },
                                                                    [&picked] (int index) { picked = index; }),
                         { 10, 10, 200, staple::SegmentedSwitch::height });
    CHECK (sw.chosen() == 0);
    sw.segment (1).onClick();
    host.settle();
    CHECK (picked == 1);
    CHECK (sw.chosen() == 1);
    sw.setChosen (0);
    CHECK (sw.segment (0).getToggleState());
    CHECK (sw.idealWidth() > 0);
}

TEST_CASE ("A control slab lets every click through, and starts its controls under its bell only when it has one")
{
    Editor host;
    auto& bell = host.add (std::make_unique<staple::ControlSlab>(), { 0, 0, 400, 200 });
    auto& flat = host.add (std::make_unique<staple::ControlSlab> (staple::ControlSlab::Shape::flat), { 0, 200, 400, 150 });
    CHECK (bell.bellHeight() == staple::ControlSlab::bell);
    CHECK (flat.bellHeight() == 0);
    bool clicks = true, childClicks = true;
    bell.getInterceptsMouseClicks (clicks, childClicks);
    CHECK_FALSE (clicks);
    // Both shapes paint.
    for (auto* slab : { &bell, &flat })
    {
        slab->setDividers ({ { 100, 40, 1, 80 } });
        const auto image = harness::paintImage (slab->getWidth(), slab->getHeight(),
                                                [slab] (juce::Graphics& g) { slab->paintEntireComponent (g, false); });
        CHECK (image.getPixelAt (slab->getWidth() / 2, slab->getHeight() / 2).getAlpha() > 0);
    }
}
