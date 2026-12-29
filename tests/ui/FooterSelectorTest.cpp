// New in plugkit: the footer's selector (FooterSelector.h), in the look of eq1's Analyzer label and button.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/FooterSelector.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>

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

TEST_CASE ("A footer selector is its label, then its choice, the label gap apart")
{
    Footer f;
    auto& box = f.selector.chip();
    CHECK (f.selector.getIdealWidth() == box.widestIdealWidth());
    CHECK (box.getBounds() == f.selector.getLocalBounds());
    CHECK (box.getInlineLabel() == "Placement");
    for (int x : { 14, labelWidth() + 20, box.getWidth() - 16 })
        CHECK (f.selector.getComponentAt (x, box.getHeight() / 2) == &box);
    CHECK (box.getButtonText() == "Stereo");
    CHECK (box.getTitle() == f.parameter (TestProcessor::placementId).getName (100));
    // The box carries the name; the label is drawn and takes no focus.
    CHECK (f.selector.getNumChildComponents() == 1);
}

TEST_CASE ("Footer chevrons indicate a dropdown in both states and use colour for an open panel")
{
    for (const auto gap : { 8.0f, 10.0f })
    {
        const auto closed = staple::TextChip::footerChevron (gap);
        const auto open = staple::TextChip::footerChevron (gap, true);
        CHECK (closed.icon == staple::Icon::dropdown);
        CHECK (open.icon == closed.icon);
        CHECK (open.size == closed.size);
        CHECK (open.gap == closed.gap);
        CHECK_FALSE (closed.expanded);
        CHECK (open.expanded);
    }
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

TEST_CASE ("Reselecting an active footer choice does not reapply its settings")
{
    harness::OpenEditor<TestProcessor> host;
    auto& placement = host.parameter (TestProcessor::placementId);
    int applications = 0;
    plugkit::ui::FooterSelector selector (placement, host.processor.editHistory(), "Setup",
        plugkit::ui::FooterSelector::presetChoice ({ .choose = [&] (int) { ++applications; } }));
    auto& box = selector.chip();
    box.pick (0);
    CHECK (applications == 0);
    // An open menu can outlast the value that was checked when it opened.
    placement.setValueNotifyingHost (placement.convertTo0to1 (2.0f));
    box.pick (2);
    CHECK (applications == 0);
    box.pick (0);
    CHECK (applications == 1);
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

TEST_CASE ("A selector keeps its padding, value and down chevron on a transparent surface inside and outside a footer")
{
    Footer f;
    auto& box = f.selector.chip();
    CHECK (f.selector.getName() == "Placement");

    const float text = juce::GlyphArrangement::getStringWidth (staple::font (tokens::size::fs3, staple::Weight::medium), "Stereo");
    CHECK (box.getIdealWidth() == static_cast<int> (std::ceil (text + static_cast<float> (labelWidth() + tokens::footer::labelGap) + 12.0f + 10.0f + 8.0f + 10.0f)));

    auto* handler = box.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    REQUIRE (handler->getValueInterface() != nullptr);
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == "Stereo");

    // Inline choices and footer choices share the same resting treatment.
    harness::OpenEditor<TestProcessor> host;
    staple::ChoiceChip::Config config;
    config.look = staple::TextChip::Look::plain;
    plugkit::ui::FooterSelector selector { host.parameter (TestProcessor::placementId), host.processor.editHistory(), "Placement", config };
    host.editor->addAndMakeVisible (selector);
    selector.setBounds (10, 8, selector.getIdealWidth(), tokens::footer::itemHeight);
    host.settle();
    auto& plainBox = selector.chip();
    const auto w = plainBox.getWidth();
    const auto h = plainBox.getHeight();
    const auto image = harness::paintImage (w, h, [&] (juce::Graphics& g) { plainBox.paintButton (g, false, false); });
    CHECK (image.getPixelAt (3, h / 2).isTransparent());
    CHECK (image.getPixelAt (w / 2, 0).isTransparent());
    staple::TextChip::markFooter (selector);
    const auto resting = harness::paintImage (w, h, [&] (juce::Graphics& g) { plainBox.paintButton (g, false, false); });
    const auto hovered = harness::paintImage (w, h, [&] (juce::Graphics& g) { plainBox.paintButton (g, true, false); });
    CHECK (resting.getPixelAt (3, h / 2).isTransparent());
    CHECK (hovered.getPixelAt (3, h / 2) == tokens::colour::fill1);
    CHECK (plainBox.getAccessibilityHandler()->getCurrentState().isCollapsed());
    plainBox.openMenu();
    CHECK (plainBox.getAccessibilityHandler()->getCurrentState().isExpanded());
    REQUIRE (host.settleUntil ([] { return harness::openMenu() != nullptr; }));
    const auto opened = harness::paintImage (w, h, [&] (juce::Graphics& g) { plainBox.paintButton (g, false, false); });
    CHECK (opened.getPixelAt (3, h / 2).getAlpha() > hovered.getPixelAt (3, h / 2).getAlpha());
    harness::openMenu()->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
    harness::deliverModalResults();
    REQUIRE (host.settleUntil ([] { return harness::openMenu() == nullptr; }));
    REQUIRE (host.settleUntil ([&] {
        const auto closed = harness::paintImage (w, h, [&] (juce::Graphics& g) { plainBox.paintButton (g, false, false); });
        return closed.getPixelAt (3, h / 2).isTransparent();
    }));
    CHECK (plainBox.getAccessibilityHandler()->getCurrentState().isCollapsed());
    plainBox.setEnabled (false);
    const auto disabled = harness::paintImage (w, h, [&] (juce::Graphics& g) { plainBox.paintButton (g, true, false); });
    CHECK (disabled.getPixelAt (3, h / 2).isTransparent());
    host.editor->removeChildComponent (&selector);
}

TEST_CASE ("A footer selector's label dims with its box")
{
    Footer f;
    const auto w = f.selector.getWidth();
    const auto h = f.selector.getHeight();
    const auto strongestInLabel = [&] (const juce::Image& image) {
        int strongest = 0;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < labelWidth(); ++x)
                strongest = std::max (strongest, static_cast<int> (image.getPixelAt (x, y).getAlpha()));
        return strongest;
    };
    const auto enabled = harness::paintImage (w, h, [&] (juce::Graphics& g) { f.selector.chip().paintButton (g, false, false); });
    CHECK (strongestInLabel (enabled) > 0x90);

    f.selector.setEnabled (false);
    CHECK (f.selector.chip().isEnabled() == false);
    const auto disabled = harness::paintImage (w, h, [&] (juce::Graphics& g) { f.selector.chip().paintButton (g, false, false); });
    CHECK (strongestInLabel (disabled) < 0x50);
}
