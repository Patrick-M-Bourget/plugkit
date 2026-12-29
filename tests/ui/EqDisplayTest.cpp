// The EQ display lifted from eq1 (EqDisplay, HoverCard) over a plugin that is not eq1: 6 Bands, Band 1 a fixed Low Cut
// on a parameter of the plugin's own (EqBands.h), and an EqHost that leaves Live Gains and the Analyzer at their
// defaults. eq1's own tests keep covering the rest once eq1 runs on these pieces.

#include "EqBands.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/eq/EqDisplay.h"
#include "plugkit/ui/eq/HoverCard.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Tokens.h"

#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/Accessibility.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinRel;
namespace eq = plugkit::ui::eq;

namespace
{
class DisplayProcessor final : public eqtest::BandsProcessor
{
public:
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
};

class DisplayEditor final : public juce::AudioProcessorEditor, public plugkit::ui::EditorTick::Host, public eq::EqHost
{
public:
    explicit DisplayEditor (DisplayProcessor& p) : AudioProcessorEditor (p), tick (p), history (p), parameters (p.state, eqtest::slots, eqtest::bandId),
                                                    editing (parameters, history)
    {
        parameters.setFixed (1, eqtest::lowCutBand());
        display = std::make_unique<eq::EqDisplay> (*this, editing);
        addAndMakeVisible (*display);
        setSize (720, 360);
    }
    ~DisplayEditor() override { display.reset(); }

    plugkit::ui::EditorTick& editorTick() override { return tick; }
    plugkit::ui::EditHistory& editHistory() override { return history; }
    double sampleRate() const override { return 48000.0; }
    bool hasSolo() const override { return true; }
    int soloSlot() const override { return solo; }
    void holdSolo (int slot, SoloHolder) override { solo = slot; }
    void releaseSolo (SoloHolder) override { solo = 0; }
    const std::atomic<float>* globalBypass() const override { return &bypass; }
    int solo = 0;
    std::atomic<float> bypass { 0.0f };
    void paint (juce::Graphics& g) override { g.fillAll (staple::tokens::colour::bg0); }
    void resized() override { display->setBounds (getLocalBounds()); }

    plugkit::ui::EditorTick tick;
    plugkit::ui::EditHistory history;
    eq::BandParameters parameters;
    eq::BandEditing editing;
    std::unique_ptr<eq::EqDisplay> display;
};

juce::AudioProcessorEditor* DisplayProcessor::createEditor() { return new DisplayEditor (*this); }

struct Host : harness::OpenEditor<DisplayProcessor>
{
    DisplayEditor& ed() { return dynamic_cast<DisplayEditor&> (*editor); }
    eq::EqDisplay& display() { return *ed().display; }

    // Where Band slot's handle is: its focus element, which the display keeps at the handle.
    juce::Point<float> handle (int slot)
    {
        auto* element = harness::findChild<juce::Component> (display(), [slot] (juce::Component& c) { return c.getTitle() == "Band " + juce::String (slot); });
        INFO ("No handle for Band " << slot);
        REQUIRE (element != nullptr);
        return element->getBounds().getCentre().toFloat();
    }

    void doubleClick (juce::Point<float> at)
    {
        const auto held = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        display().mouseDown (harness::mouseEvent (display(), at, held, at, 2));
        display().mouseUp (harness::mouseEvent (display(), at, {}, at, 2));
        display().mouseDoubleClick (harness::mouseEvent (display(), at, {}, at, 2));
    }

    void drag (juce::Point<float> from, juce::Point<float> to)
    {
        const auto held = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        display().mouseDown (harness::mouseEvent (display(), from, held, from));
        display().mouseDrag (harness::mouseEvent (display(), from + (to - from) * 0.5f, held, from));
        display().mouseDrag (harness::mouseEvent (display(), to, held, from));
        display().mouseUp (harness::mouseEvent (display(), to, {}, from));
    }
};
} // namespace

