// Copied from eq1's tests/plugin/HeaderTest.cpp (eq1 at dbb1127), against plugkit's test editor (TestProcessor.h),
// whose header (HeaderBar) shows the test processor's name as its wordmark, in eq1's window. The wordmark's case
// checks the name the editor passes, not eq1's staple::wordmark, and the centring case also checks that the wordmark
// clears the Preset group.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/CompareGroup.h"
#include "plugkit/ui/HeaderBar.h"
#include "plugkit/ui/PresetBar.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/IconButton.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using plugkit::test::TestProcessor;
using plugkit::ui::CompareSide;
namespace colour = staple::tokens::colour;

namespace
{

struct Header : harness::OpenEditor<TestProcessor>
{
    plugkit::ui::Session& session = processor.sessionState();

    template <typename T = juce::Button>
    T& titled (const juce::String& title)
    {
        auto found = findAll<T> ([&title] (T& c) { return c.getTitle() == title; });
        if (found.empty())
            FAIL ("Nothing is titled " << title);
        return *found.front();
    }

    plugkit::ui::PresetNameButton& presets() { return titled<plugkit::ui::PresetNameButton> ("Presets"); }
    plugkit::ui::CompareButton& compare() { return titled<plugkit::ui::CompareButton> ("A/B Compare"); }
    juce::Button& copy() { return *findAll<juce::Button> ([] (juce::Button& b) { return b.getName() == "Copy"; }).front(); }

    // Where c paints, as runs of columns [start, end) in its own px, from a render at 4x.
    static std::vector<juce::Range<float>> inkRuns (juce::Component& c)
    {
        constexpr float scale = 4.0f;
        const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
        const juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readOnly);
        std::vector<juce::Range<float>> runs;
        int start = -1;
        for (int x = 0; x <= image.getWidth(); ++x)
        {
            bool ink = false;
            for (int y = 0; x < image.getWidth() && y < image.getHeight() && ! ink; ++y)
                ink = pixels.getPixelColour (x, y).getFloatAlpha() > 0.25f;
            if (ink && start < 0)
                start = x;
            else if (! ink && start >= 0)
            {
                runs.push_back ({ static_cast<float> (start) / scale, static_cast<float> (x) / scale });
                start = -1;
            }
        }
        return runs;
    }

    // Where c's painting ends, in the editor's px.
    float inkRight (juce::Component& c)
    {
        const auto runs = inkRuns (c);
        REQUIRE_FALSE (runs.empty());
        return static_cast<float> (editor->getLocalPoint (&c, juce::Point<int>()).x) + runs.back().getEnd();
    }

    // Settings saved as a Preset, as the Presets bar would load them.
    void loadPreset (const juce::String& name)
    {
        set (TestProcessor::bypassId, 1.0f);
        session.loadPreset (session.presetState(), name);
        settle (300);
    }
};

} // namespace

TEST_CASE ("The header shows the wordmark at its left")
{
    Header host;
    auto* header = harness::findChild<plugkit::ui::HeaderBar> (*host.editor);
    REQUIRE (header != nullptr);
    CHECK (header->wordmark() == "plugkit test");
    CHECK (header->wordmarkArea().getX() == 6);
    CHECK (host.editor->getLocalArea (header, header->wordmarkArea()).getRight() < host.inEditor (host.titled ("Undo")).getX());
}

TEST_CASE ("The Preset group stays centred in the window at any width")
{
    Header host;
    const int width = GENERATE (960, 1200, 1600);
    const bool longName = GENERATE (false, true);
    CAPTURE (width, longName);
    if (longName)
        host.loadPreset ("A Very Long Preset Name For Warm Vocal Presence With Plenty Of Air On Top");
    host.editor->setSize (width, 760);
    for (auto* button : { &host.titled ("Presets"), &host.titled ("Previous Preset"), &host.titled ("Next Preset") })
        REQUIRE (button->isShowing());

    const auto group = host.inEditor (host.titled ("Previous Preset")).getUnion (host.inEditor (host.titled ("Next Preset")));
    CHECK (std::abs (group.getCentreX() * 2 - width) <= 2);
    CHECK (host.inEditor (host.titled ("Presets")).getWidth() >= 250);
    CHECK (host.inEditor (host.titled ("Presets")).getHeight() == 36);
    // The side groups don't overlap it.
    auto& header = *harness::findChild<plugkit::ui::HeaderBar> (*host.editor);
    CHECK (host.editor->getLocalArea (&header, header.wordmarkArea()).getRight() < group.getX());
    // Lock Mix after ›, clear of the right group.
    const auto lockMix = host.inEditor (host.titled ("Lock Mix"));
    REQUIRE (host.titled ("Lock Mix").isShowing());
    CHECK (lockMix.getX() >= group.getRight());
    CHECK (host.inEditor (host.titled ("Undo")).getX() > lockMix.getRight());
}

