// The suite's control row, lifted from gate1 and delay1 (gate1 at bb30112, delay1 at 7ada278): the labelled knob, the
// hero control, the pill button, the segmented switch and the control slab, against plugkit's test editor
// (TestProcessor.h), its Gain standing in for a knob's parameter and its Stereo Placement for a switch's choices. Their
// cases in each plugin's editor (gate1's Gate Mode, delay1's Trail and Field) stay in the plugin.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/TimeEffectActions.h"
#include "plugkit/ui/TimeEffectView.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/LookAndFeel.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/ControlSlab.h"
#include "plugkit/ui/staple/controls/HeroControl.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/PillButton.h"
#include "plugkit/ui/staple/controls/SegmentedSwitch.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <vector>

using plugkit::test::TestProcessor;

namespace
{

// The test editor with the control under test added to it.
struct Editor : harness::OpenEditor<TestProcessor>
{
    template <typename T>
    T& add (std::unique_ptr<T> made, juce::Rectangle<int> bounds)
    {
        auto& component = *made;
        editor->addAndMakeVisible (component);
        component.setBounds (bounds);
        owned.push_back (std::move (made));
        return component;
    }

    ~Editor()
    {
        for (auto& c : owned)
            editor->removeChildComponent (c.get());
        owned.clear();
    }

    std::vector<std::unique_ptr<juce::Component>> owned;
};

} // namespace

TEST_CASE ("A labelled knob is named for its parameter, reads its value as told, and reads Off, dimmed, while off says so")
{
    Editor host;
    auto& knob = host.add (std::make_unique<staple::LabelledKnob> (host.parameter (TestProcessor::gainId), "Gain", 36.0f,
                                                                   [] (double plain) { return juce::String (plain, 1) + " dB"; }),
                           { 10, 10, 90, 100 });
    CHECK (knob.getName() == "Gain");
    CHECK (knob.knob().getTitle() == "Gain");
    host.set (TestProcessor::gainId, 6.0f);
    host.settle();
    CHECK (knob.valueText() == "6.0 dB");

    bool off = true;
    knob.off = [&off] { return off; };
    CHECK (knob.valueText() == "Off");
    off = false;
    knob.text = [] { return juce::String ("Custom"); };
    CHECK (knob.valueText() == "Custom");
}

TEST_CASE ("A labelled knob shows only its name, under the knob; its value is in its Knob Readout and its hint is its help")
{
    Editor host;
    auto& knob = host.add (std::make_unique<staple::LabelledKnob> (host.parameter (TestProcessor::gainId), "Gain", 36.0f,
                                                                   [] (double plain) { return juce::String (plain, 1) + " dB"; }, "How loud"),
                           { 10, 10, 90, 100 });
    host.set (TestProcessor::gainId, 6.0f);
    host.settle();
    // Name under the knob, as eq1's Band panel has it, and nothing more.
    CHECK (knob.idealHeight() == knob.knob().getIdealSize() + staple::LabelledKnob::gap + staple::LabelledKnob::labelHeight);
    CHECK (knob.labelTop() == knob.knob().getBottom() + staple::LabelledKnob::gap);
    // The Readout reads as the knob's words: its reading, then Off while off says so.
    CHECK (knob.knob().tooltipValue() == "6.0 dB");
    knob.off = [] { return true; };
    CHECK (knob.knob().tooltipValue() == "Off");
    // Its hint is help, named by the parameter, for the help strip; no hover tooltip repeats the name.
    CHECK (staple::helpAt (&knob.knob()) == staple::Help { "Gain", "How loud" });
    CHECK (knob.knob().getTooltip().isEmpty());
    knob.setHint ("Louder or softer");
    CHECK (staple::helpAt (&knob.knob()).text == "Louder or softer");
    auto& gain = host.parameter (TestProcessor::gainId);
    auto& plain = host.add (std::make_unique<staple::LabelledKnob> (gain, "Gain", 36.0f), { 110, 10, 90, 100 });
    CHECK (plain.valueText() == gain.getText (gain.getValue(), 64));
    CHECK (staple::helpAt (&plain.knob()).isEmpty());
}

