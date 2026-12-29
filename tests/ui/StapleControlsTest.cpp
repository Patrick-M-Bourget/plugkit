// Copied from eq1's tests/plugin/StapleControlsTest.cpp (eq1 at dbb1127), against plugkit's test processor: its
// controls attach to its parameters, and a token colour stands in for a Band's, with cases on the Tooltip window's
// fade-out, which eq1 has too; listed in eq1#231.

#include "TestProcessor.h"
#include "TipControls.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/DetectorActions.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/LookAndFeel.h"
#include "plugkit/ui/staple/Painting.h"
#include "plugkit/ui/staple/TooltipWindow.h"
#include "plugkit/ui/staple/controls/EdgeSelector.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/Knob.h"
#include "plugkit/ui/staple/controls/KnobTooltip.h"
#include "plugkit/ui/staple/controls/ParseValue.h"
#include "plugkit/ui/staple/controls/Popover.h"
#include "plugkit/ui/staple/controls/TextChip.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <memory>

using Catch::Matchers::WithinAbs;

namespace
{

using Attachment = juce::AudioProcessorValueTreeState;
using Processor = plugkit::test::TestProcessor;

// The kit's controls in a window of their own, drawn with Staple's LookAndFeel and attached to the test processor's
// parameters as an editor attaches them. Mouse events go straight to the control under test.
struct Kit
{
    juce::ScopedJuceInitialiser_GUI juce;
    plugkit::test::TestProcessor processor;
    plugkit::ui::EditHistory& history = processor.editHistory();
    staple::LookAndFeel lookAndFeel;
    juce::Component window;

    Kit()
    {
        window.setLookAndFeel (&lookAndFeel);
        window.setBounds (0, 0, 400, 300);
        window.addToDesktop (0);
        window.setVisible (true);
    }

    ~Kit() { window.setLookAndFeel (nullptr); }

    Attachment& state() { return processor.parameterState(); }
    float value (const juce::String& id) { return state().getRawParameterValue (id)->load(); }

    template <typename T>
    T& add (T& component, juce::Rectangle<int> bounds)
    {
        window.addAndMakeVisible (component);
        component.setBounds (bounds);
        return component;
    }

    // A press at from, a vertical drag by dy (negative is up) and a release, with mods held throughout.
    static void drag (juce::Component& target, juce::Point<float> from, float dy, juce::ModifierKeys mods = {})
    {
        const auto left = mods.withFlags (juce::ModifierKeys::leftButtonModifier);
        const auto to = from.translated (0.0f, dy);
        target.mouseDown (harness::mouseEvent (target, from, left, from));
        target.mouseDrag (harness::mouseEvent (target, from.translated (0.0f, dy / 2.0f), left, from));
        target.mouseDrag (harness::mouseEvent (target, to, left, from));
        target.mouseUp (harness::mouseEvent (target, to, mods, from));
    }

    // A press and a release at the target's centre, through Component's interface (Button's is protected).
    static void press (juce::Component& target)
    {
        const auto at = target.getLocalBounds().toFloat().getCentre();
        target.mouseDown (harness::mouseEvent (target, at, juce::ModifierKeys::leftButtonModifier, at));
    }
    static void release (juce::Component& target)
    {
        const auto at = target.getLocalBounds().toFloat().getCentre();
        target.mouseUp (harness::mouseEvent (target, at, {}, at));
    }
    static void click (juce::Component& target)
    {
        press (target);
        release (target);
    }

    static void doubleClick (juce::Component& target, juce::Point<float> at)
    {
        const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
        target.mouseDown (harness::mouseEvent (target, at, left, at));
        target.mouseUp (harness::mouseEvent (target, at, {}, at));
        target.mouseDown (harness::mouseEvent (target, at, left, at, 2));
        target.mouseDoubleClick (harness::mouseEvent (target, at, left, at, 2));
        target.mouseUp (harness::mouseEvent (target, at, {}, at, 2));
    }
};

juce::Point<float> centreOf (juce::Component& c) { return c.getLocalBounds().toFloat().getCentre(); }

double position (juce::Slider& slider) { return slider.valueToProportionOfLength (slider.getValue()); }

} // namespace

TEST_CASE ("A Knob's full range takes 200 px of vertical drag, 800 px with Shift, and each drag is one undo step")
{
    Kit kit;
    staple::Knob knob (staple::tokens::knob::gain);
    Attachment::SliderAttachment attachment (kit.state(), Processor::gainId, knob);
    kit.add (knob, { 10, 10, knob.getIdealSize(), knob.getIdealSize() });
    REQUIRE_THAT (position (knob), WithinAbs (0.5, 1.0e-6));

    kit.drag (knob, centreOf (knob), -50.0f);
    CHECK_THAT (position (knob), WithinAbs (0.75, 1.0e-4));
    CHECK (kit.history.undoSteps() == 1);

    kit.drag (knob, centreOf (knob), 80.0f, juce::ModifierKeys::shiftModifier);
    CHECK_THAT (position (knob), WithinAbs (0.65, 1.0e-4));
    CHECK (kit.history.undoSteps() == 2);

    // Past either end, it stops there.
    kit.drag (knob, centreOf (knob), -400.0f);
    CHECK_THAT (position (knob), WithinAbs (1.0, 1.0e-6));
    kit.history.undo();
    CHECK_THAT (position (knob), WithinAbs (0.65, 1.0e-4));
}

TEST_CASE ("parseValue reads a typed value in its parameter's units, with or without a unit or a k")
{
    struct Row
    {
        const char* text;
        const char* unit;
        double expected;
    };
    const Row rows[] = {
        { "1.2k", "Hz", 1200.0 },   { "1200", "Hz", 1200.0 },  { "1.2 kHz", "Hz", 1200.0 }, { "1.2KHZ", "Hz", 1200.0 },
        { "450 Hz", "Hz", 450.0 },  { "+3", "dB", 3.0 },       { "-2.5 dB", "dB", -2.5 },   { "0.7", "", 0.7 },
        { ".5", "", 0.5 },          { "15 ms", "ms", 15.0 },   { "1.2 s", "ms", 1200.0 },   { "1.2 s", "s", 1.2 },
        { "15 ms", "s", 0.015 },    { " 2,5 dB ", "dB", 2.5 }, { "40 %", "%", 40.0 },
    };
    for (const auto& row : rows)
    {
        CAPTURE (row.text, row.unit);
        const auto value = staple::parseValue (row.text, row.unit);
        REQUIRE (value.has_value());
        CHECK_THAT (*value, WithinAbs (row.expected, 1.0e-9));
    }
    // A true minus sign (U+2212), as the editor writes one.
    const auto minus = juce::String::charToString (0x2212);
    CHECK (staple::parseValue (minus + "2.5 dB", "dB") == -2.5);
    CHECK (staple::parseValue (minus + "20.0 dB", "") == -20.0);
}

TEST_CASE ("parseValue reads nothing from text that isn't a number with a unit it knows")
{
    for (const char* text : { "", "abc", "Auto", "1.2 parsecs", "3 dB dB", "--3", "k" })
    {
        CAPTURE (text);
        CHECK_FALSE (staple::parseValue (text, "dB").has_value());
    }
}

TEST_CASE ("parseValue refuses a number with a trailing point or a second point")
{
    for (const char* text : { "12.", "12. dB", "-.", "1.2.3", "1.2.3 dB" })
    {
        CAPTURE (text);
        CHECK_FALSE (staple::parseValue (text, "dB").has_value());
    }
    CHECK (staple::parseValue ("12.5", "dB") == 12.5);
}

TEST_CASE ("parseValue reads Hz on a parameter with no unit, and refuses it on one in dB")
{
    const auto value = staple::parseValue ("450 Hz", "");
    REQUIRE (value.has_value());
    CHECK (*value == 450.0);
    const auto lower = staple::parseValue ("450 hz", "");
    REQUIRE (lower.has_value());
    CHECK (*lower == 450.0);
    CHECK_FALSE (staple::parseValue ("450 Hz", "dB").has_value());
    CHECK_FALSE (staple::parseValue ("3 dB", "Hz").has_value());
}

TEST_CASE ("parseValue reserves k for frequencies and unspecified units and % for percentages")
{
    CHECK (staple::parseValue ("4.5k", "Hz") == 4500.0);
    CHECK (staple::parseValue ("1k", "") == 1000.0);
    CHECK (staple::parseValue ("2,5 kHz", "Hz") == 2500.0);
    CHECK_FALSE (staple::parseValue ("2k", "dB").has_value());
    CHECK_FALSE (staple::parseValue ("1 kHz", "ms").has_value());
    CHECK (staple::parseValue ("50%", "%") == 50.0);
    CHECK_FALSE (staple::parseValue ("50%", "dB").has_value());
    CHECK_FALSE (staple::parseValue ("50%", "ms").has_value());
}