TEST_CASE ("A narrow header leaves room for undo and redo beside the preset controls")
{
    Header host;
    auto& header = *harness::findChild<plugkit::ui::HeaderBar> (*host.editor);
    header.setSize (572, header.getHeight());
    const bool bypassed = GENERATE (false, true);
    host.set (TestProcessor::globalBypassId, bypassed ? 1.0f : 0.0f);
    auto& power = header.globalBypass();
    CHECK (power.getRight() == header.getWidth() - 6);
    CHECK (power.getWidth() == power.buttonSize);
    CHECK (host.inEditor (host.copy()).getRight() < host.inEditor (power.button()).getX());
    CHECK (host.inEditor (host.titled ("Lock Mix")).getRight() < host.inEditor (host.titled ("Undo")).getX());
    CHECK (host.inEditor (host.titled ("Undo")).getRight() <= host.inEditor (host.titled ("Redo")).getX());
    CHECK (host.inEditor (host.titled ("Redo")).getRight() <= host.inEditor (host.compare()).getX());
    CHECK (host.inEditor (host.presets()).getWidth() >= 90);
}

TEST_CASE ("With no Loaded Preset the name reads No Preset in text3; a Modified side shows the dot")
{
    Header host;
    CHECK (host.presets().getButtonText() == "No Preset");
    CHECK (host.presets().nameInk() == colour::text3);
    CHECK_FALSE (host.presets().showsModified());

    host.loadPreset ("Warm Vocal");
    CHECK (host.presets().getButtonText() == "Warm Vocal");
    CHECK (host.presets().getTooltip() == "Warm Vocal");
    CHECK (host.presets().nameInk() == colour::text1);
    CHECK_FALSE (host.presets().showsModified());

    host.set (TestProcessor::gainId, 15.0f);
    host.settle (300);
    CHECK (host.presets().showsModified());
    CHECK (host.presets().getButtonText() == "Warm Vocal"); // no *

    host.set (TestProcessor::gainId, 0.0f);
    host.settle (300);
    CHECK_FALSE (host.presets().showsModified());
}

TEST_CASE ("The Modified dot sits 14 px after the Preset name")
{
    Header host;
    host.loadPreset ("Warm Vocal");
    host.set (TestProcessor::gainId, 15.0f);
    host.settle (300);
    REQUIRE (host.presets().showsModified());
    const auto runs = Header::inkRuns (host.presets());
    REQUIRE (runs.size() >= 2);
    // The dot is the last run; the name's last glyph the one before it.
    const auto dot = runs.back(), name = runs[runs.size() - 2];
    CHECK_THAT (dot.getLength(), Catch::Matchers::WithinAbs (5.0, 1.0));
    CHECK_THAT (dot.getStart() - name.getEnd(), Catch::Matchers::WithinAbs (14.0, 1.0));
}

TEST_CASE ("Copy and Copied both end before Global Bypass, and nothing in the header moves between them")
{
    Header host;
    host.settle (300);
    const auto copyBounds = host.copy().getBounds(), compareBounds = host.compare().getBounds();
    CHECK_THAT (host.inkRight (host.copy()), Catch::Matchers::WithinAbs (1136.0, 1.0));

    host.copy().onClick();
    host.settle (100);
    REQUIRE (host.copy().getButtonText() == "Copied");
    CHECK_THAT (host.inkRight (host.copy()), Catch::Matchers::WithinAbs (1136.0, 1.0));
    CHECK (host.copy().getBounds() == copyBounds);
    CHECK (host.compare().getBounds() == compareBounds);
}

TEST_CASE ("Copy's tooltip names the direction, and it reads Copied for 1 s after a click")
{
    Header host;
    CHECK (host.copy().getTitle() == "Copy A to B");
    CHECK (host.copy().getTooltip() == "Copy A to B");
    host.session.selectCompareSide (CompareSide::B);
    host.settle (300);
    CHECK (host.copy().getTooltip() == "Copy B to A");
    CHECK (host.copy().getTitle() == "Copy B to A");

    host.set (TestProcessor::gainId, 15.0f);
    host.copy().onClick();
    host.settle (100);
    CHECK (host.copy().getButtonText() == "Copied");
    host.session.selectCompareSide (CompareSide::A);
    CHECK_THAT (host.value (TestProcessor::gainId), Catch::Matchers::WithinAbs (15.0, 1.0e-4));
    host.settle (600);
    CHECK (host.copy().getButtonText() == "Copied");
    host.settle (500);
    CHECK (host.copy().getButtonText() == "Copy");
}