TEST_CASE ("A hero control shows its title under the knob; its value is in its Knob Readout and its hint is its help")
{
    Editor host;
    auto& hero = host.add (std::make_unique<staple::HeroControl> ("Threshold", "Where it opens", 72.0f), { 10, 10, 156, 160 });
    hero.setValueText ("-40 dB");
    hero.setEnds ("Tight", "Natural");
    CHECK (hero.valueText() == "-40 dB");
    CHECK (hero.knob().tooltipValue() == "-40 dB");
    CHECK (hero.hintText() == "Where it opens");
    CHECK (staple::helpAt (&hero.knob()) == staple::Help { "Threshold", "Where it opens" });
    CHECK (hero.titleTop() == hero.knob().getIdealSize() + staple::HeroControl::gap);
    CHECK (hero.idealHeight() == hero.titleTop() + staple::HeroControl::titleHeight);
}

namespace
{
// Whether two images hold the same pixels.
bool samePixels (const juce::Image& a, const juce::Image& b)
{
    for (int y = 0; y < a.getHeight(); ++y)
        for (int x = 0; x < a.getWidth(); ++x)
            if (a.getPixelAt (x, y) != b.getPixelAt (x, y))
                return false;
    return true;
}
} // namespace

TEST_CASE ("A knob its plugin attaches itself draws its name as a labelled knob and a hero control do, with paintKnobName")
{
    Editor host;
    auto& knob = host.add (std::make_unique<staple::LabelledKnob> (host.parameter (TestProcessor::gainId), "Gain", 36.0f,
                                                                   [] (double plain) { return juce::String (plain, 1) + " dB"; }, "How loud"),
                           { 10, 10, 90, 120 });
    host.settle();
    const auto bounds = knob.getLocalBounds();
    const auto drawn = harness::paintImage (bounds.getWidth(), bounds.getHeight(), [&] (juce::Graphics& g) { knob.paint (g); });
    const auto painted = harness::paintImage (bounds.getWidth(), bounds.getHeight(), [&] (juce::Graphics& g) {
        staple::paintKnobName (g, { "Gain" }, bounds.withTop (knob.labelTop()).withHeight (staple::LabelledKnob::labelHeight));
    });
    CHECK (samePixels (drawn, painted));

    auto& hero = host.add (std::make_unique<staple::HeroControl> ("Comp", "How much it squeezes", 72.0f), { 110, 10, 156, 180 });
    const auto heroDrawn = harness::paintImage (hero.getWidth(), hero.getHeight(), [&] (juce::Graphics& g) { hero.paint (g); });
    const auto heroPainted = harness::paintImage (hero.getWidth(), hero.getHeight(), [&] (juce::Graphics& g) {
        staple::paintKnobName (g, { "Comp", true, staple::KnobName::Size::hero },
                               hero.getLocalBounds().withTop (hero.titleTop()).withHeight (staple::HeroControl::titleHeight));
    });
    CHECK (samePixels (heroDrawn, heroPainted));
}

// The hero control's edges: its name and its knob's name and title are its title, its knob's arc is curveMain,
// a later hint replaces the first, and its knob sits square and centred over its title.
TEST_CASE ("A hero control is named and titled for its title, draws its arc in curveMain, takes a later hint, and sits its knob over its title")
{
    Editor host;
    auto& hero = host.add (std::make_unique<staple::HeroControl> ("Threshold", "Where it opens", 72.0f), { 10, 10, 156, 160 });
    CHECK (hero.getName() == "Threshold");
    CHECK (hero.knob().getName() == "Threshold");
    CHECK (hero.knob().getTitle() == "Threshold");
    CHECK (hero.knob().getArcColour() == staple::tokens::colour::curveMain);
    hero.setHint ("Opens later");
    CHECK (hero.hintText() == "Opens later");
    const auto k = hero.knob().getBounds();
    const int side = hero.knob().getIdealSize();
    CHECK (k.getY() == hero.knobTop());
    CHECK (k.getWidth() == side);
    CHECK (k.getHeight() == side);
    CHECK (std::abs (2 * k.getX() + side - hero.getWidth()) <= 1);
    CHECK (k.getBottom() + staple::HeroControl::gap == hero.titleTop());
}

