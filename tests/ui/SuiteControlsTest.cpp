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

// The bell's rise pinned at a sample point, not its exact curve, a flat slab's straight top, and dividers that
// paint where set and go when cleared.
TEST_CASE ("A control slab's bell rises only at its centre, a flat slab's top is straight, and its dividers paint where set and go when cleared")
{
    Editor host;
    auto& bell = host.add (std::make_unique<staple::ControlSlab>(), { 0, 0, 400, 200 });
    auto& flat = host.add (std::make_unique<staple::ControlSlab> (staple::ControlSlab::Shape::flat), { 0, 200, 400, 150 });
    auto paint = [&] (staple::ControlSlab& slab)
    {
        return harness::paintImage (slab.getWidth(), slab.getHeight(),
                                    [&slab] (juce::Graphics& g) { slab.paintEntireComponent (g, false); });
    };
    const auto bellImage = paint (bell);
    CHECK (bellImage.getPixelAt (200, 2).getAlpha() > 0);
    CHECK (bellImage.getPixelAt (40, 2).getAlpha() == 0);
    CHECK (bellImage.getPixelAt (360, 2).getAlpha() == 0);
    CHECK (bellImage.getPixelAt (40, 30).getAlpha() > 0);
    const auto flatImage = paint (flat);
    CHECK (flatImage.getPixelAt (40, 2).getAlpha() > 0);
    const auto before = paint (bell);
    bell.setDividers ({ { 100, 40, 1, 80 } });
    const auto with = paint (bell);
    CHECK (with.getPixelAt (100, 60) != before.getPixelAt (100, 60));
    CHECK (with.getPixelAt (110, 60) == before.getPixelAt (110, 60));
    bell.setDividers ({});
    const auto cleared = paint (bell);
    CHECK (cleared.getPixelAt (100, 60) == before.getPixelAt (100, 60));
}