TEST_CASE ("An EQ handle Solo stops on focus loss or Global Bypass")
{
    Host host;
    host.set ("low_cut", 100.0f);
    host.settle();
    auto& display = host.display();
    const auto at = host.handle (1);
    display.mouseDown (harness::mouseEvent (display, at, juce::ModifierKeys::leftButtonModifier, at));
    REQUIRE (host.settleUntil ([&] { return host.ed().solo == 1; }));
    SECTION ("Focus moves away") { display.focusLost (juce::Component::focusChangedByTabKey); }
    SECTION ("Bypass") { host.ed().bypass = 1.0f; }
    CHECK (host.settleUntil ([&] { return host.ed().solo == 0; }));
    display.mouseUp (harness::mouseEvent (display, at, {}, at));
}

TEST_CASE ("A double-click on an EQ display over 6 Bands adds a Bell in the first free slot, never over its fixed Band")
{
    Host host;
    host.settle();
    CHECK_THAT (host.value ("low_cut"), WithinRel (20.0f, 1.0e-4f));

    host.doubleClick (host.display().getLocalBounds().getCentre().toFloat());
    host.settle();
    CHECK (host.value ("band2_in_use") == 1.0f);
    CHECK (host.value ("band2_shape") == 0.0f);
    CHECK_THAT (host.value ("low_cut"), WithinRel (20.0f, 1.0e-4f));
    CHECK (host.display().selection() == std::set<int> { 2 });
}

TEST_CASE ("A fixed Band's handle sits at its own parameter's Frequency, drags it, and Delete leaves it in place")
{
    Host host;
    host.set ("low_cut", 100.0f);
    host.settle();
    const auto at100 = host.handle (1);
    host.set ("low_cut", 1000.0f);
    host.settle();
    const auto at1k = host.handle (1);
    CHECK (at1k.x > at100.x + 50.0f);

    host.drag (at1k, at1k.translated (-80.0f, 0.0f));
    host.settle();
    CHECK (host.value ("low_cut") < 600.0f);
    CHECK (host.display().selection() == std::set<int> { 1 });
    CHECK (host.handle (1).x < at1k.x - 40.0f);

    host.display().grabKeyboardFocus();
    host.press (juce::KeyPress (juce::KeyPress::deleteKey));
    host.settle();
    CHECK (host.ed().parameters.read (1).eq.inUse);
}

TEST_CASE ("An EQ display draws its plugin's own curves under the Bands' and over them")
{
    Host host;
    int under = 0, over = 0;
    host.display().paintUnder = [&under] (juce::Graphics& g, const plugkit::ui::eq::DisplayGeometry&) {
        ++under;
        g.setColour (juce::Colours::red);
        g.fillRect (10, 10, 4, 4);
    };
    host.display().paintOver = [&over] (juce::Graphics&, const plugkit::ui::eq::DisplayGeometry&) { ++over; };
    const auto image = harness::paintImage (host.display().getWidth(), host.display().getHeight(),
                                            [&] (juce::Graphics& g) { host.display().paintEntireComponent (g, false); });
    CHECK (under == 1);
    CHECK (over == 1);
    CHECK (image.getPixelAt (11, 11).getRed() > image.getPixelAt (11, 11).getGreen());
}

TEST_CASE ("An EQ display's own help line shows over empty space and after the pointer leaves, a handle's over a handle; none without one")
{
    Host host;
    const juce::Point<float> empty { 600.0f, 60.0f };
    host.display().mouseMove (harness::mouseEvent (host.display(), empty, {}, empty));
    CHECK (staple::helpTextOf (host.display()).isEmpty());

    host.display().setDisplayHelp ("Double-click to add a Band", "EQ Display");
    host.display().mouseMove (harness::mouseEvent (host.display(), host.handle (1), {}, host.handle (1)));
    CHECK (staple::helpTextOf (host.display()).startsWith ("Drag to set Frequency and Gain"));
    host.display().mouseMove (harness::mouseEvent (host.display(), empty, {}, empty));
    CHECK (staple::helpTextOf (host.display()) == "Double-click to add a Band");
    host.display().mouseMove (harness::mouseEvent (host.display(), host.handle (1), {}, host.handle (1)));
    host.display().mouseExit (harness::mouseEvent (host.display(), empty, {}, empty));
    CHECK (staple::helpTextOf (host.display()) == "Double-click to add a Band");
}

