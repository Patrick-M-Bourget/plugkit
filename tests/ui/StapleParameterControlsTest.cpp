// The Staple controls moved from comp1 (comp1 at fb13add): the choice chip, the drag handle and its look, and the level
// ring, against plugkit's test editor (TestProcessor.h), its Stereo Placement standing in for comp1's choices and its
// Gain for the knobs a ring sits on. Their cases in comp1's editor (the Style chip, the Transfer Curve's handles, the
// Detection Level and Ceiling rings) stay in comp1.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/KeyboardControl.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/ShowMenu.h"
#include "plugkit/ui/staple/controls/ChoiceChip.h"
#include "plugkit/ui/staple/controls/DragHandle.h"
#include "plugkit/ui/staple/controls/HandlePainting.h"
#include "plugkit/ui/staple/controls/Knob.h"
#include "plugkit/ui/staple/controls/LevelRing.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"
#include "plugkit/ui/staple/controls/MainPanelRow.h"
#include "plugkit/ui/staple/controls/RangeRing.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cstdlib>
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

TEST_CASE ("A dropdown starts at the current offered choice without editing the parameter")
{
    Editor host;
    staple::ChoiceChip::Config config;
    config.offered = [] { return std::vector<int> { 4, 3, 0 }; };
    auto& chip = placementChip (host, config);
    host.set (TestProcessor::placementId, 3.0f);
    const int steps = host.history.undoSteps();
    auto menu = chip.menu();
    CHECK (plugkit::ui::prepareChoiceMenu (menu) == 2);
    int index = 0;
    for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
    {
        auto& row = it.getItem();
        ++index;
        CHECK (row.itemID == index);
        CHECK (row.isTicked == (index == 2));
    }
    CHECK (index == 3);
    CHECK (host.history.undoSteps() == steps);
    host.set (TestProcessor::placementId, 1.0f);
    auto filtered = chip.menu();
    CHECK (plugkit::ui::prepareChoiceMenu (filtered) == 0);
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
    // Its bounds hold the handle's glow (handles::paintedReach), past its hit radius.
    const auto c = handle.localCentre().toInt();
    CHECK (handle.localCentre() == c.toFloat());
    CHECK (static_cast<float> (c.x) >= staple::handles::paintedReach (6.0f));

    CHECK (handle.hitTest (c.x, c.y));
    CHECK (handle.hitTest (c.x + 8, c.y));
    CHECK_FALSE (handle.hitTest (c.x + 11, c.y));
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

TEST_CASE ("A control handle draws eq1's look: a curve-main disc, larger and white-ringed while selected, grown on hover, grey when off")
{
    juce::ScopedJuceInitialiser_GUI juce;
    namespace handles = staple::handles;
    const auto drawn = [] (handles::Look look) {
        return harness::paintImage (48, 48, [look] (juce::Graphics& g) { handles::paint (g, { 24.0f, 24.0f }, look); });
    };
    const auto plain = drawn ({ 8.0f }), selected = drawn ({ 8.0f, true }), hovered = drawn ({ 8.0f, false, true }),
               off = drawn ({ 8.0f, false, false, handles::offAlpha });
    // The disc's centre is curveMain under the sheen, the same selected or not; off, it is curveMainOff's.
    const auto same = [] (juce::Colour a, juce::Colour b) {
        return std::abs (a.getRed() - b.getRed()) <= 3 && std::abs (a.getGreen() - b.getGreen()) <= 3 && std::abs (a.getBlue() - b.getBlue()) <= 3;
    };
    CHECK (same (plain.getPixelAt (24, 24), selected.getPixelAt (24, 24)));
    CHECK (plain.getPixelAt (24, 24).getRed() > plain.getPixelAt (24, 24).getBlue());
    CHECK_FALSE (same (off.getPixelAt (24, 24), plain.getPixelAt (24, 24)));
    // Selected, the disc reaches past the plain one's edge, ringed white there; hovered, it reaches a little past too.
    const auto ringAt = selected.getPixelAt (24 + 10, 24);
    CHECK (ringAt.getBrightness() > 0.9f);
    CHECK (plain.getPixelAt (24 + 9, 24).getAlpha() < hovered.getPixelAt (24 + 9, 24).getAlpha());
    // Nothing far from it.
    CHECK (plain.getPixelAt (1, 1).getAlpha() == 0);
    // A component holding one has room for its selected glow.
    CHECK (handles::paintedReach (8.0f) >= 8.0f * 22.0f / 16.0f + 10.0f);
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
    // Meter-only lanes must not advertise an edit target or open the face readout.
    const auto lane = r.knob.getFaceCentre().translated (0.0f, -r.knob.getFaceRadius() - staple::tokens::knob::ringOffset);
    CHECK (r.knob.isInRingLane (lane));
    CHECK_FALSE (r.knob.isOnRing (lane));
    CHECK_FALSE (r.knob.hitTest (juce::roundToInt (lane.x), juce::roundToInt (lane.y)));
    r.knob.mouseWheelMove (harness::mouseEvent (r.knob, lane), harness::wheelTurn());
    CHECK_THAT (r.knob.getValue(), WithinAbs (0.0, 1.0e-6));
    CHECK_FALSE (r.knob.isTooltipShown());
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

namespace
{

// A main row's knob on Gain with a parameter ring setting another parameter, both in the editor, the ring over the knob
// as a HeroControl puts it.
struct Paired
{
    Editor host;
    std::unique_ptr<staple::Knob> made = std::make_unique<staple::Knob> (staple::tokens::knob::gain, "Gain");
    staple::Knob& knob = *made;
    juce::SliderParameterAttachment gain { host.parameter (TestProcessor::gainId), knob };
    std::unique_ptr<staple::ParameterRing> ring;

    Paired (const juce::String& id, staple::ParameterRing::Fill fill)
    {
        ring = std::make_unique<staple::ParameterRing> (knob, host.parameter (id), fill);
        host.add (std::move (made), { 40, 40, 90, 90 });
        knob.setSize (knob.getIdealSize(), knob.getIdealSize());
        host.layer.addAndMakeVisible (*ring);
        ring->setBounds (knob.getBounds());
        host.keys.adopt (host.layer);
        host.settle();
    }

    ~Paired()
    {
        host.layer.removeChildComponent (ring.get());
        ring.reset();
    }

    // A point on the ring's lane at 12 o'clock, in the knob's coordinates.
    juce::Point<float> onLane() const
    {
        const auto centre = knob.getFaceCentre();
        return { centre.x, centre.y - knob.getFaceRadius() - staple::ParameterRing::offset };
    }

    // A press on the lane at 12 o'clock, dragged up by pixels, and let go; the clicks-th click.
    void dragLane (float pixels, juce::ModifierKeys mods = {}, int clicks = 1)
    {
        mods = mods.withFlags (juce::ModifierKeys::leftButtonModifier);
        const auto at = onLane();
        knob.mouseDown (harness::mouseEvent (knob, at, mods, at, clicks));
        knob.mouseDrag (harness::mouseEvent (knob, at.translated (0.0f, -pixels), mods, at, clicks));
        knob.mouseUp (harness::mouseEvent (knob, at.translated (0.0f, -pixels), mods, at, clicks));
    }
};

} // namespace

TEST_CASE ("Live parameter ring activity preserves the editable depth and face")
{
    Paired p (TestProcessor::mixId, staple::ParameterRing::Fill::fromStart);
    p.ring->setStyle (staple::ParameterRing::Style::hairline);
    p.host.set (TestProcessor::mixId, 50.0f);
    REQUIRE (p.host.settleUntil ([&] { return juce::approximatelyEqual (p.ring->getValue(), 50.0); }));
    p.ring->setLiveAmount (0.25);
    CHECK_THAT (p.ring->liveAmount(), WithinAbs (0.25, 1.0e-9));
    p.ring->setLiveAmount (1.2);
    CHECK_THAT (p.ring->liveAmount(), WithinAbs (1.0, 1.0e-9));
    p.ring->setLiveAmount (-1.0);
    CHECK_THAT (p.ring->liveAmount(), WithinAbs (0.0, 1.0e-9));
    CHECK_THAT (p.ring->filled().getEnd(), WithinAbs (0.5, 1.0e-9));
    CHECK (p.knob.getValue() == 0.0);
}

TEST_CASE ("A parameter ring fills a percent from its sweep's start, and a bipolar value from 12 o'clock either way")
{
    SECTION ("Percent")
    {
        Paired p (TestProcessor::mixId, staple::ParameterRing::Fill::fromStart);
        CHECK (p.ring->getFill() == staple::ParameterRing::Fill::fromStart);
        p.host.set (TestProcessor::mixId, 25.0f);
        REQUIRE (p.host.settleUntil ([&] { return juce::approximatelyEqual (p.ring->getValue(), 25.0); }));
        CHECK_THAT (p.ring->filled().getStart(), WithinAbs (0.0, 1.0e-9));
        CHECK_THAT (p.ring->filled().getEnd(), WithinAbs (0.25, 1.0e-9));
        // The knob keeps its own value on its face.
        CHECK (p.knob.getValue() == 0.0);
    }
    SECTION ("Bipolar")
    {
        Paired p (TestProcessor::gainId, staple::ParameterRing::Fill::fromCentre);
        p.host.set (TestProcessor::gainId, -15.0f);
        REQUIRE (p.host.settleUntil ([&] { return juce::approximatelyEqual (p.ring->getValue(), -15.0); }));
        CHECK_THAT (p.ring->filled().getStart(), WithinAbs (0.25, 1.0e-9));
        CHECK_THAT (p.ring->filled().getEnd(), WithinAbs (0.5, 1.0e-9));
        p.host.set (TestProcessor::gainId, 15.0f);
        REQUIRE (p.host.settleUntil ([&] { return juce::approximatelyEqual (p.ring->getValue(), 15.0); }));
        CHECK_THAT (p.ring->filled().getStart(), WithinAbs (0.5, 1.0e-9));
        CHECK_THAT (p.ring->filled().getEnd(), WithinAbs (0.75, 1.0e-9));
    }
}

TEST_CASE ("A parameter ring is titled and read as its parameter, and the knob's Readout shows it while the lane is dragged")
{
    Paired p (TestProcessor::mixId, staple::ParameterRing::Fill::fromStart);
    CHECK (p.ring->getTitle() == "Mix");
    CHECK (p.ring->ringTitle() == "Mix");
    CHECK (p.ring->ringValue() == spoken (*p.ring));
    CHECK (p.ring->ringValue().contains ("100"));
    CHECK (p.knob.isOnRing (p.onLane()));
    CHECK_FALSE (p.knob.isOnRing (p.knob.getFaceCentre()));

    const auto at = p.onLane();
    p.knob.mouseDown (harness::mouseEvent (p.knob, at, juce::ModifierKeys::leftButtonModifier));
    CHECK (p.knob.isTooltipOnRing());
    CHECK (p.knob.tooltipTitle() == "Mix");
    p.knob.mouseUp (harness::mouseEvent (p.knob, at, juce::ModifierKeys::leftButtonModifier));
}

TEST_CASE ("Dragging a parameter ring's lane sets its parameter as one undo step, leaving the knob's; a double-click sets its default")
{
    Paired p (TestProcessor::mixId, staple::ParameterRing::Fill::fromStart);
    p.host.set (TestProcessor::mixId, 20.0f);
    REQUIRE (p.host.settleUntil ([&] { return juce::approximatelyEqual (p.ring->getValue(), 20.0); }));
    const int steps = p.host.history.undoSteps();

    // Its whole range per dragPixels: a quarter of them, a quarter of the range.
    p.dragLane (staple::tokens::knob::dragPixels / 4.0f);
    CHECK_THAT (p.host.value (TestProcessor::mixId), WithinAbs (45.0, 0.5));
    CHECK (p.host.value (TestProcessor::gainId) == 0.0f);
    CHECK (p.host.history.undoSteps() == steps + 1);

    // With Shift, a quarter of a fine drag.
    p.dragLane (staple::tokens::knob::fineDragPixels / 4.0f / 4.0f, juce::ModifierKeys::shiftModifier);
    CHECK_THAT (p.host.value (TestProcessor::mixId), WithinAbs (51.25, 0.5));

    // A double-click on the lane: the default, 100 %, as one more step.
    p.dragLane (0.0f, {}, 2);
    CHECK_THAT (p.host.value (TestProcessor::mixId), WithinAbs (100.0, 1.0e-3));
    CHECK (p.host.history.undoSteps() == steps + 3);

    p.host.history.undo();
    CHECK_THAT (p.host.value (TestProcessor::mixId), WithinAbs (51.25, 0.5));
}

TEST_CASE ("Alt with the arrows on a knob steps its parameter ring, and the arrows alone step the knob")
{
    Paired p (TestProcessor::mixId, staple::ParameterRing::Fill::fromStart);
    p.host.set (TestProcessor::mixId, 50.0f);
    REQUIRE (p.host.settleUntil ([&] { return juce::approximatelyEqual (p.ring->getValue(), 50.0); }));
    p.knob.grabKeyboardFocus();
    REQUIRE (p.knob.hasKeyboardFocus (false));
    const double knobBefore = p.knob.getValue();

    p.host.press (juce::KeyPress (juce::KeyPress::upKey, juce::ModifierKeys::altModifier, 0));
    CHECK (p.host.value (TestProcessor::mixId) > 50.0f);
    CHECK (p.knob.getValue() == knobBefore);

    const float ringNow = p.host.value (TestProcessor::mixId);
    p.host.press (up);
    CHECK (p.knob.getValue() > knobBefore);
    CHECK (p.host.value (TestProcessor::mixId) == ringNow);
}

TEST_CASE ("An enabled parameter ring keeps its readout and wheel when Auto disables only the face")
{
    Paired p (TestProcessor::mixId, staple::ParameterRing::Fill::fromStart);
    p.host.set (TestProcessor::mixId, 50.0f);
    p.host.settle();
    p.knob.setEnabled (false);
    const auto gain = p.knob.getValue();
    const auto mix = p.ring->getValue();
    const auto face = harness::mouseEvent (p.knob, p.knob.getFaceCentre());
    const auto lane = harness::mouseEvent (p.knob, p.onLane());
    p.knob.mouseWheelMove (face, harness::wheelTurn());
    CHECK (p.ring->getValue() == mix);
    CHECK (p.knob.getValue() == gain);
    p.knob.mouseEnter (lane);
    CHECK (p.knob.isTooltipOnRing());
    CHECK (p.knob.tooltipTitle() == "Mix");
    p.knob.mouseWheelMove (lane, harness::wheelTurn());
    CHECK (p.ring->getValue() != mix);
    CHECK (p.knob.getValue() == gain);
    const auto changed = p.ring->getValue();
    p.ring->setEnabled (false);
    p.knob.mouseWheelMove (lane, harness::wheelTurn());
    CHECK (p.ring->getValue() == changed);
}

TEST_CASE ("A ring drag crossing the face stays with the ring until hidden or cancelled")
{
    Paired p (TestProcessor::mixId, staple::ParameterRing::Fill::fromStart);
    p.host.set (TestProcessor::mixId, 70.0f);
    p.host.settle();
    const auto down = p.onLane();
    const auto face = p.knob.getFaceCentre();
    const auto mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    p.knob.mouseDown (harness::mouseEvent (p.knob, down, mods));
    p.knob.mouseDrag (harness::mouseEvent (p.knob, face, mods, down));
    const auto saved = p.host.value (TestProcessor::mixId);
    REQUIRE (saved < 70.0f);
    REQUIRE (p.knob.isRingLit());
    CHECK_FALSE (p.knob.isLit());
    SECTION ("Hide then restore")
    {
        p.ring->setVisible (false);
        p.ring->ringCommitTypedText ("15");
        p.knob.mouseWheelMove (harness::mouseEvent (p.knob, down), harness::wheelTurn());
        p.ring->setVisible (true);
    }
    SECTION ("Cancel the composite")
    {
        p.knob.cancelUserEdit();
    }
    CHECK_FALSE (p.knob.isRingLit());
    const auto move = harness::mouseEvent (p.knob, face.translated (0, 10), mods, down);
    p.knob.mouseDrag (move);
    p.knob.mouseUp (move);
    CHECK (p.host.value (TestProcessor::mixId) == saved);
    CHECK (p.host.value (TestProcessor::gainId) == 0.0f);
    p.dragLane (20.0f);
    CHECK (p.host.value (TestProcessor::mixId) > saved);
}

TEST_CASE ("A disabled parameter ring takes no drag")
{
    Paired p (TestProcessor::mixId, staple::ParameterRing::Fill::fromStart);
    p.host.set (TestProcessor::mixId, 20.0f);
    REQUIRE (p.host.settleUntil ([&] { return juce::approximatelyEqual (p.ring->getValue(), 20.0); }));
    p.ring->setEnabled (false);
    CHECK_FALSE (p.knob.isOnRing (p.onLane()));
    const auto face = p.knob.getFaceCentre();
    const auto mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier);
    const auto end = face.translated (0, -40);
    p.knob.mouseDown (harness::mouseEvent (p.knob, face, mods));
    p.knob.mouseDrag (harness::mouseEvent (p.knob, end, mods, face));
    p.knob.mouseUp (harness::mouseEvent (p.knob, end, mods, face));
    CHECK (p.host.value (TestProcessor::gainId) == 0.0f);
    CHECK_FALSE (p.ring->isInteractive());
    p.dragLane (staple::tokens::knob::dragPixels / 4.0f);
    CHECK (p.host.value (TestProcessor::mixId) == 20.0f);
}

TEST_CASE ("A ring takes presses on a band wider than its drawn lane, the face keeping its own; Alt on the face drags the ring")
{
    Paired p (TestProcessor::mixId, staple::ParameterRing::Fill::fromStart);
    p.host.set (TestProcessor::mixId, 20.0f);
    REQUIRE (p.host.settleUntil ([&] { return juce::approximatelyEqual (p.ring->getValue(), 20.0); }));
    const auto centre = p.knob.getFaceCentre();
    const float drawnOuter = p.knob.getFaceRadius() + staple::ParameterRing::offset + staple::ParameterRing::lane / 2.0f;
    // 3 px outside the drawn lane, still the ring.
    CHECK (p.knob.isOnRing ({ centre.x, centre.y - drawnOuter - 3.0f }));
    // Inside the face, the knob.
    CHECK_FALSE (p.knob.isOnRing ({ centre.x, centre.y - p.knob.getFaceRadius() + 2.0f }));

    // A drag with Alt on the face moves the ring, not the knob.
    const auto mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier);
    const auto face = centre.translated (0.0f, -10.0f);
    p.knob.mouseDown (harness::mouseEvent (p.knob, face, mods));
    p.knob.mouseDrag (harness::mouseEvent (p.knob, face.translated (0.0f, -staple::tokens::knob::dragPixels / 4.0f), mods, face));
    p.knob.mouseUp (harness::mouseEvent (p.knob, face.translated (0.0f, -staple::tokens::knob::dragPixels / 4.0f), mods, face));
    CHECK_THAT (p.host.value (TestProcessor::mixId), WithinAbs (45.0, 0.5));
    CHECK (p.host.value (TestProcessor::gainId) == 0.0f);
}

