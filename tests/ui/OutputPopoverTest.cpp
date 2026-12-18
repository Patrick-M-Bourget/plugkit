// Ported from eq1's tests/plugin/FooterTest.cpp (eq1 at 9f171ae): its output popover cases, against plugkit's test
// processor made with the Output section (TestProcessor.h) and its editor, the Output readout and plugkit's
// OutputPopover put in its footer by attachTo, as eq1's FooterBar wires them. The cases without the Output Meter's
// toggle, and on the Output section's parameters (addOutputParameters, OutputParameterReader), are new in plugkit.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/OutputParameters.h"
#include "plugkit/ui/OutputPopover.h"
#include "plugkit/ui/OutputReadout.h"
#include "plugkit/ui/PopoverSlider.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/Knob.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/controls/KnobTooltip.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>

using Catch::Matchers::WithinAbs;

namespace
{

const juce::KeyPress escape (juce::KeyPress::escapeKey), left (juce::KeyPress::leftKey);

// Switches the processor's main input and output to channels, as a host does (the test processor has no Sidechain,
// which harness::useLayout gives a plugin).
void useChannels (juce::AudioProcessor& processor, const juce::AudioChannelSet& channels)
{
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (channels);
    layout.outputBuses.add (channels);
    REQUIRE (processor.setBusesLayout (layout));
    processor.prepareToPlay (48000.0, 512);
}

// The test processor with the Output section's parameters at the end of its layout.
struct OutputTestProcessor final : plugkit::test::TestProcessor
{
    OutputTestProcessor() : TestProcessor ({}, {}, true, true) {}
};

// The test processor with the Output section's parameters but no Auto Gain (OutputParameterIds::withoutAutoGain()).
struct NoAutoGainProcessor final : plugkit::test::TestProcessor
{
    NoAutoGainProcessor() : TestProcessor ({}, {}, true, true, false) {}
};

// The test editor with the Output readout and the output popover in its footer, left of its UI Scale menu: the readout
// draggable as Output Gain, the popover attached to it (attachTo), with the Output Meter's toggle over meterShown,
// standing in for eq1's isOutputMeterShown, unless made without it.
struct Footer : harness::OpenEditor<OutputTestProcessor>
{
    juce::Component& footer = *harness::findChild<juce::Component> (*editor, [] (juce::Component& c) { return c.getTitle() == "Footer"; });
    bool meterShown = true;
    int meterToggles = 0;
    plugkit::ui::OutputReadout output;
    plugkit::ui::OutputPopover popover;
    juce::SliderParameterAttachment outputGainAttachment { parameter ("output_gain"), output.outputGain() };

    explicit Footer (bool withMeterToggle = true, plugkit::ui::OutputExtras extras = {}, bool panRing = false,
                     plugkit::ui::OutputPopoverInput input = {})
        : popover (processor, processor.parameterState(), options (withMeterToggle, std::move (extras), panRing, std::move (input)))
    {
        output.makeDraggable();
        footer.addAndMakeVisible (output);
        popover.attachTo (output, footer);
        popover.onMeterToggled = [this] { ++meterToggles; };
        output.setBounds (footer.getLocalBounds().withTrimmedRight (44 + 18).removeFromRight (70).withSizeKeepingCentre (70, 28));
    }

    ~Footer()
    {
        popover.onClose = nullptr;
        popover.close();
    }

    plugkit::ui::OutputPopover::Options options (bool withMeterToggle, plugkit::ui::OutputExtras extras, bool panRing,
                                                 plugkit::ui::OutputPopoverInput input)
    {
        plugkit::ui::OutputPopover::Options o;
        o.extras = std::move (extras);
        o.panRing = panRing;
        o.input = std::move (input);
        if (withMeterToggle)
        {
            o.isMeterShown = [this] { return meterShown; };
            o.setMeterShown = [this] (bool shown) { meterShown = shown; };
        }
        return o;
    }

    // The popover's control titled title; the test fails without one.
    template <typename T>
    T& titled (const juce::String& title)
    {
        for (auto* child : popover.getChildren())
            if (auto* t = dynamic_cast<T*> (child); t != nullptr && t->getTitle() == title)
                return *t;
        FAIL ("Nothing in the popover is titled " << title);
        throw std::logic_error ("unreachable");
    }

    bool has (const juce::String& title)
    {
        for (auto* child : popover.getChildren())
            if (child->getTitle() == title)
                return true;
        return false;
    }

    void doubleClick (juce::Component& component, juce::Point<float> at = { 10.0f, 10.0f })
    {
        const juce::ModifierKeys leftButton (juce::ModifierKeys::leftButtonModifier);
        component.mouseDown (harness::mouseEvent (component, at, leftButton, at, 2));
        component.mouseUp (harness::mouseEvent (component, at, {}, at, 2));
        component.mouseDoubleClick (harness::mouseEvent (component, at, {}, at, 2));
    }

    void openPopover()
    {
        output.onClick();
        REQUIRE (popover.isOpen());
    }

    int undoSteps() { return processor.editHistory().undoSteps(); }
};

} // namespace

TEST_CASE ("The output popover opens above the Output readout attached to it, right-aligned to it, and closes on a second click, Escape or a click outside")
{
    Footer host;
    CHECK_FALSE (host.popover.isOpen());
    CHECK (host.popover.getParentComponent() == &host.footer);
    CHECK_FALSE (host.popover.isVisible());
    host.openPopover();
    CHECK (host.output.isOpen());
    REQUIRE (host.settleUntil ([&] { return ! host.popover.isTransformed(); })); // popped in
    CHECK (host.popover.isVisible());
    const auto card = host.editor->getLocalArea (&host.popover, host.popover.getCardBounds());
    const auto readout = host.inEditor (host.output);
    CHECK (card.getBottom() < readout.getY());
    CHECK (card.getRight() == readout.getRight());

    host.output.onClick();
    CHECK_FALSE (host.popover.isOpen());
    CHECK_FALSE (host.output.isOpen());
    // Back in the footer, hidden.
    CHECK (host.popover.getParentComponent() == &host.footer);
    CHECK_FALSE (host.popover.isVisible());

    host.openPopover();
    host.titled<juce::Slider> ("Output Gain").grabKeyboardFocus();
    CHECK (host.press (escape));
    CHECK_FALSE (host.popover.isOpen());
    CHECK_FALSE (host.output.isOpen());

    host.openPopover();
    host.popover.mouseDown (harness::mouseEvent (host.footer, { 20.0f, 20.0f }, juce::ModifierKeys::leftButtonModifier));
    CHECK_FALSE (host.popover.isOpen());
    // And it opens again.
    host.openPopover();
}

TEST_CASE ("The shared output popover follows its Output Meter toggle's state only while it is open, and shows it again as it opens")
{
    Footer host;
    host.openPopover();
    auto& toggle = host.titled<juce::Button> ("Output Meter");
    REQUIRE (toggle.getToggleState());
    host.output.onClick();
    REQUIRE_FALSE (host.popover.isOpen());
    // A restored session hides the Output Meter while the popover is closed: nothing follows it until the popover
    // opens.
    host.meterShown = false;
    host.settle (300);
    CHECK (toggle.getToggleState());
    host.openPopover();
    CHECK_FALSE (toggle.getToggleState());
}

