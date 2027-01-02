// Copied from eq1's tests/plugin/FooterTest.cpp (eq1 at dbb1127): its Output readout and output popover cases, against
// plugkit's test processor and its editor (TestProcessor.h), the readout and a popover on the frame put in its footer
// as a plugin's footer holds them; listed in eq1#231. The footer readout cases at the end, against a Saturation
// readout as comp1's footer holds one, are new in plugkit.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/FooterPopoverFrame.h"
#include "plugkit/ui/KeyboardControl.h"
#include "plugkit/ui/OutputReadout.h"
#include "plugkit/ui/staple/LookAndFeel.h"

#include "plugkit/ui/staple/Help.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <limits>

namespace
{

const juce::String minus = juce::String::charToString (0x2212);
const juce::KeyPress escape (juce::KeyPress::escapeKey);

// An output popover on the frame, standing in for a plugin's: eq1's card width, and one toggle, eq1's Output Meter's,
// which shows what the processor holds (meterShown, standing in for eq1's isOutputMeterShown) each time the frame has
// it follow the processor.
struct TestPopover final : plugkit::ui::FooterPopoverFrame
{
    TestPopover()
    {
        setCardSize (176, 120);
        addAndMakeVisible (meter);
        meter.setBounds (getCardBounds().reduced (12).removeFromBottom (30).removeFromLeft (48));
        followProcessor();
    }

    void followProcessor() override { meter.setToggleState (meterShown, juce::dontSendNotification); }

    bool meterShown = true;
    plugkit::ui::OutputToggle meter { "Output Meter", staple::Icon::meter };
};

// The test editor with an Output readout and the popover in its footer, left of its UI Scale menu, wired as eq1's
// FooterBar wires them: a click on the readout opens or closes the popover, the readout fill2 while it is open, and
// the popover back in the footer, hidden, once closed.
struct Footer : harness::OpenEditor<plugkit::test::TestProcessor>
{
    juce::Component& footer = *harness::findChild<juce::Component> (*editor, [] (juce::Component& c) { return c.getTitle() == "Footer"; });
    plugkit::ui::OutputReadout output;
    TestPopover popover;

    Footer()
    {
        popover.attachTo (output, footer);
        footer.addAndMakeVisible (output);
        output.setBounds (footer.getLocalBounds().withTrimmedRight (44 + 18).removeFromRight (70).withSizeKeepingCentre (70, 28));
    }

    ~Footer()
    {
        popover.onClose = nullptr;
        popover.close();
    }

    void openPopover()
    {
        output.onClick();
        REQUIRE (popover.isOpen());
    }
};

// A readout as it paints now, hovered or pressed or neither.
juce::Image paintOf (plugkit::ui::FooterReadout& readout, bool highlighted = false, bool down = false)
{
    return harness::paintImage (readout.getWidth(), readout.getHeight(), [&] (juce::Graphics& g) { readout.paintButton (g, highlighted, down); });
}

// What is behind its text: a pixel 3 px in from its left edge, left of the text's padding.
juce::Colour behindText (const juce::Image& image) { return image.getPixelAt (3, image.getHeight() / 2); }

// The columns its text inks, from the first to the last.
juce::Range<int> inkedColumns (const juce::Image& image)
{
    juce::Range<int> inked;
    for (int x = 0; x < image.getWidth(); ++x)
        for (int y = 0; y < image.getHeight(); ++y)
            if (image.getPixelAt (x, y).getAlpha() > 0x40)
            {
                inked = inked.isEmpty() ? juce::Range<int> (x, x + 1) : inked.getUnionWith (juce::Range<int> (x, x + 1));
                break;
            }
    return inked;
}

// Its text's strongest ink: the highest alpha it paints.
int inkAlpha (const juce::Image& image)
{
    int strongest = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            strongest = std::max (strongest, static_cast<int> (image.getPixelAt (x, y).getAlpha()));
    return strongest;
}

} // namespace