TEST_CASE ("A pill button is titled with its name, takes focus, and is as wide as its text and its padding")
{
    Editor host;
    auto& pill = host.add (std::make_unique<staple::PillButton> ("Freeze", staple::tokens::colour::freeze),
                           { 10, 10, 100, staple::PillButton::height });
    CHECK (pill.getTitle() == "Freeze");
    CHECK (pill.getWantsKeyboardFocus());
    CHECK (pill.idealWidth() > 2 * staple::tokens::controls::pillPadding);
}

TEST_CASE ("A compact pill button is a Segmented Switch's height, with room for its icon, and still lit while on")
{
    Editor host;
    auto& pill = host.add (std::make_unique<staple::PillButton> ("Freeze", staple::tokens::colour::freeze),
                           { 10, 10, 100, staple::PillButton::compactHeight });
    const int standard = pill.idealWidth();
    pill.setCompact (staple::Icon::freeze);
    CHECK (pill.isCompact());
    CHECK (staple::PillButton::compactHeight == staple::tokens::controls::switchHeight);
    CHECK (pill.idealWidth() > 0);
    CHECK (pill.idealWidth() < standard + 20);
    pill.setCompact (std::nullopt);
    const int withoutIcon = pill.idealWidth();
    pill.setCompact (staple::Icon::freeze);
    CHECK (pill.idealWidth() == withoutIcon + 17);
}

namespace
{
template <typename Toggle>
void checkHoldGesture (Toggle& button)
{
    button.setClickingTogglesState (true);
    int clicks = 0;
    button.onClick = [&clicks] { ++clicks; };
    // A left-button press and its release, ms after it.
    const auto centre = button.getLocalBounds().getCentre().toFloat();
    const auto press = [&] { button.mouseDown (harness::mouseEvent (button, centre, juce::ModifierKeys::leftButtonModifier)); };
    const auto release = [&] (int ms)
    {
        const auto downAt = juce::Time::getCurrentTime();
        const auto upAt = downAt + juce::RelativeTime::milliseconds (ms);
        button.mouseUp ({ juce::Desktop::getInstance().getMainMouseSource(), centre, {}, juce::MouseInputSource::defaultPressure,
                        juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation,
                        juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY, &button, &button, upAt, centre,
                        downAt, 1, false });
    };
    const int hold = staple::tokens::controls::momentaryHoldMs;

    // Off by default: a press does nothing until the release, as any button.
    CHECK_FALSE (button.hasMomentaryHold());
    press();
    CHECK_FALSE (button.getToggleState());
    CHECK (clicks == 0);
    button.mouseUp (harness::mouseEvent (button, centre));
    button.setToggleState (false, juce::dontSendNotification);
    clicks = 0;

    button.setMomentaryHold (true);
    // A quick click: on at the press, and it stays on.
    press();
    CHECK (button.getToggleState());
    CHECK (button.isHeldOn());
    CHECK (clicks == 1);
    release (hold / 2);
    CHECK (button.getToggleState());
    CHECK_FALSE (button.isHeldOn());
    CHECK (clicks == 1);

    // Pressed while on, a click turns it off as any toggle.
    button.mouseDown (harness::mouseEvent (button, centre, juce::ModifierKeys::leftButtonModifier));
    CHECK_FALSE (button.isHeldOn());
    button.setToggleState (false, juce::sendNotification);
    clicks = 0;

    // Held past the hold time: on while held, off on release.
    press();
    CHECK (button.getToggleState());
    release (hold + 50);
    CHECK_FALSE (button.getToggleState());
    CHECK (clicks == 2);
    button.onClick = nullptr;
}
} // namespace

TEST_CASE ("A pill button with momentary hold latches on a quick click and lets go after a long press")
{
    Editor host;
    auto& pill = host.add (std::make_unique<staple::PillButton> ("Freeze", staple::tokens::colour::freeze),
                           { 10, 10, 100, staple::PillButton::compactHeight });
    checkHoldGesture (pill);
}