TEST_CASE ("parseNoteValue reads a typed note: a fraction or bars, dotted or triplet, or a bare feel for the current note")
{
    using plugkit::NoteFeel;
    using plugkit::NoteLength;
    using plugkit::NoteValue;
    struct Row
    {
        const char* text;
        NoteValue expected;
    };
    const Row rows[] = {
        { "1/8", { NoteLength::eighth, NoteFeel::straight } },
        { "1/4d", { NoteLength::quarter, NoteFeel::dotted } },
        { "1/4 d", { NoteLength::quarter, NoteFeel::dotted } },
        { "1/4.", { NoteLength::quarter, NoteFeel::dotted } },
        { "1/8t", { NoteLength::eighth, NoteFeel::triplet } },
        { "1/16 triplet", { NoteLength::sixteenth, NoteFeel::triplet } },
        { "3/16", { NoteLength::eighth, NoteFeel::dotted } },
        { "1/12", { NoteLength::eighth, NoteFeel::triplet } },
        { "1/64", { NoteLength::sixtyFourth, NoteFeel::straight } },
        { "1/2", { NoteLength::half, NoteFeel::straight } },
        { "1/1", { NoteLength::bar, NoteFeel::straight } },
        { "1 bar", { NoteLength::bar, NoteFeel::straight } },
        { "2 bars", { NoteLength::twoBars, NoteFeel::straight } },
        { "4bars", { NoteLength::fourBars, NoteFeel::straight } },
        { "4/1", { NoteLength::fourBars, NoteFeel::straight } },
        { "2 bars t", { NoteLength::twoBars, NoteFeel::triplet } },
        { "3 bars", { NoteLength::twoBars, NoteFeel::dotted } },
        { " 1/8 D ", { NoteLength::eighth, NoteFeel::dotted } },
    };
    for (const auto& row : rows)
    {
        CAPTURE (row.text);
        const auto value = staple::parseNoteValue (row.text);
        REQUIRE (value.has_value());
        CHECK (*value == row.expected);
    }
    // A bare feel switches the current note's, and needs one.
    const NoteValue eighth { NoteLength::eighth, NoteFeel::straight };
    CHECK (staple::parseNoteValue ("d", eighth) == NoteValue { NoteLength::eighth, NoteFeel::dotted });
    CHECK (staple::parseNoteValue ("t", eighth) == NoteValue { NoteLength::eighth, NoteFeel::triplet });
    CHECK (staple::parseNoteValue ("s", NoteValue { NoteLength::half, NoteFeel::dotted }) == NoteValue { NoteLength::half, NoteFeel::straight });
    CHECK_FALSE (staple::parseNoteValue ("d").has_value());
}

TEST_CASE ("parseNoteValue refuses text that is no note it has")
{
    for (const char* text : { "", "abc", "1/128", "5/16", "1/0", "0/4", "1/", "/4", "1/8x", "1/4dd", "5 bars", "3/16d", "250 ms", "1.5/4", "-1/4", "1/8 dotted t" })
    {
        CAPTURE (text);
        CHECK_FALSE (staple::parseNoteValue (text).has_value());
    }
}

TEST_CASE ("A double-click on a Knob resets its parameter to the default as one undo step")
{
    Kit kit;
    staple::Knob knob (staple::tokens::knob::frequency);
    Attachment::SliderAttachment attachment (kit.state(), Processor::frequencyId, knob);
    kit.add (knob, { 10, 10, knob.getIdealSize(), knob.getIdealSize() });
    const float defaultFrequency = kit.value (Processor::frequencyId);
    kit.drag (knob, centreOf (knob), -60.0f);
    REQUIRE (kit.value (Processor::frequencyId) > defaultFrequency * 2.0f);
    const int steps = kit.history.undoSteps();

    kit.doubleClick (knob, centreOf (knob));
    CHECK_THAT (kit.value (Processor::frequencyId), WithinAbs (defaultFrequency, 1.0e-2));
    CHECK (kit.history.undoSteps() == steps + 1);
    kit.history.undo();
    CHECK (kit.value (Processor::frequencyId) > defaultFrequency * 2.0f);
}

TEST_CASE ("A disabled Knob ignores drags, double-clicks and arrow keys, and shows no tooltip")
{
    Kit kit;
    staple::Knob knob (staple::tokens::knob::gain);
    Attachment::SliderAttachment attachment (kit.state(), Processor::gainId, knob);
    kit.add (knob, { 10, 10, knob.getIdealSize(), knob.getIdealSize() });
    kit.processor.parameterState().getParameter (Processor::gainId)->setValueNotifyingHost (0.6f);
    knob.setEnabled (false);

    kit.drag (knob, centreOf (knob), -50.0f);
    kit.doubleClick (knob, centreOf (knob));
    CHECK (knob.keyPressed (juce::KeyPress (juce::KeyPress::upKey)) == false);
    knob.mouseEnter (harness::mouseEvent (knob, centreOf (knob), {}, centreOf (knob)));
    CHECK_FALSE (knob.isTooltipShown());
    CHECK_THAT (position (knob), WithinAbs (0.6, 1.0e-4));
    CHECK (kit.history.undoSteps() == 0);
}

TEST_CASE ("A Knob's tooltip shows its title and its value text with the unit while hovered or dragged")
{
    Kit kit;
    staple::Knob knob (staple::tokens::knob::gain);
    Attachment::SliderAttachment attachment (kit.state(), Processor::gainId, knob);
    knob.setTitle ("Band 4 Gain"); // its accessible name
    knob.setTextValueSuffix (" dB");
    kit.add (knob, { 150, 150, knob.getIdealSize(), knob.getIdealSize() });
    knob.setValue (-11.42, juce::sendNotificationSync);
    CHECK_FALSE (knob.isTooltipShown());

    knob.mouseEnter (harness::mouseEvent (knob, centreOf (knob), {}, centreOf (knob)));
    REQUIRE (knob.isTooltipShown());
    auto& tooltip = *knob.getKnobTooltip();
    CHECK (tooltip.getParentComponent() == &kit.window); // a child of the editor, not a window of its own
    CHECK (tooltip.titleText() == "Band 4 Gain");
    CHECK (tooltip.valueText() == "-11.42 dB");
    CHECK (tooltip.getY() >= kit.window.getLocalArea (&knob, knob.getLocalBounds()).getCentreY() + 33); // below the face

    // It follows a drag, and stays while the drag goes on outside the knob.
    const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    const auto from = centreOf (knob);
    knob.mouseDown (harness::mouseEvent (knob, from, left, from));
    knob.mouseExit (harness::mouseEvent (knob, from.translated (0.0f, -200.0f), left, from));
    knob.mouseDrag (harness::mouseEvent (knob, from.translated (0.0f, -200.0f), left, from));
    CHECK (knob.isTooltipShown());
    CHECK (tooltip.valueText() == "30.00 dB");
    knob.mouseUp (harness::mouseEvent (knob, from.translated (0.0f, -200.0f), {}, from));
    CHECK_FALSE (knob.isTooltipShown());
}

TEST_CASE ("A Knob Readout sits above its knob where there is no room below")
{
    Kit kit;
    staple::Knob knob (staple::tokens::knob::small);
    kit.add (knob, { 10, kit.window.getHeight() - knob.getIdealSize(), knob.getIdealSize(), knob.getIdealSize() });
    knob.mouseEnter (harness::mouseEvent (knob, centreOf (knob), {}, centreOf (knob)));
    REQUIRE (knob.isTooltipShown());
    CHECK (knob.getKnobTooltip()->getBottom() <= knob.getBounds().getCentreY() - 15);
}

TEST_CASE ("A Knob Readout covers its knob's label from the label's top, and stays put while the knob is dragged")
{
    Kit kit;
    staple::Knob knob (staple::tokens::knob::frequency);
    kit.add (knob, { 150, 100, knob.getIdealSize(), knob.getIdealSize() });
    juce::Label label ({}, "Frequency");
    kit.add (label, { 140, knob.getBounds().getCentreY() + 40, knob.getWidth() + 20, 15 }); // lower than the face's bottom
    knob.setLabel (&label);
    knob.mouseEnter (harness::mouseEvent (knob, centreOf (knob), {}, centreOf (knob)));
    REQUIRE (knob.isTooltipShown());
    auto& tooltip = *knob.getKnobTooltip();
    CHECK (tooltip.getY() == label.getY());
    CHECK (tooltip.getBottom() >= label.getBottom());
    CHECK (tooltip.getBounds().getCentreX() == knob.getBounds().getCentreX());

    const auto shown = tooltip.getBounds();
    const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    const auto from = centreOf (knob);
    knob.mouseDown (harness::mouseEvent (knob, from, left, from));
    knob.mouseDrag (harness::mouseEvent (knob, from.translated (0.0f, -60.0f), left, from));
    CHECK (tooltip.getY() == shown.getY());
    CHECK (tooltip.getBounds().getCentreX() == shown.getCentreX());
    knob.mouseUp (harness::mouseEvent (knob, from.translated (0.0f, -60.0f), {}, from));
}

