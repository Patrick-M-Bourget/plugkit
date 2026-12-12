// The Staple controls moved from comp1 (comp1 at fb13add): the choice chip, the drag handle and its look, and the level
// ring, against plugkit's test editor (TestProcessor.h), its Stereo Placement standing in for comp1's choices and its
// Gain for the knobs a ring sits on. Their cases in comp1's editor (the Style chip, the Transfer Curve's handles, the
// Detection Level and Ceiling rings) stay in comp1.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/KeyboardControl.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/ChoiceChip.h"
#include "plugkit/ui/staple/controls/DragHandle.h"
#include "plugkit/ui/staple/controls/HandlePainting.h"
#include "plugkit/ui/staple/controls/Knob.h"
#include "plugkit/ui/staple/controls/LevelRing.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <memory>
#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::test::TestProcessor;

namespace
{

const juce::KeyPress up (juce::KeyPress::upKey), down (juce::KeyPress::downKey);

// The test editor with the control under test added to it, so it follows the editor's tick and takes keys through
// its window, the keys every control shares (KeyboardControl) as the editor's own controls take them.
struct Editor : harness::OpenEditor<TestProcessor>
{
    plugkit::ui::EditHistory& history = processor.editHistory();
    plugkit::ui::KeyboardControl keys { history };
    // Over the whole editor, passing the mouse through but to the controls in it.
    juce::Component layer;

    Editor()
    {
        editor->addAndMakeVisible (layer);
        layer.setBounds (editor->getLocalBounds());
        layer.setInterceptsMouseClicks (false, true);
    }

    template <typename T>
    T& add (std::unique_ptr<T> made, juce::Rectangle<int> bounds)
    {
        auto& component = *made;
        layer.addAndMakeVisible (component);
        component.setBounds (bounds);
        owned.push_back (std::move (made));
        keys.adopt (layer);
        return component;
    }

    ~Editor()
    {
        juce::PopupMenu::dismissAllActiveMenus();
        layer.removeAllChildren();
        editor->removeChildComponent (&layer);
    }

    std::vector<std::unique_ptr<juce::Component>> owned;
};

// A chip on Stereo Placement, with config.
staple::ChoiceChip& placementChip (Editor& host, staple::ChoiceChip::Config config = {})
{
    auto& chip = host.add (std::make_unique<staple::ChoiceChip> (host.parameter (TestProcessor::placementId), host.history, std::move (config)),
                           { 20, 20, 120, 24 });
    host.settle();
    return chip;
}

juce::String spoken (juce::Component& c)
{
    auto* handler = c.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    REQUIRE (handler->getValueInterface() != nullptr);
    return handler->getValueInterface()->getCurrentValueAsString();
}

} // namespace

TEST_CASE ("A choice chip shows its parameter's choice, titled with its name and read with the choice; its menu lists the choices, the one shown ticked")
{
    Editor host;
    auto& chip = placementChip (host);
    host.set (TestProcessor::placementId, 3.0f);
    REQUIRE (host.settleUntil ([&] { return chip.getButtonText() == "Mid"; }));
    CHECK (chip.getTitle() == "Stereo Placement");
    CHECK (spoken (chip) == "Mid");
    CHECK (staple::choiceOf (host.parameter (TestProcessor::placementId)) == 3);

    juce::StringArray items, ticked;
    const auto menu = chip.menu();
    for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
    {
        items.add (it.getItem().text);
        if (it.getItem().isTicked)
            ticked.add (it.getItem().text);
    }
    CHECK (items == TestProcessor::placementNames());
    CHECK (ticked == juce::StringArray { "Mid" });
}

TEST_CASE ("A pick from a choice chip writes its choice as one undo step, and the chip follows undo")
{
    Editor host;
    auto& chip = placementChip (host);
    const int steps = host.history.undoSteps();

    chip.pick (4);
    CHECK (host.value (TestProcessor::placementId) == 4.0f);
    CHECK (host.history.undoSteps() == steps + 1);
    CHECK (chip.getButtonText() == "Side");

    host.history.undo();
    CHECK (host.value (TestProcessor::placementId) == 0.0f);
    CHECK (host.settleUntil ([&] { return chip.getButtonText() == "Stereo"; }));
}