TEST_CASE ("Freeze uses the same click and hold gesture on a named toolbar icon")
{
    using View = plugkit::ui::TimeEffectView;
    Editor host;
    const juce::Rectangle<int> selector { 12, 10, 152, 22 };
    auto& button = host.add (std::make_unique<staple::IconButton> ("Freeze", staple::Icon::freeze), View::freezeBounds (selector));
    checkHoldGesture (button);
    button.setMomentaryHold (false);
    View::configureFreeze (button, "Hold the tail.");
    CHECK (button.hasMomentaryHold());
    CHECK (button.getTitle() == "Freeze");
    CHECK (button.getIcon() == staple::Icon::freeze);
    CHECK (button.getBounds().getCentreY() == selector.getCentreY());
    CHECK (button.getX() == View::afterSwitch (selector.getRight()));
    CHECK (button.getWidth() == 26);
    CHECK (button.getHeight() == 26);

}

TEST_CASE ("A segmented switch on a choice parameter writes a pick as one undo step and follows the host")
{
    Editor host;
    auto& history = host.processor.editHistory();
    auto& sw = host.add (std::make_unique<staple::SegmentedSwitch> (host.parameter (TestProcessor::placementId)),
                         { 10, 10, 400, staple::SegmentedSwitch::height });
    CHECK (sw.getTitle() == "Stereo Placement");
    const auto track = [&] { return sw.createComponentSnapshot (sw.getLocalBounds()).getPixelAt (6, 5); };
    CHECK (track().getAlpha() > 0);
    sw.setNavigation (true);
    CHECK (track().getAlpha() == 0);
    CHECK (sw.segment (2).getTitle() == TestProcessor::placementNames()[2]);
    const int steps = history.undoSteps();

    sw.segment (2).onClick();
    host.settle();
    CHECK (juce::roundToInt (host.value (TestProcessor::placementId)) == 2);
    CHECK (sw.chosen() == 2);
    CHECK (sw.segment (2).getToggleState());
    CHECK (history.undoSteps() == steps + 1);

    host.set (TestProcessor::placementId, 4.0f);
    CHECK (host.settleUntil ([&] { return sw.chosen() == 4; }));
}

TEST_CASE ("A segmented switch inherits the editor surface and dims its selection when disabled")
{
    juce::ScopedJuceInitialiser_GUI init;
    staple::LookAndFeel look;
    look.setRefinedSurfaces (true);
    look.setColour (staple::LookAndFeel::fillId, juce::Colour (0xff124829));
    staple::SegmentedSwitch sw ("View", { "Trail", "Field" }, [] (int) {});
    sw.setLookAndFeel (&look);
    sw.setSize (200, staple::SegmentedSwitch::height);
    const auto face = [&] { return sw.createComponentSnapshot (sw.getLocalBounds()).getPixelAt (16, sw.getHeight() / 2); };
    // View navigation is transparent. A choice on the same control uses a quiet track.
    CHECK (face().getAlpha() == 0);
    sw.setNavigation (false);
    const auto enabled = face();
    CHECK (enabled.getGreen() > enabled.getRed() + 20);
    sw.setEnabled (false);
    CHECK (face().getAlpha() < enabled.getAlpha());
    sw.setLookAndFeel (nullptr);
}

TEST_CASE ("The segmented switch accent sits below the active label and follows selection")
{
    juce::ScopedJuceInitialiser_GUI init;
    staple::SegmentedSwitch sw ("View", { "Level", "Detector" }, [] (int) {});
    sw.setRefined (true);
    sw.setSize (sw.idealWidth(), staple::SegmentedSwitch::height);
    sw.setColour (staple::LookAndFeel::accentId, juce::Colours::limegreen);
    const auto hasAccent = [&] (int index, bool top = false) {
        const auto area = sw.segment (index).getBounds();
        const auto pixel = sw.createComponentSnapshot (sw.getLocalBounds()).getPixelAt (
            area.getCentreX(), top ? area.getY() : area.getBottom() - 1);
        return pixel.getGreen() > pixel.getRed() + 60;
    };
    CHECK (hasAccent (0));
    CHECK_FALSE (hasAccent (0, true));
    CHECK_FALSE (hasAccent (1));
    sw.setChosen (1);
    CHECK_FALSE (hasAccent (0));
    CHECK (hasAccent (1));
    CHECK_FALSE (hasAccent (1, true));
}