TEST_CASE ("The Hover Card of a fixed low cut exposes only Frequency")
{
    Host host;
    host.set ("low_cut", 1000.0f);
    host.settle();
    const auto at = host.handle (1);
    auto* card = harness::findChild<eq::HoverCard> (*host.editor);
    REQUIRE (card != nullptr);
    REQUIRE (host.settleUntil ([&] {
        host.display().mouseMove (harness::mouseEvent (host.display(), at));
        return card->shownSlot() == 1;
    }));

    int visibleValues = 0;
    for (auto* child : card->getChildren())
    {
        if (! child->isVisible()) continue;
        if (auto* slider = dynamic_cast<juce::Slider*> (child))
        {
            CHECK (slider->isEnabled());
            CHECK_THAT (static_cast<float> (slider->getValue()), WithinRel (1000.0f, 1.0e-4f));
            ++visibleValues;
        }
        CHECK_FALSE (child->getTitle() == "Delete Band 1");
        CHECK_FALSE (child->getTitle() == "Band 1 Bypass");
    }
    CHECK (visibleValues == 1);
}

TEST_CASE ("Frequency card follows a drag, stays open on the route into the card and closes with its layer")
{
    Host host;
    auto& display = host.display();
    display.cardDuringDrag = true;
    host.set ("low_cut", 1000.0f);
    host.settle();
    auto* card = harness::findChild<eq::HoverCard> (*host.editor);
    REQUIRE (card);
    const auto at = host.handle (1);
    host.drag (at, at.translated (42, 0));
    REQUIRE (card->shownSlot() == 1);
    host.settle();
    const auto node = host.handle (1);
    const auto box = display.getLocalArea (card->getParentComponent(), card->body()).toFloat();
    const auto gap = juce::Point<float> (node.x, box.getBottom() + 3);
    display.mouseMove (harness::mouseEvent (display, gap));
    host.settle (350);
    CHECK (card->shownSlot() == 1);
    CHECK (display.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));
    CHECK_FALSE (card->isVisible());
    display.mouseMove (harness::mouseEvent (display, node));
    REQUIRE (host.settleUntil ([&] { return card->shownSlot() == 1; }));
    display.setVisible (false);
    CHECK_FALSE (card->isVisible());
    display.setVisible (true);
    host.settle (350);
    CHECK_FALSE (card->isVisible());
}

TEST_CASE ("A detector cut wakes only for a meaningful single-node edit and undo restores power with frequency")
{
    Host host;
    auto& parameters = host.ed().parameters;
    parameters.setDetector (1, *parameters.state().getParameter ("band2_bypass"));
    parameters.setFixedName (1, "Low Cut");
    host.set ("low_cut", 100.0f);
    host.settle();
    auto& history = host.ed().history;
    const int before = history.undoSteps();
    const auto node = host.handle (1);
    CHECK (host.display().spokenBand (1).contains ("Off"));
    host.drag (node, node.translated (1, 0));
    host.drag (node, node.translated (0, 50));
    CHECK (parameters.read (1).eq.bypass);
    CHECK (history.undoSteps() == before);
    host.drag (node, node.translated (65, 0));
    CHECK_FALSE (parameters.read (1).eq.bypass);
    CHECK (host.value ("low_cut") > 100);
    CHECK (history.undoSteps() == before + 1);
    history.undo();
    CHECK (parameters.read (1).eq.bypass);
    CHECK_THAT (host.value ("low_cut"), WithinRel (100.0f, 1.0e-4f));
    history.redo();
    CHECK_FALSE (parameters.read (1).eq.bypass);
}

TEST_CASE ("Cancelling a dormant detector press prevents a late drag from waking the filter")
{
    Host host;
    auto& display = host.display();
    auto& parameters = host.ed().parameters;
    parameters.setDetector (1, *parameters.state().getParameter ("band2_bypass"));
    host.set ("low_cut", 100);
    host.settle();
    const auto node = host.handle (1);
    const auto end = node.translated (65, 0);
    const auto held = juce::ModifierKeys::leftButtonModifier;
    const int before = host.ed().history.undoSteps();
    display.mouseDown (harness::mouseEvent (display, node, held));
    SECTION ("Escape before motion") { CHECK (display.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey))); }
    SECTION ("The layer is hidden and restored")
    {
        display.setVisible (false);
        display.setVisible (true);
    }
    SECTION ("Focus leaves the display") { display.focusLost (juce::Component::focusChangedByTabKey); }
    display.mouseDrag (harness::mouseEvent (display, end, held, node));
    display.mouseUp (harness::mouseEvent (display, end, {}, node));
    CHECK (parameters.read (1).eq.bypass);
    CHECK_THAT (host.value ("low_cut"), WithinRel (100.0f, 1.0e-4f));
    CHECK (host.ed().history.undoSteps() == before);
}