TEST_CASE ("Up and down held on a choice chip step it among the choices offered, one undo step with their repeats; Return and Space open its menu")
{
    Editor host;
    staple::ChoiceChip::Config config;
    config.offered = [] { return std::vector<int> { 0, 1, 2 }; };
    auto& chip = placementChip (host, config);
    chip.grabKeyboardFocus();
    REQUIRE (chip.hasKeyboardFocus (false));
    int steps = host.history.undoSteps();

    // Down, held with a repeat: two steps, one undo step; a third finds no choice offered past Right.
    CHECK (host.hold (down));
    CHECK (host.hold (down));
    CHECK (host.hold (down));
    host.release();
    CHECK (host.value (TestProcessor::placementId) == 2.0f);
    CHECK (host.history.undoSteps() == steps + 1);
    // Then up, pressed and released: a step of its own.
    CHECK (host.press (up));
    CHECK (host.value (TestProcessor::placementId) == 1.0f);
    CHECK (host.history.undoSteps() == steps + 2);
    CHECK (harness::openMenu() == nullptr);

    const auto key = GENERATE (juce::KeyPress::returnKey, juce::KeyPress::spaceKey);
    CAPTURE (key);
    CHECK (host.press (juce::KeyPress (key)));
    REQUIRE (host.settleUntil ([] { return harness::openMenu() != nullptr; }));
    juce::PopupMenu::dismissAllActiveMenus();
    CHECK (host.value (TestProcessor::placementId) == 1.0f);
}

TEST_CASE ("A choice chip told not to step leaves its choice to up and down, and a chip not available is disabled")
{
    Editor host;
    bool available = true;
    staple::ChoiceChip::Config config;
    config.available = [&] { return available; };
    config.steps = false;
    auto& chip = placementChip (host, config);
    chip.grabKeyboardFocus();
    REQUIRE (chip.hasKeyboardFocus (false));
    const int steps = host.history.undoSteps();

    host.press (down);
    host.press (up);
    CHECK (host.value (TestProcessor::placementId) == 0.0f);
    CHECK (host.history.undoSteps() == steps);

    available = false;
    CHECK (host.settleUntil ([&] { return ! chip.isEnabled(); }));
}

TEST_CASE ("A choice chip's own text, item and pick stand in for its parameter's")
{
    Editor host;
    int chosen = -1;
    staple::ChoiceChip::Config config;
    config.text = [] (int choice) { return "Placement " + juce::String (choice); };
    config.item = [] (int choice) { return "Item " + juce::String (choice); };
    config.choose = [&] (int choice) { chosen = choice; };
    auto& chip = placementChip (host, config);
    CHECK (chip.getButtonText() == "Placement 0");
    CHECK (spoken (chip) == "Item 0");
    const int steps = host.history.undoSteps();
    chip.pick (3);
    CHECK (chosen == 3);
    CHECK (host.value (TestProcessor::placementId) == 0.0f);
    CHECK (host.history.undoSteps() == steps);
}

TEST_CASE ("A choice chip is as wide as its widest choice needs, whichever it shows")
{
    Editor host;
    auto& chip = placementChip (host);
    const int widest = chip.widestIdealWidth();
    CHECK (widest == chip.widestIdealWidth (TestProcessor::placementNames()));
    bool reached = false;
    for (int choice = 0; choice < TestProcessor::placementNames().size(); ++choice)
    {
        chip.pick (choice);
        CAPTURE (chip.getButtonText());
        CHECK (chip.getIdealWidth() <= widest);
        reached = reached || chip.getIdealWidth() == widest;
    }
    CHECK (reached);
}

namespace
{

// A display's owner of one handle, noting what the handle hands it.
struct HandleOwner final : staple::DragHandle::Owner
{
    staple::handles::Look lookOf (const staple::DragHandle&) const override { return { 6.0f }; }
    void grab (staple::DragHandle&, const juce::MouseEvent&) override { events.add ("grab"); }
    void dragTo (const juce::MouseEvent&) override { events.add ("drag"); }
    void letGo() override { events.add ("let go"); }
    void altChanged (staple::DragHandle& handle) override { events.add (handle.altHeld ? "alt" : "no alt"); }