TEST_CASE ("A segmented switch on plain choices calls picked and shows what its owner sets")
{
    Editor host;
    int picked = -1;
    auto& sw = host.add (std::make_unique<staple::SegmentedSwitch> ("View", juce::StringArray { "Trail", "Field" },
                                                                    [&picked] (int index) { picked = index; }),
                         { 10, 10, 200, staple::SegmentedSwitch::height });
    CHECK (sw.chosen() == 0);
    sw.segment (1).onClick();
    host.settle();
    CHECK (picked == 1);
    CHECK (sw.chosen() == 1);
    sw.setChosen (0);
    CHECK (sw.segment (0).getToggleState());
    CHECK (sw.idealWidth() > 0);
}

// The edges of setChosen on a plain switch: it clamps, never calls picked, and says what it draws by itself.
TEST_CASE ("A segmented switch clamps what it is set to without calling picked, and splits its width evenly")
{
    Editor host;
    int calls = 0;
    auto& sw = host.add (std::make_unique<staple::SegmentedSwitch> ("View", juce::StringArray { "A", "Wide choice", "B" },
                                                                     [&calls] (int) { ++calls; }),
                         { 10, 10, 400, staple::SegmentedSwitch::height });
    sw.setChosen (-1);
    CHECK (sw.chosen() == 0);
    CHECK (sw.segment (0).getToggleState());
    CHECK_FALSE (sw.segment (1).getToggleState());
    CHECK_FALSE (sw.segment (2).getToggleState());
    sw.setChosen (99);
    CHECK (sw.chosen() == 2);
    CHECK_FALSE (sw.segment (0).getToggleState());
    CHECK_FALSE (sw.segment (1).getToggleState());
    CHECK (sw.segment (2).getToggleState());
    CHECK (calls == 0);
    CHECK (sw.segment (1).getTooltip() == "View: Wide choice");
    CHECK (sw.idealWidth() == 3 * (staple::textWidth (staple::font (staple::tokens::size::fs3, staple::Weight::semiBold), "Wide choice") + 2 * staple::tokens::controls::segmentPadding) + 4);
    CHECK (sw.segment (0).getBounds() == juce::Rectangle<int> (2, 2, 132, 22));
    CHECK (sw.segment (2).getBounds() == juce::Rectangle<int> (266, 2, 132, 22));
}

TEST_CASE ("A floating control slab sits centred on the bottom, as wide as its controls, and the display runs behind its bell")
{
    using staple::ControlSlab;
    const juce::Rectangle<int> body { 14, 66, 1172, 600 };
    const auto slab = ControlSlab::floatingBounds (body, 700, 120);
    CHECK (slab.getWidth() == 700 + 2 * ControlSlab::paddingSide);
    CHECK (slab.getHeight() == ControlSlab::bell + ControlSlab::paddingTop + 120 + ControlSlab::paddingBottom);
    CHECK (slab.getBottom() == body.getBottom());
    CHECK (slab.getCentreX() == body.getCentreX());
    // Never wider than the body.
    CHECK (ControlSlab::floatingBounds (body, 2000, 120).getWidth() == body.getWidth());
    // The controls take the slab's inside, under the bell.
    CHECK (ControlSlab::contentArea (slab) == juce::Rectangle<int> (slab.getX() + ControlSlab::paddingSide, slab.getY() + ControlSlab::bell + ControlSlab::paddingTop, 700, 120));
    // The display above ends underBell past the bell's foot.
    CHECK (ControlSlab::displayBottom (slab) == slab.getY() + ControlSlab::bell + ControlSlab::underBell);
    // And the slab covers that much of its bottom, from the bell's top.
    CHECK (ControlSlab::displayBottom (slab) - ControlSlab::coveredDisplay == slab.getY());
}