TEST_CASE ("The output popover's card is the prototype's 176 x 188.5 px, within 1 px, with or without the Output Meter's toggle")
{
    const bool withMeterToggle = GENERATE (true, false);
    Footer host (withMeterToggle);
    const auto card = host.popover.getCardBounds();
    CHECK (card.getWidth() == 176);
    CHECK (card.getHeight() >= 188);
    CHECK (card.getHeight() <= 189);
}

TEST_CASE ("The output popover's controls set their parameters")
{
    Footer host;
    useChannels (host.processor, juce::AudioChannelSet::stereo());
    host.openPopover();
    harness::settle();

    auto& gain = host.titled<staple::Knob> ("Output Gain");
    CHECK (gain.getDiameter() == 64.0f);
    gain.setValue (-4.5, juce::sendNotificationSync);
    CHECK_THAT (host.value ("output_gain"), WithinAbs (-4.5, 1.0e-3));
    host.doubleClick (gain, gain.getFaceCentre());
    CHECK_THAT (host.value ("output_gain"), WithinAbs (0.0, 1.0e-3));

    auto& panMode = host.titled<juce::Button> ("Pan Mode");
    CHECK (panMode.getButtonText() == "L/R");
    const int steps = host.undoSteps();
    panMode.setToggleState (true, juce::sendNotificationSync);
    CHECK (host.value ("pan_mode") == 1.0f);
    CHECK (host.undoSteps() == steps + 1);
    harness::settle();
    CHECK (panMode.getButtonText() == "M/S");
    CHECK (panMode.getTooltip().contains ("Pan Mode"));

    auto& pan = host.titled<juce::Slider> ("Output Pan");
    CHECK (host.popover.panReadout() == "Centre");
    // A click at 70% across sets 40 towards Side.
    const juce::Point<float> at { pan.getWidth() * 0.7f, 7.0f };
    pan.mouseDown (harness::mouseEvent (pan, at, juce::ModifierKeys::leftButtonModifier, at));
    pan.mouseUp (harness::mouseEvent (pan, at, {}, at));
    CHECK_THAT (host.value ("output_pan"), WithinAbs (40.0, 1.0e-3));
    CHECK (host.popover.panReadout() == "40 S");
    pan.grabKeyboardFocus();
    CHECK (host.press (left));
    CHECK_THAT (host.value ("output_pan"), WithinAbs (35.0, 1.0e-3));
    host.doubleClick (pan, at);
    CHECK_THAT (host.value ("output_pan"), WithinAbs (0.0, 1.0e-3));
    CHECK (host.popover.panReadout() == "Centre");
    host.set ("output_pan", -40.0f);
    host.set ("pan_mode", 0.0f);
    CHECK (host.popover.panReadout() == "40 L");
    CHECK (plugkit::ui::outputPanText (20.0, true) == "20 S");
    CHECK (plugkit::ui::outputPanText (-20.0, true) == "20 M");
    CHECK (plugkit::ui::outputPanText (0.4, false) == "Centre");
    CHECK (plugkit::ui::outputPanText (100.0, false) == "100 R");

    for (const auto& [title, id] : { std::pair { "Phase Invert", "phase_invert" }, std::pair { "Auto Gain", "auto_gain" } })
    {
        CAPTURE (title);
        auto& toggle = host.titled<juce::Button> (title);
        toggle.setToggleState (true, juce::sendNotificationSync);
        CHECK (host.value (id) == 1.0f);
        toggle.setToggleState (false, juce::sendNotificationSync);
        CHECK (host.value (id) == 0.0f);
    }
}

TEST_CASE ("The output popover's controls carry eq1's tooltips, the Auto Gain one the plugin's own if it gives one")
{
    Footer host;
    CHECK (host.titled<juce::Slider> ("Output Pan").getTooltip() == "Output Pan: drag; double-click to centre");
    CHECK (host.titled<juce::Button> ("Phase Invert").getTooltip() == "Phase Invert");
    CHECK (host.titled<juce::Button> ("Output Meter").getTooltip() == "Show or hide the Output Meter");
    CHECK (host.titled<juce::Button> ("Auto Gain").getTooltip() == plugkit::ui::OutputPopover::Options {}.autoGainTooltip);
    CHECK (host.titled<juce::Button> ("Pan Mode").getTooltip()
           == "Pan Mode L/R: Output Pan balances Left against Right. Click for M/S");

    plugkit::ui::OutputPopover::Options eq1Text;
    eq1Text.autoGainTooltip = "Auto Gain: compensates the output level so EQ changes are heard without a loudness bias";
    plugkit::ui::OutputPopover own (host.processor, host.processor.parameterState(), eq1Text);
    bool found = false;
    for (auto* child : own.getChildren())
        if (child->getTitle() == "Auto Gain")
            found = dynamic_cast<juce::Button&> (*child).getTooltip() == eq1Text.autoGainTooltip;
    CHECK (found);
}