TEST_CASE ("A ring at its start still draws a stub at its value, so the knob reads as having a ring")
{
    Paired p (TestProcessor::mixId, staple::ParameterRing::Fill::fromStart);
    p.host.set (TestProcessor::mixId, 0.0f);
    REQUIRE (p.host.settleUntil ([&] { return juce::approximatelyEqual (p.ring->getValue(), 0.0); }));
    p.ring->setColour (juce::Colours::red);
    const int side = p.knob.getWidth();
    const auto drawn = harness::paintImage (side, side, [&] (juce::Graphics& g) { p.knob.paintEntireComponent (g, false); });
    // The lane's start, at the sweep's start (7:30), where the stub sits.
    const auto centre = p.knob.getFaceCentre();
    const float radius = p.knob.getFaceRadius() + staple::ParameterRing::offset;
    const float angle = juce::degreesToRadians (-staple::tokens::knob::sweepDegrees / 2.0f + 1.0f);
    const auto at = juce::Point<float> (centre.x + radius * std::sin (angle), centre.y - radius * std::cos (angle)).roundToInt();
    const auto pixel = drawn.getPixelAt (at.x, at.y);
    CHECK (pixel.getRed() > pixel.getGreen() + 40);
}

TEST_CASE ("A band ring lights the band between its value and its knob's on their shared scale, open at an end that is off")
{
    Editor host;
    auto made = std::make_unique<staple::Knob> (staple::tokens::knob::gain, "Tone");
    auto& knob = *made;
    knob.setNormalisableRange ({ 20.0, 20000.0, 0.0, 0.2 });
    knob.setValue (5000.0);
    auto ring = std::make_unique<staple::ParameterRing> (knob, host.parameter (TestProcessor::frequencyId), staple::ParameterRing::Fill::band);
    const juce::NormalisableRange<double> scale { 20.0, 20000.0, [] (double s, double e, double p) { return s * std::pow (e / s, p); },
                                                  [] (double s, double e, double v) { return std::log (v / s) / std::log (e / s); } };
    ring->setBandScale (scale);
    host.add (std::move (made), { 40, 40, 110, 110 });

    host.set (TestProcessor::frequencyId, 200.0f);
    REQUIRE (host.settleUntil ([&] { return std::abs (ring->getValue() - 200.0) < 0.5; }));
    CHECK_THAT (ring->filled().getStart(), WithinAbs (scale.convertTo0to1 (200.0), 1.0e-3));
    CHECK_THAT (ring->filled().getEnd(), WithinAbs (scale.convertTo0to1 (5000.0), 1.0e-3));

    // The knob at its top (a cut that is off) opens the band to the sweep's end.
    knob.setValue (20000.0);
    CHECK_THAT (ring->filled().getEnd(), WithinAbs (1.0, 1.0e-9));

    // Crossed, nothing lit.
    knob.setValue (100.0);
    CHECK (ring->filled().isEmpty());
    knob.setRing (nullptr);
}