    juce::StringArray events;
};

} // namespace

TEST_CASE ("A drag handle takes a press only within its hit radius of its centre, hands its mouse to its owner, and is no stop for Tab or a screen reader")
{
    juce::ScopedJuceInitialiser_GUI juce;
    HandleOwner owner;
    staple::DragHandle handle (owner, "Threshold", 10.0f, juce::MouseCursor::DraggingHandCursor);
    handle.place ({ 50.0f, 40.0f });
    CHECK (handle.getBounds().toFloat().getCentre() == juce::Point<float> (50.0f, 40.0f));
    CHECK (handle.localCentre() == juce::Point<float> (11.0f, 11.0f));

    CHECK (handle.hitTest (11, 11));
    CHECK (handle.hitTest (11 + 8, 11));
    CHECK_FALSE (handle.hitTest (11 + 11, 11));
    CHECK_FALSE (handle.hitTest (0, 0));

    CHECK_FALSE (handle.isAccessible());
    CHECK_FALSE (handle.getWantsKeyboardFocus());

    const auto at = handle.localCentre();
    handle.mouseDown (harness::mouseEvent (handle, at, juce::ModifierKeys::leftButtonModifier, at));
    handle.mouseDrag (harness::mouseEvent (handle, at.translated (0.0f, 4.0f), juce::ModifierKeys::leftButtonModifier, at));
    handle.mouseUp (harness::mouseEvent (handle, at.translated (0.0f, 4.0f), {}, at));
    CHECK (owner.events == juce::StringArray { "grab", "drag", "let go" });
}

TEST_CASE ("A drag handle tells its owner when Alt is pressed or let go over it, and when the pointer leaves it with Alt held")
{
    juce::ScopedJuceInitialiser_GUI juce;
    HandleOwner owner;
    staple::DragHandle handle (owner, "Ratio", 10.0f, juce::MouseCursor::DraggingHandCursor);
    handle.place ({ 20.0f, 20.0f });
    const auto at = handle.localCentre();

    handle.mouseEnter (harness::mouseEvent (handle, at));
    CHECK (handle.hovered);
    CHECK (owner.events.isEmpty());
    // Alt pressed while away changes nothing.
    handle.mouseExit (harness::mouseEvent (handle, at));
    handle.modifierKeysChanged (juce::ModifierKeys::altModifier);
    CHECK (owner.events.isEmpty());

    handle.mouseMove (harness::mouseEvent (handle, at, juce::ModifierKeys::altModifier));
    handle.modifierKeysChanged ({});
    handle.modifierKeysChanged (juce::ModifierKeys::altModifier);
    handle.mouseExit (harness::mouseEvent (handle, at, juce::ModifierKeys::altModifier));
    CHECK (owner.events == juce::StringArray { "alt", "no alt", "alt", "no alt" });
    CHECK_FALSE (handle.hovered);
}

TEST_CASE ("A dragged handle's readout card sits beside it, to its right unless that leaves the area, level with it within the area")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const juce::Rectangle<float> area (0.0f, 0.0f, 300.0f, 200.0f);
    const float radius = 6.0f;

    const auto right = staple::handles::readoutBeside ({ 50.0f, 100.0f }, radius, area, "Threshold", "-20.0 dB");
    CHECK_THAT (right.getX(), WithinAbs (50.0 + radius + staple::handles::readoutGap, 1.0e-4));
    CHECK_THAT (right.getCentreY(), WithinAbs (100.0, 1.0e-4));

    const auto left = staple::handles::readoutBeside ({ 290.0f, 100.0f }, radius, area, "Threshold", "-20.0 dB");
    CHECK_THAT (left.getRight(), WithinAbs (290.0 - radius - staple::handles::readoutGap, 1.0e-4));

    const auto top = staple::handles::readoutBeside ({ 50.0f, 2.0f }, radius, area, "Threshold", "-20.0 dB");
    CHECK (top.getY() == area.getY());
    const auto bottom = staple::handles::readoutBeside ({ 50.0f, 199.0f }, radius, area, "Threshold", "-20.0 dB");
    CHECK (bottom.getBottom() == area.getBottom());
}