TEST_CASE ("The Output readout's text is a signed level to one decimal, or -inf dB at Output Gain's silent bottom")
{
    using plugkit::ui::outputReadoutText;
    CHECK (outputReadoutText (0.0) == "+0.0 dB");
    CHECK (outputReadoutText (2.25) == "+2.3 dB");
    CHECK (outputReadoutText (-1.84) == minus + "1.8 dB");
    CHECK (outputReadoutText (-6.0) == minus + "6.0 dB");
    // A range with no silent bottom (comp1's -36 dB) reads its bottom as a level.
    CHECK (outputReadoutText (-36.0) == minus + "36.0 dB");
    CHECK (outputReadoutText (-std::numeric_limits<double>::infinity()) == minus + "inf dB");
    CHECK (outputReadoutText (std::numeric_limits<double>::quiet_NaN()) == minus + "inf dB");
    // At and below the silent bottom eq1's -80 dB is.
    CHECK (outputReadoutText (-80.0, -80.0) == minus + "inf dB");
    CHECK (outputReadoutText (-90.0, -80.0) == minus + "inf dB");
    CHECK (outputReadoutText (-79.9, -80.0) == minus + "79.9 dB");
}

TEST_CASE ("The Output readout reads as its value, draws text4 while not applied, and uses a subtle accent while its popover is open")
{
    Footer host;
    auto& readout = host.output;
    REQUIRE (readout.getWidth() == 70);
    CHECK (readout.getTitle() == "Output");
    CHECK (readout.getButtonText() == "+0.0 dB");
    CHECK (readout.getTooltip().isEmpty());
    CHECK (staple::helpAt (&readout).title == "Output");
    auto* handler = readout.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    REQUIRE (handler->getValueInterface() != nullptr);
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == "+0.0 dB");

    // Applied, in text1 (opaque); not applied, in text4 (about a third of it).
    CHECK_FALSE (readout.isNotApplied());
    CHECK (inkAlpha (paintOf (readout)) > 0xC0);
    readout.setNotApplied (true);
    CHECK (readout.isNotApplied());
    CHECK (inkAlpha (paintOf (readout)) < 0x60);
    readout.setNotApplied (false);
    CHECK (inkAlpha (paintOf (readout)) > 0xC0);

    // Closed: nothing behind its text, and fill1 while hovered or pressed.
    CHECK_FALSE (readout.isOpen());
    CHECK (behindText (paintOf (readout)).getAlpha() == 0);
    CHECK (behindText (paintOf (readout, true)) == staple::tokens::colour::fill1);
    // Keep the same quiet opacity across palettes and pointer states.
    readout.setColour (staple::LookAndFeel::accentId, staple::tokens::colour::greenAccent);
    readout.setOpen (true);
    CHECK (readout.isOpen());
    for (const bool lit : { false, true })
    {
        CAPTURE (lit);
        const auto tint = behindText (paintOf (readout, lit, lit));
        CHECK (tint.getAlpha() == staple::tokens::colour::fill2.getAlpha());
        CHECK (tint.getGreen() > tint.getRed());
        CHECK (tint.getGreen() > tint.getBlue());
    }
    readout.setOpen (false);
    CHECK (behindText (paintOf (readout)).getAlpha() == 0);
}

// The footer with its Output readout made draggable, and attached to the test processor's Gain (linear, -30 to +30 dB,
// 0 dB by default) as a plugin attaches it to Output Gain; the readout's text follows a drag at once, as eq1's does.
// The editor-wide keys take in the footer's controls, the readout among them (KeyboardControl), as an editor's take in
// every control it holds as it opens: the fixture adds the readout after. Return on it clicks it then, at once.
struct DraggableFooter : Footer
{
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
    plugkit::ui::KeyboardControl keys { processor.editHistory() };

    DraggableFooter()
    {
        output.makeDraggable();
        keys.adopt (footer);
        attachment = std::make_unique<juce::SliderParameterAttachment> (parameter (plugkit::test::TestProcessor::gainId),
                                                                         output.outputGain());
        output.outputGain().onValueChange = [this] { output.setButtonText (plugkit::ui::outputReadoutText (output.outputGain().getValue())); };
    }

    void dragUp (float pixels, bool shift)
    {
        juce::Component& c = output;
        const juce::Point<float> from { 10.0f, 10.0f }, to { 10.0f, 10.0f - pixels };
        const auto mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | (shift ? juce::ModifierKeys::shiftModifier : 0));
        c.mouseDown (harness::mouseEvent (c, from, mods, from));
        c.mouseDrag (harness::mouseEvent (c, to, mods, from));
        c.mouseUp (harness::mouseEvent (c, to, mods.withoutMouseButtons(), from));
    }

    void click (int clicks = 1)
    {
        juce::Component& c = output;
        const juce::Point<float> at { 10.0f, 10.0f };
        c.mouseDown (harness::mouseEvent (c, at, juce::ModifierKeys::leftButtonModifier, at, clicks));
        c.mouseUp (harness::mouseEvent (c, at, {}, at, clicks));
        if (clicks >= 2)
            c.mouseDoubleClick (harness::mouseEvent (c, at, {}, at, clicks));
    }

    float gain() { return value (plugkit::test::TestProcessor::gainId); }
    int undoSteps() { return processor.editHistory().undoSteps(); }
};

