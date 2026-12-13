// The help strip (HelpStrip.h) under the test editor's footer (TestProcessor.h), and the help it shows (staple/Help.h).

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/HelpStrip.h"
#include "plugkit/ui/staple/Help.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>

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
        CHECK_FALSE (strip.toggleButton().getWantsKeyboardFocus());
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