TEST_CASE ("EQ card keys enter an ordinary or fixed node and Escape unwinds typing before the card")
{
    Host host;
    host.set ("low_cut", 100);
    host.set ("band2_in_use", 1);
    host.settle();
    int slot = 2;
    SECTION ("Fixed cut") { slot = 1; }
    SECTION ("Editable band") {}
    auto* node = harness::findChild<juce::Component> (host.display(), [slot] (auto& c) { return c.getTitle() == "Band " + juce::String (slot); });
    REQUIRE (node);
    node->grabKeyboardFocus();
    const auto before = host.ed().history.undoSteps();
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::F2Key)));
    auto* row = dynamic_cast<eq::HoverCard::Value*> (juce::Component::getCurrentlyFocusedComponent());
    REQUIRE (row);
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::returnKey)));
    REQUIRE (row->isTypingIn());
    CHECK (row->getTypeInField()->isAccessible());
    row->getTypeInField()->setText ("2300", false);
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::escapeKey)));
    CHECK_FALSE (row->isTypingIn());
    CHECK (row->hasKeyboardFocus (false));
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::escapeKey)));
    CHECK (node->hasKeyboardFocus (false));
    CHECK_FALSE (row->getWantsKeyboardFocus());
    CHECK (host.ed().history.undoSteps() == before);
}

TEST_CASE ("EQ card keyboard entry protects bypass and keeps invalid edits available for correction")
{
    Host host;
    host.set ("band2_in_use", 1);
    host.set ("band2_bypass", 1);
    host.settle();
    auto* node = harness::findChild<juce::Component> (host.display(), [] (auto& c) { return c.getTitle() == "Band 2"; });
    REQUIRE (node);
    node->grabKeyboardFocus();
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::returnKey)));
    auto* focused = juce::Component::getCurrentlyFocusedComponent();
    REQUIRE (focused);
    REQUIRE (focused->getTitle() == "Band 2 Bypass");
    CHECK (host.ed().parameters.read (2).eq.bypass);
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::escapeKey)));
    CHECK (node->hasKeyboardFocus (false));
    host.set ("band2_bypass", 0);
    host.settle();
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::returnKey)));
    auto* row = dynamic_cast<eq::HoverCard::Value*> (juce::Component::getCurrentlyFocusedComponent());
    REQUIRE (row);
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::F2Key)));
    REQUIRE (row->isTypingIn());
    row->getTypeInField()->setText ("invalid", false);
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::returnKey)));
    REQUIRE (row->isTypingIn());
    CHECK_THAT (host.value ("band2_frequency"), WithinRel (1000.0f, 1.0e-4f));
    row->getTypeInField()->setText ("1.25 kHz", false);
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK_THAT (host.value ("band2_frequency"), WithinRel (1250.0f, 1.0e-4f));
    CHECK (row->hasKeyboardFocus (false));
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::returnKey)));
    REQUIRE (row->isTypingIn());
    row->getTypeInField()->setText ("2600", false);
    SECTION ("Hiding the layer cancels the field and removes its focus stops")
    {
        host.display().setVisible (false);
        CHECK_FALSE (row->getWantsKeyboardFocus());
    }
    SECTION ("Host bypass cancels the field and returns focus to power")
    {
        host.set ("band2_bypass", 1);
        REQUIRE (host.settleUntil ([&] { return focused->hasKeyboardFocus (false); }));
        REQUIRE (host.press (juce::KeyPress (juce::KeyPress::escapeKey)));
        CHECK (node->hasKeyboardFocus (false));
    }
    CHECK_FALSE (row->isTypingIn());
    CHECK_THAT (host.value ("band2_frequency"), WithinRel (1250.0f, 1.0e-4f));
}

