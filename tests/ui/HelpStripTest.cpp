// The help strip (HelpStrip.h) under the test editor's footer (TestProcessor.h), and the help it shows (staple/Help.h).

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/HelpStrip.h"
#include "plugkit/ui/TimeEffectActions.h"
#include "plugkit/ui/staple/Help.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <vector>

using plugkit::test::TestProcessor;

namespace
{

plugkit::ui::HelpStrip& stripOf (juce::Component& editor)
{
    auto* strip = harness::findChild<plugkit::ui::HelpStrip> (editor);
    REQUIRE (strip != nullptr);
    return *strip;
}

juce::Component& titled (juce::Component& editor, const juce::String& title)
{
    auto* found = harness::findChild<juce::Component> (editor, [&title] (juce::Component& c) { return c.getTitle() == title; });
    REQUIRE (found != nullptr);
    return *found;
}

// A press and a release at the centre of target, as the mouse makes them.
void click (juce::Component& target)
{
    const auto at = target.getLocalBounds().toFloat().getCentre();
    target.mouseDown (harness::mouseEvent (target, at, juce::ModifierKeys::leftButtonModifier, at));
    target.mouseUp (harness::mouseEvent (target, at, {}, at));
}

} // namespace

TEST_CASE ("A component's help is its own or its nearest parent's, named by its title, and goes no further up than asked")
{
    juce::Component outer, inner, leaf;
    outer.addChildComponent (inner);
    inner.addChildComponent (leaf);
    CHECK (staple::helpAt (&leaf).isEmpty());
    outer.setTitle ("Outer");
    staple::setHelp (outer, "The whole thing");
    CHECK (staple::helpAt (&leaf) == staple::Help { "Outer", "The whole thing" });
    CHECK (staple::helpAt (&leaf, &inner).isEmpty());
    inner.setName ("Inner");
    staple::setHelp (inner, "Just this part");
    CHECK (staple::helpAt (&leaf) == staple::Help { "Inner", "Just this part" });
    staple::setHelp (inner, "Named otherwise", "Other");
    CHECK (staple::helpAt (&leaf) == staple::Help { "Other", "Named otherwise" });
    staple::setHelp (inner, {});
    CHECK (staple::helpAt (&leaf).title == "Outer");
}

TEST_CASE ("The help strip shows the help of the control under the pointer, and asks for a pointer elsewhere")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TestProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto& strip = stripOf (*editor);
    auto& gain = titled (*editor, "Gain");
    CHECK (strip.isOpen());
    CHECK (strip.shown().isEmpty());

    staple::setHelp (gain, "How loud it plays");
    strip.showHelpOf (&gain);
    CHECK (strip.shown() == staple::Help { "Gain", "How loud it plays" });
    strip.showHelpOf (&titled (*editor, "Body"));
    CHECK (strip.shown().isEmpty());
    // A component outside the editor shows nothing.
    juce::Component elsewhere;
    staple::setHelp (elsewhere, "Not this editor's");
    strip.showHelpOf (&gain);
    strip.showHelpOf (&elsewhere);
    CHECK (strip.shown().isEmpty());
}

TEST_CASE ("Closing the help strip leaves a lip that opens it; the body takes the room, and a new instance opens it as last left")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const juce::TemporaryFile settings;
    TestProcessor processor (settings.getFile());
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        auto& strip = stripOf (*editor);
        auto& body = titled (*editor, "Body");
        REQUIRE (strip.isOpen());
        CHECK (strip.getHeight() == plugkit::ui::HelpStrip::openHeight);
        const int bodyOpen = body.getHeight();

        click (strip.toggleButton());
        CHECK_FALSE (strip.isOpen());
        CHECK (strip.getHeight() == plugkit::ui::HelpStrip::closedHeight);
        CHECK (body.getHeight() == bodyOpen + plugkit::ui::HelpStrip::openHeight - plugkit::ui::HelpStrip::closedHeight);
        CHECK (strip.toggleButton().getTitle() == "Show help");
        CHECK (strip.toggleButton().getWantsKeyboardFocus());
        // Not undoable: it's the user's view.
        CHECK_FALSE (processor.sessionState().editHistory().canUndo());
    }
    TestProcessor next (settings.getFile());
    std::unique_ptr<juce::AudioProcessorEditor> editor (next.createEditor());
    CHECK_FALSE (stripOf (*editor).isOpen());
    click (stripOf (*editor).toggleButton());
    TestProcessor third (settings.getFile());
    std::unique_ptr<juce::AudioProcessorEditor> thirdEditor (third.createEditor());
    CHECK (stripOf (*thirdEditor).isOpen());
}