TEST_CASE ("A parameter ring on a band or a choice at its edges: the ring as the high end, the knob's own range, no arc when stepped, the choice nearest a click")
{
    SECTION ("Band")
    {
        Editor host;
        auto made = std::make_unique<staple::Knob> (staple::tokens::knob::gain, "Tone");
        auto& knob = *made;
        knob.setNormalisableRange ({ 20.0, 20000.0, 0.0, 0.2 });
        knob.setValue (5000.0);
        auto ring = std::make_unique<staple::ParameterRing> (knob, host.parameter (TestProcessor::frequencyId), staple::ParameterRing::Fill::band);
        host.add (std::move (made), { 40, 40, 110, 110 });

        // No scale yet: the knob's own range.
        host.set (TestProcessor::frequencyId, 200.0f);
        REQUIRE (host.settleUntil ([&] { return std::abs (ring->getValue() - 200.0) < 0.5; }));
        CHECK_THAT (ring->filled().getStart(), WithinAbs (knob.valueToProportionOfLength (200.0), 1.0e-3));
        CHECK_THAT (ring->filled().getEnd(), WithinAbs (knob.valueToProportionOfLength (5000.0), 1.0e-3));

        const juce::NormalisableRange<double> scale { 20.0, 20000.0, [] (double s, double e, double p) { return s * std::pow (e / s, p); },
                                                      [] (double s, double e, double v) { return std::log (v / s) / std::log (e / s); } };
        ring->setBandScale (scale, false);

        // The ring is the band's high end.
        host.set (TestProcessor::frequencyId, 5000.0f);
        REQUIRE (host.settleUntil ([&] { return std::abs (ring->getValue() - 5000.0) < 0.5; }));
        knob.setValue (200.0);
        CHECK_THAT (ring->filled().getStart(), WithinAbs (scale.convertTo0to1 (200.0), 1.0e-3));
        CHECK_THAT (ring->filled().getEnd(), WithinAbs (scale.convertTo0to1 (5000.0), 1.0e-3));

        // The ring under the knob it should top: crossed, nothing lit.
        knob.setValue (5000.0);
        host.set (TestProcessor::frequencyId, 200.0f);
        REQUIRE (host.settleUntil ([&] { return std::abs (ring->getValue() - 200.0) < 0.5; }));
        CHECK (ring->filled().isEmpty());
        knob.setRing (nullptr);
    }

    SECTION ("Stepped")
    {
        Paired p (TestProcessor::placementId, staple::ParameterRing::Fill::fromStart);
        p.host.set (TestProcessor::placementId, 2.0f);
        REQUIRE (p.host.settleUntil ([&] { return juce::approximatelyEqual (p.ring->getValue(), 2.0); }));
        CHECK (p.ring->filled().isEmpty());

        // A click on the lane off 12 o'clock picks the choice nearest it.
        const auto mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        const auto centre = p.knob.getFaceCentre();
        const auto radius = p.knob.getFaceRadius() + staple::ParameterRing::offset;

        // 9 o'clock: the angle is -90 of a 270-degree sweep, proportion 1/6, choice 1.
        const auto west = juce::Point<float> (centre.x - radius, centre.y);
        p.knob.mouseDown (harness::mouseEvent (p.knob, west, mods));
        p.knob.mouseUp (harness::mouseEvent (p.knob, west, mods));
        CHECK (p.host.value (TestProcessor::placementId) == 1.0f);

        // 3 o'clock: proportion 5/6, choice 3.
        const auto east = juce::Point<float> (centre.x + radius, centre.y);
        p.knob.mouseDown (harness::mouseEvent (p.knob, east, mods));
        p.knob.mouseUp (harness::mouseEvent (p.knob, east, mods));
        CHECK (p.host.value (TestProcessor::placementId) == 3.0f);
    }
}