TEST_CASE ("Stacked detector handles cycle without editing and the keyboard card returns to its own node")
{
    Host host;
    auto& display = host.display();
    auto& params = host.ed().parameters;
    auto& state = params.state();
    params.setDetector (1, *state.getParameter ("band3_bypass"));
    params.setFixedName (1, "Low Cut");
    params.setFixed (2, {});
    params.setDetector (2, *state.getParameter ("band4_bypass"));
    host.set ("band2_in_use", 1);
    host.set ("low_cut", 1000);
    host.settle();
    const auto at = host.handle (1);
    display.selectBand (2);
    const auto before = host.ed().history.undoSteps();
    host.drag (at, at);
    CHECK (display.selection() == std::set<int> { 1 });
    CHECK (host.ed().history.undoSteps() == before);
    REQUIRE (display.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));
    auto* node = harness::findChild<juce::Component> (display, [] (auto& c) { return c.getTitle() == "Band 1"; });
    REQUIRE (node);
    node->grabKeyboardFocus();
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::returnKey)));
    auto* card = harness::findChild<eq::HoverCard> (*host.editor);
    REQUIRE (card);
    REQUIRE (card->hasKeyboardFocus (true));
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::escapeKey)));
    CHECK (node->hasKeyboardFocus (false));
    CHECK (params.read (1).eq.bypass);
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::spaceKey)));
    CHECK_FALSE (params.read (1).eq.bypass);
    CHECK (params.read (2).eq.bypass);
}

TEST_CASE ("EQ display edges: a Band is spoken as Shape, Frequency, Gain if it has one, Q, then Bypassed and Dynamic Band")
{
    Host host;
    host.set ("low_cut", 1000.0f);
    host.settle();
    const auto& lowCut = host.parameter ("low_cut");
    const auto lowCutSpoken = plugkit::ui::accessibility::spokenValue (lowCut, lowCut.getValue());
    CHECK (host.display().spokenBand (1)
           == eq::shapeNames()[static_cast<int> (plugkit::Shape::LowCut)] + ", " + lowCutSpoken);

    host.set ("band2_in_use", 1.0f);
    host.set ("band2_shape", 0.0f);
    host.set ("band2_gain", 3.5f);
    host.set ("band2_frequency", 1000.0f);
    host.set ("band2_q", 1.0f);
    host.settle();
    const auto& frequency = host.parameter ("band2_frequency");
    const auto& gain = host.parameter ("band2_gain");
    const auto& q = host.parameter ("band2_q");
    const auto bell = eq::shapeNames()[0] + ", "
                      + plugkit::ui::accessibility::spokenValue (frequency, frequency.getValue()) + ", "
                      + plugkit::ui::accessibility::spokenValue (gain, gain.getValue()) + ", Q "
                      + plugkit::ui::accessibility::spokenValue (q, q.getValue());
    CHECK (host.display().spokenBand (2) == bell);

    host.set ("band2_bypass", 1.0f);
    host.settle();
    CHECK (host.display().spokenBand (2) == bell + ", Bypassed");

    host.set ("band2_dynamic_range", -6.0f);
    host.settle();
    CHECK (host.display().spokenBand (2) == bell + ", Bypassed, Dynamic Band");
}