TEST_CASE ("A control slab lets every click through, and starts its controls under its bell only when it has one")
{
    Editor host;
    auto& bell = host.add (std::make_unique<staple::ControlSlab>(), { 0, 0, 400, 200 });
    auto& flat = host.add (std::make_unique<staple::ControlSlab> (staple::ControlSlab::Shape::flat), { 0, 200, 400, 150 });
    CHECK (bell.bellHeight() == staple::ControlSlab::bell);
    CHECK (flat.bellHeight() == 0);
    bool clicks = true, childClicks = true;
    bell.getInterceptsMouseClicks (clicks, childClicks);
    CHECK_FALSE (clicks);
    // Both shapes paint.
    for (auto* slab : { &bell, &flat })
    {
        slab->setDividers ({ { 100, 40, 1, 80 } });
        const auto image = harness::paintImage (slab->getWidth(), slab->getHeight(),
                                                [slab] (juce::Graphics& g) { slab->paintEntireComponent (g, false); });
        CHECK (image.getPixelAt (slab->getWidth() / 2, slab->getHeight() / 2).getAlpha() > 0);
    }
}

// The bell's rise pinned at a sample point, not its exact curve, a flat slab's straight top, and dividers that
// paint where set and go when cleared.
TEST_CASE ("A control slab's bell rises only at its centre, a flat slab's top is straight, and its dividers paint where set and go when cleared")
{
    Editor host;
    auto& bell = host.add (std::make_unique<staple::ControlSlab>(), { 0, 0, 400, 200 });
    auto& flat = host.add (std::make_unique<staple::ControlSlab> (staple::ControlSlab::Shape::flat), { 0, 200, 400, 150 });
    auto paint = [&] (staple::ControlSlab& slab)
    {
        return harness::paintImage (slab.getWidth(), slab.getHeight(),
                                    [&slab] (juce::Graphics& g) { slab.paintEntireComponent (g, false); });
    };
    const auto bellImage = paint (bell);
    CHECK (bellImage.getPixelAt (200, 2).getAlpha() > 0);
    CHECK (bellImage.getPixelAt (40, 2).getAlpha() == 0);
    CHECK (bellImage.getPixelAt (360, 2).getAlpha() == 0);
    CHECK (bellImage.getPixelAt (40, 30).getAlpha() > 0);
    const auto flatImage = paint (flat);
    CHECK (flatImage.getPixelAt (40, 2).getAlpha() > 0);
    const auto before = paint (bell);
    bell.setDividers ({ { 100, 40, 1, 80 } });
    const auto with = paint (bell);
    CHECK (with.getPixelAt (100, 60) != before.getPixelAt (100, 60));
    CHECK (with.getPixelAt (110, 60) == before.getPixelAt (110, 60));
    bell.setDividers ({});
    const auto cleared = paint (bell);
    CHECK (cleared.getPixelAt (100, 60) == before.getPixelAt (100, 60));
}

TEST_CASE ("Time actions Key Listen follows the processor and clears its request when unavailable")
{
    // A processor of the shape updateKeyListen reads: it takes its Key Listen request and reports
    // whether the sidechain is connected.
    struct Host
    {
        bool connected = false, listening = false;
        int cleared = 0;
        bool sidechainConnected() const { return connected; }
        void setKeyListen (bool on) { listening = on; if (! on) ++cleared; }
        bool keyListen() const { return listening; }
    };

    Editor host;
    auto& b = host.add (std::make_unique<staple::IconButton> ("x", staple::Icon::freeze), { 10, 10, 26, 26 });
    plugkit::ui::timeEffect::bindKeyListen (b, [] (bool) {});

    Host p;
    p.connected = false; p.listening = true;
    REQUIRE (plugkit::ui::timeEffect::updateKeyListen (b, p, false, false));
    CHECK (b.getToggleState());
    CHECK (b.isEnabled());
    CHECK (p.cleared == 0);
    CHECK (b.getName() == "Key Listen");

    p.connected = false; p.listening = true;
    CHECK_FALSE (plugkit::ui::timeEffect::updateKeyListen (b, p, false, true));
    CHECK_FALSE (b.getToggleState());
    CHECK_FALSE (b.isEnabled());
    CHECK (p.cleared == 1);
    CHECK_FALSE (p.listening);
    CHECK (staple::helpTextOf (b) == "Enable the sidechain in your DAW or select Internal to listen.");

    p.connected = true; p.listening = true;
    CHECK_FALSE (plugkit::ui::timeEffect::updateKeyListen (b, p, true, true));
    CHECK (p.cleared == 2);
    CHECK (staple::helpTextOf (b) == "Turn off Global Bypass to listen.");

    p.connected = true; p.listening = false;
    CHECK_FALSE (plugkit::ui::timeEffect::updateKeyListen (b, p, false, true));
    CHECK_FALSE (b.getToggleState());
    CHECK (b.isEnabled());
    CHECK (p.cleared == 2);
    CHECK (staple::helpTextOf (b).startsWith ("Hold to hear the selected Duck and Gate key."));
}

