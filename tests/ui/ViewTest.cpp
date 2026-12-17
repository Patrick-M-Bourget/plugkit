// The editor's two views (Session::View), as FabFilter Pro-L 2 has them: the Full view every plugin has, and the
// Compact view a plugin may offer, switched from the UI Scale menu, each keeping its own size, saved with the session.
// Against plugkit's test processor and its editor (TestProcessor.h), whose Compact view is one size, as limiter1's is.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/UiScaleMenu.h"
#include "plugkit/ui/ViewSwitch.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <vector>

using plugkit::test::TestProcessor;
using View = plugkit::ui::Session::View;

namespace
{

// A test processor that offers the Compact view.
struct CompactProcessor final : TestProcessor
{
    CompactProcessor() : TestProcessor ({}, {}, true, false, true, true) {}
};

plugkit::ui::UiScaleMenu& uiScaleMenu (juce::AudioProcessorEditor& editor)
{
    auto* menu = harness::findChild<plugkit::ui::UiScaleMenu> (editor, [] (plugkit::ui::UiScaleMenu& c) { return c.getTitle() == "UI Scale"; });
    REQUIRE (menu != nullptr);
    return *menu;
}

plugkit::ui::EditorShell& shell (juce::AudioProcessorEditor& editor)
{
    auto* shown = dynamic_cast<plugkit::ui::EditorShell*> (&editor);
    REQUIRE (shown != nullptr);
    return *shown;
}

struct Item
{
    juce::String text;
    int id;
    bool ticked;
};

// The menu's items after the "View" section's title, or none without it.
std::vector<Item> viewItems (plugkit::ui::UiScaleMenu& menu)
{
    std::vector<Item> items;
    bool inView = false;
    const auto popup = menu.menu();
    for (juce::PopupMenu::MenuItemIterator it (popup); it.next();)
    {
        const auto& item = it.getItem();
        if (item.isSectionHeader)
            inView = item.text == "View";
        else if (inView)
            items.push_back ({ item.text, item.itemID, item.isTicked });
    }
    return items;
}

std::unique_ptr<juce::AudioProcessorEditor> openEditor (TestProcessor& processor)
{
    return std::unique_ptr<juce::AudioProcessorEditor> (processor.createEditor());
}

void reload (TestProcessor& into, TestProcessor& from) { harness::restoreState (into, harness::savedBlock (from)); }

} // namespace

TEST_CASE ("A plugin without a Compact view: its UI Scale menu has no View section, and it stays in the Full view")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TestProcessor processor;
    auto& session = processor.sessionState();
    CHECK_FALSE (session.offersCompactView());
    session.setView (View::compact);
    CHECK (session.view() == View::full);

    const auto editor = openEditor (processor);
    auto& menu = uiScaleMenu (*editor);
    CHECK (viewItems (menu).empty());
    CHECK (menu.getTooltip() == "UI Scale");
    CHECK_FALSE (shell (*editor).showsCompactView());
    CHECK_FALSE (harness::savedState (processor).hasProperty ("editorView"));
    CHECK_FALSE (harness::savedState (processor).hasProperty ("compactWidth"));
}

TEST_CASE ("A new instance opens in the Full view, and its UI Scale menu offers Full and Compact under View, Full ticked")
{
    juce::ScopedJuceInitialiser_GUI juce;
    CompactProcessor processor;
    CHECK (processor.sessionState().offersCompactView());
    CHECK (processor.sessionState().view() == View::full);

    const auto editor = openEditor (processor);
    auto& menu = uiScaleMenu (*editor);
    const auto items = viewItems (menu);
    REQUIRE (items.size() == 2);
    CHECK (items[0].text == "Full");
    CHECK (items[0].ticked);
    CHECK (items[1].text == "Compact");
    CHECK_FALSE (items[1].ticked);
    CHECK (menu.getTooltip() == "UI Scale and view");
    CHECK (editor->getWidth() == TestProcessor::window.defaultSize.x);
    CHECK (editor->getHeight() == TestProcessor::window.defaultSize.y);
    CHECK (editor->isResizable());
}