TEST_CASE ("EQ display edges: a right-click selects a Band outside the selection alone, keeps one inside it, and the ghost Bell hides over a handle and with every slot in use")
{
    Host host;
    host.set ("band2_in_use", 1.0f);
    host.set ("band3_in_use", 1.0f);
    host.set ("band2_frequency", 100.0f);
    host.set ("band3_frequency", 5000.0f);
    host.set ("band2_gain", 0.0f);
    host.set ("band3_gain", 0.0f);
    host.settle();

    // A Band outside the selection becomes the selection alone.
    host.display().selectBand (2);
    host.display().rightClickAt (host.handle (3));
    CHECK (host.display().selection() == std::set<int> { 3 });

    // A Band inside the selection keeps it.
    host.display().grabKeyboardFocus();
    host.press (juce::KeyPress ('a', juce::ModifierKeys::commandModifier, 0));
    host.settle();
    CHECK (host.display().selection() == std::set<int> { 1, 2, 3 });
    host.display().rightClickAt (host.handle (2));
    CHECK (host.display().selection() == std::set<int> { 1, 2, 3 });

    // On empty space the selection is kept and the menu offers Paste and Select All.
    const auto menu = host.display().rightClickAt ({ 360.0f, 40.0f });
    CHECK (host.display().selection() == std::set<int> { 1, 2, 3 });
    std::vector<juce::String> items;
    for (juce::PopupMenu::MenuItemIterator it (menu, false); it.next();)
        if (! it.getItem().isSeparator)
            items.push_back (it.getItem().text);
    REQUIRE (items.size() == 2);
    CHECK (items[0].startsWith ("Paste"));
    CHECK (items[1] == "Select All");

    // The ghost Bell follows the pointer over empty space, and hides over a handle at once.
    host.display().mouseMove (harness::mouseEvent (host.display(), { 360.0f, 40.0f }));
    CHECK (host.display().ghost().has_value());
    host.display().mouseMove (harness::mouseEvent (host.display(), host.handle (2)));
    CHECK (! host.display().ghost().has_value());

    // With every Band Slot in use it hides, even over empty space.
    host.set ("band4_in_use", 1.0f);
    host.set ("band5_in_use", 1.0f);
    host.set ("band6_in_use", 1.0f);
    host.settle();
    host.display().mouseMove (harness::mouseEvent (host.display(), { 360.0f, 40.0f }));
    auto* card = harness::findChild<eq::HoverCard> (*host.editor);
    REQUIRE (card != nullptr);
    REQUIRE (host.settleUntil ([&] { return card->shownSlot() == 0; }));
    CHECK (! host.display().ghost().has_value());
}

TEST_CASE ("Page scrolling over a selected EQ band preserves Q and the undo history")
{
    Host host;
    auto& graph = host.display();
    host.settle();
    host.doubleClick (graph.getLocalBounds().getCentre().toFloat());
    host.settle();
    auto& parameters = host.ed().parameters;
    SECTION ("Ordinary band") {}
    SECTION ("Dormant detector")
    {
        parameters.setFixed (2, {});
        parameters.setDetector (2, *parameters.state().getParameter ("band3_bypass"));
        host.settle();
        REQUIRE (parameters.read (2).eq.bypass);
    }
    const bool dormant = parameters.read (2).eq.bypass;
    const auto point = host.handle (2);
    const auto q = [&] { return host.ed().parameters.read (2).eq.q; };
    const auto original = q();
    const int steps = host.ed().history.undoSteps();

    juce::Viewport viewport;
    host.ed().addAndMakeVisible (viewport);
    viewport.setBounds (0, 0, 720, 220);
    viewport.setViewedComponent (&graph, false);
    REQUIRE (viewport.canScrollVertically());
    auto wheel = harness::wheelTurn();
    wheel.deltaY = -0.25f;
    const auto turn = [&] (juce::ModifierKeys mods = {}) {
        graph.mouseWheelMove (harness::mouseEvent (graph, point, mods), wheel);
    };
    turn();
    CHECK (viewport.getViewPositionY() > 0);
    wheel.isInertial = true;
    turn (juce::ModifierKeys::shiftModifier);
    wheel.isInertial = false;
    wheel.deltaX = 0.5f;
    turn (juce::ModifierKeys::shiftModifier);
    CHECK (host.ed().history.undoSteps() == steps);
    CHECK_THAT (q(), WithinRel (original, 1.0e-5));
    wheel.deltaX = 0.0f;
    if (dormant)
    {
        // Intentional wheel edits on empty graph space cannot wake the selected detector.
        graph.mouseWheelMove (harness::mouseEvent (graph, { 15, 15 }, juce::ModifierKeys::shiftModifier), wheel);
        CHECK (parameters.read (2).eq.bypass);
        CHECK (host.ed().history.undoSteps() == steps);
    }
    turn (juce::ModifierKeys::shiftModifier);
    CHECK_FALSE (parameters.read (2).eq.bypass);
    CHECK (q() < original);
    CHECK (host.ed().history.undoSteps() == steps + 1);
    host.ed().history.undo();
    CHECK_THAT (q(), WithinRel (original, 1.0e-5));
    CHECK (parameters.read (2).eq.bypass == dormant);
    viewport.setViewedComponent (nullptr, false);
    host.ed().addAndMakeVisible (graph);
}