TEST_CASE ("On mono, Pan Mode and Output Pan are disabled")
{
    Footer host;
    const bool mono = GENERATE (true, false);
    useChannels (host.processor, mono ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
    host.openPopover();
    host.settle (300);
    CHECK (host.titled<juce::Button> ("Pan Mode").isEnabled() != mono);
    CHECK (host.titled<juce::Slider> ("Output Pan").isEnabled() != mono);
    CHECK (host.titled<juce::Slider> ("Output Gain").isEnabled());
}

TEST_CASE ("The popover's Output Meter toggle shows and hides the Output Meter through the plugin, and isn't undoable")
{
    Footer host;
    host.openPopover();
    auto& toggle = host.titled<juce::Button> ("Output Meter");
    CHECK (host.popover.hasMeterToggle());
    CHECK (toggle.getToggleState());
    const int steps = host.undoSteps();
    toggle.setToggleState (false, juce::sendNotificationSync);
    CHECK_FALSE (host.meterShown);
    CHECK (host.meterToggles == 1);
    CHECK (host.undoSteps() == steps);
    toggle.setToggleState (true, juce::sendNotificationSync);
    CHECK (host.meterShown);
    CHECK (host.meterToggles == 2);
}

TEST_CASE ("Without the Output Meter's toggle, Phase Invert and Auto Gain share the row, in the focus order after Output Pan")
{
    Footer host (false);
    CHECK_FALSE (host.popover.hasMeterToggle());
    CHECK_FALSE (host.has ("Output Meter"));
    host.openPopover();
    auto& phaseInvert = host.titled<juce::Button> ("Phase Invert");
    auto& autoGain = host.titled<juce::Button> ("Auto Gain");
    auto& pan = host.titled<juce::Slider> ("Output Pan");
    CHECK (phaseInvert.getY() == autoGain.getY());
    CHECK (phaseInvert.getX() == pan.getX());
    CHECK (autoGain.getRight() >= pan.getRight() - 1);
    CHECK (autoGain.getX() - phaseInvert.getRight() == 4);
    CHECK (phaseInvert.getWidth() == autoGain.getWidth());
    CHECK (phaseInvert.getExplicitFocusOrder() > pan.getExplicitFocusOrder());
    CHECK (autoGain.getExplicitFocusOrder() > phaseInvert.getExplicitFocusOrder());
}

TEST_CASE ("With the Output Meter's toggle, the three toggles share the row as eq1's do")
{
    Footer host;
    host.openPopover();
    auto& phaseInvert = host.titled<juce::Button> ("Phase Invert");
    auto& autoGain = host.titled<juce::Button> ("Auto Gain");
    auto& meter = host.titled<juce::Button> ("Output Meter");
    const int width = (host.titled<juce::Slider> ("Output Pan").getWidth() - 2 * 4) / 3;
    for (auto* toggle : { &phaseInvert, &autoGain, &meter })
    {
        CHECK (toggle->getWidth() == width);
        CHECK (toggle->getHeight() == 30);
    }
    CHECK (autoGain.getX() == phaseInvert.getRight() + 4);
    CHECK (meter.getX() == autoGain.getRight() + 4);
}

// The Output section's parameters.

TEST_CASE ("addOutputParameters adds eq1's five output parameters: their IDs, names, ranges and defaults")
{
    harness::OpenEditor<OutputTestProcessor> host;
    auto& gain = host.parameter ("output_gain");
    CHECK (gain.getName (100) == "Output Gain");
    CHECK (gain.getNormalisableRange().start == -80.0f);
    CHECK (gain.getNormalisableRange().end == 36.0f);
    CHECK (host.value ("output_gain") == 0.0f);
    // 0 dB at the centre, exactly.
    CHECK (gain.convertTo0to1 (0.0f) == 0.5f);
    CHECK (gain.convertFrom0to1 (0.5f) == 0.0f);

    auto& pan = host.parameter ("output_pan");
    CHECK (pan.getName (100) == "Output Pan");
    CHECK (pan.getNormalisableRange().start == -100.0f);
    CHECK (pan.getNormalisableRange().end == 100.0f);
    CHECK (host.value ("output_pan") == 0.0f);

    auto& panMode = host.parameter ("pan_mode");
    CHECK (panMode.getName (100) == "Pan Mode");
    CHECK (dynamic_cast<juce::AudioParameterChoice&> (panMode).choices == plugkit::ui::panModeNames());
    CHECK (plugkit::ui::panModeNames() == juce::StringArray { "L/R", "M/S" });
    CHECK (host.value ("pan_mode") == 0.0f);

    for (const auto& [id, name] : { std::pair { "phase_invert", "Phase Invert" }, std::pair { "auto_gain", "Auto Gain" } })
    {
        CAPTURE (id);
        CHECK (host.parameter (id).getName (100) == name);
        CHECK (dynamic_cast<juce::AudioParameterBool*> (&host.parameter (id)) != nullptr);
        CHECK (host.value (id) == 0.0f);
    }
}

TEST_CASE ("The output parameters' texts round-trip, Output Gain's bottom as -inf")
{
    harness::OpenEditor<OutputTestProcessor> host;
    auto& gain = host.parameter ("output_gain");
    CHECK (gain.getText (gain.convertTo0to1 (-80.0f), 100) == "-inf");
    CHECK (gain.getValueForText ("-inf") == 0.0f);
    CHECK (gain.getValueForText (" -INF ") == 0.0f);
    CHECK (gain.getLabel() == "dB");
    for (float db : { -79.5f, -12.25f, 0.0f, 6.5f, 36.0f })
    {
        CAPTURE (db);
        const auto text = gain.getText (gain.convertTo0to1 (db), 100);
        CHECK (text == juce::String (db, 2));
        CHECK_THAT (gain.convertFrom0to1 (gain.getValueForText (text)), WithinAbs (db, 1.0e-3));
    }
    auto& pan = host.parameter ("output_pan");
    CHECK (pan.getLabel() == "%");
    for (float percent : { -100.0f, -40.5f, 0.0f, 25.0f, 100.0f })
    {
        CAPTURE (percent);
        const auto text = pan.getText (pan.convertTo0to1 (percent), 100);
        CHECK (text == juce::String (percent, 1));
        CHECK_THAT (pan.convertFrom0to1 (pan.getValueForText (text)), WithinAbs (percent, 1.0e-3));
    }
    auto& panMode = host.parameter ("pan_mode");
    CHECK (panMode.getText (0.0f, 100) == "L/R");
    CHECK (panMode.getText (1.0f, 100) == "M/S");
}

TEST_CASE ("OutputParameterReader reads the output parameters as OutputSettings, and whether Auto Gain is on")
{
    harness::OpenEditor<OutputTestProcessor> host;
    const plugkit::ui::OutputParameterReader reader (host.processor.parameterState());
    CHECK (reader.read() == plugkit::OutputSettings {});
    CHECK_FALSE (reader.autoGain());

    host.set ("output_gain", -6.5f);
    host.set ("output_pan", 40.0f);
    host.set ("pan_mode", 1.0f);
    host.set ("phase_invert", 1.0f);
    host.set ("auto_gain", 1.0f);
    const auto settings = reader.read();
    CHECK_THAT (settings.gainDb, WithinAbs (-6.5, 1.0e-4));
    CHECK_THAT (settings.pan, WithinAbs (0.4, 1.0e-6));
    CHECK (settings.panMode == plugkit::PanMode::MidSide);
    CHECK (settings.phaseInvert);
    CHECK (reader.autoGain());

    // The bottom is silence.
    host.set ("output_gain", -80.0f);
    CHECK (reader.read().gainDb == -std::numeric_limits<double>::infinity());
    host.set ("output_pan", -100.0f);
    CHECK (reader.read().pan == -1.0);
}

TEST_CASE ("Without Auto Gain there is no Auto Gain parameter, the reader reads it as off, and the popover's row holds Phase Invert alone")
{
    harness::OpenEditor<NoAutoGainProcessor> host;
    auto& state = host.processor.parameterState();
    const auto ids = plugkit::ui::OutputParameterIds::withoutAutoGain();
    CHECK_FALSE (ids.hasAutoGain());
    CHECK (state.getParameter ("auto_gain") == nullptr);
    for (const auto* id : { "output_gain", "output_pan", "pan_mode", "phase_invert" })
        CHECK (state.getParameter (id) != nullptr);

    const plugkit::ui::OutputParameterReader reader (state, ids);
    CHECK_FALSE (reader.autoGain());
    host.set ("output_gain", 6.0f);
    CHECK_THAT (reader.read().gainDb, WithinAbs (6.0, 1.0e-4));

    plugkit::ui::OutputPopover::Options options;
    options.ids = ids;
    options.panRing = GENERATE (false, true);
    plugkit::ui::OutputPopover popover (host.processor, state, options);
    CHECK_FALSE (popover.hasAutoGainToggle());
    popover.setBounds (0, 0, 600, 600);
    juce::Component *phaseInvert = nullptr, *pan = nullptr;
    for (auto* child : popover.getChildren())
    {
        CHECK (child->getTitle() != "Auto Gain");
        if (child->getTitle() == "Phase Invert")
            phaseInvert = child;
        if (child->getTitle() == "Output Pan")
            pan = child;
    }
    REQUIRE (phaseInvert != nullptr);
    REQUIRE (pan != nullptr);
    CHECK (phaseInvert->getBounds().getCentreX() == pan->getBounds().getCentreX());
    CHECK (phaseInvert->getY() > pan->getBottom());
    if (options.panRing)
    {
        CHECK (pan == popover.outputPanRing());
        CHECK (phaseInvert->getWidth() > pan->getWidth());
    }
    else
        CHECK (phaseInvert->getWidth() == pan->getWidth());
}

// The optional pieces (OutputExtras) on the test processor's own parameters, standing in for comp1's: Threshold as
// Ceiling, Gain and Depth as Dry and Wet, Bypass as the Limiter's switch.
plugkit::ui::OutputExtras comp1Extras (double* shownReduction = nullptr)
{
    plugkit::ui::OutputExtras extras;
    extras.ceiling = plugkit::test::TestProcessor::thresholdId;
    if (shownReduction != nullptr)
        extras.limiterGainReduction = [shownReduction] (double) { return *shownReduction; };
    extras.dry = plugkit::test::TestProcessor::gainId;
    extras.wet = plugkit::test::TestProcessor::depthId;
    extras.limiter = plugkit::test::TestProcessor::bypassId;
    return extras;
}

TEST_CASE ("Without the optional pieces the output popover is eq1's: no Ceiling, Dry, Wet or Limiter")
{
    Footer host;
    CHECK (host.popover.ceilingKnob() == nullptr);
    CHECK (host.popover.drySlider() == nullptr);
    CHECK (host.popover.wetSlider() == nullptr);
    CHECK (host.popover.limiterToggle() == nullptr);
    CHECK (host.popover.ceilingRing() == nullptr);
}

TEST_CASE ("With the optional pieces, Ceiling sits beside Output Gain, Dry and Wet under Output Pan and L after Auto Gain, in reading order")
{
    double reduction = 0.0;
    Footer host (true, comp1Extras (&reduction));
    host.openPopover();
    auto* ceiling = host.popover.ceilingKnob();
    REQUIRE (ceiling != nullptr);
    REQUIRE (host.popover.drySlider() != nullptr);
    REQUIRE (host.popover.wetSlider() != nullptr);
    REQUIRE (host.popover.limiterToggle() != nullptr);
    auto& gain = host.titled<juce::Slider> ("Output Gain");
    auto& pan = host.titled<juce::Slider> ("Output Pan");
    auto& panMode = host.titled<juce::Button> ("Pan Mode");
    auto& dry = *host.popover.drySlider();
    auto& wet = *host.popover.wetSlider();
    auto& limiter = *host.popover.limiterToggle();
    auto& autoGain = host.titled<juce::Button> ("Auto Gain");
    auto& meter = host.titled<juce::Button> ("Output Meter");
    // Titled by their parameters.
    CHECK (ceiling->getTitle() == "Threshold");
    CHECK (dry.getTitle() == "Gain");
    CHECK (wet.getTitle() == "Depth");
    CHECK (limiter.getTitle() == "Bypass");
    // The wider card; the knobs side by side, left of Pan Mode, their faces on one line, clear of each other.
    CHECK (host.popover.getCardBounds().getWidth() == 232);
    CHECK (ceiling->getBounds().getCentreY() == gain.getBounds().getCentreY());
    CHECK (ceiling->getX() > gain.getX());
    CHECK (panMode.getX() >= ceiling->getX() + juce::roundToInt (ceiling->getFaceCentre().x) + 32);
    // Dry, then Wet, under Output Pan, as wide as it; the toggles under Wet.
    CHECK (dry.getY() > pan.getBottom());
    CHECK (wet.getY() == dry.getBottom() + 8);
    CHECK (dry.getX() == pan.getX());
    CHECK (wet.getWidth() == pan.getWidth());
    CHECK (limiter.getY() > wet.getBottom());
    // Four toggles share the row: Phase Invert, Auto Gain, L, the Output Meter's.
    CHECK (limiter.getX() == autoGain.getRight() + 4);
    CHECK (meter.getX() == limiter.getRight() + 4);
    CHECK (meter.getRight() <= pan.getRight());
    // Everything inside the card, the knobs' faces included.
    for (auto* c : std::initializer_list<juce::Component*> { &panMode, &pan, &dry, &wet, &limiter, &meter })
    {
        CAPTURE (c->getTitle());
        CHECK (host.popover.getCardBounds().contains (c->getBounds()));
    }
    for (auto* knob : { static_cast<staple::Knob*> (&host.titled<staple::Knob> ("Output Gain")), ceiling })
    {
        const auto face = juce::Rectangle<float> (64.0f, 64.0f).withCentre (knob->getPosition().toFloat() + knob->getFaceCentre());
        CHECK (host.popover.getCardBounds().toFloat().contains (face));
    }
    // Tab's order is the reading order.
    std::vector<juce::Component*> order { &gain, ceiling, &panMode, &pan, &dry, &wet, &host.titled<juce::Button> ("Phase Invert"), &autoGain, &limiter, &meter };
    for (size_t i = 1; i < order.size(); ++i)
        CHECK (order[i]->getExplicitFocusOrder() > order[i - 1]->getExplicitFocusOrder());
}

TEST_CASE ("The optional pieces set their own parameters: Ceiling, Dry and Wet as levels reading Off at a silent bottom, L as a switch")
{
    Footer host (true, comp1Extras());
    host.openPopover();
    auto& ceiling = *host.popover.ceilingKnob();
    ceiling.setValue (-6.0, juce::sendNotificationSync);
    CHECK_THAT (host.value (plugkit::test::TestProcessor::thresholdId), WithinAbs (-6.0, 1.0e-3));
    auto& dry = *host.popover.drySlider();
    dry.setValue (-12.0, juce::sendNotificationSync);
    CHECK_THAT (host.value (plugkit::test::TestProcessor::gainId), WithinAbs (-12.0, 1.0e-3));
    const auto readout = dry.readoutNow();
    CHECK (readout.left == "Gain");
    CHECK (readout.right == plugkit::ui::valueText::signedDb (-12.0));
    CHECK (dry.readout (-std::numeric_limits<double>::infinity()).right == "Off");
    auto& limiter = *host.popover.limiterToggle();
    CHECK_FALSE (limiter.getToggleState());
    limiter.setToggleState (true, juce::sendNotificationSync);
    CHECK (host.value (plugkit::test::TestProcessor::bypassId) == 1.0f);
    CHECK (limiter.getTooltip() == "Limiter: keeps the output from passing the Ceiling");
}

TEST_CASE ("Ceiling's ring shows the limiter's Gain Reduction the plugin gives, from the top of its range")
{
    double reduction = 0.0;
    Footer host (true, comp1Extras (&reduction));
    host.openPopover();
    auto* ring = host.popover.ceilingRing();
    REQUIRE (ring != nullptr);
    reduction = 8.0;
    harness::settleUntil ([ring] { return ring->shownDb() > 7.9; });
    CHECK (ring->shownDb() == Catch::Approx (8.0).margin (0.1));
    CHECK (ring->filledFrom() < 1.0);
    CHECK (ring->filledTo() == Catch::Approx (1.0));
}

TEST_CASE ("Without panRing, Output Pan is the slider under Output Gain and there is no ring")
{
    Footer host;
    CHECK (host.popover.outputPanRing() == nullptr);
    CHECK (host.has ("Output Pan"));
    CHECK (host.titled<juce::Slider> ("Output Pan").getY() > host.titled<juce::Button> ("Pan Mode").getBottom());
}

TEST_CASE ("With panRing, Output Pan is a ring on Output Gain, filled from 12 o'clock: no slider, the card a slider's row shorter, after Output Gain in Tab's order")
{
    const bool withMeterToggle = GENERATE (true, false);
    Footer slider (withMeterToggle);
    Footer host (withMeterToggle, {}, true);
    host.openPopover();
    auto* ring = host.popover.outputPanRing();
    REQUIRE (ring != nullptr);
    CHECK (ring->getStyle() == staple::ParameterRing::Style::hairline);
    CHECK (ring->getFill() == staple::ParameterRing::Fill::fromCentre);
    CHECK (host.titled<staple::Knob> ("Output Gain").getLook() == staple::Knob::Look::refined);
    CHECK (ring->getTitle() == "Output Pan");
    // The only control titled Output Pan is the ring.
    int pans = 0;
    for (auto* child : host.popover.getChildren())
        if (child->getTitle() == "Output Pan")
        {
            ++pans;
            CHECK (child == ring);
        }
    CHECK (pans == 1);
    auto& gain = host.titled<staple::Knob> ("Output Gain");
    CHECK (ring->getBounds() == gain.getBounds());
    CHECK (host.popover.getCardBounds().getWidth() == slider.popover.getCardBounds().getWidth());
    // The Pan slider's row and its gap go; the knob's row grows by the ring's reach above and below its face.
    const int reach = static_cast<int> (staple::ParameterRing::offset + staple::ParameterRing::lane / 2.0f);
    CHECK (host.popover.getCardBounds().getHeight()
           == slider.popover.getCardBounds().getHeight() - (12 + plugkit::ui::PopoverSlider::height) + 2 * reach);
    // The ring clear of the card's edge and of the toggles under it.
    auto& phase = host.titled<juce::Button> ("Phase Invert");
    const auto face = gain.getPosition().toFloat() + gain.getFaceCentre();
    const float outer = gain.getDiameter() / 2.0f + staple::ParameterRing::offset + staple::ParameterRing::lane / 2.0f;
    CHECK (face.y - outer >= host.popover.getCardBounds().getY() + 8);
    CHECK (face.y + outer < phase.getY());
    CHECK (host.popover.getCardBounds().contains (phase.getBounds()));
    // Tab: Output Gain, its ring, Pan Mode, then the toggles.
    std::vector<juce::Component*> order { &gain, ring, &host.titled<juce::Button> ("Pan Mode"), &phase, &host.titled<juce::Button> ("Auto Gain") };
    for (size_t i = 1; i < order.size(); ++i)
        CHECK (order[i]->getExplicitFocusOrder() > order[i - 1]->getExplicitFocusOrder());
}

TEST_CASE ("Output Pan defaults to the gain ring")
{
    const plugkit::ui::OutputPopover::Options options;
    CHECK (options.panRing);
}

TEST_CASE ("Output pan accepts its own direction labels and rejects malformed entries without a gesture")
{
    Footer host (true, {}, true);
    useChannels (host.processor, juce::AudioChannelSet::stereo());
    host.openPopover();
    harness::settle();
    auto& pan = *host.popover.outputPanRing();
    auto* access = pan.getAccessibilityHandler()->getValueInterface();
    REQUIRE (access != nullptr);
    const int before = host.undoSteps();
    pan.ringCommitTypedText ("40 L");
    CHECK_THAT (host.value ("output_pan"), WithinAbs (-40, 0.001));
    CHECK (pan.ringTextToType() == "40 L");
    CHECK (host.undoSteps() == before + 1);
    for (auto bad : { "", "Left", "40 M", "-40 R", "40 k", "10 dB", "1.2.3" })
    {
        pan.ringCommitTypedText (bad);
        access->setValueAsString (bad);
    }
    CHECK_THAT (host.value ("output_pan"), WithinAbs (-40, 0.001));
    CHECK (host.undoSteps() == before + 1);
    const auto spoken = access->getCurrentValueAsString();
    pan.ringCommitTypedText ("21,5% r");
    CHECK_THAT (host.value ("output_pan"), WithinAbs (21.5, 0.001));
    access->setValueAsString (spoken);
    CHECK_THAT (host.value ("output_pan"), WithinAbs (-40, 0.001));
    host.set ("pan_mode", 1.0f);
    harness::settle();
    REQUIRE (pan.typedValueHint);
    CHECK (pan.typedValueHint() == "Use M or S");
    pan.ringCommitTypedText ("60m");
    CHECK (pan.ringValue() == "60 M");
    access->setValueAsString ("25 S");
    CHECK (pan.ringValue() == "25 S");
    pan.ringCommitTypedText ("-15%");
    CHECK (pan.ringValue() == "15 M");
    pan.ringCommitTypedText ("centre");
    CHECK (pan.ringValue() == "Centre");
    CHECK_THAT (host.value ("output_gain"), WithinAbs (0, 0.001));
}

TEST_CASE ("Output pan help and the readout follow the active lane and return to gain")
{
    Footer host (true, {}, true);
    useChannels (host.processor, juce::AudioChannelSet::stereo());
    host.openPopover();
    harness::settle();
    auto& knob = host.titled<staple::Knob> ("Output Gain");
    auto& pan = *host.popover.outputPanRing();
    const auto centre = knob.getFaceCentre();
    const auto lane = centre.translated (0, -knob.getFaceRadius() - 5);
    knob.mouseEnter (harness::mouseEvent (knob, centre, {}));
    REQUIRE (knob.getKnobTooltip());
    CHECK (knob.pointerHelpTarget() == &knob);
    knob.mouseMove (harness::mouseEvent (knob, lane, {}));
    CHECK (knob.pointerHelpTarget() == &pan);
    CHECK (staple::helpAt (knob.getKnobTooltip()).title == "Output Pan");
    knob.mouseMove (harness::mouseEvent (knob, centre, {}));
    CHECK (staple::helpAt (knob.getKnobTooltip()).title == "Output Gain");
    pan.grabKeyboardFocus();
    CHECK (host.press (left));
    CHECK (knob.isRingLit());
    CHECK (knob.isTooltipShown());
    CHECK (knob.getKnobTooltip()->valueText() == "5 L");
    knob.grabKeyboardFocus();
    CHECK_FALSE (knob.isRingLit());
    CHECK (knob.pointerHelpTarget() == &knob);
}

TEST_CASE ("Output wheel targets the face, ring and footer independently with one undo step per notch")
{
    Footer host (true, {}, true);
    useChannels (host.processor, juce::AudioChannelSet::stereo());
    auto wheel = harness::wheelTurn();
    const auto fine = juce::ModifierKeys::shiftModifier;
    host.output.mouseWheelMove (harness::mouseEvent (host.output, {}, fine), wheel);
    CHECK_FALSE (host.popover.isOpen());
    CHECK_THAT (host.value ("output_gain"), WithinAbs (0.1, 0.001));
    host.openPopover();
    REQUIRE (host.settleUntil ([&] { return ! host.popover.isTransformed(); }));
    auto& knob = host.titled<staple::Knob> ("Output Gain");
    auto& pan = *host.popover.outputPanRing();
    const auto centre = knob.getFaceCentre();
    const auto lane = centre.translated (0, -knob.getFaceRadius() - 5);
    const auto before = host.undoSteps();
    const auto turn = [&] (juce::Point<float> p, juce::ModifierKeys mods = {}) {
        knob.mouseWheelMove (harness::mouseEvent (knob, p, mods), wheel);
    };
    turn (lane);
    CHECK_THAT (host.value ("output_pan"), WithinAbs (5, 0.001));
    CHECK_THAT (host.value ("output_gain"), WithinAbs (0.1, 0.001));
    CHECK (knob.isRingLit());
    CHECK (knob.pointerHelpTarget() == &pan);
    CHECK (knob.tooltipValue() == "5 R");
    CHECK (host.undoSteps() == before + 1);
    wheel.isReversed = true;
    turn (centre, fine | juce::ModifierKeys::altModifier);
    CHECK_THAT (host.value ("output_pan"), WithinAbs (4, 0.001));
    turn (centre);
    CHECK_FALSE (knob.isRingLit());
    CHECK_THAT (host.value ("output_gain"), WithinAbs (-0.9, 0.001));
    CHECK (host.undoSteps() == before + 3);

    wheel.isInertial = true;
    turn (centre);
    turn (lane);
    wheel.isInertial = false;
    wheel.deltaX = 0.4f;
    turn (centre);
    turn (lane);
    wheel.deltaX = 0;
    pan.setEnabled (false);
    turn (lane);
    pan.setEnabled (true);
    turn (centre, juce::ModifierKeys::leftButtonModifier);
    turn (centre, juce::ModifierKeys::ctrlModifier);
    REQUIRE (knob.keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
    turn (lane);
    turn (centre);
    CHECK (knob.getKnobTooltip()->isEditing());
    CHECK_THAT (host.value ("output_gain"), WithinAbs (-0.9, 0.001));
    CHECK_THAT (host.value ("output_pan"), WithinAbs (4, 0.001));
    CHECK (host.undoSteps() == before + 3);
}

TEST_CASE ("Output wheel scrolls through nested viewports and accumulates fine trackpad motion only on the intended control")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::Component page, fitted;
    juce::Viewport outer, inner;
    outer.setSize (300, 200);
    page.setSize (250, 600);
    outer.setViewedComponent (&page, false);
    inner.setSize (180, 155);
    page.addAndMakeVisible (inner);
    fitted.setSize (160, 140);
    inner.setViewedComponent (&fitted, false);
    staple::Knob knob (56, "Gain");
    fitted.addAndMakeVisible (knob);
    knob.setBounds (0, 0, 80, 80);
    knob.setRange (-20, 20);
    knob.setValue (0);
    knob.setArrowSteps (1, 0.1);
    auto wheel = harness::wheelTurn();
    wheel.deltaY = -0.1f;
    const auto turn = [&] (juce::ModifierKeys mods = {}) {
        knob.mouseWheelMove (harness::mouseEvent (knob, knob.getFaceCentre(), mods), wheel);
    };
    turn();
    CHECK (outer.getViewPositionY() > 0);
    CHECK_THAT (knob.getValue(), WithinAbs (0, 0.001));
    const int scroll = outer.getViewPositionY();
    wheel.isSmooth = true;
    wheel.deltaY = 0.06f;
    turn (juce::ModifierKeys::shiftModifier);
    CHECK_THAT (knob.getValue(), WithinAbs (0, 0.001));
    turn (juce::ModifierKeys::shiftModifier);
    CHECK_THAT (knob.getValue(), WithinAbs (0.1, 0.001));
    CHECK (outer.getViewPositionY() == scroll);
}

TEST_CASE ("Output keyboard entry targets the focused knob or ring and returns focus after Enter or Escape")
{
    Footer host (true, {}, true);
    useChannels (host.processor, juce::AudioChannelSet::stereo());
    host.openPopover();
    REQUIRE (host.settleUntil ([&] { return ! host.popover.isTransformed(); }));
    auto& gain = host.titled<staple::Knob> ("Output Gain");
    auto& pan = *host.popover.outputPanRing();
    const juce::KeyPress enter (juce::KeyPress::returnKey);
    const auto start = [&] (juce::Component& target, const juce::KeyPress& key) {
        target.grabKeyboardFocus();
        REQUIRE (host.press (key));
        auto* tip = gain.getKnobTooltip();
        REQUIRE (tip != nullptr);
        REQUIRE (tip->isEditing());
        CHECK (tip->titleText() == target.getTitle());
        CHECK (gain.isRingLit() == (&target == &pan));
        REQUIRE (tip->getEditor()->hasKeyboardFocus (false));
        return tip->getEditor();
    };
    const auto lane = gain.getFaceCentre().translated (0, -gain.getFaceRadius() - 5);
    gain.mouseEnter (harness::mouseEvent (gain, lane, {}));
    host.set ("output_gain", -6.253f);
    const auto before = host.undoSteps();
    start (gain, enter);
    REQUIRE (host.press (enter));
    CHECK (gain.hasKeyboardFocus (false));
    CHECK_THAT (host.value ("output_gain"), WithinAbs (-6.253, 0.0001));
    CHECK (host.undoSteps() == before);
    auto* retry = start (gain, enter);
    retry->setText ("3 kHz");
    REQUIRE (host.press (enter));
    REQUIRE (gain.getKnobTooltip()->getEditor() == retry);
    CHECK (retry->getHighlightedText() == "3 kHz");
    CHECK (retry->hasKeyboardFocus (false));
    CHECK (retry->getTitle().contains ("Enter dB"));
    CHECK (host.undoSteps() == before);
    CHECK_THAT (host.value ("output_gain"), WithinAbs (-6.253, 0.0001));
    retry->insertTextAtCaret ("-12.5 dB");
    REQUIRE (host.press (enter));
    CHECK (gain.hasKeyboardFocus (false));
    CHECK_THAT (host.value ("output_gain"), WithinAbs (-12.5, 0.001));
    CHECK (host.undoSteps() == before + 1);
    gain.mouseMove (harness::mouseEvent (gain, gain.getFaceCentre(), {}));
    start (pan, enter)->setText ("25 R");
    REQUIRE (host.press (escape));
    CHECK (pan.hasKeyboardFocus (false));
    CHECK (host.popover.isOpen());
    CHECK_THAT (host.value ("output_pan"), WithinAbs (0, 0.001));
    CHECK (host.undoSteps() == before + 1);
    auto* panField = start (pan, juce::KeyPress (juce::KeyPress::F2Key));
    auto delayedLoss = panField->onFocusLost;
    panField->setText ("35 M");
    REQUIRE (host.press (enter));
    REQUIRE (gain.getKnobTooltip()->getEditor() == panField);
    CHECK (panField->getHighlightedText() == "35 M");
    CHECK (panField->hasKeyboardFocus (false));
    CHECK (panField->getTitle().contains ("Use L or R"));
    CHECK (gain.isRingLit());
    CHECK (host.undoSteps() == before + 1);
    panField->insertTextAtCaret ("35 L");
    REQUIRE (host.press (enter));
    CHECK (pan.hasKeyboardFocus (false));
    CHECK_THAT (host.value ("output_pan"), WithinAbs (-35, 0.001));
    CHECK (host.undoSteps() == before + 2);
    auto* gainField = start (gain, enter);
    gainField->setText ("9");
    // The harness runs timers only. Deliver the queued JUCE focus callbacks explicitly.
    delayedLoss();
    REQUIRE (gain.getKnobTooltip()->getEditor() == gainField);
    pan.grabKeyboardFocus();
    gainField->onFocusLost();
    CHECK (pan.hasKeyboardFocus (false));
    CHECK_FALSE (gain.getKnobTooltip()->isEditing());
    CHECK_THAT (host.value ("output_gain"), WithinAbs (-12.5, 0.001));
    CHECK (host.undoSteps() == before + 2);
}

TEST_CASE ("Output gain rejects malformed values and unrelated units without moving gain or starting an edit")
{
    Footer host (true, {}, true);
    host.openPopover();
    auto& gain = host.titled<staple::Knob> ("Output Gain");
    host.set ("output_gain", -9.0f);
    const auto before = host.undoSteps();
    for (auto text : { "two", "4 kHz", "-6 dBFS", "7k", "1.2.3", "+inf", "NaN", "9%", "12 s", "--3" })
        CHECK_FALSE (gain.commitTypedText (text));
    CHECK_THAT (gain.getValue(), WithinAbs (-9, 0.001));
    CHECK (host.undoSteps() == before);
    CHECK (gain.commitTypedText ("-inf dB"));
    CHECK_THAT (gain.getValue(), WithinAbs (gain.getMinimum(), 0.001));
    CHECK (gain.commitTypedText ("-3,25 dB"));
    CHECK_THAT (gain.getValue(), WithinAbs (-3.25, 0.001));
}

TEST_CASE ("Output pan readout stays attached while typing and an outside click still dismisses the panel")
{
    Footer host (true, {}, true);
    useChannels (host.processor, juce::AudioChannelSet::stereo());
    host.openPopover();
    REQUIRE (host.settleUntil ([&] { return ! host.popover.isTransformed(); }));
    auto& knob = host.titled<staple::Knob> ("Output Gain");
    const auto lane = knob.getFaceCentre().translated (0, -knob.getFaceRadius() - 5);
    knob.mouseEnter (harness::mouseEvent (knob, lane, {}));
    auto* tip = knob.getKnobTooltip();
    REQUIRE (tip);
    CHECK (host.inEditor (*tip).getBottom() < host.inEditor (knob).getY());
    const auto at = tip->getLocalBounds().toFloat().getCentre();
    host.popover.mouseDown (harness::mouseEvent (*tip, at, juce::ModifierKeys::leftButtonModifier));
    REQUIRE (host.popover.isOpen());
    tip->mouseDoubleClick (harness::mouseEvent (*tip, at, juce::ModifierKeys::leftButtonModifier, at, 2));
    auto* field = tip->getEditor();
    REQUIRE (field);
    host.popover.mouseDown (harness::mouseEvent (*field, { 2, 2 }, juce::ModifierKeys::leftButtonModifier));
    REQUIRE (host.popover.isOpen());
    field->setText ("35 L");
    CHECK (field->keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK_THAT (host.value ("output_pan"), WithinAbs (-35, 0.001));
    CHECK (host.popover.isOpen());
    host.popover.mouseDown (harness::mouseEvent (host.footer, { 20, 20 }, juce::ModifierKeys::leftButtonModifier));
    CHECK_FALSE (host.popover.isOpen());
}

TEST_CASE ("The pan ring sets Output Pan, steps 5 a key, reads Pan Mode's sides, and is disabled on mono")
{
    Footer host (true, {}, true);
    useChannels (host.processor, juce::AudioChannelSet::stereo());
    host.openPopover();
    harness::settle();
    auto& ring = *host.popover.outputPanRing();
    CHECK (ring.isEnabled());
    CHECK (host.popover.panReadout() == "Centre");
    host.set ("output_pan", 40.0f);
    CHECK_THAT (ring.getValue(), WithinAbs (40.0, 1.0e-3));
    CHECK (ring.ringValue() == "40 R");
    CHECK (host.popover.panReadout() == "40 R");
    CHECK (ring.filled().getStart() == Catch::Approx (0.5));
    CHECK (ring.filled().getEnd() > 0.5);
    host.set ("pan_mode", 1.0f);
    harness::settle();
    CHECK (ring.ringValue() == "40 S");
    ring.grabKeyboardFocus();
    CHECK (host.press (left));
    CHECK_THAT (host.value ("output_pan"), WithinAbs (35.0, 1.0e-3));
    host.set ("output_pan", -20.0f);
    CHECK (ring.ringValue() == "20 M");
    CHECK (ring.filled().getEnd() == Catch::Approx (0.5));

    useChannels (host.processor, juce::AudioChannelSet::mono());
    host.settle (300);
    CHECK_FALSE (ring.isEnabled());
    CHECK_FALSE (host.titled<juce::Button> ("Pan Mode").isEnabled());
}

// Input Gain and Input Pan on the test processor's own parameters, standing in for reverb1's: Gain as Input Gain, Mix
// as Input Pan.
plugkit::ui::OutputPopoverInput reverb1Input()
{
    return { plugkit::test::TestProcessor::gainId, plugkit::test::TestProcessor::mixId };
}

TEST_CASE ("Without an Input the popover has no Input Gain knob or Input Pan ring, and its size is unchanged")
{
    Footer host;
    CHECK (host.popover.inputGainKnob() == nullptr);
    CHECK (host.popover.inputPanRing() == nullptr);
    host.openPopover();
    CHECK (host.popover.getCardBounds().getWidth() == 176);
}

TEST_CASE ("With an Input, Input Gain sits left of Output Gain with Input Pan on its ring, first in Tab's order, the card a column wider")
{
    const bool panRing = GENERATE (false, true);
    Footer plain (true, {}, panRing);
    Footer host (true, {}, panRing, reverb1Input());
    host.openPopover();
    plain.openPopover();
    auto* input = host.popover.inputGainKnob();
    auto* ring = host.popover.inputPanRing();
    REQUIRE (input != nullptr);
    REQUIRE (ring != nullptr);
    CHECK (input->getLook() == staple::Knob::Look::refined);
    CHECK (input->getTitle() == "Gain");
    CHECK (ring->getTitle() == "Mix");
    CHECK (ring->getStyle() == staple::ParameterRing::Style::hairline);
    CHECK (ring->getFill() == staple::ParameterRing::Fill::fromCentre);
    CHECK (ring->getBounds() == input->getBounds());
    auto& gain = host.titled<staple::Knob> ("Output Gain");
    auto& panMode = host.titled<juce::Button> ("Pan Mode");
    // A column more, a little wider for the rings to keep clear of each other.
    CHECK (host.popover.getCardBounds().getWidth() == plain.popover.getCardBounds().getWidth() + 72);
    const float reach = gain.getDiameter() / 2.0f + staple::ParameterRing::offset + staple::ParameterRing::lane / 2.0f;
    CHECK ((gain.getPosition().toFloat() + gain.getFaceCentre()).x - (input->getPosition().toFloat() + input->getFaceCentre()).x > 2.0f * reach);
    CHECK (input->getBounds().getCentreY() == gain.getBounds().getCentreY());
    CHECK (input->getX() < gain.getX());
    CHECK (panMode.getX() >= gain.getX() + juce::roundToInt (gain.getFaceCentre().x) + 32);
    // The ring clear of the card, the knobs named under them.
    const auto face = input->getPosition().toFloat() + input->getFaceCentre();
    const float outer = input->getDiameter() / 2.0f + staple::ParameterRing::offset + staple::ParameterRing::lane / 2.0f;
    CHECK (face.y - outer >= host.popover.getCardBounds().getY() + 8);
    CHECK (face.x - outer >= host.popover.getCardBounds().getX() + 8);
    CHECK (host.popover.getCardBounds().getHeight() > plain.popover.getCardBounds().getHeight());
    // Tab: Input Gain, its ring, then Output Gain.
    CHECK (input->getExplicitFocusOrder() < ring->getExplicitFocusOrder());
    CHECK (ring->getExplicitFocusOrder() < gain.getExplicitFocusOrder());
}

TEST_CASE ("Input Gain and its ring set their own parameters, the ring reading L and R")
{
    Footer host (true, {}, false, reverb1Input());
    useChannels (host.processor, juce::AudioChannelSet::stereo());
    host.openPopover();
    harness::settle();
    host.set ("gain", 6.0f);
    CHECK_THAT (host.popover.inputGainKnob()->getValue(), WithinAbs (6.0, 1.0e-3));
    auto& ring = *host.popover.inputPanRing();
    host.set ("mix", 40.0f);
    CHECK_THAT (ring.getValue(), WithinAbs (40.0, 1.0e-3));
    CHECK (ring.ringValue() == "40 R");
    CHECK (ring.keyPressed (left));
    CHECK_THAT (host.value ("mix"), WithinAbs (35.0, 1.0e-3));
}

TEST_CASE ("Output popover snapshots: with Output Pan's slider, with its ring, and with an Input", "[.screens]")
{
    for (const bool panRing : { false, true })
    {
        Footer host (true, {}, panRing);
        useChannels (host.processor, juce::AudioChannelSet::stereo());
        host.set ("output_gain", -3.0f);
        host.set ("output_pan", 30.0f);
        host.openPopover();
        harness::settle (300);
        harness::writeSnapshot (host.popover, panRing ? "output-popover-pan-ring" : "output-popover-pan-slider");
    }
    // With an Input before Output Gain, and Output Pan's ring.
    Footer host (true, {}, true, reverb1Input());
    useChannels (host.processor, juce::AudioChannelSet::stereo());
    host.set ("gain", 4.0f);
    host.set ("mix", 60.0f);
    host.set ("output_gain", -3.0f);
    host.set ("output_pan", -20.0f);
    host.openPopover();
    harness::settle (300);
    harness::writeSnapshot (host.popover, "output-popover-input");
}

TEST_CASE ("Output popover pieces alone: Dry without Wet adds neither, Dry and Wet keep the plain width with their own tooltips")
{
    int plainHeight = 0;
    {
        Footer plain;
        plainHeight = plain.popover.getCardBounds().getHeight();
    }
    {
        plugkit::ui::OutputExtras extras;
        extras.dry = plugkit::test::TestProcessor::gainId;
        Footer host (true, std::move (extras));
        CHECK (host.popover.drySlider() == nullptr);
        CHECK (host.popover.wetSlider() == nullptr);
        CHECK (host.popover.getCardBounds().getWidth() == 176);
        CHECK (host.popover.getCardBounds().getHeight() == plainHeight);
    }
    {
        plugkit::ui::OutputExtras extras;
        extras.dry = plugkit::test::TestProcessor::gainId;
        extras.wet = plugkit::test::TestProcessor::depthId;
        Footer host (true, std::move (extras));
        REQUIRE (host.popover.drySlider() != nullptr);
        REQUIRE (host.popover.wetSlider() != nullptr);
        CHECK (host.popover.drySlider()->getTooltip() == "Dry: the unprocessed signal's level, summed with Wet for parallel processing. Double-click for Off");
        CHECK (host.popover.wetSlider()->getTooltip() == "Wet: the processed signal's level. Double-click for 0 dB");
        CHECK (host.popover.ceilingKnob() == nullptr);
        CHECK (host.popover.limiterToggle() == nullptr);
        CHECK (host.popover.getCardBounds().getWidth() == 176);
        CHECK (host.popover.getCardBounds().getHeight() == plainHeight + 2 * plugkit::ui::PopoverSlider::height + 20);
    }
}

TEST_CASE ("Output popover pieces alone: a Ceiling without a ring, and L alone with the plugin's tooltip")
{
    int plainHeight = 0;
    {
        Footer plain;
        plainHeight = plain.popover.getCardBounds().getHeight();
    }
    {
        plugkit::ui::OutputExtras extras;
        extras.ceiling = plugkit::test::TestProcessor::thresholdId;
        Footer host (true, std::move (extras));
        CHECK (host.popover.ceilingKnob() != nullptr);
        CHECK (host.popover.ceilingRing() == nullptr);
        CHECK (host.popover.drySlider() == nullptr);
        CHECK (host.popover.wetSlider() == nullptr);
        CHECK (host.popover.limiterToggle() == nullptr);
        CHECK (host.popover.getCardBounds().getWidth() == 232);
        CHECK (host.popover.getCardBounds().getHeight() == plainHeight + staple::LabelledKnob::gap + staple::LabelledKnob::labelHeight);
    }
    {
        plugkit::ui::OutputExtras extras;
        extras.limiter = plugkit::test::TestProcessor::bypassId;
        extras.limiterTooltip = "Limiter: the plugin's own words";
        Footer host (true, std::move (extras));
        REQUIRE (host.popover.limiterToggle() != nullptr);
        CHECK (host.popover.limiterToggle()->getTooltip() == "Limiter: the plugin's own words");
        CHECK (host.popover.ceilingKnob() == nullptr);
        CHECK (host.popover.getCardBounds().getWidth() == 176);
        CHECK (host.popover.getCardBounds().getHeight() == plainHeight);
    }
}