TEST_CASE ("Picking Compact shows the Compact view at its one size, times the UI Scale, not resizable, and tells the editor")
{
    juce::ScopedJuceInitialiser_GUI juce;
    CompactProcessor processor;
    const auto editor = openEditor (processor);
    auto& menu = uiScaleMenu (*editor);
    const auto applyUiScale = menu.onPicked;
    int told = 0;
    menu.onPicked = [&] (int percent) {
        told = percent;
        applyUiScale (percent);
    };

    menu.pick (plugkit::ui::UiScaleMenu::compactViewItem);
    CHECK (processor.sessionState().view() == View::compact);
    CHECK (told == 100);
    CHECK (menu.showsCompactView());
    CHECK (shell (*editor).showsCompactView());
    CHECK (editor->getWidth() == 760);
    CHECK (editor->getHeight() == 470);
    CHECK_FALSE (editor->isResizable());
    const auto items = viewItems (menu);
    REQUIRE (items.size() == 2);
    CHECK_FALSE (items[0].ticked);
    CHECK (items[1].ticked);

    // The plugin lays out for it: the test editor hides its Shape box.
    auto* shape = harness::findChild<juce::ComboBox> (*editor, [] (juce::ComboBox& c) { return c.getTitle() == "Shape"; });
    REQUIRE (shape != nullptr);
    CHECK_FALSE (shape->isVisible());

    menu.pick (150);
    CHECK (editor->getWidth() == 1140);
    CHECK (editor->getHeight() == 705);
    CHECK (processor.sessionState().view() == View::compact);
}

TEST_CASE ("Each view keeps its own size: back in the Full view, the window is the size it was")
{
    juce::ScopedJuceInitialiser_GUI juce;
    CompactProcessor processor;
    const auto editor = openEditor (processor);
    auto& menu = uiScaleMenu (*editor);
    editor->setSize (1400, 900);
    menu.pickView (View::compact);
    CHECK (editor->getWidth() == 760);
    menu.pickView (View::full);
    CHECK_FALSE (shell (*editor).showsCompactView());
    CHECK (editor->getWidth() == 1400);
    CHECK (editor->getHeight() == 900);
    CHECK (editor->isResizable());
    auto* shape = harness::findChild<juce::ComboBox> (*editor, [] (juce::ComboBox& c) { return c.getTitle() == "Shape"; });
    REQUIRE (shape != nullptr);
    CHECK (shape->isVisible());
}

TEST_CASE ("The view is saved with the session, not in a Preset, and is neither an undo step nor Modified")
{
    juce::ScopedJuceInitialiser_GUI juce;
    CompactProcessor saved;
    auto& session = saved.sessionState();
    REQUIRE (session.loadPreset (session.presetState(), "Current"));
    const int steps = saved.editHistory().undoSteps();
    const auto preset = session.presetState().createXml()->toString();
    {
        const auto editor = openEditor (saved);
        uiScaleMenu (*editor).pickView (View::compact);
    }
    CHECK_FALSE (session.isLoadedPresetModified());
    CHECK (saved.editHistory().undoSteps() == steps);
    CHECK (session.presetState().createXml()->toString() == preset);
    CHECK (harness::savedState (saved).getProperty ("editorView") == juce::var ("compact"));

    CompactProcessor restored;
    reload (restored, saved);
    CHECK (restored.sessionState().view() == View::compact);
    const auto editor = openEditor (restored);
    CHECK (uiScaleMenu (*editor).showsCompactView());
    CHECK (editor->getWidth() == 760);
    CHECK (editor->getHeight() == 470);
    // The parameters' state holds none of the window's properties.
    CHECK_FALSE (restored.parameterState().state.hasProperty ("editorView"));
    CHECK_FALSE (restored.parameterState().state.hasProperty ("compactWidth"));
}

TEST_CASE ("A session saved before views, or in Compact by a plugin without one, opens in the Full view")
{
    juce::ScopedJuceInitialiser_GUI juce;
    {
        CompactProcessor processor;
        processor.sessionState().setView (View::compact);
        const auto older = juce::parseXML (R"(<plugkit_test version="2"><PARAM id="gain" value="-4.5"/></plugkit_test>)");
        REQUIRE (older != nullptr);
        harness::restoreState (processor, *older);
        CHECK (processor.sessionState().view() == View::full);
    }
    CompactProcessor compact;
    compact.sessionState().setView (View::compact);
    TestProcessor without;
    reload (without, compact);
    CHECK (without.sessionState().view() == View::full);
}