TEST_CASE ("A drag handle draws its look: a disc ringed brighter while selected")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const auto drawn = [] (bool selected) {
        return harness::paintImage (24, 24, [selected] (juce::Graphics& g) { staple::handles::paint (g, { 12.0f, 12.0f }, { 8.0f, selected }); });
    };
    const auto plain = drawn (false), selected = drawn (true);
    // The disc's centre in curveMain either way; its ring differs.
    CHECK (plain.getPixelAt (12, 12) == selected.getPixelAt (12, 12));
    CHECK (plain.getPixelAt (12, 12).getAlpha() > 0);
    CHECK (plain.getPixelAt (12 + 8, 12) != selected.getPixelAt (12 + 8, 12));
    CHECK (plain.getPixelAt (1, 1).getAlpha() == 0);
}

namespace
{

// A knob on Gain with a level ring reading level, its tick fixed at 1/60 s. The ring is made before its knob is put in
// the editor, as a plugin's section makes it, so it joins the editor's tick with its knob.
struct Ringed
{
    Editor host;
    std::unique_ptr<staple::Knob> made = std::make_unique<staple::Knob> (48.0f, "Gain");
    staple::Knob& knob = *made;
    juce::RangedAudioParameter& gain = host.parameter (TestProcessor::gainId);
    double level;
    std::unique_ptr<staple::LevelRing> ring;

    Ringed (staple::LevelRing::Reading reading, staple::LevelRing::Placement placement = {})
        : level (staple::LevelRing::floorOf (host.parameter (TestProcessor::gainId), reading))
    {
        host.fixTickSeconds (1.0 / 60.0);
        knob.setRange (-30.0, 30.0);
        knob.setValue (0.0);
        ring = std::make_unique<staple::LevelRing> (knob, gain, [this] (double) { return level; }, reading, std::move (placement));
        knob.setRing (ring.get());
        host.add (std::move (made), { 40, 40, 80, 80 });
    }

    ~Ringed()
    {
        knob.setRing (nullptr);
        ring.reset();
    }
};

} // namespace

TEST_CASE ("A level ring fills its knob's lane from the bottom of its scale up to the level, and shows nothing at the bottom")
{
    Ringed r ({ false, staple::tokens::colour::anSc });
    CHECK (r.ring->shownDb() == -30.0);
    CHECK_FALSE (r.host.editorTick().rateHz() == 0);

    r.level = 0.0;
    REQUIRE (r.host.settleUntil ([&] { return r.ring->shownDb() == 0.0; }));
    CHECK (r.ring->filledFrom() == 0.0);
    CHECK_THAT (r.ring->filledTo(), WithinAbs (0.5, 1.0e-6));

    // Held within the scale.
    r.level = 40.0;
    REQUIRE (r.host.settleUntil ([&] { return r.ring->shownDb() == 30.0; }));
    CHECK_THAT (r.ring->filledTo(), WithinAbs (1.0, 1.0e-6));
    r.level = -90.0;
    REQUIRE (r.host.settleUntil ([&] { return r.ring->shownDb() == -30.0; }));
}

TEST_CASE ("A level ring filled from the top fills down by the level, no further than its scale's bottom")
{
    Ringed r ({ true, staple::tokens::colour::dynRange });
    CHECK (r.ring->shownDb() == 0.0);
    CHECK (r.ring->filledTo() == 1.0);

    r.level = 15.0;
    REQUIRE (r.host.settleUntil ([&] { return r.ring->shownDb() == 15.0; }));
    CHECK_THAT (r.ring->filledFrom(), WithinAbs (0.75, 1.0e-6));

    r.level = 80.0;
    REQUIRE (r.host.settleUntil ([&] { return r.ring->shownDb() == 60.0; }));
    CHECK_THAT (r.ring->filledFrom(), WithinAbs (0.0, 1.0e-6));
}