TEST_CASE ("Help strip edges: setOpen is quiet, a click tells onToggle the new state, and the chevron fills the right end")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::Component outer, watched, leaf;
    outer.addChildComponent (watched);
    watched.addChildComponent (leaf);
    plugkit::ui::HelpStrip strip (watched);
    strip.setBounds (0, 0, 300, plugkit::ui::HelpStrip::openHeight);
    std::vector<bool> told;
    strip.onToggle = [&told] (bool open) { told.push_back (open); };

    // Align the chevron with UI Scale and retain its width when collapsed.
    CHECK (strip.toggleButton().getBounds() == juce::Rectangle<int> (252, 0, 48, 22));
    CHECK (strip.toggleButton().getTitle() == "Hide help");

    strip.setOpen (false);
    CHECK (told.empty());
    CHECK_FALSE (strip.isOpen());
    CHECK (strip.toggleButton().getTitle() == "Show help");
    CHECK (strip.idealHeight() == 14);
    strip.setOpen (false);
    CHECK (told.empty());
    strip.setOpen (true);
    CHECK (told.empty());
    CHECK (strip.toggleButton().getTitle() == "Hide help");
    CHECK (strip.idealHeight() == 22);

    click (strip.toggleButton());
    CHECK_FALSE (strip.isOpen());
    CHECK (told == std::vector<bool> { false });

    strip.setSize (300, strip.idealHeight());
    CHECK (strip.toggleButton().getBounds() == juce::Rectangle<int> (252, 0, 48, 14));

    click (strip.toggleButton());
    CHECK (strip.isOpen());
    CHECK (told == std::vector<bool> { false, true });
}

TEST_CASE ("Help strip edges: help only from the watched component and inside it, and kept while closed")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::Component outer, watched, leaf;
    outer.addChildComponent (watched);
    watched.addChildComponent (leaf);
    plugkit::ui::HelpStrip strip (watched);
    strip.setBounds (0, 0, 300, plugkit::ui::HelpStrip::openHeight);

    // Help set above the watched tree goes no further up than watched.
    staple::setHelp (outer, "Above it", "Outer");
    strip.showHelpOf (&leaf);
    CHECK (strip.shown().isEmpty());

    staple::setHelp (watched, "The whole panel", "Panel");
    strip.showHelpOf (&watched);
    CHECK (strip.shown() == staple::Help { "Panel", "The whole panel" });
    strip.showHelpOf (&leaf);
    CHECK (strip.shown() == staple::Help { "Panel", "The whole panel" });
    strip.showHelpOf (&outer);
    CHECK (strip.shown().isEmpty());
    strip.showHelpOf (&leaf);
    CHECK (strip.shown() == staple::Help { "Panel", "The whole panel" });
    strip.showHelpOf (nullptr);
    CHECK (strip.shown().isEmpty());

    // Closed, the help is kept: only the repaint is skipped.
    staple::setHelp (leaf, "Just this one", "Leaf");
    strip.setOpen (false);
    strip.showHelpOf (&leaf);
    CHECK (strip.shown() == staple::Help { "Leaf", "Just this one" });
}

TEST_CASE ("controlsWithoutHelp lists the showing controls the help strip would say nothing for, and skips those marked")
{
    juce::Component top, group;
    juce::Slider knob;
    juce::TextButton button ("Go");
    juce::ComboBox menu;
    juce::Label plain;
    top.addAndMakeVisible (group);
    group.addAndMakeVisible (knob);
    group.addAndMakeVisible (button);
    group.addAndMakeVisible (plain);
    top.addChildComponent (menu);
    knob.setTitle ("Knob");

    // A label isn't a control; the hidden menu counts only when hidden ones are asked for.
    CHECK (staple::controlsWithoutHelp (top) == std::vector<const juce::Component*> { &knob, &button });
    CHECK (staple::controlsWithoutHelp (top, true).size() == 3);
    CHECK (staple::describeControlsWithoutHelp (top) == "Knob\nGo");

    // A parent's help covers what is in it; help above top doesn't count.
    staple::setHelp (group, "Both of these");
    CHECK (staple::controlsWithoutHelp (top).empty());
    staple::setHelp (group, {});
    juce::Component outside;
    outside.addAndMakeVisible (top);
    staple::setHelp (outside, "Above top");
    CHECK (staple::controlsWithoutHelp (top).size() == 2);

    staple::setHelp (knob, "Turns it");
    staple::setNeedsNoHelp (group);
    CHECK (staple::controlsWithoutHelp (top).empty());
    staple::setNeedsNoHelp (group, false);
    CHECK (staple::controlsWithoutHelp (top) == std::vector<const juce::Component*> { &button });
    CHECK (staple::describeControlsWithoutHelp (top).isEmpty() == false);
}

TEST_CASE ("controlsWithoutHelp counts a plain component with a cursor of its own, or marked setPointedAt, as a control")
{
    juce::Component top, dragged, marked, painted;
    top.addAndMakeVisible (dragged);
    top.addAndMakeVisible (marked);
    top.addAndMakeVisible (painted);
    dragged.setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    staple::setPointedAt (marked);

    // A painted component with the normal cursor and no focus is a picture, not a control.
    CHECK (staple::controlsWithoutHelp (top) == std::vector<const juce::Component*> { &dragged, &marked });
    staple::setHelp (dragged, "Drag it");
    staple::setHelp (marked, "Press it");
    CHECK (staple::controlsWithoutHelp (top).empty());
}