TEST_CASE ("A readout not made draggable moves nothing on a drag or up and down, and says only that a click opens its popover")
{
    Footer host;
    // Its hidden slider is attached, so only the readout's own handling keeps Gain still.
    juce::SliderParameterAttachment attachment { host.parameter (plugkit::test::TestProcessor::gainId), host.output.outputGain() };
    CHECK_FALSE (host.output.isDraggable());
    CHECK_FALSE (staple::helpAt (&host.output).text.contains ("Drag"));
    juce::Component& c = host.output;
    const juce::Point<float> from { 10.0f, 10.0f }, to { 10.0f, -10.0f };
    c.mouseDown (harness::mouseEvent (c, from, juce::ModifierKeys::leftButtonModifier, from));
    c.mouseDrag (harness::mouseEvent (c, to, juce::ModifierKeys::leftButtonModifier, from));
    c.mouseUp (harness::mouseEvent (c, to, {}, from));
    CHECK_FALSE (host.output.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    CHECK (host.value (plugkit::test::TestProcessor::gainId) == 0.0f);
}

TEST_CASE ("A vertical drag on a draggable Output readout moves Output Gain as a Knob does, one undo step, without opening the popover")
{
    DraggableFooter host;
    CHECK (host.output.isDraggable());
    CHECK (host.output.outputGain().getTitle() == "Output Gain");
    const int steps = host.undoSteps();
    // The whole range over 200 px, so 20 px up from the centre's 0 dB is 60% of it: +6 dB.
    host.dragUp (20.0f, false);
    CHECK (host.gain() == Catch::Approx (6.0f).margin (1.0e-3));
    CHECK (host.undoSteps() == steps + 1);
    CHECK_FALSE (host.popover.isOpen());
    // The readout follows at once, not at the next tick.
    CHECK (host.output.getButtonText() == "+6.0 dB");

    // With Shift, the whole range over 800 px: 20 px down from 0 dB is 47.5% of it, -1.5 dB.
    host.set (plugkit::test::TestProcessor::gainId, 0.0f);
    host.dragUp (-20.0f, true);
    CHECK (host.gain() == Catch::Approx (-1.5f).margin (1.0e-3));
    CHECK (host.undoSteps() == steps + 2);
    CHECK_FALSE (host.popover.isOpen());
}

TEST_CASE ("A click on a draggable Output readout without a drag opens and closes the output popover, moving nothing")
{
    DraggableFooter host;
    const int steps = host.undoSteps();
    host.click();
    CHECK (host.popover.isOpen());
    host.click();
    CHECK_FALSE (host.popover.isOpen());
    CHECK (host.gain() == 0.0f);
    CHECK (host.undoSteps() == steps);
}

TEST_CASE ("Secondary presses leave the Output tray and gain alone")
{
    DraggableFooter host;
    host.set (plugkit::test::TestProcessor::gainId, -6.0f);
    const auto steps = host.undoSteps();
    juce::Component& c = host.output;
    const juce::Point<float> at { 10, 10 };
    for (const auto mods : { juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier),
                             juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::rightButtonModifier),
                             juce::ModifierKeys (juce::ModifierKeys::middleButtonModifier) })
    {
        for (const int clicks : { 1, 2 })
        {
            c.mouseDown (harness::mouseEvent (c, at, mods, at, clicks));
            if (clicks == 2) c.mouseDrag (harness::mouseEvent (c, at.translated (0, -20), mods, at, clicks));
            c.mouseUp (harness::mouseEvent (c, at, {}, at, clicks));
            CHECK_FALSE (host.popover.isOpen());
            CHECK (host.gain() == Catch::Approx (-6.0f).margin (1.0e-4));
            CHECK (host.undoSteps() == steps);
        }
    }
    host.click();
    CHECK (host.popover.isOpen());
}

