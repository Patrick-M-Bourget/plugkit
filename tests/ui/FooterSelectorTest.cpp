// New in plugkit: the footer's selector (FooterSelector.h), in the look of eq1's Analyzer label and button.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/FooterSelector.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>

namespace
{

using plugkit::test::TestProcessor;
namespace tokens = staple::tokens;

struct Footer : harness::OpenEditor<TestProcessor>
{
    plugkit::ui::FooterSelector selector { parameter (TestProcessor::placementId), processor.editHistory(), "Placement" };

    Footer()
    {
        editor->addAndMakeVisible (selector);
        selector.setBounds (10, 8, selector.getIdealWidth(), tokens::footer::itemHeight);
        settle();
    }

    ~Footer() { juce::PopupMenu::dismissAllActiveMenus(); editor->removeChildComponent (&selector); }
};

int labelWidth() { return staple::textWidth (staple::font (tokens::size::fs3), "Placement"); }

} // namespace

TEST_CASE ("A footer selector is its label, then its choice in a filled box, the label gap apart")
{
    Footer f;
    auto& box = f.selector.chip();
    CHECK (f.selector.getIdealWidth() == labelWidth() + tokens::footer::labelGap + box.widestIdealWidth());
    CHECK (box.getBounds() == juce::Rectangle<int> (labelWidth() + tokens::footer::labelGap, 0, box.widestIdealWidth(), tokens::footer::itemHeight));
    CHECK (box.getButtonText() == "Stereo");
    CHECK (box.getTitle() == f.parameter (TestProcessor::placementId).getName (100));
    // The box carries the name; the label is drawn and takes no focus.
    CHECK (f.selector.getNumChildComponents() == 1);
}

TEST_CASE ("A footer selector's box shows the parameter's choice and picks one as a ChoiceChip does")
{
    Footer f;
    auto& box = f.selector.chip();
    box.pick (3);
    f.settle();
    CHECK (staple::choiceOf (f.parameter (TestProcessor::placementId)) == 3);
    CHECK (box.getButtonText() == "Mid");
    f.processor.editHistory().undo();
    f.settle();
    CHECK (box.getButtonText() == "Stereo");
}

TEST_CASE ("A footer selector's choice and look come from its config")
{
    harness::OpenEditor<TestProcessor> host;
    staple::ChoiceChip::Config config;
    config.text = [] (int choice) { return choice == 0 ? juce::String ("Both") : juce::String ("One"); };
    plugkit::ui::FooterSelector selector { host.parameter (TestProcessor::placementId), host.processor.editHistory(), "Placement", config };
    host.editor->addAndMakeVisible (selector);
    host.settle();
    CHECK (selector.chip().getButtonText() == "Both");
    host.editor->removeChildComponent (&selector);
}