TEST_CASE ("Time actions Sync is titled and explained for its target and writes its parameter")
{
    Editor host;
    const std::vector<std::pair<plugkit::ui::timeEffect::Target, std::pair<juce::String, juce::String>>> targets {
        { plugkit::ui::timeEffect::Target::delay, { "Sync", "Locks Time to the beat. Switch off to return to milliseconds." } },
        { plugkit::ui::timeEffect::Target::preDelay, { "Pre-delay Sync", "Switch Pre-delay between milliseconds and note lengths at the host tempo." } },
        { plugkit::ui::timeEffect::Target::gateHold, { "Gate Hold Sync", "Switch Hold between milliseconds and note lengths." } },
    };

    std::vector<std::unique_ptr<juce::ButtonParameterAttachment>> attachments;
    std::vector<staple::IconButton*> buttons;
    for (const auto& entry : targets)
    {
        auto& button = host.add (std::make_unique<staple::IconButton> ("Sync", staple::Icon::note), { 10, 10, 26, 26 });
        attachments.push_back (plugkit::ui::timeEffect::bindSync (button, host.parameter (TestProcessor::invertId), entry.first));
        buttons.push_back (&button);
        CHECK (button.getTitle() == entry.second.first);
        CHECK (staple::helpTextOf (button) == entry.second.second);
        CHECK (button.getClickingTogglesState());
    }

    auto& button = *buttons.front();
    host.set (TestProcessor::invertId, 1.0f);
    REQUIRE (host.settleUntil ([&] { return button.getToggleState(); }));
    button.setToggleState (false, juce::sendNotificationSync);
    CHECK (host.value (TestProcessor::invertId) == 0.0f);
}

TEST_CASE ("Time actions Time reads milliseconds or the note and Freeze shows without clicking")
{
    Editor host;
    staple::Knob dial { staple::tokens::knob::small, "x" };
    plugkit::ui::timeEffect::configureTime (dial, host.parameter (TestProcessor::gainId), false, false);
    CHECK (dial.getName() == "Gain");
    CHECK (dial.getTitle() == "Gain");
    CHECK (dial.textFromValueFunction (375.0) == "375 ms");
    const auto typed = dial.parseTypedValue ("0.5 s");
    REQUIRE (typed.has_value());
    CHECK (*typed == 500.0);

    plugkit::ui::timeEffect::configureTime (dial, host.parameter (TestProcessor::shapeId), true, false);
    CHECK (dial.getName() == "Shape");
    CHECK (dial.textFromValueFunction (2.0) == "Low Cut");
    CHECK (dial.typedValueHint() == "Try 1/8 or 1/4t");

    auto& b = host.add (std::make_unique<staple::IconButton> ("x", staple::Icon::freeze), { 10, 10, 26, 26 });
    int clicks = 0;
    b.onClick = [&clicks] { ++clicks; };
    plugkit::ui::timeEffect::showFreeze (b, true);
    CHECK (b.getToggleState());
    CHECK (clicks == 0);
    plugkit::ui::timeEffect::showFreeze (b, false);
    CHECK_FALSE (b.getToggleState());
    CHECK (clicks == 0);

    bool written = false;
    int writeCount = 0;
    auto& f = host.add (std::make_unique<staple::IconButton> ("x", staple::Icon::freeze), { 10, 40, 26, 26 });
    plugkit::ui::timeEffect::bindFreeze (f, "Hold the tail.", true, [&] (bool v) { written = v; ++writeCount; });
    CHECK (f.getToggleState());
    CHECK (writeCount == 0);
    f.setToggleState (false, juce::sendNotificationSync);
    CHECK (writeCount == 1);
    CHECK_FALSE (written);
}