TEST_CASE ("A stepped ring on a choice puts a detent per choice over the sweep, snaps a drag to them and picks one on a click")
{
    Paired p (TestProcessor::placementId, staple::ParameterRing::Fill::fromStart);
    REQUIRE (p.ring->isStepped());
    CHECK (p.ring->numChoices() == 5);
    CHECK (p.ring->detentAt (0) == 0.0);
    CHECK (p.ring->detentAt (2) == 0.5);
    CHECK (p.ring->detentAt (4) == 1.0);
    CHECK (p.ring->ringTitle() == "Stereo Placement");
    CHECK (p.ring->ringValue() == "Stereo");

    // A click on the detent at 12 o'clock picks the middle choice.
    const auto mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    const auto top = p.onLane();
    p.knob.mouseDown (harness::mouseEvent (p.knob, top, mods));
    p.knob.mouseUp (harness::mouseEvent (p.knob, top, mods));
    CHECK (p.host.value (TestProcessor::placementId) == 2.0f);
    CHECK (p.ring->ringValue() == "Right");

    // A drag snaps: a little over a choice's worth up lands on the next.
    p.dragLane (staple::tokens::knob::dragPixels / 4.0f * 1.2f);
    CHECK (p.host.value (TestProcessor::placementId) == 3.0f);
}