TEST_CASE ("The A/B Compare button switches sides as one undo step, its active letter lit")
{
    Header host;
    auto& history = host.processor.editHistory();
    host.settle (300);
    CHECK (host.compare().letterInk (CompareSide::A) == colour::text1);
    CHECK (host.compare().letterInk (CompareSide::B) == colour::text4);

    const int steps = history.undoSteps();
    host.compare().onClick();
    host.settleAnimations (300);
    CHECK (host.session.compareSide() == CompareSide::B);
    CHECK (history.undoSteps() == steps + 1);
    CHECK (host.compare().letterInk (CompareSide::A) == colour::text4);
    CHECK (host.compare().letterInk (CompareSide::B) == colour::text1);

    host.titled ("Undo").onClick();
    host.settleAnimations (300);
    CHECK (host.session.compareSide() == CompareSide::A);
    CHECK (host.compare().letterInk (CompareSide::A) == colour::text1);
}

TEST_CASE ("Undo and Redo are disabled when there is nothing to undo or redo")
{
    Header host;
    CHECK_FALSE (host.titled ("Undo").isEnabled());
    CHECK_FALSE (host.titled ("Redo").isEnabled());
    host.parameter (TestProcessor::gainId).beginChangeGesture();
    host.set (TestProcessor::gainId, 3.0f);
    host.parameter (TestProcessor::gainId).endChangeGesture();
    host.settle (300);
    CHECK (host.titled ("Undo").isEnabled());
    CHECK_FALSE (host.titled ("Redo").isEnabled());
    host.titled ("Undo").onClick();
    host.settle (100);
    CHECK_FALSE (host.titled ("Undo").isEnabled());
    CHECK (host.titled ("Redo").isEnabled());
}

namespace
{
// The test processor as a plugin with no Mix has it: its Session names none, so it offers no Lock Mix.
struct ProcessorWithoutMix final : TestProcessor
{
    ProcessorWithoutMix() : TestProcessor ({}, {}, false) {}
};

// The most opaque pixel of the button's paint, at rest and not hovered: how strongly its icon is inked.
juce::uint8 inkAlpha (staple::IconButton& button)
{
    const auto image = harness::paintImage (button.getWidth() * 4, button.getHeight() * 4, [&button] (juce::Graphics& g) {
        g.addTransform (juce::AffineTransform::scale (4.0f));
        button.paintButton (g, false, false);
    });
    juce::uint8 most = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            most = std::max (most, image.getPixelAt (x, y).getAlpha());
    return most;
}

// A click on a toggle button, as JUCE delivers it from the message loop (which tests don't run): the state flips,
// then onClick.
void clickToggle (juce::Button& button)
{
    REQUIRE (button.getClickingTogglesState());
    button.setToggleState (! button.getToggleState(), juce::sendNotification);
}
} // namespace

TEST_CASE ("Lock Mix shows after Next Preset, as large as it, when the plugin names a Mix")
{
    Header host;
    auto& lockMix = host.titled<staple::IconButton> ("Lock Mix");
    REQUIRE (lockMix.isShowing());
    CHECK (lockMix.getIcon() == staple::Icon::lock);
    const auto next = host.inEditor (host.titled ("Next Preset"));
    const auto lock = host.inEditor (lockMix);
    CHECK (lock.getX() == next.getRight() + plugkit::ui::PresetBar::gap);
    CHECK (lock.getCentreY() == next.getCentreY());
    CHECK (lock.getWidth() == next.getWidth());
    CHECK (lock.getHeight() == next.getHeight());
}

TEST_CASE ("Without a named Mix the header has no Lock Mix, and the Preset group is laid out as without it")
{
    harness::OpenEditor<ProcessorWithoutMix> host;
    for (auto* lockMix : host.findAll<juce::Button> ([] (juce::Button& b) { return b.getTitle() == "Lock Mix"; }))
        CHECK_FALSE (lockMix->isVisible());
    auto* bar = harness::findChild<plugkit::ui::PresetBar> (*host.editor);
    REQUIRE (bar != nullptr);
    CHECK (bar->getSmallestWidth() == 2 * (plugkit::ui::PresetBar::stepButtonSize + plugkit::ui::PresetBar::gap) + plugkit::ui::PresetNameButton::minimumWidth);
    const auto previous = host.inEditor (host.showing<juce::Button> ("Previous Preset"));
    CHECK (previous.getX() == host.inEditor (*bar).getX());
    CHECK (host.inEditor (host.showing<juce::Button> ("Next Preset")).getRight() == host.inEditor (*bar).getRight());
}