TEST_CASE ("Home resets the focused Output value once without opening or closing the panel")
{
    const bool alreadyOpen = GENERATE (false, true);
    DraggableFooter host;
    if (alreadyOpen) host.openPopover();
    host.set (plugkit::test::TestProcessor::gainId, -6.0f);
    const int steps = host.undoSteps();
    const juce::KeyPress home (juce::KeyPress::homeKey);
    CHECK_FALSE (host.output.keyPressed (juce::KeyPress (juce::KeyPress::homeKey, juce::ModifierKeys::shiftModifier, 0)));
    CHECK (host.gain() == Catch::Approx (-6.0f).margin (1.0e-4));
    CHECK (host.output.keyPressed (home));
    CHECK (host.output.keyPressed (home));
    CHECK (host.gain() == 0.0f);
    CHECK (host.undoSteps() == steps + 1);
    CHECK (host.popover.isOpen() == alreadyOpen);
    host.output.setEnabled (false);
    CHECK_FALSE (host.output.keyPressed (home));
}

TEST_CASE ("A double-click on a draggable Output readout resets once and preserves the original panel state")
{
    const bool alreadyOpen = GENERATE (false, true);
    DraggableFooter host;
    if (alreadyOpen) host.openPopover();
    host.set (plugkit::test::TestProcessor::gainId, -6.0f);
    const int steps = host.undoSteps();
    host.click();
    CHECK (host.popover.isOpen() != alreadyOpen);
    host.click (2);
    CHECK (host.gain() == 0.0f);
    CHECK (host.undoSteps() == steps + 1);
    CHECK (host.popover.isOpen() == alreadyOpen);
    CHECK (host.output.isOpen() == alreadyOpen);
    host.processor.editHistory().undo();
    CHECK (host.gain() == Catch::Approx (-6.0f).margin (1.0e-3));
}

TEST_CASE ("The output popover stays anchored when the footer moves with the editor")
{
    DraggableFooter host;
    host.openPopover();
    REQUIRE (host.settleUntil ([&] { return ! host.popover.isTransformed(); }));
    const auto before = host.editor->getLocalArea (&host.popover, host.popover.getCardBounds());
    host.output.setTopLeftPosition (host.output.getPosition().translated (-35, -10));
    CHECK (host.settleUntil ([&] {
        return host.editor->getLocalArea (&host.popover, host.popover.getCardBounds()) == before.translated (-35, -10);
    }));
    CHECK (host.output.isOpen());
}