TEST_CASE ("EQ display help edges: its own line shows at once with its own title, comes back with it after a handle and on leaving, and an empty one takes it away")
{
    Host host;
    const juce::Point<float> empty { 600.0f, 60.0f };
    const auto help = [&] { return staple::helpAt (&host.display()); };

    host.display().setDisplayHelp ("Double-click to add a Band", "Spectrum");
    CHECK (help() == staple::Help { "Spectrum", "Double-click to add a Band" });

    host.display().mouseMove (harness::mouseEvent (host.display(), host.handle (1), {}, host.handle (1)));
    CHECK (help().title == "Band 1");

    host.display().mouseMove (harness::mouseEvent (host.display(), empty, {}, empty));
    CHECK (help() == staple::Help { "Spectrum", "Double-click to add a Band" });

    host.display().mouseMove (harness::mouseEvent (host.display(), host.handle (1), {}, host.handle (1)));
    host.display().mouseExit (harness::mouseEvent (host.display(), empty, {}, empty));
    CHECK (help() == staple::Help { "Spectrum", "Double-click to add a Band" });

    host.display().setDisplayHelp ({}, {});
    CHECK (help().isEmpty());
    host.display().mouseMove (harness::mouseEvent (host.display(), empty, {}, empty));
    CHECK (help().isEmpty());
}

TEST_CASE ("Hover Card place: above its handle past 100 px from the display's top, else below, and 6 px inside its sides")
{
    Host host;
    eq::HoverCard card (host.ed(), host.ed().editing);
    const auto display = juce::Rectangle<int> (50, 40, 600, 300);

    card.show (2, { 350.0f, 141.0f }, display);
    CHECK (card.body() == juce::Rectangle<int> (264, 53, 172, 70));
    CHECK (card.getBounds() == juce::Rectangle<int> (232, 21, 236, 134));

    card.show (2, { 350.0f, 140.0f }, display);
    CHECK (card.body() == juce::Rectangle<int> (264, 158, 172, 70));

    card.show (2, { 350.6f, 141.0f }, display);
    CHECK (card.body() == juce::Rectangle<int> (265, 53, 172, 70));

    card.show (2, { 60.0f, 200.0f }, display);
    CHECK (card.body() == juce::Rectangle<int> (56, 112, 172, 70));

    card.show (2, { 640.0f, 200.0f }, display);
    CHECK (card.body() == juce::Rectangle<int> (472, 112, 172, 70));

    card.show (2, { 100.0f, 200.0f }, juce::Rectangle<int> (50, 40, 100, 300));
    CHECK (card.body() == juce::Rectangle<int> (56, 112, 172, 70));

    card.show (3, { 350.0f, 141.0f }, display);
    CHECK (card.shownSlot() == 3);
    CHECK (card.isVisible());
    card.hide();
    CHECK (card.shownSlot() == 0);
    CHECK_FALSE (card.isVisible());
}

TEST_CASE ("Hover Card place: a value's text, Q's decimals at 1, and read-only text only while disabled")
{
    eq::HoverCard::Value q (eq::HoverCard::Value::Kind::q);
    q.setRange (0.025, 40.0);
    q.setValue (0.999);
    CHECK (q.text() == "Q 0.999");
    q.setValue (1.0);
    CHECK (q.text() == "Q 1.00");
    q.readOnlyText = "Q 0.70";
    CHECK (q.text() == "Q 1.00");
    q.setEnabled (false);
    CHECK (q.text() == "Q 0.70");
    q.readOnlyText = {};
    CHECK (q.text() == "Q 1.00");

    eq::HoverCard::Value gain (eq::HoverCard::Value::Kind::gain);
    gain.setRange (-30.0, 30.0);
    gain.setValue (3.0);
    CHECK (gain.text() == "+3.00 dB");

    eq::HoverCard::Value frequency (eq::HoverCard::Value::Kind::frequency);
    frequency.setRange (10.0, 30000.0);
    frequency.setValue (85.0);
    CHECK (frequency.text() == "85.0 Hz");
    frequency.setValue (1000.0);
    CHECK (frequency.text() == "1.00 kHz");
}