TEST_CASE ("A level ring placed around a Threshold passes its knob's pointer exactly while the level is over the Threshold")
{
    double threshold = -10.0;
    Ringed r ({ false, staple::tokens::colour::anSc }, {});
    const auto place = staple::LevelRing::aroundThreshold (r.knob, r.gain, [&] { return threshold; });
    r.knob.setValue (r.knob.proportionOfLengthToValue (0.25));
    const double pointer = r.knob.valueToProportionOfLength (r.knob.getValue());

    CHECK_THAT (place (-30.0), WithinAbs (0.0, 1.0e-9));
    CHECK_THAT (place (-10.0), WithinAbs (pointer, 1.0e-9));
    CHECK_THAT (place (-20.0), WithinAbs (pointer / 2.0, 1.0e-9));
    CHECK_THAT (place (10.0), WithinAbs (pointer + (1.0 - pointer) * 0.5, 1.0e-9));
    CHECK_THAT (place (30.0), WithinAbs (1.0, 1.0e-9));
    CHECK_THAT (place (90.0), WithinAbs (1.0, 1.0e-9));

    // The Threshold moving moves where the level lands.
    threshold = 10.0;
    CHECK_THAT (place (10.0), WithinAbs (pointer, 1.0e-9));
}

// A Threshold below or above the scale, or exactly at an end, sits at that end for the placement.
TEST_CASE ("A level ring placed around a Threshold at or outside its scale's ends places the level as if the Threshold sat at that end")
{
    double threshold = -40.0;
    Ringed r ({ false, staple::tokens::colour::anSc }, {});
    const auto place = staple::LevelRing::aroundThreshold (r.knob, r.gain, [&] { return threshold; });
    r.knob.setValue (r.knob.proportionOfLengthToValue (0.25));
    const double pointer = r.knob.valueToProportionOfLength (r.knob.getValue());

    // A Threshold below the bottom sits at the bottom.
    CHECK_THAT (place (-30.0), WithinAbs (pointer, 1.0e-9));
    CHECK_THAT (place (0.0), WithinAbs (pointer + (1.0 - pointer) * 0.5, 1.0e-9));
    CHECK_THAT (place (30.0), WithinAbs (1.0, 1.0e-9));

    // A Threshold at the bottom places a level at the bottom on the pointer, not NaN.
    threshold = -30.0;
    CHECK_THAT (place (-30.0), WithinAbs (pointer, 1.0e-9));
    CHECK_THAT (place (0.0), WithinAbs (pointer + (1.0 - pointer) * 0.5, 1.0e-9));

    // A Threshold above the top sits at the top.
    threshold = 50.0;
    CHECK_THAT (place (0.0), WithinAbs (pointer * 0.5, 1.0e-9));
    CHECK_THAT (place (30.0), WithinAbs (pointer, 1.0e-9));
    CHECK_THAT (place (90.0), WithinAbs (pointer, 1.0e-9));
}

TEST_CASE ("A level ring repaints its knob only while its level moves, and keeps the tick active only while it shows a level")
{
    Ringed r ({ false, staple::tokens::colour::anSc });
    harness::RepaintCounter* counter = new harness::RepaintCounter();
    r.knob.setCachedComponentImage (counter);
    auto& tick = r.host.editorTick();
    REQUIRE (r.host.settleUntil ([&] { return tick.rateHz() == plugkit::ui::EditorTick::idleHz; }));

    counter->count = 0;
    r.host.settle (150);
    CHECK (counter->count == 0);

    r.level = 0.0;
    REQUIRE (r.host.settleUntil ([&] { return r.ring->shownDb() == 0.0; }));
    CHECK (counter->count > 0);
    CHECK (tick.rateHz() == plugkit::ui::EditorTick::activeHz);

    r.level = -30.0;
    REQUIRE (r.host.settleUntil ([&] { return r.ring->shownDb() == -30.0; }));
    CHECK (r.host.settleUntil ([&] { return tick.rateHz() == plugkit::ui::EditorTick::idleHz; }));
    r.knob.setCachedComponentImage (nullptr);
}