TEST_CASE ("A range ring hangs below its knob's value or centres on it, as placed, and dragging up always widens it")
{
    Editor host;
    auto made = std::make_unique<staple::Knob> (staple::tokens::knob::gain, "Threshold");
    auto& knob = *made;
    knob.setRange (-80.0, 0.0);
    knob.setValue (-40.0);
    auto ring = std::make_unique<staple::RangeRing> (knob, "Hysteresis");
    ring->setRange (0.0, 12.0, 0.5);
    ring->setValue (6.0);
    ring->setActive (true);
    host.add (std::move (made), { 40, 40, 110, 110 });
    // Like Gate1's Threshold, mount the ring over the knob before sending pointer events.
    CHECK_FALSE (ring->isInteractive());
    host.layer.addAndMakeVisible (*ring);
    ring->setBounds (knob.getBounds());
    REQUIRE (ring->isInteractive());

    using Placement = staple::RangeRing::Placement;
    CHECK (ring->getPlacement() == Placement::fromValue);
    CHECK (ring->rangeEnds (-40.0, 6.0) == juce::Range<double> (-40.0, -34.0));
    ring->setPlacement (Placement::belowValue);
    CHECK (ring->rangeEnds (-40.0, 6.0) == juce::Range<double> (-46.0, -40.0));
    CHECK (ring->hintAt (-40.0, 6.0) == -46.0);
    ring->setPlacement (Placement::centredOnValue);
    CHECK (ring->rangeEnds (-40.0, 6.0) == juce::Range<double> (-43.0, -37.0));
    CHECK (ring->hintAt (-40.0, 6.0) == -37.0);

    // Up widens, below as centred.
    ring->setPlacement (Placement::belowValue);
    const auto centre = knob.getFaceCentre();
    const auto lane = juce::Point<float> (centre.x, centre.y - knob.getFaceRadius() - staple::tokens::knob::ringOffset);
    const auto mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    knob.mouseDown (harness::mouseEvent (knob, lane, mods));
    knob.mouseDrag (harness::mouseEvent (knob, lane.translated (0.0f, -20.0f), mods, lane));
    knob.mouseUp (harness::mouseEvent (knob, lane.translated (0.0f, -20.0f), mods, lane));
    CHECK (ring->getValue() > 6.0);
    CHECK (knob.getValue() == -40.0);

    // On a main row's knob, the narrower lane: the ring reaches no further than the hero column.
    ring->setLane (staple::ParameterRing::lane, staple::ParameterRing::offset);
    CHECK (knob.getDiameter() + 2.0f * (staple::ParameterRing::offset + staple::ParameterRing::lane / 2.0f) <= static_cast<float> (staple::mainPanel::heroColumn));
    CHECK (knob.isOnRing ({ centre.x, centre.y - knob.getFaceRadius() - staple::ParameterRing::offset }));
    knob.setRing (nullptr);
}