TEST_CASE ("A session restored while the editor is open shows its view on the next tick")
{
    juce::ScopedJuceInitialiser_GUI juce;
    CompactProcessor processor;
    const auto editor = openEditor (processor);
    CompactProcessor saved;
    saved.sessionState().setView (View::compact);
    reload (processor, saved);
    harness::settle (300);
    CHECK (shell (*editor).showsCompactView());
    CHECK (uiScaleMenu (*editor).showsCompactView());
    CHECK (editor->getWidth() == 760);
}

TEST_CASE ("A screen reader reads the UI Scale menu's value with the view when it is Compact")
{
    // On the desktop, as a host shows it, so the menu has its screen reader's value.
    harness::OpenEditor<CompactProcessor> host;
    auto& menu = uiScaleMenu (*host.editor);
    auto* handler = menu.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    REQUIRE (handler->getValueInterface() != nullptr);
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == "100%");
    menu.pickView (View::compact);
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == "100%, Compact");
}

TEST_CASE ("A plugin's own view property is its own: the Session saves its view as editorView and leaves \"view\" to the plugin")
{
    juce::ScopedJuceInitialiser_GUI juce;
    // delay1 saves its Trail or Field view as "view": a Compact session keeps it, and the plugin's reader gets it back.
    CompactProcessor processor;
    processor.sessionState().setView (View::compact);
    auto saved = processor.sessionState().saved();
    saved.setProperty ("view", "field", nullptr);
    juce::String read;
    CompactProcessor restored;
    REQUIRE (restored.sessionState().restore (saved, [&read] (juce::ValueTree& state) {
        read = state.getProperty ("view").toString();
        state.removeProperty ("view", nullptr);
    }));
    CHECK (read == "field");
    CHECK (restored.sessionState().view() == View::compact);

    // A session saved before editorView, with Compact as "view", still opens Compact, and its plugin reads nothing there.
    auto former = processor.sessionState().saved();
    former.removeProperty ("editorView", nullptr);
    former.setProperty ("view", "compact", nullptr);
    CompactProcessor older;
    read = "unread";
    REQUIRE (older.sessionState().restore (former, [&read] (juce::ValueTree& state) { read = state.getProperty ("view").toString(); }));
    CHECK (older.sessionState().view() == View::compact);
    CHECK (read.isEmpty());
}

TEST_CASE ("The footer's Full | Compact switch picks the view as the UI Scale menu does, and follows the session")
{
    juce::ScopedJuceInitialiser_GUI juce;
    CompactProcessor processor;
    const auto editor = openEditor (processor);
    auto* footer = harness::findChild<juce::Component> (*editor, [] (juce::Component& c) { return c.getTitle() == "Footer"; });
    REQUIRE (footer != nullptr);
    plugkit::ui::ViewSwitch views (processor.sessionState());
    footer->addAndMakeVisible (views);
    views.onPicked = [&] { shell (*editor).applyUiScale(); };
    CHECK (views.shownView() == View::full);
    CHECK (views.getTitle() == "Switch to Compact view");

    views.setBounds (0, 0, views.idealWidth(), 24);
    views.onClick();
    CHECK (views.getIcon() == staple::Icon::fullView);
    CHECK (views.getTitle() == "Switch to Full view");
    harness::settle (100);
    CHECK (processor.sessionState().view() == View::compact);
    CHECK (views.shownView() == View::compact);
    CHECK (shell (*editor).showsCompactView());
    CHECK (editor->getWidth() == 760);

    // A pick in the UI Scale menu shows here on the next tick.
    uiScaleMenu (*editor).pick (plugkit::ui::UiScaleMenu::fullViewItem);
    harness::settle (300);
    CHECK (views.shownView() == View::full);
    footer->removeChildComponent (&views);
}