// The readouts' fonts are regular Manrope at 11, 13 and 16 pt, not letter-spaced, and the card that
// shows them is as wide as its title or its value plus 10 px a side, never narrower than 86 px.
// The short knob gets a two-decimal range so its card stays narrower than 86 px.
TEST_CASE ("The readout fonts are regular Manrope at 11, 13 and 16 pt, and a Knob Readout card is as wide as its title or value in them plus 10 px a side, at least 86 px")
{
    Kit kit;
    const juce::SharedResourcePointer<staple::Typefaces> held;

    const auto label = staple::readoutLabelFont();
    CHECK (label.getTypefacePtr() == staple::typeface (staple::Weight::regular));
    CHECK_THAT (label.getHeightInPoints(), WithinAbs (11.0f, 1.0e-4));
    CHECK_THAT (label.getExtraKerningFactor(), WithinAbs (0.0f, 1.0e-6));
    const auto value = staple::readoutValueFont();
    CHECK (value.getTypefacePtr() == staple::typeface (staple::Weight::regular));
    CHECK_THAT (value.getHeightInPoints(), WithinAbs (13.0f, 1.0e-4));
    CHECK_THAT (value.getExtraKerningFactor(), WithinAbs (0.0f, 1.0e-6));
    const auto hero = staple::readoutHeroValueFont();
    CHECK (hero.getTypefacePtr() == staple::typeface (staple::Weight::regular));
    CHECK_THAT (hero.getHeightInPoints(), WithinAbs (16.0f, 1.0e-4));
    CHECK_THAT (hero.getExtraKerningFactor(), WithinAbs (0.0f, 1.0e-6));

    CHECK (staple::tokens::readout::label == staple::tokens::colour::text3);
    CHECK (staple::tokens::readout::hint == staple::tokens::colour::text3);
    CHECK (staple::tokens::readout::value == staple::tokens::colour::text1);

    // The title is wider here, the value there, so the width is the max of the two, not a fixed size.
    CHECK (staple::readoutCardWidth ("Band 4 Frequency", "1")
           == static_cast<float> (staple::textWidth (staple::font (11.0f), "Band 4 Frequency") + 20));
    CHECK (staple::readoutCardWidth ("Q", "20.00 kHz")
           == static_cast<float> (staple::textWidth (staple::font (13.0f), "20.00 kHz") + 20));

    staple::Knob shortKnob (staple::tokens::knob::small);
    shortKnob.setTitle ("Q");
    shortKnob.setRange (0.0, 1.0, 0.01);
    const auto size = shortKnob.getIdealSize();
    kit.add (shortKnob, { 60, 100, size, size });
    shortKnob.mouseEnter (harness::mouseEvent (shortKnob, centreOf (shortKnob), {}, centreOf (shortKnob)));
    REQUIRE (shortKnob.isTooltipShown());
    auto& shortTip = *shortKnob.getKnobTooltip();
    REQUIRE (staple::readoutCardWidth (shortTip.titleText(), shortTip.valueText()) < 86.0f);
    CHECK (shortTip.getWidth() == 86);

    staple::Knob longKnob (staple::tokens::knob::small);
    longKnob.setTitle ("Band 4 Frequency, Low Shelf");
    kit.add (longKnob, { 250, 100, size, size });
    longKnob.mouseEnter (harness::mouseEvent (longKnob, centreOf (longKnob), {}, centreOf (longKnob)));
    REQUIRE (longKnob.isTooltipShown());
    auto& longTip = *longKnob.getKnobTooltip();
    CHECK (longTip.getWidth() == static_cast<int> (staple::readoutCardWidth (longTip.titleText(), longTip.valueText())));
    CHECK (longTip.getWidth() > 86);
}

TEST_CASE ("A value typed into a Knob's tooltip commits as one undo step on Enter, and Esc cancels it")
{
    Kit kit;
    staple::Knob knob (staple::tokens::knob::frequency);
    Attachment::SliderAttachment attachment (kit.state(), Processor::frequencyId, knob);
    knob.setTitle ("Band 1 Frequency");
    knob.setTextValueSuffix (" Hz");
    kit.add (knob, { 150, 150, knob.getIdealSize(), knob.getIdealSize() });
    knob.mouseEnter (harness::mouseEvent (knob, centreOf (knob), {}, centreOf (knob)));
    auto& tooltip = *knob.getKnobTooltip();

    kit.doubleClick (tooltip, centreOf (tooltip));
    REQUIRE (tooltip.isEditing());
    auto* field = tooltip.getEditor();
    CHECK (field->getTitle() == "Band 1 Frequency value");
    CHECK (field->getWantsKeyboardFocus());
    field->setText ("1.2k");
    field->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
    CHECK_FALSE (tooltip.isEditing());
    CHECK_THAT (kit.value (Processor::frequencyId), WithinAbs (1200.0, 0.5));
    CHECK (kit.history.undoSteps() == 1);

    tooltip.startEditing();
    tooltip.getEditor()->setText ("50 Hz");
    tooltip.getEditor()->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
    CHECK_FALSE (tooltip.isEditing());
    CHECK_THAT (kit.value (Processor::frequencyId), WithinAbs (1200.0, 0.5));
    CHECK (kit.history.undoSteps() == 1);

    // Out of range, it stops at the end of the range.
    tooltip.startEditing();
    tooltip.getEditor()->setText ("90 kHz");
    tooltip.getEditor()->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
    CHECK_THAT (position (knob), WithinAbs (1.0, 1.0e-6));
    CHECK (kit.history.undoSteps() == 2);
}

TEST_CASE ("Space holds only audition buttons and releases on key up, focus loss, hide or disable")
{
    Kit kit;
    staple::IconButton listen ("Listen", staple::Icon::headphones);
    kit.add (listen, { 10, 10, 24, 24 });
    const juce::KeyPress space (juce::KeyPress::spaceKey);
    CHECK_FALSE (listen.keyPressed (space));
    listen.setSpaceHoldEnabled (true);
    CHECK (listen.getWantsKeyboardFocus());
    CHECK_FALSE (listen.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey, juce::ModifierKeys::shiftModifier, 0)));
    for (int reason = 0; reason < 4; ++reason)
    {
        listen.setVisible (true);
        listen.setEnabled (true);
        REQUIRE (listen.keyPressed (space));
        CHECK (listen.keyPressed (space));
        CHECK (listen.isDown());
        if (reason == 0) CHECK (listen.keyStateChanged (false));
        if (reason == 1) listen.focusLost (juce::Component::focusChangedByTabKey);
        if (reason == 2) listen.setVisible (false);
        if (reason == 3) listen.setEnabled (false);
        CHECK_FALSE (listen.isDown());
        CHECK_FALSE (listen.keyStateChanged (false));
    }
    CHECK_FALSE (listen.keyPressed (space));
}

TEST_CASE ("Detector toolbars keep Key Listen beside the tabs and reclaim their space in Compact")
{
    Kit kit;
    staple::SegmentedSwitch views ("Display", { "Level", "Detector" }, [] (int) {});
    staple::IconButton listen ("Key Listen", staple::Icon::headphones);
    kit.add (views, {});
    kit.add (listen, {});
    const juce::Rectangle<int> row { 12, 8, 360, 28 };
    for (bool visible : { true, false, true })
    {
        views.setVisible (visible);
        const auto remaining = plugkit::ui::detector::layOutToolbar (row, views, listen);
        CHECK (listen.getX() == (visible ? views.getRight() + 8 : row.getX()));
        CHECK (listen.getWidth() == 24);
        CHECK (listen.getRight() == remaining.getX());
        CHECK (remaining.getRight() == row.getRight());
    }
}

TEST_CASE ("Detector analysis shows only the filtered key when a source is connected")
{
    for (bool connected : { false, true })
    {
        const auto settings = plugkit::ui::detector::filteredKey (connected);
        CHECK (settings.showPostEq == connected);
        CHECK_FALSE (settings.showPreEq);
        CHECK_FALSE (settings.showSidechain);
        CHECK_FALSE (settings.peakHold);
    }
}