TEST_CASE ("Lock Mix is titled Lock Mix and read as a checkable button, On or Off, that a screen reader can press; a click or its toggle switches it")
{
    Header host;
    auto& session = host.session;
    auto& lockMix = host.titled<staple::IconButton> ("Lock Mix");
    auto* handler = lockMix.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    CHECK (handler->getRole() == juce::AccessibilityRole::button);
    CHECK (handler->getTitle() == "Lock Mix");
    CHECK (handler->getHelp() == "Lock Mix: keep Mix where it is when a Preset loads");
    REQUIRE (handler->getValueInterface() != nullptr);
    CHECK (handler->getValueInterface()->isReadOnly());
    const auto reads = [handler] { return handler->getValueInterface()->getCurrentValueAsString(); };

    CHECK (handler->getCurrentState().isCheckable());
    CHECK_FALSE (handler->getCurrentState().isChecked());
    CHECK (reads() == "Off");
    CHECK_FALSE (lockMix.isLit());

    CHECK (handler->getActions().contains (juce::AccessibilityActionType::press));
    clickToggle (lockMix);
    CHECK (session.isMixLocked());
    CHECK (lockMix.getToggleState());
    CHECK (handler->getCurrentState().isChecked());
    CHECK (reads() == "On");
    CHECK (lockMix.isLit());

    REQUIRE (handler->getActions().invoke (juce::AccessibilityActionType::toggle));
    CHECK_FALSE (session.isMixLocked());
    CHECK (reads() == "Off");
    REQUIRE (handler->getActions().invoke (juce::AccessibilityActionType::toggle));
    CHECK (session.isMixLocked());
    CHECK (reads() == "On");
    // The editor's tick keeps it as the session has it.
    host.settle (200);
    CHECK (lockMix.getToggleState());
}

TEST_CASE ("Lock Mix's padlock rests in text3 and is lit in text1 while on")
{
    Header host;
    auto& lockMix = host.titled<staple::IconButton> ("Lock Mix");
    REQUIRE (lockMix.getWidth() > 0);
    const auto off = inkAlpha (lockMix);
    CHECK (off > colour::text3.getAlpha() - 8);
    CHECK (off <= colour::text3.getAlpha());
    clickToggle (lockMix);
    REQUIRE (lockMix.getToggleState());
    CHECK (inkAlpha (lockMix) == colour::text1.getAlpha());
}

TEST_CASE ("Lock Mix follows a session restored while the editor is open")
{
    Header host;
    auto& lockMix = host.titled<staple::IconButton> ("Lock Mix");
    juce::MemoryBlock locked;
    {
        TestProcessor saved;
        saved.sessionState().setMixLocked (true);
        saved.getStateInformation (locked);
    }
    harness::restoreState (host.processor, locked);
    CHECK (host.settleUntil ([&lockMix] { return lockMix.getToggleState(); }));
    CHECK (host.session.isMixLocked());

    juce::MemoryBlock unlocked;
    TestProcessor().getStateInformation (unlocked);
    harness::restoreState (host.processor, unlocked);
    CHECK (host.settleUntil ([&lockMix] { return ! lockMix.getToggleState(); }));
}

// Renders the Preset group with Lock Mix off and on for checking by hand (harness::writeSnapshot): lock-mix-off and
// lock-mix-on, each the window's top 80 px at 2x, with a Preset loaded.
TEST_CASE ("Lock Mix snapshots: off and on", "[.screens]")
{
    Header host;
    host.loadPreset ("Warm Vocal Presence");
    host.settle (300);
    const auto write = [&] (const char* name) {
        harness::writeSnapshot (*host.editor, juce::String ("lock-mix-") + name, host.editor->getLocalBounds().removeFromTop (80));
    };
    write ("off");
    clickToggle (host.titled ("Lock Mix"));
    host.settle (100);
    REQUIRE (host.session.isMixLocked());
    write ("on");
}

// Renders the test editor's header for checking by hand against the prototype (harness::writeSnapshot):
// header-no-preset and header-modified-copied, each the window's top 80 px (the header and the padding round it) at 2x.
TEST_CASE ("Header snapshots: no Loaded Preset, and Modified on B just after Copy", "[.screens]")
{
    Header host;
    host.settle (300);
    const auto write = [&] (const char* name) {
        harness::writeSnapshot (*host.editor, juce::String ("header-") + name, host.editor->getLocalBounds().removeFromTop (80));
    };
    write ("no-preset");
    host.loadPreset ("Warm Vocal Presence");
    host.compare().onClick();
    host.set (TestProcessor::gainId, 3.0f);
    host.settleAnimations (300);
    host.copy().onClick();
    host.settle (100);
    write ("modified-copied");
}