TEST_CASE ("A draggable Output readout steps Output Gain on up and down as a Knob does, each press one undo step, and opens the popover on Return")
{
    DraggableFooter host;
    CHECK (staple::helpAt (&host.output).text.contains ("Drag"));
    host.output.grabKeyboardFocus();
    REQUIRE (host.output.hasKeyboardFocus (false));
    const int steps = host.undoSteps();
    // Steps are in dB, independent of the attached range.
    CHECK (host.press (juce::KeyPress (juce::KeyPress::upKey)));
    CHECK (host.gain() == Catch::Approx (1.0f).margin (1.0e-3));
    CHECK (host.press (juce::KeyPress (juce::KeyPress::downKey)));
    CHECK (host.gain() == Catch::Approx (0.0f).margin (1.0e-4));
    CHECK (host.undoSteps() == steps + 2);
    CHECK (host.press (juce::KeyPress (juce::KeyPress::downKey, juce::ModifierKeys::shiftModifier, 0)));
    CHECK (std::abs (host.gain() + 0.1f) < 1.0e-4f);
    CHECK (host.undoSteps() == steps + 3);
    CHECK_FALSE (host.popover.isOpen());
    CHECK (host.press (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK (host.settleUntil ([&] { return host.popover.isOpen(); }));
}

TEST_CASE ("The output popover opens above the Output readout, right-aligned to it, and closes on a second click, Escape or a click outside")
{
    Footer host;
    CHECK_FALSE (host.popover.isOpen());
    host.openPopover();
    CHECK (host.output.isOpen());
    // Popping in about where it ends up, from the first frame.
    harness::checkPopInStart (host.popover, host.popover.getCardBounds().toFloat() + host.popover.getPosition().toFloat());
    REQUIRE (host.settleUntil ([&] { return ! host.popover.isTransformed(); })); // popped in
    CHECK (host.popover.isVisible());
    const auto card = host.editor->getLocalArea (&host.popover, host.popover.getCardBounds());
    const auto readout = host.inEditor (host.output);
    CHECK (card.getBottom() < readout.getY());
    CHECK (card.getRight() == readout.getRight());

    host.output.onClick();
    CHECK_FALSE (host.popover.isOpen());
    CHECK_FALSE (host.output.isOpen());

    host.openPopover();
    host.popover.meter.grabKeyboardFocus();
    REQUIRE (host.popover.meter.hasKeyboardFocus (false));
    CHECK (host.press (escape));
    CHECK_FALSE (host.popover.isOpen());
    CHECK_FALSE (host.output.isOpen());

    host.openPopover();
    host.popover.mouseDown (harness::mouseEvent (host.footer, { 20.0f, 20.0f }, juce::ModifierKeys::leftButtonModifier));
    CHECK_FALSE (host.popover.isOpen());
    // And it opens again.
    host.openPopover();
}

TEST_CASE ("The output popover opened from a readout near the window's left edge keeps its card inside the window")
{
    Footer host;
    host.output.setBounds (host.output.getBounds().withX (4));
    host.openPopover();
    // In the overlay layer it opens in, the editor's scaled content.
    auto* layer = host.popover.getParentComponent();
    REQUIRE (layer != nullptr);
    const auto card = host.popover.getCardBounds() + host.popover.getPosition();
    CHECK (card.getX() == 0);
    CHECK (card.getBottom() < layer->getLocalArea (&host.output, host.output.getLocalBounds()).getY());
}

TEST_CASE ("The output popover follows the processor only while it is open, and shows the processor's state as it opens")
{
    Footer host;
    auto& toggle = host.popover.meter;
    host.openPopover();
    REQUIRE (toggle.getToggleState());
    // While open, on the editor's tick.
    host.popover.meterShown = false;
    REQUIRE (host.settleUntil ([&] { return ! toggle.getToggleState(); }));
    host.popover.meterShown = true;
    REQUIRE (host.settleUntil ([&] { return toggle.getToggleState(); }));
    host.output.onClick();
    REQUIRE_FALSE (host.popover.isOpen());
    // A restored session hides the Output Meter while the popover is closed: nothing follows it until
    // the popover opens.
    host.popover.meterShown = false;
    host.settle (300);
    CHECK (toggle.getToggleState());
    host.openPopover();
    CHECK_FALSE (toggle.getToggleState());
}

TEST_CASE ("Output icons and letters share a subtle rest surface and a stronger active tint")
{
    Footer host;
    plugkit::ui::OutputToggle icon ("Phase Invert", staple::Icon::phaseInvert), letter ("Auto Gain", std::nullopt, "A");
    for (auto* toggle : { &icon, &letter })
    {
        host.footer.addAndMakeVisible (*toggle);
        toggle->setBounds (0, 0, 48, 30);
    }
    CHECK (icon.getTitle() == "Phase Invert");
    CHECK (letter.getTitle() == "Auto Gain");
    CHECK (letter.getButtonText() == "A");
    const auto paint = [] (plugkit::ui::OutputToggle& toggle) {
        return harness::paintImage (toggle.getWidth(), toggle.getHeight(), [&] (juce::Graphics& g) { toggle.paintButton (g, false, false); });
    };
    for (auto* toggle : { &icon, &letter })
    {
        CAPTURE (toggle->getTitle());
        CHECK_FALSE (toggle->getToggleState());
        auto off = paint (*toggle);
        CHECK (behindText (off).getAlpha() > 0);
        const int offInk = inkAlpha (off);
        CHECK (toggle->getClickingTogglesState());
        toggle->setToggleState (true, juce::dontSendNotification);
        const auto on = paint (*toggle);
        CHECK (behindText (on).getAlpha() > behindText (off).getAlpha());
        CHECK (inkAlpha (on) > offInk);
        CHECK (offInk > 0);
    }
}

namespace
{

// A Saturation readout, as comp1's footer holds one: "SAT" and its Drive.
struct SaturationReadout final : plugkit::ui::FooterReadout
{
    SaturationReadout() : plugkit::ui::FooterReadout ("Saturation", "SAT", "Saturation: Drive. Click for the saturation controls")
    {
        setButtonText ("SAT +6.0 dB");
    }
};

} // namespace

TEST_CASE ("A footer readout given its full width shows its text, and given less shows only its label, read in full either way")
{
    // In a footer, as a screen reader finds it.
    Footer host;
    SaturationReadout full, shrunk, label;
    label.setButtonText ("SAT");
    for (auto* readout : { &full, &shrunk, &label })
        host.footer.addAndMakeVisible (*readout);
    const int fullWidth = full.getIdealWidth();
    // Its label and padding: the least a footer gives it.
    CHECK (full.getShrunkWidth() == label.getIdealWidth());
    CHECK (full.getShrunkWidth() < fullWidth);
    full.setBounds (0, 0, fullWidth, 28);
    shrunk.setBounds (0, 0, fullWidth - 1, 28);
    label.setBounds (shrunk.getBounds());

    CHECK_FALSE (full.isShrunk());
    CHECK (shrunk.isShrunk());
    // Shrunk, it paints as a readout reading "SAT" does; at its full width, over twice as wide.
    const auto shrunkInk = inkedColumns (paintOf (shrunk));
    CHECK (shrunkInk == inkedColumns (paintOf (label)));
    CHECK (inkedColumns (paintOf (full)).getLength() > shrunkInk.getLength() * 2);
    // Its width given back, its text again.
    shrunk.setBounds (full.getBounds());
    CHECK_FALSE (shrunk.isShrunk());
    CHECK (inkedColumns (paintOf (shrunk)) == inkedColumns (paintOf (full)));

    // Narrower than its label, it still shows, clipped: never hidden.
    shrunk.setBounds (0, 0, full.getShrunkWidth() / 2, 28);
    CHECK (shrunk.isShrunk());
    CHECK (shrunk.isVisible());
    CHECK_FALSE (inkedColumns (paintOf (shrunk)).isEmpty());

    // A screen reader reads its title and its whole text, shrunk or not.
    for (auto* readout : { &full, &shrunk })
    {
        CHECK (readout->getTitle() == "Saturation");
        CHECK (readout->getButtonText() == "SAT +6.0 dB");
        auto* handler = readout->getAccessibilityHandler();
        REQUIRE (handler != nullptr);
        REQUIRE (handler->getValueInterface() != nullptr);
        CHECK (handler->getValueInterface()->getCurrentValueAsString() == "SAT +6.0 dB");
    }
}

TEST_CASE ("A footer readout draws text4 while not applied, full or shrunk")
{
    SaturationReadout readout;
    for (const int width : { readout.getIdealWidth(), readout.getShrunkWidth() })
    {
        CAPTURE (width);
        readout.setBounds (0, 0, width, 28);
        readout.setNotApplied (false);
        CHECK (inkAlpha (paintOf (readout)) > 0xC0);
        readout.setNotApplied (true);
        CHECK (readout.isNotApplied());
        CHECK (inkAlpha (paintOf (readout)) < 0x60);
    }
}

TEST_CASE ("A footer readout's popover opens above it, right-aligned to it, shrunk or not, and closes on a second click or Escape")
{
    Footer host;
    SaturationReadout saturation;
    saturation.onClick = [&] {
        if (host.popover.isOpen())
            host.popover.close();
        else
        {
            host.popover.openFrom (saturation);
            saturation.setOpen (host.popover.isOpen());
        }
    };
    host.popover.onClose = [&] {
        saturation.setOpen (false);
        host.footer.addChildComponent (host.popover);
    };
    host.footer.addAndMakeVisible (saturation);
    // Where the Output readout's right edge is, standing in for it.
    const int right = host.output.getRight();
    for (const int width : { saturation.getIdealWidth(), saturation.getShrunkWidth() })
    {
        CAPTURE (width);
        saturation.setBounds (host.output.getBounds().withX (right - width).withWidth (width));
        saturation.onClick();
        REQUIRE (host.popover.isOpen());
        CHECK (saturation.isOpen());
        REQUIRE (host.settleUntil ([&] { return ! host.popover.isTransformed(); })); // popped in
        const auto card = host.editor->getLocalArea (&host.popover, host.popover.getCardBounds());
        const auto readout = host.inEditor (saturation);
        CHECK (card.getBottom() < readout.getY());
        CHECK (card.getRight() == readout.getRight());
        saturation.onClick();
        CHECK_FALSE (host.popover.isOpen());
        CHECK_FALSE (saturation.isOpen());

        saturation.onClick();
        REQUIRE (host.popover.isOpen());
        host.popover.meter.grabKeyboardFocus();
        REQUIRE (host.popover.meter.hasKeyboardFocus (false));
        CHECK (host.press (escape));
        CHECK_FALSE (host.popover.isOpen());
        CHECK_FALSE (saturation.isOpen());
    }
    host.popover.onClose = nullptr;
}