TEST_CASE ("A held audition ignores hover, other buttons and clicks from the other input")
{
    Kit kit;
    staple::IconButton listen ("Key Listen", staple::Icon::headphones);
    kit.add (listen, { 10, 10, 24, 24 });
    int presses = 0, releases = 0;
    plugkit::ui::detector::configureAudition (listen, [&] (bool down) { down ? ++presses : ++releases; });
    const auto at = centreOf (listen);
    const juce::KeyPress space (juce::KeyPress::spaceKey);
    listen.mouseDown (harness::mouseEvent (listen, at, juce::ModifierKeys::rightButtonModifier, at));
    CHECK_FALSE (listen.isDown());
    CHECK_FALSE (listen.keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
    REQUIRE (listen.keyPressed (space));
    listen.mouseEnter (harness::mouseEvent (listen, at, {}, at));
    listen.mouseExit (harness::mouseEvent (listen, at, {}, at));
    Kit::click (listen);
    CHECK (listen.isLit());
    CHECK (presses == 1);
    CHECK (releases == 0);
    CHECK (listen.keyStateChanged (false));
    CHECK_FALSE (listen.isLit());
    CHECK (releases == 1);

    Kit::press (listen);
    CHECK (listen.keyPressed (space));
    CHECK_FALSE (listen.keyStateChanged (false));
    CHECK (listen.isLit());
    Kit::release (listen);
    CHECK_FALSE (listen.isLit());
    CHECK (presses == 2);
    CHECK (releases == 2);
}

TEST_CASE ("Escape releases a keyboard audition once and ignores Space repeats until release")
{
    Kit kit;
    staple::IconButton button ("Key Listen", staple::Icon::headphones);
    kit.add (button, { 10, 10, 24, 24 });
    int edges = 0;
    plugkit::ui::detector::configureAudition (button, [&] (bool) { ++edges; });
    const juce::KeyPress space (juce::KeyPress::spaceKey), escape (juce::KeyPress::escapeKey);
    const auto idle = button.getDescription();
    CHECK_FALSE (button.keyPressed (escape));
    REQUIRE (button.keyPressed (space));
    CHECK (button.getDescription().contains ("Escape"));
    CHECK (button.keyPressed (escape));
    CHECK (button.keyPressed (space));
    CHECK_FALSE (button.isLit());
    CHECK (button.getDescription() == idle);
    CHECK (button.keyStateChanged (false));
    CHECK (edges == 2);
    CHECK (button.keyPressed (space));
    CHECK (button.isLit());
    CHECK (button.keyStateChanged (false));
    CHECK (edges == 4);
}

TEST_CASE ("Hiding a parent or withdrawing an audition releases it until a fresh press")
{
    Kit kit;
    juce::Component panel;
    kit.add (panel, { 10, 10, 60, 60 });
    staple::IconButton listen ("Key Listen", staple::Icon::headphones);
    panel.addAndMakeVisible (listen);
    listen.setBounds (0, 0, 24, 24);
    int presses = 0, releases = 0;
    plugkit::ui::detector::configureAudition (listen, [&] (bool down) { down ? ++presses : ++releases; });
    Kit::press (listen);
    REQUIRE (listen.isLit());
    panel.setVisible (false);
    CHECK_FALSE (listen.isLit());
    panel.setVisible (true);
    CHECK_FALSE (listen.isDown());
    Kit::release (listen);
    CHECK (presses == 1);
    CHECK (releases == 1);

    for (const bool bypass : { false, true })
    {
        REQUIRE (listen.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
        CHECK_FALSE (plugkit::ui::detector::updateAuditionAvailability (listen, bypass, ! bypass));
        CHECK_FALSE (listen.isLit());
        CHECK (plugkit::ui::detector::updateAuditionAvailability (listen, false, false));
        CHECK_FALSE (listen.isDown());
        CHECK_FALSE (listen.keyStateChanged (false));
    }
    CHECK (presses == 3);
    CHECK (releases == 3);
}

TEST_CASE ("A momentary IconButton is lit only while held, and reports its press and release")
{
    Kit kit;
    staple::IconButton solo ("Solo", staple::Icon::headphones);
    solo.setMomentary (true);
    solo.setLitColour (staple::tokens::colour::curveMain);
    int presses = 0, releases = 0;
    solo.onPress = [&] { ++presses; };
    solo.onRelease = [&] { ++releases; };
    kit.add (solo, { 10, 10, 24, 24 });
    CHECK_FALSE (solo.isLit());

    Kit::press (solo);
    CHECK (solo.isLit());
    CHECK (presses == 1);
    CHECK (releases == 0);
    Kit::release (solo);
    CHECK_FALSE (solo.isLit());
    CHECK (presses == 1);
    CHECK (releases == 1);
    CHECK_FALSE (solo.getToggleState()); // held, never toggled
}

TEST_CASE ("An IconButton attached as a toggle is lit while on, or shows Off for a Bypass-style power button")
{
    Kit kit;
    staple::IconButton phase ("Phase Invert", staple::Icon::phaseInvert);
    phase.setClickingTogglesState (true);
    Attachment::ButtonAttachment phaseAttachment (kit.state(), Processor::invertId, phase);
    staple::IconButton bypass ("Bypass", staple::Icon::power);
    bypass.setOffLook (true);
    bypass.setClickingTogglesState (true);
    Attachment::ButtonAttachment bypassAttachment (kit.state(), Processor::bypassId, bypass);
    kit.add (phase, { 10, 10, 24, 24 });
    kit.add (bypass, { 40, 10, 24, 24 });

    CHECK_FALSE (phase.isLit());
    Kit::click (phase);
    CHECK (kit.value (Processor::invertId) == 1.0f);
    CHECK (phase.isLit());
    CHECK (kit.history.undoSteps() == 1);

    CHECK_FALSE (bypass.isOff());
    kit.processor.parameterState().getParameter (Processor::bypassId)->setValueNotifyingHost (1.0f);
    CHECK (bypass.getToggleState());
    CHECK (bypass.isOff());
    CHECK_FALSE (bypass.isLit());
}

TEST_CASE ("Actions reveal a surface on hover, toggles keep a footprint and disabled buttons ignore pointer state")
{
    Kit kit;
    staple::IconButton bypass ("Bypass", staple::Icon::power);
    bypass.setOffLook (true);
    bypass.setClickingTogglesState (true);
    bypass.setToggleState (true, juce::dontSendNotification);
    kit.add (bypass, { 10, 10, 24, 24 });
    REQUIRE (bypass.isOff());
    staple::IconButton action ("Restart", staple::Icon::restart);
    kit.add (action, { 40, 10, 24, 24 });
    // Sample the surface above the icon and inside its border.
    const auto tint = [] (staple::IconButton& button, bool highlighted, bool down = false) {
        const auto image = harness::paintImage (24, 24, [&] (juce::Graphics& g) { button.paintButton (g, highlighted, down); });
        return static_cast<int> (image.getPixelAt (12, 3).getAlpha());
    };
    CHECK (tint (action, false) == 0);
    CHECK (tint (action, true) > 0);
    const int rest = tint (bypass, false);
    CHECK (rest > 0);
    CHECK (tint (bypass, true) > rest);
    CHECK (tint (bypass, true, true) < tint (bypass, true));
    bypass.setToggleState (false, juce::dontSendNotification);
    CHECK (tint (bypass, false) > rest);
    bypass.setEnabled (false);
    CHECK (tint (bypass, true, true) == tint (bypass, false));
}

namespace
{
// The Shape Edge selector, its items in the parameter's order, each with its icon.
void addShapes (staple::EdgeSelector& selector)
{
    const staple::Icon icons[] = { staple::Icon::bell,     staple::Icon::lowShelf, staple::Icon::lowCut,    staple::Icon::highShelf,
                                   staple::Icon::highCut,  staple::Icon::notch,    staple::Icon::bandPass,  staple::Icon::tiltShelf,
                                   staple::Icon::flatTilt, staple::Icon::allPass };
    const auto& names = Processor::shapeNames();
    for (int i = 0; i < names.size(); ++i)
        selector.addItem (names[i], i + 1, icons[i]);
}
} // namespace

TEST_CASE ("An EdgeSelector attached with ComboBoxAttachment sets its parameter when an item is picked, and steps with up and down")
{
    Kit kit;
    staple::EdgeSelector shape ("Shape", staple::EdgeSelector::Side::left);
    addShapes (shape);
    Attachment::ComboBoxAttachment attachment (kit.state(), Processor::shapeId, shape);
    kit.add (shape, { 0, 10, 104, 34 });
    CHECK (shape.getText() == "Bell");

    shape.setSelectedId (5, juce::sendNotificationSync); // as a pick from its list does
    CHECK (kit.value (Processor::shapeId) == 4.0f);
    CHECK (kit.history.undoSteps() == 1);

    CHECK (shape.keyPressed (juce::KeyPress (juce::KeyPress::downKey)));
    CHECK (kit.value (Processor::shapeId) == 5.0f);
    CHECK (shape.getText() == "Notch");
    CHECK (shape.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    CHECK (shape.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    CHECK (kit.value (Processor::shapeId) == 3.0f);
    CHECK (kit.history.undoSteps() == 4);

    // Its list carries the same icons.
    CHECK (shape.getRootMenu()->getNumItems() == 10);
    juce::PopupMenu::MenuItemIterator items (*shape.getRootMenu());
    REQUIRE (items.next());
    CHECK (items.getItem().image != nullptr);
}

TEST_CASE ("Knob and EdgeSelector keep JUCE's accessibility and the arrow-key steps")
{
    Kit kit;
    staple::Knob gain (staple::tokens::knob::gain);
    Attachment::SliderAttachment gainAttachment (kit.state(), Processor::gainId, gain);
    gain.setTitle ("Band 2 Gain");
    gain.setTextValueSuffix (" dB");
    staple::EdgeSelector placement ("Stereo Placement", staple::EdgeSelector::Side::right);
    const staple::Icon icons[] = { staple::Icon::placementStereo, staple::Icon::placementLeft, staple::Icon::placementRight,
                                   staple::Icon::placementMid, staple::Icon::placementSide };
    for (int i = 0; i < Processor::placementNames().size(); ++i)
        placement.addItem (Processor::placementNames()[i], i + 1, icons[i]);
    Attachment::ComboBoxAttachment placementAttachment (kit.state(), Processor::placementId, placement);
    placement.setTitle ("Band 2 Stereo Placement");
    kit.add (gain, { 10, 10, gain.getIdealSize(), gain.getIdealSize() });
    kit.add (placement, { 200, 10, 104, 34 });
    gain.setValue (3.0, juce::sendNotificationSync);

    auto* knobHandler = gain.getAccessibilityHandler();
    REQUIRE (knobHandler != nullptr);
    CHECK (knobHandler->getTitle() == "Band 2 Gain");
    REQUIRE (knobHandler->getValueInterface() != nullptr);
    CHECK (knobHandler->getValueInterface()->getCurrentValueAsString() == "3.00 dB");
    auto* selectorHandler = placement.getAccessibilityHandler();
    REQUIRE (selectorHandler != nullptr);
    CHECK (selectorHandler->getTitle() == "Band 2 Stereo Placement");
    REQUIRE (selectorHandler->getValueInterface() != nullptr);
    CHECK (selectorHandler->getValueInterface()->getCurrentValueAsString() == "Stereo");

    CHECK (gain.getWantsKeyboardFocus());
    const double before = position (gain);
    CHECK (gain.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    CHECK_THAT (position (gain), WithinAbs (before + 0.01, 1.0e-4));
    CHECK (placement.getWantsKeyboardFocus());
    CHECK (placement.keyPressed (juce::KeyPress (juce::KeyPress::downKey)));
    CHECK (selectorHandler->getValueInterface()->getCurrentValueAsString() == "Left");
}

TEST_CASE ("A Popover closes on an outside click and on Esc, returns focus to its opener, and its contents leave the focus order")
{
    Kit kit;
    juce::TextButton opener ("Analyzer"), elsewhere ("Elsewhere");
    kit.add (opener, { 20, 20, 80, 24 });
    kit.add (elsewhere, { 200, 200, 80, 24 });
    staple::Popover popover;
    juce::TextButton inside ("Pre + Post");
    popover.addAndMakeVisible (inside);
    popover.setCardSize (160, 80);
    inside.setBounds (popover.getCardBounds().reduced (8).withHeight (24));
    int closes = 0;
    popover.onClose = [&] { ++closes; };

    // Tab reaches c: it is showing, and among the focus stops of its focus container.
    const auto inFocusOrder = [&] (juce::Component& c) {
        auto* container = c.findKeyboardFocusContainer();
        const auto all = juce::KeyboardFocusTraverser().getAllComponents (container != nullptr ? container : &kit.window);
        return c.isShowing() && std::find (all.begin(), all.end(), &c) != all.end();
    };
    CHECK_FALSE (inFocusOrder (inside));

    // Opened from the keyboard: focus moves in.
    kit.lookAndFeel.showFocusRing (true);
    opener.grabKeyboardFocus();
    popover.open (opener);
    REQUIRE (popover.isOpen());
    CHECK (popover.getParentComponent() == &kit.window); // inside the editor, not a window of its own
    CHECK (popover.getCardBounds().translated (popover.getX(), popover.getY()).getY() >= opener.getBottom()); // below its opener
    CHECK (inside.hasKeyboardFocus (false));
    CHECK (inFocusOrder (inside));

    // A click inside, or on its opener, leaves it open; a click anywhere else closes it.
    popover.mouseDown (harness::mouseEvent (inside, centreOf (inside), juce::ModifierKeys::leftButtonModifier, centreOf (inside)));
    CHECK (popover.isOpen());
    popover.mouseDown (harness::mouseEvent (elsewhere, centreOf (elsewhere), juce::ModifierKeys::leftButtonModifier, centreOf (elsewhere)));
    CHECK_FALSE (popover.isOpen());
    CHECK (closes == 1);
    CHECK (opener.hasKeyboardFocus (false));
    CHECK_FALSE (inFocusOrder (inside));

    popover.open (opener);
    REQUIRE (inside.hasKeyboardFocus (false));
    CHECK (kit.window.getPeer()->handleKeyPress (juce::KeyPress (juce::KeyPress::escapeKey)));
    CHECK_FALSE (popover.isOpen());
    CHECK (closes == 2);
    CHECK (opener.hasKeyboardFocus (false));
    CHECK_FALSE (inFocusOrder (inside));

    // Opened by a click: focus stays where it was, Esc from there still closes it, and closing leaves
    // focus there.
    kit.lookAndFeel.showFocusRing (false);
    elsewhere.grabKeyboardFocus();
    popover.open (opener);
    CHECK (elsewhere.hasKeyboardFocus (false));
    CHECK (kit.window.getPeer()->handleKeyPress (juce::KeyPress (juce::KeyPress::escapeKey)));
    CHECK_FALSE (popover.isOpen());
    CHECK (elsewhere.hasKeyboardFocus (false));
}

TEST_CASE ("A Popover stays open while an item is picked from a menu opened inside it, and closes on a click in another window")
{
    Kit kit;
    juce::TextButton opener ("Saturation");
    kit.add (opener, { 20, 20, 80, 24 });
    staple::Popover popover;
    juce::ComboBox position;
    position.addItem ("Pre", 1);
    position.addItem ("Post", 2);
    position.setSelectedId (1, juce::dontSendNotification);
    popover.addAndMakeVisible (position);
    popover.setCardSize (160, 80);
    position.setBounds (popover.getCardBounds().reduced (8).withHeight (24));
    popover.open (opener);
    REQUIRE (popover.isOpen());

    // The menu is a window of its own: the press on its item reaches the popover as a global mouse listener.
    position.showPopup();
    juce::Component* menu = nullptr;
    REQUIRE (harness::settleUntil ([&] { return (menu = harness::openMenu()) != nullptr; }));
    CHECK (menu->getTopLevelComponent() != kit.window.getTopLevelComponent());
    juce::Component* post = nullptr;
    for (auto* item : menu->getChildren())
        if (auto* handler = item->getAccessibilityHandler(); handler != nullptr && handler->getTitle() == "Post")
            post = item;
    REQUIRE (post != nullptr);
    popover.mouseDown (harness::mouseEvent (*post, centreOf (*post), juce::ModifierKeys::leftButtonModifier, centreOf (*post)));
    CHECK (popover.isOpen());
    REQUIRE (post->getAccessibilityHandler()->getActions().invoke (juce::AccessibilityActionType::press));
    harness::deliverModalResults();
    CHECK (position.getSelectedId() == 2);
    CHECK (popover.isOpen());

    // A window it doesn't own is outside it.
    juce::Component other;
    other.setBounds (300, 300, 100, 60);
    other.addToDesktop (0);
    other.setVisible (true);
    popover.mouseDown (harness::mouseEvent (other, centreOf (other), juce::ModifierKeys::leftButtonModifier, centreOf (other)));
    CHECK_FALSE (popover.isOpen());
}

TEST_CASE ("A Popover opens on its preferred side where there is room, else on the other, 10 px above its opener or 6 px below")
{
    Kit kit; // 400 x 300
    juce::TextButton opener ("Opener");
    staple::Popover popover;
    popover.setCardSize (160, 120);
    const auto card = [&] { return popover.getCardBounds().translated (popover.getX(), popover.getY()); };

    SECTION ("Above, as preferred")
    {
        kit.add (opener, { 20, 200, 80, 28 });
        popover.open (opener, staple::Popover::Placement::above);
        REQUIRE (popover.isOpen());
        CHECK (opener.getY() - card().getBottom() == 10);
    }
    SECTION ("Below, as preferred")
    {
        kit.add (opener, { 20, 20, 80, 28 });
        popover.open (opener, staple::Popover::Placement::below);
        REQUIRE (popover.isOpen());
        CHECK (card().getY() - opener.getBottom() == 6);
    }
    SECTION ("Above, preferring below where there is no room below")
    {
        kit.add (opener, { 20, 260, 80, 24 });
        popover.open (opener, staple::Popover::Placement::below);
        REQUIRE (popover.isOpen());
        CHECK (opener.getY() - card().getBottom() == 10);
    }
    SECTION ("Below, preferring above where there is no room above")
    {
        kit.add (opener, { 20, 40, 80, 28 });
        popover.open (opener, staple::Popover::Placement::above);
        REQUIRE (popover.isOpen());
        CHECK (card().getY() - opener.getBottom() == 6);
    }
}

TEST_CASE ("A Popover pops in about its card's centre, from 3 px lower, wherever it is placed")
{
    Kit kit; // 400 x 300
    juce::TextButton opener ("Opener");
    kit.add (opener, { 220, 200, 80, 28 });
    staple::Popover popover;
    popover.setCardSize (160, 120);
    popover.open (opener, staple::Popover::Placement::above);
    REQUIRE (popover.isOpen());
    // The card where it ends up, in the window's pixels.
    harness::checkPopInStart (popover, popover.getCardBounds().toFloat() + popover.getPosition().toFloat());
}

TEST_CASE ("A TextChip clicks as a Button, and is as wide as its text, padding and chevron")
{
    Kit kit;
    staple::TextChip range ("12 dB", staple::TextChip::Look::filled);
    staple::TextChip plain ("Copy", staple::TextChip::Look::plain);
    range.setChevron (true);
    kit.add (range, { 10, 10, range.getIdealWidth(), 22 });
    int clicks = 0;
    range.onClick = [&] { ++clicks; };
    Kit::click (range);
    CHECK (clicks == 1);

    const float text = juce::GlyphArrangement::getStringWidth (staple::font (staple::tokens::size::fs3, staple::Weight::medium), "Copy");
    CHECK (plain.getIdealWidth() >= static_cast<int> (text) + 12);
    CHECK (range.getIdealWidth() > plain.getIdealWidth());
    range.setChevron (false);
    const int withoutChevron = range.getIdealWidth();
    range.setChevron (true);
    CHECK (range.getIdealWidth() >= withoutChevron + 8);
}

TEST_CASE ("A Knob's outer ring lane reports presses, drags and hovers to its handler, and doesn't turn the knob")
{
    struct Ring final : staple::Knob::RingHandler
    {
        int downs = 0, drags = 0, ups = 0, hoversOn = 0, hoversOff = 0, paints = 0;
        float inner = 0.0f, outer = 0.0f;
        void paintRing (juce::Graphics&, staple::Knob&, juce::Point<float>, float in, float out) override
        {
            ++paints;
            inner = in;
            outer = out;
        }
        void ringMouseDown (staple::Knob&, const juce::MouseEvent&) override { ++downs; }
        void ringMouseDrag (staple::Knob&, const juce::MouseEvent&) override { ++drags; }
        void ringMouseUp (staple::Knob&, const juce::MouseEvent&) override { ++ups; }
        void ringHover (staple::Knob&, bool over) override { ++(over ? hoversOn : hoversOff); }
    } ring;

    Kit kit;
    staple::Knob gain (staple::tokens::knob::gain);
    Attachment::SliderAttachment attachment (kit.state(), Processor::gainId, gain);
    gain.setRing (&ring); // the Gain knob's 12 px lane at r + 10
    kit.add (gain, { 10, 10, gain.getIdealSize(), gain.getIdealSize() });
    const auto centre = gain.getFaceCentre();
    const auto onRing = centre.translated (0.0f, -(33.0f + 10.0f));
    const auto beyond = centre.translated (0.0f, -(33.0f + 17.0f));
    CHECK (gain.getIdealSize() >= 66 + 2 * 16);
    CHECK (gain.isOnRing (onRing));
    CHECK_FALSE (gain.isOnRing (centre));
    CHECK_FALSE (gain.isOnRing (beyond));
    CHECK (gain.hitTest (juce::roundToInt (onRing.x), juce::roundToInt (onRing.y)));
    CHECK_FALSE (gain.hitTest (juce::roundToInt (beyond.x), juce::roundToInt (beyond.y)));

    gain.mouseMove (harness::mouseEvent (gain, onRing, {}, onRing));
    CHECK (ring.hoversOn == 1);
    gain.mouseMove (harness::mouseEvent (gain, centre, {}, centre));
    CHECK (ring.hoversOff == 1);

    Kit::drag (gain, onRing, -50.0f);
    CHECK (ring.downs == 1);
    CHECK (ring.drags == 2);
    CHECK (ring.ups == 1);
    Kit::doubleClick (gain, onRing);
    CHECK (ring.downs == 3);
    CHECK_THAT (position (gain), WithinAbs (0.5, 1.0e-6));
    CHECK (kit.history.undoSteps() == 0);

    harness::paintImage (gain.getWidth(), gain.getHeight(), [&] (juce::Graphics& g) { gain.paintEntireComponent (g, false); });
    CHECK (ring.paints == 1);
    CHECK_THAT (ring.inner, WithinAbs (33.0 + 4.0, 1.0e-4));
    CHECK_THAT (ring.outer, WithinAbs (33.0 + 16.0, 1.0e-4));
}

namespace
{
// An Edge selector in a Kit window that counts the repaints asked of it. The pointer's events go to it
// as JUCE delivers them: over its child Label, to the Label's mouse listeners, the selector among them.
// (A window that isn't in front, as a test's isn't, takes no pointer from its peer, nor paints before
// its next frame.)
struct HoverKit
{
    Kit kit;
    staple::EdgeSelector shape { "Shape", staple::EdgeSelector::Side::left };
    // Stands in for the window's own drawing, which is all children's, and counts repaints asked of it.
    harness::RepaintCounter* repaints = nullptr;

    HoverKit()
    {
        addShapes (shape);
        shape.setSelectedId (1);
        shape.setEdgeColour (staple::tokens::colour::curveMain);
        shape.setIconColour (staple::tokens::colour::curveMain);
        kit.add (shape, { 20, 20, 104, 34 });
        repaints = &harness::countRepaintsOf (kit.window); // owned by the window
    }

    ~HoverKit()
    {
        kit.window.setCachedComponentImage (nullptr);
        juce::PopupMenu::dismissAllActiveMenus();
    }

    juce::Label& label() { return *harness::findChild<juce::Label> (shape); }

    // An event at the Label's centre, from the Label, as its listeners get it.
    juce::MouseEvent overLabel (juce::ModifierKeys mods = {})
    {
        const auto at = label().getLocalBounds().toFloat().getCentre();
        return harness::mouseEvent (label(), at, mods);
    }

    // The face's mean brightness, as it paints now.
    float brightness()
    {
        const auto image = shape.createComponentSnapshot (shape.getLocalBounds(), true, 1.0f);
        const juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readOnly);
        double sum = 0.0;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
            {
                const auto c = pixels.getPixelColour (x, y);
                sum += (c.getFloatRed() + c.getFloatGreen() + c.getFloatBlue()) * c.getFloatAlpha();
            }
        return static_cast<float> (sum / (image.getWidth() * image.getHeight()));
    }
};
} // namespace

TEST_CASE ("An Edge selector paints brighter while hovered, and brighter again while pressed")
{
    HoverKit h;
    const float rest = h.brightness();
    const auto at = centreOf (h.shape);
    h.shape.mouseEnter (harness::mouseEvent (h.shape, at));
    const float hovered = h.brightness();
    CHECK (hovered > rest * 1.02f);

    Kit::press (h.shape);
    const float pressed = h.brightness();
    CHECK (pressed > hovered * 1.02f);
    Kit::release (h.shape);
    CHECK_THAT (h.brightness(), WithinAbs (hovered, 1.0e-6));
    h.shape.mouseExit (harness::mouseEvent (h.shape, at));
    CHECK_THAT (h.brightness(), WithinAbs (rest, 1.0e-6));
}

TEST_CASE ("An Edge selector lights the moment the pointer enters over its Label, and unlights the moment it leaves")
{
    HoverKit h;
    const float rest = h.brightness();

    const int before = h.repaints->count;
    h.shape.mouseEnter (h.overLabel());
    CHECK (h.repaints->count > before);
    CHECK (h.brightness() > rest * 1.02f);

    const int lit = h.repaints->count;
    h.shape.mouseExit (h.overLabel());
    CHECK (h.repaints->count > lit);
    CHECK_THAT (h.brightness(), WithinAbs (rest, 1.0e-6));
}

TEST_CASE ("A disabled Edge selector paints the same hovered, pressed or not")
{
    HoverKit h;
    h.shape.setEnabled (false);
    const float rest = h.brightness();
    h.shape.mouseEnter (h.overLabel());
    CHECK_THAT (h.brightness(), WithinAbs (rest, 1.0e-6));
    h.shape.mouseDown (h.overLabel (juce::ModifierKeys::leftButtonModifier));
    CHECK_THAT (h.brightness(), WithinAbs (rest, 1.0e-6));
}

TEST_CASE ("A hero Knob paints its arc and glow wider than the Gain knob's, in proportion to its diameter")
{
    // How much arc colour the knob's row through its centre carries across the arc at 9 o'clock, in px of full colour:
    // the arc's width plus 30 % of its glow either side.
    const auto [diameter, expected] = GENERATE (table<float, float> ({
        { staple::tokens::knob::gain, 3.0f + 2.0f * 0.3f * 1.5f },
        { staple::tokens::knob::hero, 5.454545f + 2.0f * 0.3f * 2.727273f }, // 120 / 66 of the Gain knob's widths
    }));
    CAPTURE (diameter);
    Kit kit;
    kit.window.setSize (300, 300);
    staple::Knob knob (diameter);
    knob.setArcColour (staple::tokens::colour::curveMain);
    knob.setRange (0.0, 1.0);
    knob.setValue (1.0);
    kit.add (knob, { 0, 0, knob.getIdealSize(), knob.getIdealSize() });
    const auto image = knob.createComponentSnapshot (knob.getLocalBounds(), true, 1.0f);

    const auto centre = centreOf (knob).roundToInt();
    const float arcRadius = diameter / 2.0f - std::max (4.5f, std::round (diameter * 0.1f));
    // From well inside the arc, past its centre line, to short of the rim.
    const float inner = arcRadius - expected, outer = std::floor (arcRadius + 0.6f * (diameter / 2.0f - 1.0f - arcRadius));
    const auto red = [&] (float fromCentre) {
        return static_cast<float> (image.getPixelAt (centre.x - juce::roundToInt (fromCentre), centre.y).getRed());
    };
    const float face = red (inner - 2.0f);
    const float full = static_cast<float> (staple::tokens::colour::curveMain.getRed());
    float coverage = 0.0f;
    for (int x = juce::roundToInt (inner); x <= juce::roundToInt (outer); ++x)
        coverage += (red (static_cast<float> (x)) - face) / (full - face);
    CHECK_THAT (coverage, WithinAbs (expected, 0.35));
}

TEST_CASE ("Tab skips a disabled Knob")
{
    Kit kit;
    staple::Knob knob (staple::tokens::knob::q);
    kit.add (knob, { 10, 10, knob.getIdealSize(), knob.getIdealSize() });
    const auto focusStops = [&] { return juce::KeyboardFocusTraverser().getAllComponents (&kit.window); };
    CHECK (focusStops().size() == 1);
    knob.setEnabled (false);
    CHECK (focusStops().empty());
}

// Not run by ctest: draws every kit control in its states as gallery (harness::writeSnapshot), for
// checking by hand against the prototype (docs/staple-handoff/prototype/Main.dc.html).
TEST_CASE ("The Staple controls kit's gallery", "[.screens]")
{
    Kit kit;
    auto& w = kit.window;
    w.setSize (760, 520);
    w.setOpaque (true);
    struct Background final : juce::Component
    {
        void paint (juce::Graphics& g) override { g.fillAll (staple::tokens::colour::bg0); }
    } background;
    kit.add (background, w.getLocalBounds());

    struct Lane final : staple::Knob::RingHandler
    {
        void paintRing (juce::Graphics& g, staple::Knob&, juce::Point<float> c, float inner, float outer) override
        {
            juce::Path lane;
            const float r = (inner + outer) / 2.0f;
            lane.addCentredArc (c.x, c.y, r, r, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
            g.setColour (staple::tokens::colour::knobRingLane);
            g.strokePath (lane, juce::PathStrokeType (outer - inner));
        }
    } lane;

    namespace t = staple::tokens;
    std::vector<std::unique_ptr<juce::Component>> owned;
    const auto keep = [&] (auto* c) {
        owned.emplace_back (c);
        return c;
    };

    // Knobs: Frequency, Gain (bipolar, with its ring lane), Q, a 30 px dynamics knob, Output Gain from
    // 0 dB on its skewed range, and a disabled one.
    auto* frequency = keep (new staple::Knob (t::knob::frequency, "Frequency"));
    auto* gain = keep (new staple::Knob (t::knob::gain, "Gain"));
    auto* q = keep (new staple::Knob (t::knob::q, "Q"));
    auto* small = keep (new staple::Knob (t::knob::small, "Attack"));
    auto* output = keep (new staple::Knob (64.0f, "Output Gain"));
    auto* disabled = keep (new staple::Knob (t::knob::q, "Q"));
    Attachment::SliderAttachment a1 (kit.state(), Processor::frequencyId, *frequency), a2 (kit.state(), Processor::gainId, *gain);
    for (auto* k : { frequency, gain, q, small, disabled })
        k->setArcColour (t::colour::curveMain);
    output->setArcColour (t::colour::curveMain);
    output->setArcOrigin (0.0);
    gain->setBipolar (true);
    gain->setRing (&lane);
    gain->setTitle ("Band 4 Gain");
    gain->setTextValueSuffix (" dB");
    frequency->setTitle ("Band 4 Frequency");
    frequency->setTextValueSuffix (" Hz");
    frequency->setValue (2400.0, juce::sendNotificationSync);
    gain->setValue (-11.42, juce::sendNotificationSync);
    q->setRange (0.025, 40.0);
    q->setSkewFactorFromMidPoint (1.0);
    q->setValue (2.0, juce::sendNotificationSync);
    small->setRange (0.0, 100.0);
    small->setValue (30.0);
    output->setRange (-80.0, 36.0);
    output->setSkewFactorFromMidPoint (0.0);
    output->setValue (3.0, juce::sendNotificationSync);
    disabled->setEnabled (false);
    int x = 20;
    for (auto* k : { frequency, gain, q, small, output, disabled })
    {
        const int s = k->getIdealSize();
        kit.add (*k, { x, 150 - s / 2, s, s });
        x += s + 16;
    }
    gain->mouseEnter (harness::mouseEvent (*gain, centreOf (*gain), {}, centreOf (*gain)));
    gain->getKnobTooltip()->startEditing();

    // Icon buttons: normal, hover, pressed, lit, Off, Off hovered, disabled, focused.
    x = 20;
    std::vector<staple::IconButton*> icons;
    for (int i = 0; i < 8; ++i)
    {
        auto* b = keep (new staple::IconButton ("icon", i == 4 || i == 5 ? staple::Icon::power : staple::Icon::headphones));
        b->setLitColour (t::colour::curveMain);
        kit.add (*b, { x, 230, 24, 24 });
        icons.push_back (b);
        x += 40;
    }
    icons[1]->setState (juce::Button::buttonOver);
    icons[2]->setState (juce::Button::buttonDown);
    icons[3]->setToggleState (true, juce::dontSendNotification);
    for (int i : { 4, 5 })
    {
        icons[static_cast<size_t> (i)]->setOffLook (true);
        icons[static_cast<size_t> (i)]->setToggleState (true, juce::dontSendNotification);
    }
    icons[5]->setState (juce::Button::buttonOver);
    icons[6]->setEnabled (false);

    // Text chips: filled with a chevron (normal, hover, pressed), plain (normal, hover), disabled.
    x = 20;
    std::vector<staple::TextChip*> chips;
    for (int i = 0; i < 6; ++i)
    {
        const bool filled = i < 3 || i == 5;
        auto* c = keep (new staple::TextChip (filled ? "12 dB" : "A/B", filled ? staple::TextChip::Look::filled : staple::TextChip::Look::plain));
        c->setChevron (filled);
        kit.add (*c, { x, 290, c->getIdealWidth(), 22 });
        chips.push_back (c);
        x += c->getIdealWidth() + 16;
    }
    chips[1]->setState (juce::Button::buttonOver);
    chips[2]->setState (juce::Button::buttonDown);
    chips[4]->setState (juce::Button::buttonOver);
    chips[5]->setEnabled (false);

    // Edge selectors: Shape on a panel's left side, Stereo Placement on its right, and a disabled one.
    struct Panel final : juce::Component
    {
        void paint (juce::Graphics& g) override
        {
            g.setColour (staple::tokens::colour::raised);
            g.fillRoundedRectangle (getLocalBounds().toFloat(), staple::tokens::size::r3);
        }
    } panel;
    kit.add (panel, { 20, 340, 480, 60 });
    staple::EdgeSelector shape ("Shape", staple::EdgeSelector::Side::left);
    addShapes (shape);
    shape.setSelectedId (1);
    shape.setEdgeColour (t::colour::curveMain);
    shape.setIconColour (t::colour::curveMain);
    staple::EdgeSelector placement ("Stereo Placement", staple::EdgeSelector::Side::right);
    placement.addItem ("Stereo", 1, staple::Icon::placementStereo, t::colour::placeStereo);
    placement.setSelectedId (1);
    placement.setEdgeColour (t::colour::curveMain);
    staple::EdgeSelector off ("Shape", staple::EdgeSelector::Side::left);
    addShapes (off);
    off.setSelectedId (3);
    off.setEdgeColour (t::colour::curveMain);
    off.setIconColour (t::colour::curveMain);
    off.setEnabled (false);
    panel.addAndMakeVisible (shape);
    panel.addAndMakeVisible (placement);
    shape.setBounds (0, 13, 104, 34);
    placement.setBounds (480 - 104, 13, 104, 34);
    kit.add (off, { 560, 353, 104, 34 });

    // A popover, opened under a chip.
    staple::TextChip opener ("Analyzer", staple::TextChip::Look::filled);
    opener.setChevron (true);
    kit.add (opener, { 540, 230, opener.getIdealWidth(), 22 });
    staple::Popover popover;
    staple::TextChip item1 ("Pre + Post", staple::TextChip::Look::plain), item2 ("Post", staple::TextChip::Look::plain);
    popover.setCardSize (150, 74);
    popover.addAndMakeVisible (item1);
    popover.addAndMakeVisible (item2);
    item1.setBounds (popover.getCardBounds().reduced (6).withHeight (30));
    item2.setBounds (item1.getBounds().translated (0, 32));
    item1.setState (juce::Button::buttonOver);
    popover.open (opener);
    harness::settleAnimations(); // its pop-in, played to the end
    // A Readout shown after the settle: its watchdog would hide it meanwhile, since the machine's real pointer isn't on
    // its knob. The typed-into one stays.
    frequency->mouseEnter (harness::mouseEvent (*frequency, centreOf (*frequency), {}, centreOf (*frequency)));

    // The focus ring, as LookAndFeel's FocusOutline draws it after Tab (a window of its own, so drawn
    // here in its place).
    struct FocusRing final : juce::Component
    {
        void paint (juce::Graphics& g) override
        {
            namespace size = staple::tokens::size;
            g.setColour (staple::tokens::colour::focus);
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (size::focusWidth / 2.0f),
                                    size::r2 + size::focusOffset + size::focusWidth / 2.0f, size::focusWidth);
        }
    } focusRing;
    focusRing.setInterceptsMouseClicks (false, false);
    kit.add (focusRing, icons[7]->getBounds().expanded (4));
    juce::Desktop::getInstance().getAnimator().cancelAllAnimations (true);

    CHECK (popover.isOpen());
    CHECK (popover.isVisible());
    CHECK (popover.getAlpha() == 1.0f);
    harness::writeSnapshot (w, "gallery");
}

// Not run by ctest: draws the kit's knob sizes side by side, small to hero, at one value, as knob-sizes
// (harness::writeSnapshot), for checking by hand that every size reads as the same recipe.
TEST_CASE ("The Staple controls kit's knob sizes", "[.screens]")
{
    Kit kit;
    auto& w = kit.window;
    w.setSize (500, 200);
    w.setOpaque (true);
    struct Background final : juce::Component
    {
        void paint (juce::Graphics& g) override { g.fillAll (staple::tokens::colour::bg0); }
    } background;
    kit.add (background, w.getLocalBounds());

    namespace t = staple::tokens;
    std::vector<std::unique_ptr<staple::Knob>> knobs;
    int x = 16;
    for (const float d : { t::knob::small, t::knob::q, t::knob::gain, t::knob::hero })
    {
        auto& k = *knobs.emplace_back (std::make_unique<staple::Knob> (d));
        k.setArcColour (t::colour::curveMain);
        k.setRange (0.0, 1.0);
        k.setValue (0.7);
        const int s = k.getIdealSize();
        kit.add (k, { x, w.getHeight() / 2 - s / 2, s, s });
        x += s + 8;
    }
    harness::writeSnapshot (w, "knob-sizes");
}

TEST_CASE ("A Knob's tooltip and a Popover open inside the editor's scaled content, so they scale with it")
{
    Kit kit;
    juce::Component content; // as the editor's, drawn at the UI Scale through one transform
    kit.add (content, { 0, 0, 300, 200 });
    content.setTransform (juce::AffineTransform::scale (1.5f));
    staple::Knob knob (staple::tokens::knob::frequency);
    content.addAndMakeVisible (knob);
    knob.setBounds (100, 100, knob.getIdealSize(), knob.getIdealSize());
    knob.mouseEnter (harness::mouseEvent (knob, centreOf (knob), {}, centreOf (knob)));
    REQUIRE (knob.isTooltipShown());
    CHECK (knob.getKnobTooltip()->getParentComponent() == &content);

    juce::TextButton opener ("Analyzer");
    content.addAndMakeVisible (opener);
    opener.setBounds (10, 10, 80, 24);
    staple::Popover popover;
    popover.setCardSize (100, 40);
    popover.open (opener);
    CHECK (popover.getParentComponent() == &content);
}

namespace
{
// The editor's Tooltip window over scaled content (as the editor's, drawn at the UI Scale through one
// transform), holding the Tooltip tests' controls (TipControls). The pointer's events go to the window as
// JUCE sends every one to it, a global mouse listener. A tip is shown for a control as JUCE shows it on
// a rest: after asking the control for it.
struct TooltipKit
{
    Kit kit;
    juce::Component content;
    plugkit::test::TipControls controls;
    juce::TextButton &gain = controls.gain, &mix = controls.mix;
    juce::Component& bare = controls.bare;
    staple::TooltipWindow tips { &content };

    explicit TooltipKit (float scale = 1.0f)
    {
        kit.add (content, plugkit::test::TipControls::contentArea());
        content.setTransform (juce::AffineTransform::scale (scale));
        controls.placeIn (content);
    }

    // (JUCE's getTipFor answers nothing to a process in the background, as a test's is.)
    void show (juce::TextButton& control)
    {
        tips.getTipFor (control);
        tips.displayTip (control.getScreenBounds().getCentre(), control.getTooltip());
        REQUIRE (tips.isVisible());
    }

    // The pointer moved onto c, or pressed there, as the window hears of it.
    void moveOnto (juce::Component& c) { listener().mouseMove (harness::mouseEvent (c, centreOf (c))); }
    void pressOn (juce::Component& c)
    {
        listener().mouseDown (harness::mouseEvent (c, centreOf (c), juce::ModifierKeys::leftButtonModifier));
    }
    void turnWheelOn (juce::Component& c) { listener().mouseWheelMove (harness::mouseEvent (c, centreOf (c)), harness::wheelTurn()); }
    juce::MouseListener& listener() { return tips; }
};
} // namespace

TEST_CASE ("A Tooltip starts fading out the moment the pointer leaves its control, and is gone about 100 ms later")
{
    const float scale = GENERATE (1.0f, 1.5f);
    TooltipKit t (scale);
    t.show (t.gain);
    const auto shownAt = t.tips.getBounds();
    const auto& fading = t.tips.fadingOut();
    CHECK_FALSE (fading.isVisible());

    t.moveOnto (t.gain); // moving within its control keeps it
    CHECK (t.tips.isVisible());
    CHECK_FALSE (fading.isVisible());

    const auto left = juce::Time::getMillisecondCounterHiRes();
    t.moveOnto (t.bare);
    CHECK_FALSE (t.tips.isVisible()); // at once, not on JUCE's next tick
    REQUIRE (fading.isVisible());
    CHECK (fading.getParentComponent() == &t.content);
    CHECK (fading.getBounds() == shownAt);
    CHECK (fading.getAlpha() == 1.0f);
    CHECK (t.content.getComponentAt (shownAt.getCentre()) != &fading); // the pointer passes through it

    REQUIRE (harness::settleUntil ([&] { return ! fading.isVisible(); }));
    CHECK (juce::Time::getMillisecondCounterHiRes() - left >= staple::TooltipWindow::fadeOutMs);
    CHECK (fading.getAlpha() == 0.0f);
}

TEST_CASE ("A Tooltip fades out the moment the pointer leaves the window from its control")
{
    TooltipKit t;
    t.show (t.mix);
    t.listener().mouseExit (harness::mouseEvent (t.gain, centreOf (t.gain))); // another control's exit
    CHECK (t.tips.isVisible());
    t.listener().mouseExit (harness::mouseEvent (t.mix, centreOf (t.mix)));
    CHECK_FALSE (t.tips.isVisible());
    CHECK (t.tips.fadingOut().isVisible());
}

TEST_CASE ("A Tooltip fading out finishes fading while the next control's tip shows")
{
    TooltipKit t;
    t.show (t.gain);
    const auto& fading = t.tips.fadingOut();
    t.moveOnto (t.mix);
    REQUIRE (fading.isVisible());
    t.show (t.mix);
    CHECK (fading.isVisible());
    CHECK (t.tips.getAlpha() == 1.0f);
    CHECK (harness::settleUntil ([&] { return ! fading.isVisible(); }));
}

TEST_CASE ("A click hides a Tooltip at once, and ends one fading out")
{
    TooltipKit t;
    t.show (t.gain);
    t.pressOn (t.gain);
    CHECK_FALSE (t.tips.isVisible());

    t.show (t.gain);
    t.moveOnto (t.bare);
    REQUIRE (t.tips.fadingOut().isVisible());
    t.pressOn (t.bare);
    CHECK_FALSE (t.tips.fadingOut().isVisible());
}

TEST_CASE ("A wheel turn hides a Tooltip at once, and ends one fading out")
{
    TooltipKit t;
    t.show (t.gain);
    t.turnWheelOn (t.gain);
    CHECK_FALSE (t.tips.isVisible());

    t.show (t.gain);
    t.moveOnto (t.bare);
    REQUIRE (t.tips.fadingOut().isVisible());
    t.turnWheelOn (t.bare);
    CHECK_FALSE (t.tips.fadingOut().isVisible());
}

TEST_CASE ("A Tooltip stays inside the area it is given: above a control with no room below, clamped at the side, sideways too")
{
    TooltipKit t;
    t.mix.setBounds (100, 100, 60, 24);
    t.show (t.mix);
    CHECK (t.tips.getBounds().getY() == 130);
    const auto noAreaX = t.tips.getBounds().getX();
    t.tips.hideTip();

    t.tips.placeWithin = [] { return juce::Rectangle<int> (0, 0, 300, 140); };
    t.show (t.mix);
    CHECK (t.tips.getBounds().getBottom() == 94);
    CHECK (juce::Rectangle<int> (0, 0, 300, 140).contains (t.tips.getBounds()));
    t.tips.hideTip();

    t.tips.placeWithin = [] { return juce::Rectangle<int> (120, 0, 180, 200); };
    CHECK (noAreaX < 120);
    t.show (t.mix);
    CHECK (t.tips.getBounds().getX() == 120);
    CHECK (t.tips.getBounds().getY() == 130);
    t.tips.hideTip();

    t.mix.setBounds (200, 10, 60, 180);
    const auto tipHeight = t.tips.getBounds().getHeight();
    REQUIRE (180 >= 4 * tipHeight);
    t.tips.placeWithin = nullptr;
    t.show (t.mix);
    CHECK (t.tips.getBounds().getRight() == 194);
    CHECK_THAT (t.tips.getBounds().getCentre().getY(), WithinAbs (100.0f, 1.0f));
    t.tips.hideTip();

    t.tips.placeWithin = [] { return juce::Rectangle<int> (0, 0, 150, 200); };
    t.show (t.mix);
    CHECK (t.tips.getBounds().getRight() == 150);
    CHECK_THAT (t.tips.getBounds().getCentre().getY(), WithinAbs (100.0f, 1.0f));
}

TEST_CASE ("Audition helpers sync lights only a shown available held button")
{
    Kit kit;
    staple::IconButton listen ("Key Listen", staple::Icon::headphones);
    kit.add (listen, { 10, 10, 24, 24 });
    int presses = 0, releases = 0;
    plugkit::ui::detector::configureAudition (listen, [&] (bool down) { down ? ++presses : ++releases; }, "Hold to hear the key.");

    CHECK (plugkit::ui::detector::syncAudition (listen, false, false, true));
    CHECK (listen.isLit());
    CHECK (presses == 0);
    CHECK (releases == 0);

    CHECK_FALSE (plugkit::ui::detector::syncAudition (listen, false, false, false));
    CHECK_FALSE (listen.getToggleState());
    CHECK (presses == 0);
    CHECK (releases == 0);

    CHECK_FALSE (plugkit::ui::detector::syncAudition (listen, true, false, true));
    CHECK_FALSE (listen.isEnabled());
    CHECK_FALSE (listen.getToggleState());

    CHECK_FALSE (plugkit::ui::detector::syncAudition (listen, false, true, true));
    CHECK_FALSE (listen.isEnabled());
    CHECK_FALSE (listen.getToggleState());

    // A button not in any window never shows, so a sync cannot light it whatever the caller holds.
    staple::IconButton hidden ("Key Listen", staple::Icon::headphones);
    int hiddenPresses = 0, hiddenReleases = 0;
    plugkit::ui::detector::configureAudition (hidden, [&] (bool down) { down ? ++hiddenPresses : ++hiddenReleases; }, "Hold to hear the key.");
    CHECK_FALSE (plugkit::ui::detector::syncAudition (hidden, false, false, true));
    CHECK_FALSE (hidden.getToggleState());
    CHECK (hiddenPresses == 0);
    CHECK (hiddenReleases == 0);

    CHECK (plugkit::ui::detector::syncAudition (listen, false, false, true));
    CHECK (listen.isLit());
    listen.setVisible (false);
    CHECK_FALSE (plugkit::ui::detector::syncAudition (listen, false, false, true));
    CHECK_FALSE (listen.getToggleState());
}

TEST_CASE ("Audition helpers sync ends a held press when the processor stops listening")
{
    Kit kit;
    staple::IconButton listen ("Key Listen", staple::Icon::headphones);
    kit.add (listen, { 10, 10, 24, 24 });
    int presses = 0, releases = 0;
    plugkit::ui::detector::configureAudition (listen, [&] (bool down) { down ? ++presses : ++releases; }, "Hold to hear the key.");

    Kit::press (listen);
    CHECK (listen.isLit());
    CHECK (presses == 1);
    CHECK (releases == 0);

    CHECK_FALSE (plugkit::ui::detector::syncAudition (listen, false, false, false));
    CHECK_FALSE (listen.isDown());
    CHECK_FALSE (listen.getToggleState());
    CHECK (releases == 1);

    Kit::release (listen);
    CHECK (presses == 1);
    CHECK (releases == 1);

    // An audition with no hold behind it is a plain toggle highlight: no press or release.
    plugkit::ui::detector::showAudition (listen, true);
    CHECK (listen.isLit());
    CHECK (presses == 1);
    CHECK (releases == 1);
}

TEST_CASE ("Audition helpers name the reason a listen is unavailable")
{
    Kit kit;
    staple::IconButton listen ("Key Listen", staple::Icon::headphones);
    kit.add (listen, { 10, 10, 24, 24 });
    int presses = 0, releases = 0;
    plugkit::ui::detector::configureAudition (listen, [&] (bool down) { down ? ++presses : ++releases; }, "Hold to hear the key.");
    using plugkit::ui::detector::updateAuditionAvailability;

    CHECK_FALSE (updateAuditionAvailability (listen, false, true));
    CHECK (staple::helpTextOf (listen) == "Enable the sidechain in your DAW or select Internal to listen.");
    CHECK (staple::helpAt (&listen).title == "Key Listen");

    CHECK_FALSE (updateAuditionAvailability (listen, true, false));
    CHECK (staple::helpTextOf (listen) == "Turn off Global Bypass to listen.");
    CHECK (staple::helpAt (&listen).title == "Key Listen");

    CHECK_FALSE (updateAuditionAvailability (listen, true, true));
    CHECK (staple::helpTextOf (listen) == "Enable the sidechain in your DAW or select Internal to listen.");
    CHECK (staple::helpAt (&listen).title == "Key Listen");

    CHECK (updateAuditionAvailability (listen, false, false));
    CHECK (staple::helpTextOf (listen) == "Hold to hear the key.");
    CHECK (staple::helpAt (&listen).title == "Key Listen");

    staple::IconButton power ("Gate Power", staple::Icon::power);
    plugkit::ui::detector::configureSwitch (power, true);
    kit.add (power, { 40, 10, 24, 24 });
    CHECK (power.getTitle() == "Gate Power");
    CHECK (power.getClickingTogglesState());
    CHECK (power.getWantsKeyboardFocus());
    Kit::click (power);
    CHECK (power.getToggleState());
    Kit::click (power);
    CHECK_FALSE (power.getToggleState());

    staple::IconButton gate ("Drive Power", staple::Icon::power);
    plugkit::ui::detector::configureSwitch (gate, false);
    kit.add (gate, { 70, 10, 24, 24 });
    Kit::click (gate);
    CHECK_FALSE (gate.getToggleState());
}