TEST_CASE ("A parameter ring takes typed text as one undo step, and a disabled ring or a blank text sets nothing")
{
    Paired p (TestProcessor::mixId, staple::ParameterRing::Fill::fromStart);
    p.host.set (TestProcessor::mixId, 20.0f);
    REQUIRE (p.host.settleUntil ([&] { return juce::approximatelyEqual (p.ring->getValue(), 20.0); }));
    const int steps = p.host.history.undoSteps();

    p.ring->ringCommitTypedText ("40");
    CHECK_THAT (p.host.value (TestProcessor::mixId), WithinAbs (40.0, 1.0e-3));
    CHECK (p.host.value (TestProcessor::gainId) == 0.0f);
    CHECK (p.host.history.undoSteps() == steps + 1);

    // Blank text sets nothing, and is no step.
    p.ring->ringCommitTypedText ("   ");
    CHECK_THAT (p.host.value (TestProcessor::mixId), WithinAbs (40.0, 1.0e-3));
    CHECK (p.host.history.undoSteps() == steps + 1);

    // Round trip: what the ring shows as typed is what it takes back.
    p.host.set (TestProcessor::mixId, 62.5f);
    REQUIRE (p.host.settleUntil ([&] { return juce::approximatelyEqual (p.ring->getValue(), 62.5); }));
    CHECK (p.ring->ringTextToType() == "62.5");
    p.ring->ringCommitTypedText (p.ring->ringTextToType());
    CHECK_THAT (p.host.value (TestProcessor::mixId), WithinAbs (62.5, 1.0e-3));

    // A disabled ring takes nothing.
    p.ring->setEnabled (false);
    const int disabledSteps = p.host.history.undoSteps();
    p.ring->ringCommitTypedText ("10");
    CHECK_THAT (p.host.value (TestProcessor::mixId), WithinAbs (62.5, 1.0e-3));
    CHECK (p.host.history.undoSteps() == disabledSteps);
}