TEST_CASE ("Every control the editor shell itself adds says what it does in the help strip")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TestProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    // The test plugin's own controls; the shell's (header, footer, help strip) bring their own help.
    for (const auto* title : { "Gain", "Frequency", "Phase Invert", "Reset Gain", "Shape" })
        staple::setHelp (titled (*editor, title), "The test plugin's");
    INFO (staple::describeControlsWithoutHelp (*editor));
    CHECK (staple::controlsWithoutHelp (*editor).empty());
}

TEST_CASE ("Time help refreshes under a stationary pointer when the host tempo changes")
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::Component editor;
    editor.setSize (200, 100);
    editor.setTopLeftPosition (juce::Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt().translated (24, 24));
    editor.addToDesktop (0);
    editor.setVisible (true);
    staple::Knob knob { staple::tokens::knob::small, "Time" };
    editor.addAndMakeVisible (knob);
    plugkit::ui::HelpStrip strip (editor);
    plugkit::ui::timeEffect::showTimeHelp (knob, "Repeat interval.", false, 8.0, 0.375);
    strip.showHelpOf (&knob);
    CHECK (strip.shown().text.startsWith ("375 ms at this tempo"));
    REQUIRE (knob.isShowing());
    plugkit::ui::timeEffect::showTimeHelp (knob, "Repeat interval.", false, 8.0, 0.5);
    CHECK (harness::settleUntil ([&] { return strip.shown().text.startsWith ("500 ms at this tempo"); }));
    plugkit::ui::timeEffect::showTimeHelp (knob, "Repeat interval.", true, 8.0, 12.0);
    CHECK (harness::settleUntil ([&] { return strip.shown().text.contains ("8.00 s") && strip.shown().text.contains ("12.0 s"); }));
    plugkit::ui::timeEffect::showTimeHelp (knob, "Repeat interval.", false, 8.0, 8.0);
    CHECK (harness::settleUntil ([&] { return strip.shown().text == "8.00 s at this tempo. Repeat interval."; }));
}

TEST_CASE ("Help line edges: helpLineOf drops a short leading name and capitalises the rest, and leaves anything else whole")
{
    CHECK (staple::helpLineOf ("Gain: turns the level up") == "Turns the level up");
    CHECK (staple::helpLineOf ("Turns the level up") == "Turns the level up");
    CHECK (staple::helpLineOf (": no name") == ": no name");
    CHECK (staple::helpLineOf ("Mix:dry") == "Mix:dry");
    CHECK (staple::helpLineOf ("Mix: dry: wet") == "Dry: wet");
    CHECK (staple::helpLineOf ("Mix: 50 % wet") == "50 % wet");
    CHECK (staple::helpLineOf ("ABCDEFGHIJKLMNOPQRSTUVWX: kept") == "Kept");
    CHECK (staple::helpLineOf ("ABCDEFGHIJKLMNOPQRSTUVWXY: kept") == "ABCDEFGHIJKLMNOPQRSTUVWXY: kept");
}

TEST_CASE ("Help line edges: describe names a control by its named parents outermost first, a control's own parts aren't listed, focus counts and the parent cursor doesn't")
{
    juce::Component top, outer, unnamed, inner;
    top.setName ("Editor");
    top.addAndMakeVisible (outer);
    outer.setName ("Outer");
    outer.addAndMakeVisible (unnamed);
    unnamed.addAndMakeVisible (inner);
    inner.setName ("inner-name");
    inner.setTitle ("Inner");
    juce::TextButton go ("Go");
    inner.addAndMakeVisible (go);
    CHECK (staple::describeControlsWithoutHelp (top) == "Outer > Inner > Go");

    // A control's own parts are the control: the button inside the knob is never listed.
    juce::Component top2;
    juce::Slider knob;
    knob.setTitle ("Knob");
    juce::TextButton part ("Part");
    knob.addAndMakeVisible (part);
    top2.addAndMakeVisible (knob);
    CHECK (staple::controlsWithoutHelp (top2) == std::vector<const juce::Component*> { &knob });
    staple::setHelp (knob, "Turns it");
    CHECK (staple::controlsWithoutHelp (top2).empty());

    // Wants focus counts; the parent cursor and a plain component do not.
    juce::Component focused, parented, plain;
    focused.setWantsKeyboardFocus (true);
    CHECK (staple::isHelpedControl (focused));
    parented.setMouseCursor (juce::MouseCursor::ParentCursor);
    CHECK (! staple::isHelpedControl (parented));
    CHECK (! staple::isHelpedControl (plain));

    // A control with no name or title is named by its class; one line, no parents.
    juce::Component top3;
    juce::Slider slider;
    top3.addAndMakeVisible (slider);
    const auto described = staple::describeControlsWithoutHelp (top3);
    CHECK (described.contains ("Slider"));
    CHECK (! described.contains ("\n"));
}