TEST_CASE ("A hidden parameter ring takes no Alt arrows or Alt drag from its knob")
{
    Paired p (TestProcessor::mixId, staple::ParameterRing::Fill::fromStart);
    p.host.set (TestProcessor::mixId, 50.0f);
    REQUIRE (p.host.settleUntil ([&] { return juce::approximatelyEqual (p.ring->getValue(), 50.0); }));
    p.ring->setVisible (false);
    CHECK_FALSE (p.ring->ringTakesAltDrag());

    p.knob.grabKeyboardFocus();
    REQUIRE (p.knob.hasKeyboardFocus (false));
    p.host.press (juce::KeyPress (juce::KeyPress::upKey, juce::ModifierKeys::altModifier, 0));
    CHECK (p.host.value (TestProcessor::mixId) == 50.0f);

    // Alt on the face, a quarter of a drag: the ring stays put (the knob may move).
    const auto centre = p.knob.getFaceCentre();
    const auto mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier);
    const auto face = centre.translated (0.0f, -10.0f);
    p.knob.mouseDown (harness::mouseEvent (p.knob, face, mods));
    p.knob.mouseDrag (harness::mouseEvent (p.knob, face.translated (0.0f, -staple::tokens::knob::dragPixels / 4.0f), mods, face));
    p.knob.mouseUp (harness::mouseEvent (p.knob, face.translated (0.0f, -staple::tokens::knob::dragPixels / 4.0f), mods, face));
    CHECK (p.host.value (TestProcessor::mixId) == 50.0f);

    // Visible again, it takes Alt: both the drag and the arrow.
    p.ring->setVisible (true);
    CHECK (p.ring->ringTakesAltDrag());
    p.host.press (juce::KeyPress (juce::KeyPress::upKey, juce::ModifierKeys::altModifier, 0));
    CHECK (p.host.value (TestProcessor::mixId) > 50.0f);
}

TEST_CASE ("A delayed menu choice checks current availability and offered values before writing")
{
    Editor host;
    bool available = true;
    std::vector<int> offered { 0, 3, 4 };
    staple::ChoiceChip::Config config;
    config.offered = [&] { return offered; };
    config.available = [&] { return available; };
    auto& chip = placementChip (host, config);
    const int steps = host.history.undoSteps();
    auto pending = harness::actionOf (chip.menu(), "Side");
    REQUIRE (pending != nullptr);

    // The host can change routing or sample rate before the next editor tick.
    available = false;
    pending();
    CHECK (host.value (TestProcessor::placementId) == 0.0f);
    CHECK (host.history.undoSteps() == steps);
    available = true;
    offered.pop_back();
    pending();
    CHECK (host.value (TestProcessor::placementId) == 0.0f);
    CHECK (host.history.undoSteps() == steps);
    chip.pick (3);
    CHECK (host.value (TestProcessor::placementId) == 3.0f);
    CHECK (host.history.undoSteps() == steps + 1);
}
