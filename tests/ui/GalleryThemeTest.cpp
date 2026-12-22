#include "plugkit/ui/staple/controls/HeroControl.h"
#include "plugkit/ui/GateControls.h"
#include "plugkit/ui/staple/controls/ChoiceChip.h"
#include "plugkit/ui/FooterAdvanced.h"
#include "plugkit/ui/PopoverSlider.h"
#include "../../gallery/DelayPreview.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"
#include "../../gallery/EqPreview.h"
#include "../../gallery/ReverbPreview.h"
#include "plugkit/ui/ReverbVisualizer.h"
#include "plugkit/ui/staple/controls/ControlStrip.h"
#include "plugkit/ui/OutputMeter.h"
#include "plugkit/ui/MeterNumber.h"
#include "plugkit/ui/staple/controls/SectionTab.h"
#include "plugkit/ui/staple/controls/SlideOutPanel.h"
#include "plugkit/ui/staple/controls/Wheel.h"
#include "../../gallery/CompressorPreview.h"
#include "plugkit/ui/staple/controls/ViewSelector.h"
#include "../../gallery/Gallery.h"
#include "../../gallery/EditorPreview.h"
#include "../../gallery/GatePreview.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/eq/EqDisplay.h"
#include "plugkit/ui/eq/DetectionRangeBar.h"
#include "plugkit/ui/staple/controls/DisplayRangeChip.h"
#include "plugkit/ui/eq/BandPanel.h"
#include "plugkit/ui/AnalyzerPopover.h"
#include "plugkit/ui/staple/controls/Knob.h"
#include "plugkit/ui/staple/Tokens.h"
#include <catch2/catch_test_macros.hpp>
#include "plugkit/ui/TimingResponseInset.h"
#include "plugkit/ui/LoudnessPanel.h"
#include "plugkit/ui/staple/controls/HeroRow.h"
#include "plugkit/ui/staple/controls/FaderColumn.h"
#include "plugkit/ui/staple/controls/DisplayTray.h"

namespace
{
using Look = staple::LookAndFeel;
namespace colour = staple::tokens::colour;

// Take all comparisons in the same message-loop turn. Preview timers must not move the trace
// between two images or the test could mistake a moving signal for a palette change.
juce::Image capture (gallery::Page& page)
{
    page.sendLookAndFeelChange();
    return page.createComponentSnapshot (page.getLocalBounds());
}

int changedPixels (const juce::Image& before, const juce::Image& after)
{
    const juce::Image::BitmapData a (before, juce::Image::BitmapData::readOnly);
    const juce::Image::BitmapData b (after, juce::Image::BitmapData::readOnly);
    int changed = 0;
    for (int y = 0; y < a.height; ++y)
        for (int x = 0; x < a.width; ++x)
            if (a.getPixelColour (x, y) != b.getPixelColour (x, y))
                ++changed;
    return changed;
}

void checkFallbacks (const juce::Image& image)
{
    const juce::Image::BitmapData bitmap (image, juce::Image::BitmapData::readOnly);
    // Only default decorative colours. Band identity, reduction, bypass, Freeze and signal
    // indicators have distinct meanings and must remain legible under any palette.
    for (int y = 0; y < bitmap.height; ++y)
        for (int x = 0; x < bitmap.width; ++x)
        {
            const auto pixel = bitmap.getPixelColour (x, y);
            if (pixel == colour::curveMain || pixel == colour::structureLit || pixel == colour::refinedRing)
                FAIL ("Unresolved default " << pixel.toDisplayString (false).toStdString() << " at " << x << ", " << y);
        }
}
}

TEST_CASE ("Gallery composites respond to independent palette changes without default accent leaks")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    Look look;
    look.setRefinedSurfaces (true);
    for (const auto& info : gallery::pages())
    {
        if (! info.plugin && info.slug != "editor")
            continue;
        for (auto state : { gallery::State::rest, gallery::State::hover, gallery::State::disabled })
            DYNAMIC_SECTION (info.name.toStdString() << " / " << gallery::nameOf (state))
            {
                look.setColour (Look::fillId, colour::graphite);
                look.setColour (Look::accentId, colour::greenAccent);
                look.setColour (Look::inkId, colour::text1);
                gallery::Page page (info, processor, state, 1080);
                page.setLookAndFeel (&look);
                page.applyState();
                auto base = capture (page);
                checkFallbacks (base);
                const auto probe = [&] (int id, juce::Colour replacement) {
                    const auto original = look.findColour (id);
                    look.setColour (id, replacement);
                    auto next = capture (page);
                    look.setColour (id, original);
                    return changedPixels (base, next);
                };
                CHECK (probe (Look::accentId, colour::anSc) > 20);
                // Disabled knobs may replace the value arc with a neutral track.
                if (state != gallery::State::disabled)
                    CHECK (probe (Look::inkId, colour::greenAccent) > 20);
                CHECK (probe (Look::fillId, colour::refinedFaceMid) > 100);
                page.setLookAndFeel (nullptr);
            }
    }
}

TEST_CASE ("Gallery reserves explanations for plugin help and keeps value readouts")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    gallery::GalleryView view (processor);
    const auto& pages = gallery::pages();
    const auto example = std::find_if (pages.begin(), pages.end(), [] (const auto& p) { return p.slug == "tooltips"; });
    REQUIRE (example != pages.end());
    view.show (static_cast<int> (example - pages.begin()), gallery::State::hover);
    auto* bar = harness::findChild<plugkit::ui::HelpStrip> (view, [&view] (auto& c) { return c.getParentComponent() == &view; });
    auto* port = harness::findChild<juce::Viewport> (view);
    CHECK (bar == nullptr);
    REQUIRE (port != nullptr);
    CHECK (port->getBottom() == view.getHeight());
    CHECK (harness::findChild<juce::TooltipWindow> (view) == nullptr);
    CHECK (harness::findChild<staple::Knob> (*port) != nullptr);
    auto* help = harness::findChild<plugkit::ui::HelpStrip> (*port);
    REQUIRE (help != nullptr);
    help->showHelpOf (harness::findChild<staple::Knob> (*port));
    CHECK (help->shown().text.contains ("dry and processed"));
    CHECK (harness::findChild<staple::PillButton> (*port) == nullptr);
}

TEST_CASE ("Gallery footer studies share display, loudness, output and view with the editor")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    const auto& pages = gallery::pages();
    auto info = std::find_if (pages.begin(), pages.end(), [] (const auto& p) { return p.slug == "footer"; });
    REQUIRE (info != pages.end());
    gallery::Page page (*info, processor, gallery::State::rest, 860);
    auto* frame = harness::findChild<gallery::preview::Frame> (page);
    REQUIRE (frame != nullptr);
    auto& editor = frame->editor;
    auto* speed = harness::findChild<FooterSelector> (page);
    REQUIRE (speed != nullptr);
    CHECK (speed->getLabel() == "Scroll");
    const int width = speed->getIdealWidth();
    CHECK (speed->chip().keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    CHECK (speed->chip().getButtonText() == "Fast");
    CHECK (speed->getIdealWidth() == width);
    CHECK (static_cast<int> (editor.graph.speed()) == 0);
    auto* unity = harness::findChild<staple::PillButton> (page, [] (auto& b) { return b.getButtonText() == "Unity"; });
    REQUIRE (unity != nullptr);
    REQUIRE (unity != &editor.display.unityButton());
    unity->setToggleState (true, juce::sendNotificationSync);
    CHECK (editor.source.unity);
    auto* output = harness::findChild<OutputReadout> (page, [] (auto& r) { return r.getTitle() == "Output"; });
    REQUIRE (output != nullptr);
    output->outputGain().setValue (-3, juce::sendNotificationSync);
    CHECK (std::abs (editor.footer.outputReadout().outputGain().getValue() + 3.0) < 0.001);
    auto* view = harness::findChild<ViewSwitch> (page);
    REQUIRE (view != nullptr);
    view->onClick();
    CHECK (editor.sessionRef.view() == Session::View::compact);
    CHECK (editor.strip.gain().isVisible());
    CHECK (editor.strip.getExplicitFocusOrder() < editor.display.getExplicitFocusOrder());
    CHECK_FALSE (editor.strip.timingButton().isVisible());
}

TEST_CASE ("Gallery actual size scrolls both ways, survives page changes and preserves plugin UI Scale")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    juce::PropertySet settings;
    const auto& pages = gallery::pages();
    const auto entry = std::find_if (pages.begin(), pages.end(), [] (const auto& p) { return p.slug == "editor"; });
    REQUIRE (entry != pages.end());
    const auto index = static_cast<int> (entry - pages.begin());
    const auto findSize = [] (auto& view) {
        return harness::findChild<staple::SegmentedSwitch> (view, [] (auto& c) { return c.getName() == "Preview size"; });
    };
    {
        gallery::GalleryView view (processor, &settings);
        view.setSize (960, 600);
        view.show (index, gallery::State::rest);
        auto* sizes = findSize (view);
        auto* outer = harness::findChild<juce::Viewport> (view);
        auto* frame = harness::findChild<gallery::preview::Frame> (view);
        REQUIRE (sizes != nullptr);
        REQUIRE (outer != nullptr);
        REQUIRE (frame != nullptr);
        CHECK_FALSE (frame->editor.getTransform().isIdentity());
        sizes->segment (1).onClick();
        CHECK (frame->editor.getTransform().isIdentity());
        outer->setViewPosition (120, 120);
        CHECK (outer->getViewPositionX() > 0);
        CHECK (outer->getViewPositionY() > 0);
        frame->editor.footer.uiScaleMenu().pick (150);
        sizes->segment (0).onClick();
        CHECK_FALSE (frame->editor.getTransform().isIdentity());
        CHECK (frame->session.uiScalePercent() == 150);
        sizes->segment (1).onClick();
        CHECK (frame->editor.getTransform().isIdentity());
        CHECK (frame->session.uiScalePercent() == 150);
        view.show (0, gallery::State::rest);
        view.show (index, gallery::State::rest);
        auto* reopened = harness::findChild<gallery::preview::Frame> (view);
        REQUIRE (reopened != nullptr);
        CHECK (reopened->editor.getTransform().isIdentity());
    }
    gallery::GalleryView next (processor, &settings);
    REQUIRE (findSize (next) != nullptr);
    CHECK (findSize (next)->chosen() == 1);
}

TEST_CASE ("Gallery editor binds presets, history, scaling and footer overlays in a narrow window")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    gallery::GalleryView view (processor);
    view.setSize (960, 600);
    const auto& pages = gallery::pages();
    const auto page = std::find_if (pages.begin(), pages.end(), [] (const auto& p) { return p.slug == "editor"; });
    REQUIRE (page != pages.end());
    view.show (static_cast<int> (page - pages.begin()), gallery::State::rest);
    auto* frame = harness::findChild<gallery::preview::Frame> (view);
    REQUIRE (frame != nullptr);
    auto& editor = frame->editor;
    auto& session = frame->session;
    CHECK_FALSE (frame->viewport.getHorizontalScrollBar().isVisible());
    CHECK_FALSE (frame->viewport.getVerticalScrollBar().isVisible());
    const auto presets = session.presetLibrary().factoryPresets();
    REQUIRE (presets.size() == 2);
    auto gain = [&] { return processor.parameterState().getRawParameterValue ("limiter_gain")->load(); };
    REQUIRE (session.loadPreset (presets[0].preset, presets[0].name));
    const auto first = gain();
    session.selectCompareSide (plugkit::ui::CompareSide::B);
    REQUIRE (session.loadPreset (presets[1].preset, presets[1].name));
    CHECK (std::abs (gain() - first) > 1.0f);
    session.selectCompareSide (plugkit::ui::CompareSide::A);
    CHECK (std::abs (gain() - first) < 0.01f);
    editor.toggleGlobalBypass();
    CHECK (editor.source.bypass.load() > 0.5f);
    session.editHistory().undo();
    CHECK (editor.source.bypass.load() < 0.5f);
    editor.display.rangeSelector().chip().pick (2);
    editor.display.views().segment (1).onClick();
    const auto fullDisplay = editor.display.getBounds();
    const auto steps = session.editHistory().undoSteps();
    editor.footer.viewSwitch().onClick();
    CHECK (editor.getWidth() == 960);
    CHECK (editor.getHeight() == 520);
    CHECK (editor.strip.gain().isVisible());
    CHECK_FALSE (editor.strip.timingButton().isVisible());
    CHECK (editor.display.isVisible());
    CHECK (editor.display.vuMeter().isVisible());
    CHECK (editor.inputMeter.isVisible());
    CHECK (editor.outputMeter.isVisible());
    CHECK (editor.grMeter.isVisible());
    CHECK (editor.inputMeter.getRight() <= editor.strip.getX());
    CHECK (editor.strip.getRight() <= editor.display.getX());
    CHECK (editor.display.getRight() <= editor.grMeter.getX());
    CHECK (editor.grMeter.getRight() <= editor.outputMeter.getX());
    CHECK (editor.outputMeter.config().lowDb == -16.0);
    editor.display.views().segment (2).onClick();
    CHECK (editor.programme.isVisible());
    CHECK_FALSE (editor.display.vuMeter().isVisible());
    editor.footer.viewSwitch().onClick();
    CHECK (editor.display.getBounds() == fullDisplay);
    CHECK (editor.display.getExplicitFocusOrder() < editor.strip.getExplicitFocusOrder());
    CHECK (editor.strip.timingButton().isVisible());
    CHECK (editor.programme.isVisible());
    CHECK (editor.outputMeter.config().lowDb == -16.0);
    CHECK (session.editHistory().undoSteps() == steps);
    CHECK (std::abs (gain() - first) < 0.01f);
    editor.footer.uiScaleMenu().pick (150);
    CHECK (editor.getWidth() == gallery::preview::Editor::width * 3 / 2);
    CHECK (frame->viewport.getHorizontalScrollBar().isVisible());
    editor.footer.outputPopover().openFrom (editor.footer.outputReadout());
    REQUIRE (editor.footer.outputPopover().isOpen());
    CHECK (editor.footer.outputPopover().keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));
    CHECK_FALSE (editor.footer.outputPopover().isOpen());
    editor.qualityCard.openFrom (editor.quality);
    REQUIRE (editor.qualityCard.isOpen());
    view.show (0, gallery::State::rest);
    CHECK (harness::findChild<gallery::preview::Frame> (view) == nullptr);
}

TEST_CASE ("Gallery gate and duck attenuate opposite parts of the same bursts")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    processor.set ("gate_source", 1); // vocal bursts
    gallery::preview::GateTiming (processor).update (true);
    // Compare the settled levels with a release shorter than the pause between bursts.
    processor.set ("release", 120);
    auto run = [&] (int mode) {
        processor.set ("gate_mode", static_cast<float> (mode));
        gallery::preview::GateFeed feed (processor);
        std::vector<gallery::preview::GateFeed::Record> records (15000);
        feed.readLevels (records.data(), static_cast<int> (records.size()));
        return records;
    };
    auto gate = run (0), duck = run (1);
    // Well into the burst, then in the quiet interval after it.
    for (int index : { 2400, 4350 })
    {
        const auto a = gate[static_cast<size_t> (index)], b = duck[static_cast<size_t> (index)];
        CAPTURE (index, a.gainReductionDb, b.gainReductionDb);
        CHECK (std::abs (a.inputDb - b.inputDb) < 0.001);
        // The input peak and maximum attenuation can fall on different samples
        // within one run. Bound the output using the two extrema.
        CHECK (a.outputDb <= a.inputDb + 0.001);
        CHECK (a.outputDb >= a.inputDb - a.gainReductionDb - 0.001);
        CHECK (std::abs (a.outputDb + a.gainReductionDb - a.inputDb) < 0.05);
        CHECK ((index == 2400 ? a.gainReductionDb < b.gainReductionDb : a.gainReductionDb > b.gainReductionDb));
    }
}

TEST_CASE ("Gallery EQ footer edits Gain Scale and opens the analyzer and output in the same card")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    const auto& pages = gallery::pages();
    auto info = std::find_if (pages.begin(), pages.end(), [] (const auto& p) { return p.slug == "eq1"; });
    REQUIRE (info != pages.end());
    gallery::Page page (*info, processor, gallery::State::rest, 1080);
    page.applyState();
    auto* scale = harness::findChild<GainScaleReadout> (page);
    REQUIRE (scale != nullptr);
    auto* isolated = harness::findChild<GainScaleReadout> (page, [scale] (auto& c) { return &c != scale; });
    REQUIRE (isolated != nullptr);
    REQUIRE (scale->keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    scale->keyStateChanged (false);
    CHECK (scale->text() == "105%");
    CHECK (isolated->text() == "105%");
    REQUIRE (isolated->keyPressed (juce::KeyPress (juce::KeyPress::downKey, juce::ModifierKeys::shiftModifier, 0)));
    isolated->keyStateChanged (false);
    CHECK (scale->text() == "104%");
    auto* display = harness::findChild<eq::EqDisplay> (page);
    REQUIRE (display != nullptr);
    auto* shell = display->findParentComponentOfClass<EditorShell>();
    REQUIRE (shell != nullptr);
    CHECK (shell->getLocalArea (display, display->getLocalBounds()).getX() == 0);
    CHECK (display->getParentWidth() == 1200 - staple::tokens::layout::outerPadding);
    const auto before = display->handlePlacements();
    processor.set ("gain_scale", 0);
    REQUIRE (harness::settleUntil ([&] { return display->handlePlacements() > before; }));
    CHECK (scale->text() == "0%");
    const auto zero = display->handlePlacements();
    processor.set ("gain_scale", 200);
    REQUIRE (harness::settleUntil ([&] { return display->handlePlacements() > zero; }));
    CHECK (scale->text() == "200%");
    const auto centre = scale->getLocalBounds().getCentre().toFloat();
    scale->mouseDown (harness::mouseEvent (*scale, centre, juce::ModifierKeys::leftButtonModifier, centre, 2));
    scale->mouseUp (harness::mouseEvent (*scale, centre, {}, centre, 2));
    CHECK (scale->text() == "100%");
    CHECK (processor.parameterState().getParameter ("eq_sweep") == nullptr);
    CHECK (harness::findChild<juce::Slider> (page, [] (auto& c) { return c.getName() == "Simulated input level"; }) == nullptr);
    auto* panel = harness::findChild<eq::BandPanel> (page);
    REQUIRE (panel != nullptr);
    auto* zoom = harness::findChild<staple::DisplayRangeChip> (*shell);
    auto* detection = harness::findChild<eq::DetectionRangeBar> (*shell);
    REQUIRE (zoom != nullptr);
    REQUIRE (detection != nullptr);
    CHECK (staple::helpAt (zoom).title == "Display Range");
    CHECK (staple::helpAt (detection).title == "Detection Range");
    CHECK (zoom->getRight() == display->getRight() - 6);
    CHECK (panel->getBottom() == display->getBottom() - 36);
    CHECK (display->getBottom() == display->getParentHeight());
    auto* button = harness::findChild<AnalyzerButton> (page);
    auto* output = harness::findChild<OutputReadout> (page, [] (auto& r) { return r.getTitle() == "Output"; });
    REQUIRE (button != nullptr);
    REQUIRE (output != nullptr);
    button->onClick();
    auto* analyzer = harness::findChild<AnalyzerPopover> (page);
    REQUIRE (analyzer != nullptr);
    CHECK (analyzer->isOpen());
    analyzer->close();
    output->onClick();
    auto* popup = harness::findChild<OutputPopover> (page);
    REQUIRE (popup != nullptr);
    CHECK (popup->isOpen());
    auto* meter = harness::findChild<OutputMeter> (page);
    auto* toggle = harness::findChild<juce::Button> (*popup, [] (auto& b) { return b.getName() == "Output Meter"; });
    REQUIRE (meter != nullptr);
    CHECK (meter->getHeight() == display->getHeight());
    CHECK (toggle == nullptr);
    CHECK (meter->isVisible());
    popup->close();
    auto* footer = scale->findParentComponentOfClass<PluginFooter>();
    REQUIRE (footer != nullptr);
    CHECK (output == &footer->outputReadout());
    CHECK (button->findParentComponentOfClass<PluginFooter>() == footer);
    CHECK (footer->getHeight() == staple::tokens::layout::footerHeight);
    auto* viewport = footer->findParentComponentOfClass<juce::Viewport>();
    REQUIRE (viewport != nullptr);
    footer->uiScaleMenu().pick (150);
    CHECK (viewport->getHorizontalScrollBar().isVisible());
    footer->uiScaleMenu().pick (100);
    CHECK_FALSE (viewport->getHorizontalScrollBar().isVisible());
}

TEST_CASE ("Gallery Reverb keeps the shared Decay wheel inside the curved editor strip")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    const auto& pages = gallery::pages();
    auto info = std::find_if (pages.begin(), pages.end(), [] (const auto& p) { return p.slug == "reverb1"; });
    REQUIRE (info != pages.end());
    gallery::Page page (*info, processor, gallery::State::rest, 1080);
    page.applyState();
    auto* frame = harness::findChild<gallery::preview::EditorFrame<gallery::preview::PreviewShell>> (page);
    REQUIRE (frame != nullptr);
    auto* strip = harness::findChild<staple::ControlStrip> (*frame);
    auto* wheel = harness::findChild<staple::Wheel> (*frame);
    REQUIRE (strip != nullptr);
    REQUIRE (wheel != nullptr);
    REQUIRE (wheel->satellite() != nullptr);
    REQUIRE (wheel->choiceDots() != nullptr);
    CHECK (wheel->choiceDots()->count() == 4);
    CHECK (strip->getBounds().getCentreX() == wheel->getBounds().getCentreX());
    auto* study = harness::findChild<staple::Wheel> (page, [wheel] (auto& w) { return &w != wheel; });
    REQUIRE (study != nullptr);
    REQUIRE (study->choiceDots() != nullptr);
    namespace sizes = staple::tokens::knob::refined;
    for (auto* decay : { wheel, study })
    {
        REQUIRE (decay->satellite() != nullptr);
        CHECK (juce::approximatelyEqual (decay->knob().getDiameter(), sizes::wheelCompact));
        CHECK (juce::approximatelyEqual (decay->satellite()->getDiameter(), sizes::satellite));
        CHECK (decay->getLocalBounds().contains (decay->satellite()->getBounds()));
    }
    CHECK (juce::roundToInt (strip->bulgeHeight()) == staple::ControlStrip::bulgeHeightFor (wheel->knob().getDiameter()));
    auto* pitchRing = harness::findChild<staple::ParameterRing> (*frame, [] (auto& r) { return r.getName() == "Shimmer Pitch"; });
    REQUIRE (pitchRing != nullptr);
    for (const auto& [text, index] : { std::pair { "-12 st", 0 }, { "+7", 1 }, { "12 st", 2 }, { "19", 3 }, { "+24 st", 4 } })
    {
        REQUIRE (pitchRing->commitTypedText (text));
        CHECK (juce::roundToInt (pitchRing->getValue()) == index);
    }
    CHECK_FALSE (pitchRing->commitTypedText ("+9 st"));
    CHECK_FALSE (pitchRing->commitTypedText ("7 dB"));
    CHECK (juce::roundToInt (pitchRing->getValue()) == 4);
    CHECK_FALSE (wheel->knob().commitTypedText ("2 kHz"));
    REQUIRE (wheel->knob().commitTypedText ("1650 ms"));
    CHECK (std::abs (study->knob().getValue() - 1.65) < 0.001);
    REQUIRE (study->knob().commitTypedText ("Infinite"));
    CHECK (juce::approximatelyEqual (wheel->knob().getValue(), wheel->knob().getMaximum()));
    processor.set ("reverb_space", 1.25f);
    CHECK (wheel->choiceDots()->position() == 1.25f);
    CHECK (study->choiceDots()->position() == 1.25f);
    auto* tab = harness::findChild<staple::SectionTab> (*frame, [] (auto& item) { return item.getName() == "Gate"; });
    auto* card = harness::findChild<staple::SlideOutPanel> (*frame);
    REQUIRE (tab != nullptr);
    REQUIRE (card != nullptr);
    tab->setOpen (true);
    CHECK (card->isVisible());
    auto* selector = harness::findChild<plugkit::ui::FooterSelector> (*frame, [] (auto& item) { return item.getLabel() == "Key"; });
    REQUIRE (selector != nullptr);
    auto* key = &selector->chip();
    REQUIRE (key != nullptr);
    key->pick (1);
    CHECK (processor.parameter ("reverb_key").getValue() > 0.5f);
    processor.set ("reverb_gate", 1);
    processor.set ("reverb_gate_auto", 0);
    auto* sync = harness::findChild<staple::IconButton> (*card, [] (auto& b) { return b.getTitle() == "Gate Hold Sync"; });
    REQUIRE (sync != nullptr);
    processor.set ("reverb_gate", 0);
    CHECK_FALSE (sync->isEnabled());
    CHECK_FALSE (card->threshold().isEnabled());
    processor.set ("reverb_gate", 1);
    CHECK (sync->isEnabled());
    const auto freeHold = processor.parameter ("reverb_hold").getValue();
    sync->setToggleState (true, juce::sendNotificationSync);
    CHECK (processor.parameter ("reverb_hold_sync").getValue() > 0.5f);
    processor.set ("reverb_hold_note", 12);
    sync->setToggleState (false, juce::sendNotificationSync);
    CHECK (processor.parameter ("reverb_hold").getValue() == freeHold);
    tab->openButton()->onClick();
    CHECK_FALSE (card->isVisible());
    CHECK (tab->isActive());
    CHECK (tab->powerButton() == nullptr);
    processor.set ("reverb_gate_bypass", 1);
    CHECK_FALSE (tab->isActive());
    CHECK (processor.parameter ("bypass").getValue() < 0.5f);
    tab->face().onClick();
    CHECK (card->isVisible());
    CHECK_FALSE (sync->isEnabled());
    CHECK_FALSE (card->firstKnob().isEnabled());
    auto* restore = harness::findChild<staple::IconButton> (*card, [] (auto& b) { return b.getTitle() == "Restore Duck and Gate"; });
    REQUIRE (restore != nullptr);
    CHECK (restore->isEnabled());
    CHECK (processor.parameter ("reverb_gate").getValue() > 0.5f);
    CHECK (processor.parameter ("reverb_key").getValue() > 0.5f);
    processor.set ("reverb_gate_bypass", 0);
    CHECK (tab->isActive());
    CHECK (key->isEnabled());
    CHECK (card->firstKnob().isEnabled());
    card->hideCard();
    CHECK_FALSE (tab->isOpen());
    CHECK (gallery::preview::gateHoldMs (123, true, 9, 120) == 250);
    CHECK (gallery::preview::gateHoldMs (123, false, 9, 120) == 123);
}

TEST_CASE ("Gallery Reverb Tone keeps the Low Cut ring on its Brightness face")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    const auto& pages = gallery::pages();
    auto info = std::find_if (pages.begin(), pages.end(), [] (const auto& p) { return p.slug == "reverb1"; });
    REQUIRE (info != pages.end());
    gallery::Page page (*info, processor, gallery::State::rest, 1080);
    page.applyState();
    auto* face = harness::findChild<staple::Knob> (page, [] (auto& k) { return k.getTitle() == "Brightness"; });
    auto* ring = harness::findChild<staple::ParameterRing> (page, [] (auto& r) { return r.getTitle() == "Low Cut"; });
    REQUIRE (face != nullptr);
    REQUIRE (ring != nullptr);
    CHECK (page.getLocalArea (face, face->getLocalBounds()) == page.getLocalArea (ring, ring->getLocalBounds()));
    CHECK (face->getWidth() == face->getIdealSize());
    CHECK (ring->getFill() == staple::ParameterRing::Fill::fromStart);
    REQUIRE (ring->commitTypedText ("Off"));
    CHECK (ring->ringValue() == "Off");
    CHECK (ring->filled().isEmpty());
    REQUIRE (ring->commitTypedText ("200 Hz"));
    CHECK (std::abs (ring->filled().getStart()) < 0.0001);
    CHECK (ring->filled().getEnd() > 0.5);
    CHECK (std::abs (face->getValue() - 7000) < 0.1);
}

TEST_CASE ("Gallery Reverb Sync switches the pre-delay handle without overwriting the free time")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    const auto& pages = gallery::pages();
    auto info = std::find_if (pages.begin(), pages.end(), [] (const auto& p) { return p.slug == "reverb1"; });
    REQUIRE (info != pages.end());
    gallery::Page page (*info, processor, gallery::State::rest, 1080);
    page.applyState();
    auto* view = harness::findChild<ReverbVisualizer> (page);
    auto* sync = harness::findChild<staple::IconButton> (page, [] (auto& b) { return b.getTitle() == "Pre-delay Sync"; });
    REQUIRE (view != nullptr);
    REQUIRE (sync != nullptr);
    auto* dial = harness::findChild<staple::Knob> (page, [] (auto& k) { return k.getTitle() == "Pre-delay"; });
    REQUIRE (dial != nullptr);
    const auto original = view->preDelayReadout();
    processor.set ("reverb_sync", 1);
    REQUIRE (sync->getToggleState());
    processor.set ("reverb_sync", 0);
    REQUIRE_FALSE (sync->getToggleState());
    CHECK (view->preDelayReadout() == original);
    sync->setToggleState (true, juce::sendNotificationSync);
    CHECK (dial->isVisible());
    CHECK (dial->getTitle() == processor.parameter ("pre_delay_note").getName (64));
    dial->setValue (10, juce::sendNotificationSync);
    CHECK (processor.parameter ("pre_delay_note").convertFrom0to1 (processor.parameter ("pre_delay_note").getValue()) == 10.0f);
    CHECK (view->preDelayReadout() != original);
    auto* tempo = harness::findChild<FooterReadout> (page, [] (auto& c) { return c.getName() == "Tempo"; });
    REQUIRE (tempo != nullptr);
    dial->setValue (16, juce::sendNotificationSync); // dotted half
    const auto requested = view->preDelayReadout();
    for (int bpm : { 60, 120 })
    {
        tempo->setting().setValue (bpm, juce::sendNotificationSync);
        CHECK (view->preDelayReadout() == requested);
        CHECK (staple::helpAt (dial).text.contains ("Limited to") == (bpm == 60));
    }
    sync->setToggleState (false, juce::sendNotificationSync);
    CHECK (dial->getTitle() == "Pre-delay");
    CHECK (view->preDelayReadout() == original);
}

TEST_CASE ("Gallery Reverb Frequency keeps post filter edits separate from decay shelves")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    const auto& pages = gallery::pages();
    auto info = std::find_if (pages.begin(), pages.end(), [] (const auto& p) { return p.slug == "reverb1"; });
    REQUIRE (info != pages.end());
    gallery::Page page (*info, processor, gallery::State::rest, 1080);
    page.applyState();
    auto* frame = harness::findChild<gallery::preview::EditorFrame<gallery::preview::PreviewShell>> (page);
    REQUIRE (frame != nullptr);
    auto* view = harness::findChild<ReverbVisualizer> (*frame);
    REQUIRE (view != nullptr);
    REQUIRE (view->onViewPicked);
    view->onViewPicked (3);
    auto visible = [&] { return harness::findChild<eq::EqDisplay> (*frame, [] (auto& c) { return c.isVisible(); }); };
    auto* post = visible();
    REQUIRE (post != nullptr);
    processor.set ("band3_gain", 7);
    auto* layer = harness::findChild<staple::SegmentedSwitch> (*frame, [] (auto& item) { return item.getName() == "Layer"; });
    REQUIRE (layer != nullptr);
    auto& decayButton = layer->segment (1);
    REQUIRE (frame->getComponentAt (frame->getLocalPoint (&decayButton, decayButton.getLocalBounds().getCentre())) == &decayButton);
    decayButton.onClick();
    CHECK (layer->chosen() == 1);
    REQUIRE_FALSE (post->isVisible());
    auto* decay = visible();
    REQUIRE (decay != nullptr);
    const auto before = decay->handlePlacements();
    processor.set ("low_decay", 1.8f);
    processor.set ("high_decay_hz", 6000);
    REQUIRE (harness::settleUntil ([&] { return decay->handlePlacements() > before; }));
    processor.set ("eq_layer", 0);
    CHECK (layer->chosen() == 0);
    CHECK (visible() == post);
    CHECK_FALSE (decay->isVisible());
    CHECK (std::abs (processor.parameterState().getRawParameterValue ("band3_gain")->load() - 7.0f) < 0.001f);
}


namespace
{
void moveGalleryHandle (juce::Component& h, float dx, float dy, bool fine = false)
{
    const auto start = h.getLocalBounds().getCentre().toFloat();
    const auto held = juce::ModifierKeys::leftButtonModifier | (fine ? static_cast<int> (juce::ModifierKeys::shiftModifier) : 0);
    h.mouseDown (harness::mouseEvent (h, start, held, start));
    h.mouseDrag (harness::mouseEvent (h, start.translated (dx, dy), held, start));
    h.mouseUp (harness::mouseEvent (h, start.translated (dx, dy), {}, start));
}
}

TEST_CASE ("Gallery timing handles group fine drags and keyboard repeats and finish on removal")
{
    using Inset = plugkit::ui::TimingResponseInset;
    juce::ScopedJuceInitialiser_GUI gui;
    int starts = 0, ends = 0;
    {
        Inset inset;
        inset.setSize (406, 204);
        inset.setResponse ({ { 0.1, 0 }, { 1000, 10 } }, { { 1, 10 }, { 10000, 0 } });
        auto& h = inset.attack;
        h.onDragStart = [&] { ++starts; };
        h.onDragEnd = [&] { ++ends; };
        h.setValue (5, juce::dontSendNotification);
        moveGalleryHandle (h, 24, 0, true);
        const auto fine = h.getValue();
        CHECK (fine > 5);
        h.setValue (5, juce::dontSendNotification);
        moveGalleryHandle (h, 24, 0);
        CHECK (h.getValue() > fine);
        CHECK (starts == 2);
        CHECK (ends == 2);
        const auto before = h.getValue();
        for (int i = 0; i < 3; ++i)
            REQUIRE (h.keyPressed (juce::KeyPress (juce::KeyPress::rightKey)));
        CHECK (h.getValue() > before);
        CHECK (starts == 3);
        CHECK (ends == 2);
        h.keyStateChanged (false);
        CHECK (ends == 3);
        h.mouseDown (harness::mouseEvent (h, { 12, 12 }, juce::ModifierKeys::leftButtonModifier));
    }
    CHECK (starts == 4);
    CHECK (ends == starts);
}

TEST_CASE ("Gallery delay keeps beat, feedback and width across Trail and Field")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    DelayVisualizer v (processor.delayBindings());
    v.setSize (670, 310);
    REQUIRE (DelayVisualizer::notes().size() == 24);
    for (int i = 0; i < 24; ++i)
    {
        processor.set ("echo_note", static_cast<float> (i));
        for (auto mode : { DelayVisualizer::View::field, DelayVisualizer::View::trail })
        {
            v.setView (mode);
            CHECK (v.getLocalBounds().toFloat().contains (v.timeControl().centre()));
            CHECK (v.getLocalBounds().toFloat().contains (v.feedbackControl().centre()));
        }
    }
    processor.set ("echo_note", 9);
    moveGalleryHandle (v.timeControl(), 76, 0);
    CHECK (v.timeControl().getValue() == 12);
    moveGalleryHandle (v.feedbackControl(), 0, -40);
    CHECK (v.feedbackControl().getValue() > 60);
    auto feedback = v.feedbackControl().getValue();
    v.onViewPicked (1);
    CHECK (v.timeControl().getValue() == 12);
    CHECK (v.feedbackControl().getValue() == feedback);
    CHECK (v.widthControl (false).isVisible());
    moveGalleryHandle (v.widthControl (false), -20, 0);
    CHECK (v.widthControl (true).getValue() > 75);
    moveGalleryHandle (v.widthControl (true), -40, 0);
    CHECK (v.widthControl (false).getValue() < 65);
    moveGalleryHandle (v.timeControl(), 0, 35);
    CHECK (v.timeControl().getValue() < 12);
    auto note = v.timeControl().getValue(), width = v.widthControl (false).getValue();
    v.onViewPicked (0);
    CHECK_FALSE (v.widthControl (true).isVisible());
    CHECK (v.timeControl().getValue() == note);
    CHECK (v.widthControl (false).getValue() == width);
    CHECK (v.feedbackControl().getValue() == feedback);
    processor.set ("delay_sync", 0);
    processor.set ("delay_mode", 1);
    processor.set ("delay_taps", 1);
    v.refresh();
    CHECK (&v.timeControl().parameter() == &processor.parameter ("echo_ms"));
    CHECK (v.tapLane().isVisible());
    CHECK (v.drawnEchoes().front().seconds == 0.375);
    v.setView (DelayVisualizer::View::tone);
    CHECK (v.frequencyDisplay().isVisible());
    CHECK_FALSE (v.tapLane().isVisible());
    processor.set ("delay_freeze", 1);
    v.setView (DelayVisualizer::View::trail);
    REQUIRE (v.isFrozen());
    auto before = v.createComponentSnapshot (v.getLocalBounds());
    v.update ({ -100, -100, -100 }, 0.1);
    CHECK (changedPixels (before, v.createComponentSnapshot (v.getLocalBounds())) == 0);
}


TEST_CASE ("Gallery limiter links the loudness tray, meters and fader columns")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    const auto& pages = gallery::pages();
    auto info = std::find_if (pages.begin(), pages.end(), [] (const auto& p) { return p.slug == "limiter1"; });
    REQUIRE (info != pages.end());
    gallery::Page page (*info, processor, gallery::State::rest, 1080);
    page.applyState();
    auto* frame = harness::findChild<gallery::preview::Frame> (page);
    auto* undo = harness::findChild<staple::PillButton> (page, [] (auto& button) { return button.getButtonText() == "Undo"; });
    REQUIRE (frame != nullptr);
    REQUIRE (undo != nullptr);
    auto& mainStrip = frame->editor.strip;
    auto* stripStudy = harness::findChild<LimiterStrip> (page, [&] (auto& s) { return &s != &mainStrip; });
    REQUIRE (stripStudy != nullptr);
    REQUIRE (stripStudy->timingOpen());
    CHECK_FALSE (mainStrip.timingOpen());
    auto& attack = stripStudy->knob ("limiter_attack")->knob();
    const auto oldAttack = attack.getValue();
    attack.setValue (3.5, juce::sendNotificationSync);
    mainStrip.setTimingOpen (true);
    CHECK (std::abs (mainStrip.knob ("limiter_attack")->knob().getValue() - 3.5) < 0.001);
    mainStrip.setTimingOpen (false);
    CHECK (stripStudy->timingOpen());
    attack.setValue (oldAttack, juce::sendNotificationSync);
    frame->editor.qualityCard.ditherSelector().chip().pick (2);
    CHECK (staple::choiceOf (processor.parameter ("dither")) == 2);
    CHECK (staple::choiceOf (processor.parameter ("shaping")) == 2);
    undo->onClick();
    CHECK (staple::choiceOf (processor.parameter ("dither")) == 0);
    CHECK (staple::choiceOf (processor.parameter ("shaping")) == 1);
    auto* tray = harness::findChild<staple::DisplayTray> (page);
    auto* ceiling = harness::findChild<staple::FaderColumn> (page, [] (auto& c) { return c.hasTray(); });
    auto* gain = harness::findChild<staple::FaderColumn> (page, [] (auto& c) { return c.valueRides(); });
    REQUIRE (tray != nullptr);
    REQUIRE (ceiling != nullptr);
    REQUIRE (gain != nullptr);
    processor.set ("limiter_gain", 24);
    CHECK (gain->fader().getValue() > 23.9);
    CHECK (gain->tagArea().getRight() <= static_cast<float> (gain->getWidth()));
    ceiling->fader().setValue (-6, juce::sendNotificationSync);
    CHECK (std::abs (processor.parameterState().getRawParameterValue ("ceiling")->load() + 6) < 0.01);
    tray->openTab().onClick();
    CHECK (ceiling->isTrayOpen());
    auto* horizontal = dynamic_cast<LoudnessPanel*> (tray->content());
    auto& editor = frame->editor;
    auto* study = editor.source.study.getComponent();
    REQUIRE (study != nullptr);
    study->deltaButton().setToggleState (true, juce::dontSendNotification);
    study->deltaButton().onClick();
    REQUIRE (harness::settleUntil ([&] { return editor.display.deltaButton().getToggleState(); }));
    REQUIRE (harness::settleUntil ([&] { return editor.feed->loudnessPaused() && ! editor.targets.match.isEnabled(); }));
    CHECK (editor.feed->plan().state == MatchPlan::State::monitoring);
    study->deltaButton().setToggleState (false, juce::dontSendNotification);
    study->deltaButton().onClick();
    REQUIRE (harness::settleUntil ([&] { return ! editor.feed->loudnessPaused(); }));
    CHECK (editor.inputMeter.getName() == "Drive");
    CHECK (editor.inLabel.getName() == "DRIVE");
    CHECK (editor.inputMeter.getRight() < editor.display.getX());
    CHECK (editor.display.getRight() < editor.grMeter.getX());
    CHECK (editor.display.unityButton().getParentComponent() == &editor.footer);
    CHECK (editor.display.deltaButton().getParentComponent() == &editor.footer);
    CHECK (editor.display.speedSelector().getParentComponent() == &editor.footer);
    auto* overlay = harness::findChild<juce::TooltipWindow> (editor);
    REQUIRE (overlay != nullptr);
    CHECK (overlay->getTipFor (editor.footer.outputReadout()).isEmpty());
    const int wide = editor.display.getWidth();
    editor.display.views().segment (2).onClick();
    CHECK (editor.programme.isVisible());
    CHECK_FALSE (editor.graph.isVisible());
    CHECK (editor.display.getWidth() == wide);
    CHECK (editor.programme.getParentComponent() == &editor.display);
    CHECK (editor.display.getLocalBounds().contains (editor.programme.getBounds()));
    auto* vertical = harness::findChild<LoudnessPanel> (page, [horizontal, frame] (auto& c) {
        return &c != horizontal && &c != &frame->editor.programme;
    });
    REQUIRE (horizontal != nullptr);
    REQUIRE (vertical != nullptr);
    REQUIRE (harness::settleUntil ([&] { return std::isfinite (vertical->reading().shortTerm); }));
    vertical->pauseButton().setToggleState (true, juce::dontSendNotification);
    vertical->pauseButton().onClick();
    REQUIRE (harness::settleUntil ([&] { return horizontal->pauseButton().getToggleState(); }));
    CHECK (vertical->reading().seconds == horizontal->reading().seconds);
    CHECK (frame->editor.feed->loudnessPaused());
    auto* studyTarget = harness::findChild<staple::ChoiceChip> (*vertical, [] (auto& c) { return c.getName() == "Target"; });
    REQUIRE (studyTarget != nullptr);
    studyTarget->pick (5);
    CHECK_FALSE (editor.targets.match.isEnabled());
    editor.footer.viewSwitch().onClick();
    CHECK (editor.programme.isVisible());
    CHECK_FALSE (editor.targets.match.isEnabled());
    CHECK (staple::helpAt (&editor.targets.target).text.contains ("Choose a loudness target"));
    const auto retained = editor.feed->loudest;
    editor.targets.match.onClick();
    CHECK (juce::exactlyEqual (editor.feed->loudest, retained));
    CHECK_FALSE (std::isfinite (editor.feed->loudnessTargetLufs()));
    editor.targets.target.pick (3);
    CHECK (editor.targets.match.isEnabled());
    REQUIRE (harness::settleUntil ([&] {
        return editor.targets.target.getButtonText().contains ("Bcast") && studyTarget->getButtonText().contains ("Bcast");
    }));
    CHECK (std::abs (editor.feed->loudnessTargetLufs() + 23) < 0.001);
    const auto measured = editor.feed->loudest;
    REQUIRE (std::isfinite (measured));
    const auto previous = gain->fader().getValue();
    editor.targets.match.onClick();
    const auto expectedGain = juce::jlimit (0.0, 24.0, previous - 23 - measured);
    CHECK (std::abs (processor.parameterState().getRawParameterValue ("limiter_gain")->load() - expectedGain) < 0.001);
    CHECK (std::abs (gain->fader().getValue() - expectedGain) <= 0.05); // Fader displays tenths.
    CHECK_FALSE (std::isfinite (editor.feed->loudest));
    REQUIRE (harness::settleUntil ([&] { return ! editor.targets.match.isEnabled(); }));
    CHECK (staple::helpAt (&editor.targets.target).text.contains ("Play a loud passage"));
    editor.sessionRef.editHistory().undo();
    CHECK (std::abs (gain->fader().getValue() - previous) < 0.01);
    editor.footer.viewSwitch().onClick();
    CHECK (editor.programme.isVisible());
    CHECK (editor.programme.pauseButton().getToggleState());
    horizontal->restartButton().onClick();
    REQUIRE (harness::settleUntil ([&] { return vertical->reading().seconds < 0.01; }));
    horizontal->pauseButton().setToggleState (false, juce::dontSendNotification);
    horizontal->pauseButton().onClick();
    REQUIRE (harness::settleUntil ([&] { return ! vertical->pauseButton().getToggleState(); }));
    tray->closeTab().onClick();
    CHECK_FALSE (ceiling->isTrayOpen());
    ceiling->trayButton()->setToggleState (true, juce::dontSendNotification);
    ceiling->trayButton()->onClick();
    CHECK (tray->isOpen());
}

TEST_CASE ("Gallery main rows align rings, faces and names and drive their linked controls")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    auto read = [&] (const char* id) { return processor.parameterState().getRawParameterValue (id)->load(); };
    for (const auto& info : gallery::pages())
    {
        if (info.slug != "comp1" && info.slug != "gate1") continue;
        gallery::Page page (info, processor, gallery::State::rest, 1080);
        page.applyState();
        if (info.slug == "gate1")
        {
            auto* wheel = harness::findChild<staple::Wheel> (page);
            REQUIRE (wheel != nullptr);
            auto* parent = wheel->getParentComponent();
            REQUIRE (parent != nullptr);
            auto centre = [parent] (const juce::String& title) {
                auto* hero = harness::findChild<staple::HeroControl> (*parent, [&] (auto& c) { return c.getTitle() == title; });
                REQUIRE (hero != nullptr);
                return hero->getBounds().getCentreX();
            };
            CHECK (wheel->labelText().equalsIgnoreCase ("Threshold"));
            CHECK (centre ("Ratio") < wheel->getBounds().getCentreX());
            CHECK (wheel->getBounds().getCentreX() == parent->getWidth() / 2);
            CHECK (wheel->getBounds().getCentreX() < centre ("Depth"));
            CHECK (std::abs (read ("gate_source")) < 0.001);
            CHECK (std::abs (read ("attack") - 0.05) < 0.001);
            processor.set ("gate_source", 1);
            processor.set ("character", 67);
            processor.set ("gate_character", 0.80f);
            CHECK (std::abs (read ("character") - 67) < 0.01);
            CHECK (std::abs (read ("attack") - 10) < 0.01);
            CHECK (std::abs (read ("hold") - 200) < 0.01);
            CHECK (std::abs (read ("release") - 500) < 0.01);
            processor.set ("attack", 20);
            processor.set ("hold", 100);
            processor.set ("release", 1000);
            processor.set ("gate_character", 0.55f);
            CHECK (std::abs (read ("attack") - 4) < 0.01);
            CHECK (std::abs (read ("hold") - 40) < 0.01);
            CHECK (std::abs (read ("release") - 600) < 0.01);
            processor.set ("gate_source", 0);
            CHECK (std::abs (read ("gate_character") - 0.5) < 0.01);
            CHECK (std::abs (read ("attack") - 0.05) < 0.001);
            processor.set ("gate_source", 3);
            CHECK (std::abs (read ("hysteresis") - 8) < 0.01);
            CHECK (std::abs (read ("hold") - 60) < 0.01);
            processor.set ("gate_source", 2);
            processor.set ("gate_character", 0.25f);
            CHECK (std::abs (read ("release") - 40) < 0.01);
            continue;
        }
        auto* row = harness::findChild<staple::HeroRow> (page);
        REQUIRE (row != nullptr);
        int count = 0;
        for (auto* child : row->getChildren())
            if (auto* hero = dynamic_cast<staple::HeroControl*> (child))
            {
                ++count;
                const int sideY = row->idealHeight() - staple::HeroControl::titleHeight - staple::mainPanel::wheelSideCentreToLabel;
                const int axis = hero->getTitle() == "Comp" ? row->faceCentreY() : sideY;
                CHECK (hero->getY() + hero->knob().getBounds().getCentreY() == axis);
                CHECK (hero->getY() + hero->knob().getLabel()->getBottom() == row->idealHeight());
            }
        CHECK (count == 5);
        auto* ratio = harness::findChild<staple::HeroControl> (*row, [] (auto& c) { return c.getTitle() == "Ratio"; });
        REQUIRE (ratio != nullptr);
        CHECK (ratio->knob().paintFaceContent != nullptr);
        CHECK (harness::findChild<staple::ParameterRing> (*row, [] (auto& r) { return r.getTitle() == "Max GR"; }));
        CHECK (harness::findChild<staple::ParameterRing> (*ratio, [] (auto& r) { return r.getTitle() == "Knee"; }));
        processor.set ("comp_style", 0);
        processor.set ("comp", 100);
        CHECK (std::abs (read ("comp_threshold") + 36) < 0.01);
        CHECK (std::abs (read ("ratio") - 8) < 0.01);
        CHECK (read ("comp_follow") > 0.5);
        ratio->knob().setValue (3, juce::sendNotificationSync);
        CHECK (read ("comp_follow") < 0.5);
        CHECK (std::abs (read ("ratio") - 3) < 0.01);
        CHECK (std::abs (read ("comp_threshold") + 36) < 0.01);
        processor.set ("comp", 99);
        processor.set ("comp", 100);
        CHECK (std::abs (read ("ratio") - 8) < 0.01);
        CHECK (read ("comp_follow") > 0.5);
        auto* timing = harness::findChild<plugkit::ui::TimingResponseInset> (page);
        REQUIRE (timing != nullptr);
        const int start = timing->release.getX();
        processor.set ("comp_hold", 400);
        CHECK (timing->release.getX() > start);
        const auto attackX = timing->attack.getX();
        processor.set ("comp_attack", 48);
        CHECK (timing->attack.getX() > attackX);
    }
}

TEST_CASE ("Gallery compressor shares all eight styles and manual edits across compact and expanded views")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    const auto& pages = gallery::pages();
    auto info = std::find_if (pages.begin(), pages.end(), [] (const auto& item) { return item.slug == "comp1"; });
    REQUIRE (info != pages.end());
    gallery::Page page (*info, p, gallery::State::rest, 960);
    page.applyState();
    auto* frame = harness::findChild<gallery::preview::CompressorFrame> (page);
    REQUIRE (frame != nullptr);
    auto& editor = frame->editor;
    CHECK (editor.getWidth() == 1100);
    CHECK (editor.getHeight() == 700);
    CHECK (frame->getWidth() <= 960);
    CHECK (editor.source.isVisible());
    CHECK_FALSE (editor.style.isVisible());
    CHECK (editor.footer.outputPopover().hasAutoGainToggle());
    editor.toggleGlobalBypass();
    CHECK (p.parameter ("bypass").getValue() > 0.5f);
    editor.toggleGlobalBypass();
    auto* compact = harness::findChild<juce::Component> (page, [] (auto& c) { return c.getName() == "Compact controls"; });
    auto* expanded = harness::findChild<juce::Component> (page, [] (auto& c) { return c.getName() == "Expanded controls"; });
    REQUIRE (compact != nullptr);
    REQUIRE (expanded != nullptr);
    auto value = [&] (const char* id) { return p.parameterState().getRawParameterValue (id)->load(); };
    auto* quick = harness::findChild<juce::Component> (page, [] (auto& c) { return c.getName() == "Quick controls"; });
    REQUIRE (quick != nullptr);
    CHECK (quick->isVisible());
    CHECK_FALSE (compact->isVisible());
    auto* column = harness::findChild<staple::FaderColumn> (*quick);
    REQUIRE (column != nullptr);
    CHECK (harness::findChild<staple::Wheel> (*quick) == nullptr);
    auto* detector = harness::findChild<plugkit::ui::eq::EqDisplay> (*quick);
    REQUIRE (detector != nullptr);
    const auto low = value ("detect_low"), high = value ("detect_high");
    detector->selectBand (1);
    REQUIRE (detector->keyPressed (juce::KeyPress (juce::KeyPress::rightKey)));
    detector->keyStateChanged (false);
    detector->selectBand (3);
    REQUIRE (detector->keyPressed (juce::KeyPress (juce::KeyPress::leftKey)));
    detector->keyStateChanged (false);
    editor.view.chip().pick (1);
    CHECK (value ("detect_low") > low);
    CHECK (value ("detect_high") < high);
    CHECK (value ("lp_bypass") < 0.5f);
    CHECK (value ("hp_bypass") < 0.5f);
    editor.view.chip().pick (0);
    auto& output = editor.footer.outputPopover();
    output.openFrom (editor.footer.outputReadout());
    REQUIRE (output.isOpen());
    CHECK_FALSE (editor.getLocalArea (&output, output.getLocalBounds()).intersects (
        editor.getLocalArea (column, column->getLocalBounds())));
    REQUIRE (output.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));
    const auto presets = frame->session.presetLibrary().factoryPresets();
    REQUIRE (presets.size() == 2);
    editor.source.chip().pick (1);
    p.set ("band3_gain", 4);
    for (const auto& preset : presets)
    {
        REQUIRE (frame->session.loadPreset (preset.preset, preset.name));
        CHECK_FALSE (frame->session.isLoadedPresetModified());
        CHECK (std::abs (value ("comp_source") - 1) < 0.001f);
        CHECK (std::abs (value ("band3_gain") - 4) < 0.001f);
        const int expected = preset.name == "Light touch" ? -14 : -28;
        CHECK (std::abs (column->fader().getValue() - expected) < 0.001);
    }
    column->fader().setValue (-27, juce::sendNotificationSync);
    for (int source = 0; source < 5; ++source)
    {
        editor.source.chip().pick (source);
        CHECK (std::abs (value ("comp_threshold") + 27) < 0.001f);
        CHECK (std::abs (value ("ratio") - gallery::preview::Compressor::profiles[static_cast<size_t> (source)].ratio) < 0.001f);
    }
    CHECK (harness::findChild<plugkit::ui::FooterAdvanced> (editor.footer) == nullptr);
    p.set ("comp_view", 1);
    REQUIRE (expanded->isVisible());
    auto* mainRow = harness::findChild<staple::HeroRow> (*expanded);
    REQUIRE (mainRow != nullptr);
    CHECK (mainRow->isVisible());
    REQUIRE (editor.key.isVisible());
    editor.key.chip().pick (1);
    CHECK (value ("comp_key") == 1);
    auto* listen = harness::findChild<staple::IconButton> (*expanded, [] (auto& c) { return c.getTitle() == "Detection Audition"; });
    REQUIRE (listen != nullptr);
    listen->setState (juce::Button::buttonDown);
    CHECK (listen->getToggleState());
    listen->setState (juce::Button::buttonNormal);
    CHECK_FALSE (listen->getToggleState());
    for (auto [id, name] : { std::pair { "comp_hp_slope", "High-Pass Slope" }, { "comp_lp_slope", "Low-Pass Slope" } })
    {
        auto* slope = harness::findChild<plugkit::ui::PopoverSlider> (*expanded, [name] (auto& c) { return c.getTitle() == name; });
        REQUIRE (slope != nullptr);
        slope->setValue (36, juce::sendNotificationSync);
        CHECK (value (id) == 36);
    }
    auto* gate = harness::findChild<staple::SectionTab> (*expanded);
    REQUIRE (gate != nullptr);
    CHECK_FALSE (gate->isOpen());
    gate->setOpen (true);
    auto* gateHold = harness::findChild<staple::ParameterRing> (*expanded, [] (auto& c) { return c.getName() == "Gate Hold"; });
    REQUIRE (gateHold != nullptr);
    auto* card = gateHold->findParentComponentOfClass<staple::SlideOutPanel>();
    REQUIRE (card != nullptr);
    CHECK (card->isCard());
    CHECK_FALSE (card->getBounds().intersects (mainRow->getBounds()));
    CHECK (gateHold->getBounds() == card->secondKnob().getBounds());
    auto* position = harness::findChild<staple::ChoiceChip> (*card);
    REQUIRE (position != nullptr);
    position->pick (1);
    CHECK (value ("comp_gate_position") == 1);
    p.set ("gate_on", 1);
    REQUIRE (gateHold->isEnabled());
    auto* copy = harness::findChild<staple::ParameterRing> (page, [gateHold] (auto& c) {
        return &c != gateHold && c.getName() == "Gate Hold";
    });
    REQUIRE (copy != nullptr);
    gateHold->setValue (87, juce::sendNotificationSync);
    CHECK (std::abs (copy->getValue() - 87) < 0.01);
    CHECK (std::abs (value ("comp_gate_hold") - 87) < 0.01);
    auto* outMeter = harness::findChild<plugkit::ui::OutputMeter> (editor);
    REQUIRE (outMeter != nullptr);
    CHECK (outMeter->getParentComponent()->isVisible());
    p.set ("comp_threshold", -31);
    p.set ("comp_view", 0);
    CHECK (std::abs (column->fader().getValue() + 31) < 0.001);
    editor.footer.viewSwitch().onClick();
    CHECK (editor.getWidth() == 960);
    CHECK (editor.getHeight() == 520);
    CHECK_FALSE (editor.view.isVisible());
    CHECK (harness::findChild<plugkit::ui::FooterAdvanced> (editor.footer) == nullptr);
    auto* sat = harness::findChild<plugkit::ui::FooterReadout> (editor.footer, [] (auto& c) { return c.getTitle() == "Saturation and stereo"; });
    REQUIRE (sat != nullptr);
    REQUIRE (sat->isVisible());
    CHECK (sat->getWidth() > 0);
    sat->onClick();
    CHECK (sat->isOpen());
    p.set ("saturation", 0);
    CHECK_FALSE (sat->setting().isEnabled());
    CHECK (sat->isEnabled());
    p.set ("saturation", 1);
    CHECK (sat->setting().isEnabled());
    sat->setting().setValue (19, juce::sendNotificationSync);
    CHECK (std::abs (value ("comp_drive") - 19) < 0.01);
    CHECK (outMeter->getParentComponent()->isVisible());
    editor.footer.viewSwitch().onClick();
    CHECK (quick->isVisible());
    CHECK_FALSE (sat->isVisible());
    CHECK_FALSE (sat->isOpen());
    p.set ("comp_view", 1);
    CHECK_FALSE (gate->isOpen());
    CHECK (std::abs (value ("comp_gate_hold") - 87) < 0.01);
    CHECK (mainRow->isVisible());
    editor.footer.viewSwitch().onClick();
    for (int i = 0; i < 8; ++i)
    {
        CAPTURE (i);
        p.set ("comp_style", static_cast<float> (i));
        CHECK (editor.style.isVisible());
        CHECK (staple::choiceOf (p.parameter ("comp_style")) == i);
        const auto& style = gallery::preview::compressorStyles[static_cast<size_t> (i)];
        CHECK (std::abs (value ("ratio") - style.midRatio) < 0.001f);
        CHECK (std::abs (value ("comp_attack") - style.attack) < 0.001f);
        int visible = 0;
        for (auto* child : compact->getChildren())
            if (child->isVisible()) ++visible;
        CHECK (visible == 6); // slab, wheel and two controls per side
        p.set ("comp", 100);
        CHECK (std::abs (value ("comp_threshold") - style.endThreshold) < 0.001f);
        CHECK (std::abs (value ("ratio") - style.endRatio) < 0.001f);
        editor.footer.viewSwitch().onClick();
        CHECK_FALSE (compact->isVisible());
        CHECK (expanded->isVisible());
        p.set ("ratio", 3.5f);
        editor.footer.viewSwitch().onClick();
        CHECK (compact->isVisible());
        CHECK_FALSE (expanded->isVisible());
        CHECK (value ("comp_follow") < 0.5f);
        CHECK (std::abs (value ("ratio") - 3.5f) < 0.001f);
    }
    editor.footer.viewSwitch().onClick();
    auto* display = harness::findChild<plugkit::ui::eq::EqDisplay> (*expanded);
    REQUIRE (display != nullptr);
    display->selectBand (2);
    const auto gain = value ("band3_gain");
    REQUIRE (display->keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    display->keyStateChanged (false);
    CHECK (value ("band3_gain") > gain);
}

TEST_CASE ("Gallery compressor detection edits shape the sweep and the gain reduction meter")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    gallery::preview::Compressor c (p);
    p.set ("band3_frequency", 500);
    p.set ("band3_gain", 12);
    const auto boosted = c.response (500);
    p.set ("band3_bypass", 1);
    CHECK (boosted - c.response (500) > 11.9);
    p.set ("detect_low", 2000);
    CHECK (c.response (500) < -20);
    p.set ("hp_bypass", 1);
    CHECK (c.response (500) > -1);
    c.follow (100);
    c.advance (0.1);
    CHECK (c.reduction > 1);
    c.follow (0);
    c.advance (3);
    CHECK (c.reduction < 0.01);
}

TEST_CASE ("Gallery Quick sources drive gain reduction, makeup and bypass")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    gallery::preview::Compressor c (p);
    p.set ("comp_threshold", -42);
    for (size_t source = 0; source < c.profiles.size(); ++source)
    {
        CAPTURE (source);
        c.chooseSource (source);
        p.set ("bypass", 0);
        p.set ("auto_gain", 0);
        c.advance (0.25);
        CHECK (c.reduction > 0);
        CHECK (std::abs (c.output - (c.input - c.reduction)) < 0.001);
        p.set ("auto_gain", 1);
        c.advance (0.005);
        CHECK (c.output > c.input - c.reduction);
        p.set ("bypass", 1);
        c.advance (0.005);
        CHECK (std::abs (c.output - c.input) < 0.001);
        CHECK (c.reduction < 0.001);
    }
}

TEST_CASE ("Gallery Quick cuts reduce detector energy without filtering the input")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    gallery::preview::Compressor c (p);
    for (bool bass : { true, false })
    {
        c.chooseSource (bass ? 1 : 3);
        p.set ("comp_threshold", -40);
        p.set ("hp_bypass", 1);
        c.phase = bass ? 1.5 : 1.6;
        c.reduction = 0;
        c.advance (0.04);
        const auto input = c.input, before = c.reduction;
        p.set (bass ? "detect_low" : "detect_high", bass ? 600 : 200);
        p.set (bass ? "hp_bypass" : "lp_bypass", 0);
        c.phase -= 0.04;
        c.reduction = 0;
        c.advance (0.04);
        CHECK (std::abs (c.input - input) < 0.001);
        CHECK (c.detector < input - 6);
        CHECK (c.reduction < before);
    }
}

TEST_CASE ("Gallery footer and help fade into the window without enclosing edges")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    Look look;
    look.setRefinedSurfaces (true);
    look.setColour (Look::fillId, colour::graphite);
    look.setColour (Look::accentId, colour::greenAccent);
    juce::Component theme;
    theme.setLookAndFeel (&look);
    const auto light = harness::paintImage (600, 72, [&theme] (juce::Graphics& g) {
        plugkit::ui::EditorShell::paintFooterBackground (g, theme, { 0, 0, 600, 72 });
    });
    theme.setLookAndFeel (nullptr);
    const auto alpha = [&] (int x, int y) { return light.getPixelAt (x, y).getAlpha(); };
    CHECK (alpha (300, 36) > alpha (150, 36));
    CHECK (alpha (150, 36) > alpha (0, 36));
    CHECK (alpha (300, 36) < 90);
    CHECK (alpha (0, 36) < 3);
    CHECK (alpha (599, 36) < 3);
    CHECK (alpha (300, 0) < 3);
    CHECK (alpha (300, 71) < 3);
    int compared = 0;
    for (const auto& info : gallery::pages())
    {
        if (! info.plugin && info.slug != "editor")
            continue;
        CAPTURE (info.slug.toStdString());
        gallery::Page page (info, processor, gallery::State::rest, 1520);
        page.setLookAndFeel (&look);
        page.applyState();
        auto* footer = harness::findChild<plugkit::ui::PluginFooter> (page);
        REQUIRE (footer != nullptr);
        const auto image = capture (page);
        const auto bounds = page.getLocalArea (footer, footer->getLocalBounds());
        REQUIRE (bounds.getHeight() == staple::tokens::layout::footerHeight);
        auto* help = harness::findChild<plugkit::ui::HelpStrip> (page);
        REQUIRE (help != nullptr);
        const auto lower = page.getLocalArea (help, help->getLocalBounds());
        CHECK (lower.getX() == bounds.getX());
        CHECK (lower.getRight() == bounds.getRight());
        // Check the centre and both shoulders. The radial wash over the
        // original window can round by a few RGB levels at each gradient step.
        for (int quarter : { 1, 2, 3 })
        {
            const int x = bounds.getX() + quarter * bounds.getWidth() / 4;
            for (int y = bounds.getBottom() - 7; y <= lower.getY(); ++y)
            {
                const auto before = image.getPixelAt (x, y - 1);
                const auto after = image.getPixelAt (x, y);
                CHECK (std::abs (before.getRed() - after.getRed()) <= 3);
                CHECK (std::abs (before.getGreen() - after.getGreen()) <= 3);
                CHECK (std::abs (before.getBlue() - after.getBlue()) <= 3);
            }
        }
        const auto isolated = help->createComponentSnapshot (help->getLocalBounds());
        CHECK (isolated.getPixelAt (1, help->getHeight() / 2).isTransparent());
        // The hint begins at the first setting. The inset is strongest near the top
        // and transparent at the join with the footer.
        const int mid = isolated.getWidth() / 2;
        CHECK (isolated.getPixelAt (mid, 5).getAlpha() > 60);
        CHECK (isolated.getPixelAt (mid, 0).getAlpha() < 20);
        int peakAlpha = 0;
        for (int y = 3; y < 18; ++y)
            for (int x = 17; x <= 31; ++x)
                peakAlpha = std::max (peakAlpha, static_cast<int> (isolated.getPixelAt (x, y).getAlpha()));
        CHECK (peakAlpha > 60);
        ++compared;
        page.setLookAndFeel (nullptr);
    }
    CHECK (compared == 7);
}

TEST_CASE ("Gallery product studies load example presets and release overlays when navigating")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    for (const auto& info : gallery::pages())
    {
        if (! info.plugin || info.slug == "comp1" || info.slug == "limiter1") continue;
        CAPTURE (info.slug.toStdString());
        gallery::Page page (info, processor, gallery::State::rest, 1080);
        page.applyState();
        auto* frame = harness::findChild<gallery::preview::EditorFrame<gallery::preview::PreviewShell>> (page);
        REQUIRE (frame != nullptr);
        auto* footer = harness::findChild<PluginFooter> (*frame);
        REQUIRE (footer != nullptr);
        auto& session = frame->session;
        const auto presets = session.presetLibrary().factoryPresets();
        REQUIRE (presets.size() == 2);
        const auto id = info.slug == "gate1" ? "threshold" : info.slug == "reverb1" ? "decay"
                     : info.slug == "delay1" ? "feedback" : "gain_scale";
        REQUIRE (session.loadPreset (presets[0].preset, presets[0].name));
        const auto first = processor.parameter (id).getValue();
        processor.set ("output_gain", -5);
        processor.set ("delay_tempo", 150);
        REQUIRE (session.loadPreset (presets[1].preset, presets[1].name));
        CHECK (std::abs (processor.parameter (id).getValue() - first) > 0.01f);
        CHECK (std::abs (processor.parameterState().getRawParameterValue ("output_gain")->load() + 5) < 0.01f);
        CHECK (processor.parameterState().getRawParameterValue ("delay_tempo")->load() == 150);
        frame->editor.toggleGlobalBypass();
        CHECK (processor.parameter ("bypass").getValue() > 0.5f);
        session.editHistory().undo();
        CHECK (processor.parameter ("bypass").getValue() < 0.5f);
        footer->uiScaleMenu().pick (150);
        REQUIRE (frame->viewport.getHorizontalScrollBar().isVisible());
        footer->outputReadout().onClick();
        REQUIRE (footer->outputPopover().isOpen());
        // Destruction with the popover still open must be safe.
    }
}

TEST_CASE ("Gallery limiter shares Input, Mix and Auto Gain with its loudness workflow")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    gallery::preview::LoudnessFeed feed (p);
    using State = plugkit::ui::MatchPlan::State;
    p.set ("mix", 0);
    p.set ("input_pan", -100);
    REQUIRE (feed.plan().state == State::parallel);
    gallery::preview::PreviewHistory source (p);
    std::array<gallery::preview::PreviewPeak, 1000> records {};
    REQUIRE (source.readLevels (records.data(), 1000) == 1000);
    CHECK (records.back().rightOutput < -75);
    CHECK (records.back().output > -60);
    p.set ("mix", 100);
    p.set ("auto_gain", 1);
    CHECK (source.settings().autoGain);
    CHECK (feed.plan().state == State::compensated);
}

TEST_CASE ("Gallery limiter output follows the True Peak setting")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    gallery::preview::PreviewHistory source (processor);
    std::array<gallery::preview::PreviewPeak, 200> records {};
    for (const bool enabled : { false, true, false })
    {
        processor.set ("true_peak", enabled ? 1 : 0);
        const auto count = source.readLevels (records.data(), static_cast<int> (records.size()));
        REQUIRE (count > 0);
        CHECK (source.truePeak == enabled);
        double samplePeak = plugkit::levelFloorDb;
        for (int i = 0; i < count; ++i)
            samplePeak = std::max (samplePeak, records[static_cast<size_t> (i)].output);
        CHECK (source.outputPeaks[0] >= samplePeak - 0.001);
        if (! enabled) CHECK (std::abs (source.outputPeaks[0] - samplePeak) < 0.001);
    }
}

TEST_CASE ("Gallery limiter recovery follows Release and bypass returns the delayed dry signal")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    processor.set ("auto_release", 0);
    processor.set ("limiter_gain", 12);
    processor.set ("ceiling", -4);
    const auto recovery = [&] (float release) {
        processor.set ("limiter_release", release);
        gallery::preview::PreviewHistory source (processor);
        std::vector<gallery::preview::PreviewPeak> records (1000);
        REQUIRE (source.readLevels (records.data(), 1000) == 1000);
        double sum = 0, peak = -100;
        for (const auto& record : records)
        {
            peak = std::max ({ peak, record.output, record.rightOutput });
            sum += record.reduction;
        }
        CHECK (peak <= -3.9);
        CHECK (peak > -7);
        source.bypass.store (1);
        const int count = source.readLevels (records.data(), 1000);
        REQUIRE (count > 0);
        for (int i = 0; i < count; ++i)
        {
            const auto& record = records[static_cast<size_t> (i)];
            CHECK (std::abs (record.input - record.output) < 0.001);
            CHECK (std::abs (record.rightInput - record.rightOutput) < 0.001);
            CHECK (record.reduction < 0.001);
        }
        return sum;
    };
    const double fast = recovery (5);
    CHECK (recovery (800) > fast + 100);
}

TEST_CASE ("Gallery EQ post spectrum follows each band at the frequency it processes")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::preview::LiveEq live;
    const auto set = [&] (const char* field, float value) {
        auto& p = *live.parameters.find (5, field);
        p.setValueNotifyingHost (p.convertTo0to1 (value));
    };
    const auto tone = [&] (plugkit::ui::eq::Tap tap, double hz) {
        std::array<float, 2400> data {};
        live.readAnalysis (tap, data.data(), static_cast<int> (data.size()));
        double sine = 0, cosine = 0;
        for (size_t i = 0; i < data.size(); ++i)
        {
            const double a = juce::MathConstants<double>::twoPi * hz * static_cast<double> (i) / live.sampleRate();
            sine += data[i] * std::sin (a);
            cosine += data[i] * std::cos (a);
        }
        return 20 * std::log10 (std::hypot (sine, cosine));
    };
    using Tap = plugkit::ui::eq::Tap;
    const double pre = tone (Tap::preEq, 3000);
    set ("gain", 12);
    CHECK (tone (Tap::postEq, 3000) > pre + 11);
    CHECK (std::abs (tone (Tap::preEq, 3000) - pre) < 0.01);
    set ("frequency", 180);
    CHECK (tone (Tap::postEq, 3000) < pre + 1);
    CHECK (tone (Tap::postEq, 180) > tone (Tap::preEq, 180) + 11);
    set ("bypass", 1);
    CHECK (tone (Tap::postEq, 180) < tone (Tap::preEq, 180) + 3);
    std::atomic<float> bypass { 1 };
    live.bypass = &bypass;
    CHECK (std::abs (tone (Tap::postEq, 400) - tone (Tap::preEq, 400)) < 0.01);
}

TEST_CASE ("Gallery EQ thresholds and detection limits move each signed range independently")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::preview::LiveEq live;
    const auto set = [&] (int slot, const char* field, float value) {
        auto& p = *live.parameters.find (slot, field);
        p.setValueNotifyingHost (p.convertTo0to1 (value));
    };
    set (3, "dynamic_range", -8);
    set (5, "dynamic_range", 7);
    set (5, "threshold", 0);
    live.drive = -12;
    live.advance (1);
    CHECK (live.liveGainDb (3) < -3);
    CHECK (live.liveGainDb (5) < -4.9);
    set (5, "threshold", -40);
    set (3, "detection_low", 800);
    set (3, "release", 0);
    live.advance (1);
    CHECK (live.liveGainDb (5) > 1.9);
    CHECK (live.liveGainDb (3) > 3.9);
    set (3, "detection_source", 1);
    set (3, "detection_low", 60);
    set (3, "attack", 100);
    live.advance (0.001);
    CHECK (live.liveGainDb (3) > 3);
    live.advance (1);
    CHECK (live.liveGainDb (3) < -3);
    set (3, "dynamics_bypass", 1);
    CHECK (std::abs (live.liveGainDb (3) - 4) < 0.01);
}

TEST_CASE ("Gallery compressor gates before compression and uses timing for makeup")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    gallery::preview::Compressor c (p);
    c.chooseSource (0);
    p.set ("gate_threshold", 0);
    p.set ("auto_gain", 0);
    p.set ("ratio", 1);
    c.advance (1);
    CHECK (c.gateReduction > 19);
    p.set ("comp_gate_range", 6);
    c.advance (1);
    CHECK (std::abs (c.gateReduction - 6) < 0.1);
    CHECK (std::abs (c.input - c.output - c.gateReduction) < 0.01);
    p.set ("gate_on", 0);
    c.advance (0.1);
    CHECK (std::abs (c.output - c.input) < 0.01);
    p.set ("auto_gain", 1);
    CHECK (std::abs (c.outputTrim()) < 0.01);
    p.set ("ratio", 4);
    p.set ("comp_threshold", -28);
    p.set ("comp_attack", 1);
    const auto fast = c.makeupDb();
    p.set ("comp_attack", 30);
    CHECK (fast > c.makeupDb() + 1);
    CHECK (std::abs (c.outputTrim()) < 0.01);
    p.set ("gate_on", 1);
    p.set ("bypass", 1);
    c.advance (0.2);
    CHECK (std::abs (c.output - c.input) < 0.01);
    CHECK (c.gateReduction < 0.01);
}

TEST_CASE ("Gallery Reverb measures pre-delay, hold, bypass and decay on the same stereo tank")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    p.set ("pre_delay_ms", 100);
    p.set ("reverb_shimmer", 0);
    p.set ("mix", 100);
    p.set ("decay", 2);
    gallery::preview::ReverbField field (p);
    for (int i = 0; i < 3; ++i)
        CHECK (field.advance (-90).tailDb <= -89);
    for (int i = 0; i < 13; ++i) field.advance (-90);
    auto power = [&] {
        double sum = 0;
        for (int i = 0; i < 6; ++i)
        {
            field.advance (-90, false);
            sum += field.midPower + field.sidePower;
        }
        return sum;
    };
    const auto initial = power();
    REQUIRE (initial > 1.0e-8);
    SECTION ("Bypass preserves the existing tail and ignores output gain")
    {
        p.set ("bypass", 1);
        p.set ("output_gain", -60);
        field.output.readOutputLevel (0);
        CHECK (power() > initial * 0.01);
        CHECK (field.output.readOutputLevel (0).peakDb > -70);
    }
    SECTION ("Freeze and Infinite retain energy until a finite decay resumes")
    {
        p.set ("reverb_freeze", 1);
        const double frozen = power();
        for (int i = 0; i < 5; ++i) power();
        CHECK (power() > frozen * 0.25);
        p.set ("decay", 20);
        p.set ("reverb_freeze", 0);
        const double infinite = power();
        for (int i = 0; i < 5; ++i) power();
        CHECK (power() > infinite * 0.25);
        p.set ("decay", 0.3f);
        for (int i = 0; i < 5; ++i) power();
        CHECK (power() < infinite * 0.001);
    }
    SECTION ("A one second decay loses about 60 dB in one second with flat damping")
    {
        p.set ("decay", 1);
        p.set ("low_decay", 1);
        p.set ("high_decay", 1);
        p.set ("reverb_tone", 20000);
        power();
        const double start = power();
        for (int i = 0; i < 4; ++i) power();
        const double loss = 10 * std::log10 (start / power());
        CHECK (loss > 50);
        CHECK (loss < 72);
    }
}

TEST_CASE ("Gallery Reverb width controls the wet side and output meters follow pan and clip reset")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    p.set ("mix", 100);
    p.set ("reverb_width", 0);
    p.set ("auto_gain", 0);
    gallery::preview::ReverbField field (p);
    for (int i = 0; i < 15; ++i) field.advance (-90);
    const auto left = field.output.readOutputLevel (0), right = field.output.readOutputLevel (1);
    REQUIRE (left.peakDb > -80);
    CHECK (std::abs (left.peakDb - right.peakDb) < 0.001);
    CHECK (std::abs (left.rmsDb - right.rmsDb) < 0.001);
    CHECK (field.sidePower == 0);
    p.set ("reverb_width", 150);
    p.set ("output_pan", -100);
    field.advance (-90);
    CHECK (field.sidePower > 0);
    CHECK (field.output.readOutputLevel (1).peakDb < -80);
    CHECK (field.output.readOutputLevel (0).peakDb > -80);
    p.set ("mix", 0);
    p.set ("output_gain", 24);
    for (int i = 0; i < 80; ++i) field.advance (-90);
    CHECK (field.output.isClipLit (0));
    CHECK_FALSE (field.output.isClipLit (1));
    field.output.clearClipLights();
    CHECK_FALSE (field.output.isClipLit (0));
}

TEST_CASE ("Gallery Reverb input and wet spectra share a clock and width preserves the mid signal")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    p.set ("pre_delay_ms", 100);
    gallery::preview::ReverbField normal (p), wide (p);
    const auto energy = [] (const auto& samples) {
        double sum = 0;
        for (double x : samples) sum += x * x;
        return sum;
    };
    for (int i = 0; i < 20; ++i)
    {
        p.set ("reverb_width", 100);
        normal.advance (-90);
        p.set ("reverb_width", 150);
        wide.advance (-90);
        if (i == 0)
        {
            CHECK (energy (normal.analysis->input) > 0);
            CHECK (energy (normal.analysis->wet) == 0);
        }
    }
    CHECK (normal.analysis->sequence == 20);
    CHECK (energy (normal.analysis->input) == 0);
    CHECK (energy (normal.analysis->wet) > 0);
    CHECK (normal.sidePower > 0);
    CHECK (std::abs (normal.midPower - wide.midPower) < 1.0e-8);
    CHECK (std::abs (wide.sidePower / normal.sidePower - 2.25) < 0.001);
}

TEST_CASE ("Gallery delay repeats follow time, feedback, filters and transport")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    const auto bindings = p.delayBindings();
    p.set ("delay_sync", 0);
    p.set ("echo_ms", 100);
    p.set ("feedback", 50);
    gallery::preview::DelayPreview signal;
    const auto tick = [&] (double input = -100, bool bypass = false) { return signal.advance (bindings, input, bypass).echoDb; };
    SECTION ("Ping-pong loses feedback and loop gain on each repeat")
    {
        const auto loss = 20 * std::log10 (bindings.loopGain (1000));
        CHECK (tick (-6) <= -99);
        CHECK (tick() <= -99);
        CHECK (tick() <= -99);
        CHECK (std::abs (tick() + 6) < 0.01);
        tick();
        tick();
        CHECK (std::abs (tick() - (-12.0206 + loss)) < 0.01);
    }
    SECTION ("Partial Cross splits the first repeat and high feedback stays bounded")
    {
        p.set ("delay_cross", 50);
        p.set ("delay_start", 1);
        tick (-6);
        CHECK (signal.lines[1][0] > 0.49);
        CHECK (signal.lines[0][0] < 0.001);
        tick();
        tick();
        tick();
        CHECK (std::abs (signal.lines[0][3] - signal.lines[1][3]) < 0.001);
        CHECK (signal.lines[0][3] > 0.1);
        p.set ("feedback", 200);
        REQUIRE (bindings.read().feedback > 1.99);
        double peak = -100;
        for (int i = 0; i < 300; ++i) peak = std::max (peak, tick());
        CHECK (peak > 0);
        CHECK (peak < 12.05);
    }
    SECTION ("Dual and early taps")
    {
        p.set ("delay_mode", 1);
        p.set ("echo_right_ms", 200);
        p.set ("feedback", 0);
        p.set ("delay_taps", 1);
        p.set ("tap_count", 1);
        p.set ("tap_0_time", 0.333f);
        tick (-6);
        CHECK (tick() <= -99);
        CHECK (signal.echoes[0] > 0.2);
        tick();
        CHECK (tick() > -10);
        tick();
        tick();
        CHECK (tick() > -10);
    }
    SECTION ("Bypass stops new sends and preserves a frozen tail")
    {
        tick (-6);
        p.set ("delay_freeze", 1);
        for (int i = 0; i < 3; ++i)
        {
            tick (0, true);
            tick (0, true);
            CHECK (std::abs (tick (0, true) + 6) < 0.01);
        }
        p.set ("delay_freeze", 0);
        p.set ("feedback", 0);
        tick (0, true);
        tick (0, true);
        CHECK (std::abs (tick (0, true) + 6) < 0.01);
        for (int i = 0; i < 8; ++i) CHECK (tick() <= -99);
    }
    SECTION ("Synced echoes track tempo")
    {
        p.set ("delay_sync", 1);
        p.set ("echo_note", 12);
        for (float bpm : { 90.0f, 180.0f })
        {
            p.set ("delay_tempo", bpm);
            signal = {};
            tick (-6);
            const int frames = juce::roundToInt (plugkit::noteSeconds (bindings.read().noteLeft, bpm) * signal.rate);
            for (int i = 1; i < frames; ++i)
                REQUIRE (tick() <= -99);
            CHECK (tick() > -10);
        }
    }
}

TEST_CASE ("Gallery gate source changes the excitation and the footer controls the output trace")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    using Feed = gallery::preview::GateFeed;
    std::array<double, 4> levels {};
    for (size_t i = 0; i < levels.size(); ++i)
    {
        processor.set ("gate_source", static_cast<float> (i));
        processor.set ("output_gain", -4);
        processor.set ("bypass", 0);
        Feed feed (processor);
        std::array<Feed::Record, 901> data {};
        feed.readLevels (data.data(), static_cast<int> (data.size()));
        const auto& sample = data.back();
        levels[i] = sample.inputDb;
        CHECK (std::abs (sample.outputDb - sample.inputDb + sample.gainReductionDb + 4) < 0.001);
        processor.set ("bypass", 1);
        feed.readLevels (data.data(), 1);
        CHECK (data.front().outputDb == data.front().inputDb);
        CHECK (data.front().gainReductionDb == 0);
    }
    std::sort (levels.begin(), levels.end());
    for (size_t i = 1; i < levels.size(); ++i)
        CHECK (levels[i] - levels[i - 1] > 1);
}

TEST_CASE ("Gallery limiter processes DC filtering, bit depth and noise shaping before metering")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    const auto render = [&] (float filter, float depth, float shaping) {
        processor.set ("dc_filter", filter);
        processor.set ("dither", depth);
        processor.set ("shaping", shaping);
        gallery::preview::PreviewHistory source (processor);
        std::vector<gallery::preview::PreviewPeak> records (600);
        source.readLevels (records.data(), static_cast<int> (records.size()));
        std::vector<double> peaks;
        for (const auto& record : records)
            peaks.push_back (record.output);
        return peaks;
    };
    const auto clean = render (0, 0, 0);
    CHECK (clean == render (0, 0, 2));
    CHECK (clean != render (1, 0, 0));
    const auto flat = render (0, 1, 0);
    CHECK (flat != clean);
    CHECK (flat != render (0, 1, 2));
    CHECK (flat != render (0, 2, 0));
}

TEST_CASE ("Gallery plugin headers and footers share bypass, output reset, scale and help interactions")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    for (const auto* slug : { "eq1", "comp1", "gate1", "delay1", "reverb1", "limiter1" })
    {
        CAPTURE (slug);
        gallery::GalleryProcessor processor;
        const auto& pages = gallery::pages();
        const auto info = std::find_if (pages.begin(), pages.end(), [slug] (const auto& item) { return item.slug == slug; });
        REQUIRE (info != pages.end());
        gallery::Page page (*info, processor, gallery::State::rest, 1080);
        page.applyState();
        auto* footer = harness::findChild<PluginFooter> (page);
        REQUIRE (footer != nullptr);
        auto* header = harness::findChild<HeaderBar> (page);
        REQUIRE (header != nullptr);
        CHECK (harness::findChild<HeaderBypass> (*footer) == nullptr);
        auto& power = header->globalBypass().button();
        const auto position = header->getLocalArea (&power, power.getLocalBounds());
        CHECK (position.getRight() == header->getWidth() - 6);
        auto& output = footer->outputReadout();
        CHECK (footer->outputPopover().outputPanRing() != nullptr);
        REQUIRE (footer->hasInput());
        auto& input = footer->inputReadout();
        auto& inputPanel = footer->inputPopover();
        REQUIRE (footer->outputPopover().mixKnob() != nullptr);
        CHECK (input.getRight() < output.getX());
        CHECK (input.getExplicitFocusOrder() < output.getExplicitFocusOrder());
        input.onClick();
        REQUIRE (inputPanel.isOpen());
        processor.set ("input_gain", -4.0f);
        CHECK (std::abs (inputPanel.inputGainKnob()->getValue() + 4) < 0.001);
        REQUIRE (input.keyPressed (juce::KeyPress (juce::KeyPress::homeKey)));
        CHECK (std::abs (inputPanel.inputGainKnob()->getValue()) < 0.001);
        output.onClick();
        CHECK_FALSE (inputPanel.isOpen());
        CHECK (footer->outputPopover().isOpen());
        auto* mix = footer->outputPopover().mixKnob();
        CHECK (inputPanel.inputGainKnob()->getDiameter() == mix->getDiameter());
        mix->setValue (43.0, juce::sendNotificationSync);
        CHECK (std::abs (processor.parameterState().getRawParameterValue ("mix")->load() - 43) < 0.01);
        processor.set ("mix", 100);
        CHECK (std::abs (mix->getValue() - 100) < 0.01);
        footer->outputPopover().close();
        for (auto* item : std::array<juce::Component*, 3> { &power, &output, &footer->uiScaleMenu() })
            CHECK_FALSE (staple::helpAt (item).isEmpty());
        auto* shell = header->findParentComponentOfClass<EditorShell>();
        REQUIRE (shell != nullptr);
        const auto snapshot = [&] { return shell->createComponentSnapshot (shell->getLocalBounds()); };
        harness::settle (120);
        const auto active = snapshot();
        const auto headerWidth = header->globalBypass().getWidth();
        processor.set ("bypass", 1);
        CHECK (header->globalBypass().isBypassed());
        REQUIRE (harness::settleUntil ([&] { return EditorShell::signalActivity (*footer) <= 0; }));
        harness::settle (350);
        const auto quiet = snapshot();
        CHECK (header->globalBypass().getWidth() == headerWidth);
        CHECK (changedPixels (active, quiet) > 10000);
        harness::settle (180);
        CHECK (changedPixels (quiet, snapshot()) == 0);
        CHECK (output.isEnabled());
        if (auto* meter = harness::findChild<OutputMeter> (*shell))
            CHECK (meter->numberText() == meterNumberText (-std::numeric_limits<double>::infinity()));
        CHECK (header->getLocalArea (&power, power.getLocalBounds()) == position);
        processor.set ("bypass", 0);
        CHECK_FALSE (header->globalBypass().isBypassed());
        REQUIRE (harness::settleUntil ([&] { return EditorShell::signalActivity (*footer) >= 1; }));
        CHECK (changedPixels (quiet, snapshot()) > 10000);
        processor.set ("output_gain", -4);
        REQUIRE (std::abs (output.outputGain().getValue() + 4) < 0.01);
        const auto centre = output.getLocalBounds().getCentre().toFloat();
        output.mouseDown (harness::mouseEvent (output, centre, juce::ModifierKeys::leftButtonModifier, centre, 2));
        output.mouseUp (harness::mouseEvent (output, centre, {}, centre, 2));
        CHECK (std::abs (processor.parameterState().getRawParameterValue ("output_gain")->load()) < 0.01f);
        CHECK_FALSE (footer->outputPopover().isOpen());
        output.onClick();
        CHECK (footer->outputPopover().isOpen());
        footer->outputPopover().close();
        footer->uiScaleMenu().pick (125);
        CHECK (footer->uiScaleMenu().shownPercent() == 125);
        footer->uiScaleMenu().pick (100);
        CHECK (footer->uiScaleMenu().shownPercent() == 100);
    }
}

TEST_CASE ("Gallery Duck and Gate share a key selector and undo the source change in one step")
{
    juce::ScopedJuceInitialiser_GUI gui;
    for (const auto* slug : { "delay1", "reverb1" })
    {
        CAPTURE (slug);
        gallery::GalleryProcessor processor;
        const auto& pages = gallery::pages();
        const auto info = std::find_if (pages.begin(), pages.end(), [slug] (const auto& item) { return item.slug == slug; });
        REQUIRE (info != pages.end());
        gallery::Page page (*info, processor, gallery::State::rest, 1080);
        page.applyState();
        auto* frame = harness::findChild<gallery::preview::EditorFrame<gallery::preview::PreviewShell>> (page);
        REQUIRE (frame != nullptr);
        auto* panel = harness::findChild<staple::SlideOutPanel> (*frame);
        REQUIRE (panel != nullptr);
        auto* selector = harness::findChild<plugkit::ui::FooterSelector> (*frame, [] (auto& item) { return item.getLabel() == "Key"; });
        REQUIRE (selector != nullptr);
        auto* key = &selector->chip();
        REQUIRE (key != nullptr);
        CHECK (staple::helpAt (key).title == "Key");
        CHECK (staple::helpAt (key).text.contains ("simulated"));
        REQUIRE (panel->threshold().readLevel != nullptr);
        CHECK (std::isfinite (panel->threshold().readLevel()));

        auto& source = processor.parameter (info->slug == "delay1" ? "delay_key" : "reverb_key");
        auto& history = frame->session.editHistory();
        const auto steps = history.undoSteps();
        REQUIRE (source.getValue() < 0.5f);
        key->pick (1);
        CHECK (key->getButtonText() == "External");
        CHECK (source.getValue() > 0.5f);
        REQUIRE (history.undoSteps() == steps + 1);
        history.undo();
        CHECK (source.getValue() < 0.5f);
    }
}

TEST_CASE ("Gallery delay and reverb use compact time effect buttons and release Freeze on preset load")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    for (const auto* slug : { "delay1", "reverb1" })
    {
        CAPTURE (slug);
        gallery::GalleryProcessor p;
        const auto& pages = gallery::pages();
        const auto info = std::find_if (pages.begin(), pages.end(), [slug] (const auto& item) { return item.slug == slug; });
        REQUIRE (info != pages.end());
        gallery::Page page (*info, p, gallery::State::rest, 1080);
        page.applyState();
        auto* frame = harness::findChild<gallery::preview::EditorFrame<gallery::preview::PreviewShell>> (page);
        REQUIRE (frame != nullptr);
        auto& session = frame->session;
        auto button = [&] (const char* name) {
            auto* item = harness::findChild<staple::IconButton> (*frame, [name] (auto& b) { return b.getTitle() == name; });
            REQUIRE (item != nullptr);
            CHECK (item->getWidth() >= 20);
            CHECK_FALSE (staple::helpAt (item).isEmpty());
            return item;
        };
        auto* freeze = button ("Freeze");
        auto* listen = button ("Key Listen");
        CHECK (listen->getX() >= freeze->getRight());
        CHECK (listen->getBounds().getCentreY() == freeze->getBounds().getCentreY());
        const auto edits = session.editHistory().undoSteps();
        listen->setState (juce::Button::buttonDown);
        CHECK (p.wetListen.get());
        CHECK (listen->isLit());
        listen->setState (juce::Button::buttonNormal);
        CHECK_FALSE (p.wetListen.get());
        CHECK_FALSE (listen->isLit());
        CHECK (session.editHistory().undoSteps() == edits);
        p.set ("bypass", 1);
        CHECK_FALSE (listen->isEnabled());
        p.set ("bypass", 0);
        CHECK (listen->isEnabled());
        const bool delay = info->slug == "delay1";
        if (! delay)
        {
            auto* sync = harness::findChild<staple::IconButton> (*frame, [] (auto& item) { return item.getTitle() == "Pre-delay Sync"; });
            REQUIRE (sync != nullptr);
            sync->setToggleState (! sync->getToggleState(), juce::sendNotificationSync);
            CHECK (sync->getToggleState() == (p.parameter ("reverb_sync").getValue() > 0.5f));
            CHECK (sync->getY() > freeze->getBottom());
        }
        freeze->setToggleState (true, juce::sendNotificationSync);
        REQUIRE (p.parameter (delay ? "delay_freeze" : "reverb_freeze").getValue() > 0.5f);
        const auto presets = session.presetLibrary().factoryPresets();
        REQUIRE (session.loadPreset (presets.front().preset, presets.front().name));
        CHECK_FALSE (freeze->isLit());
        if (! delay) continue;
        auto* view = harness::findChild<DelayVisualizer> (*frame);
        REQUIRE (view != nullptr);
        auto* taps = button ("Edit taps");
        CHECK (staple::helpAt (taps).text.startsWith ("Adds taps between the echoes"));
        CHECK_FALSE (freeze->getBounds().intersects (taps->getBounds()));
        view->setView (DelayVisualizer::View::field);
        taps->setToggleState (true, juce::sendNotificationSync);
        CHECK (p.parameter ("delay_taps").getValue() > 0.5f);
        CHECK (view->view() == DelayVisualizer::View::field);
        auto* sync = button ("Sync");
        auto* time = sync->findParentComponentOfClass<staple::Wheel>();
        REQUIRE (time != nullptr);
        CHECK (time->labelText().equalsIgnoreCase ("Time"));
        CHECK (time->cornerIcon (staple::Wheel::Corner::lowerRight) == sync);
        REQUIRE (time->choiceDots() != nullptr);
        CHECK (time->choiceDots()->count() == p.parameter ("delay_style").getNumSteps());
        auto* gate = button ("Gate");
        auto* panel = gate->findParentComponentOfClass<staple::SlideOutPanel>();
        REQUIRE (panel != nullptr);
        auto* threshold = &panel->threshold();
        CHECK_FALSE (threshold->isEnabled());
        gate->setToggleState (true, juce::sendNotificationSync);
        CHECK (threshold->isEnabled());
        threshold->setValue (-24, juce::sendNotificationSync);
        CHECK (harness::findChild<FooterReadout> (*frame, [] (auto& c) { return c.getName() == "Gate threshold"; }) == nullptr);
        auto* tempo = harness::findChild<FooterReadout> (*frame, [] (auto& c) { return c.getName() == "Tempo"; });
        REQUIRE (tempo != nullptr);
        auto* tap = button ("Tap tempo");
        CHECK (tap->getTooltip().isEmpty());
        CHECK (time->cornerIcon (staple::Wheel::Corner::lowerLeft) == tap);
        CHECK (tap->getRight() <= sync->getX());
        auto* channels = harness::findChild<staple::SegmentedSwitch> (*frame, [] (auto& c) { return c.getName() == "Time Channel"; });
        REQUIRE (channels != nullptr);
        p.set ("delay_mode", 0);
        CHECK_FALSE (channels->isVisible());
        p.set ("delay_mode", 1);
        CHECK (channels->isVisible());
        const auto syncArea = channels->getParentComponent()->getLocalArea (sync, sync->getLocalBounds());
        CHECK (! channels->getBounds().intersects (syncArea));
        CHECK (channels->getBounds().getCentreY() < syncArea.getCentreY());
        p.set ("delay_tempo", 300);
        p.set ("delay_freeze", 1);
        REQUIRE (view->isFrozen());
        const auto views = view->getLocalArea (&view->viewSwitch(), view->viewSwitch().getLocalBounds());
        int previousRight = views.getRight();
        for (auto* control : std::array<juce::Component*, 4> { freeze, listen, taps, tempo })
        {
            const auto bounds = view->getLocalArea (control, control->getLocalBounds());
            CHECK (bounds.getX() >= previousRight);
            CHECK (bounds.getCentreY() == views.getCentreY());
            CHECK (view->getLocalBounds().contains (bounds));
            previousRight = bounds.getRight();
        }
        CHECK (tempo->isEnabled());
        CHECK_FALSE (time->knob().commitTypedText ("220 ms"));
        CHECK (time->knob().commitTypedText ("1/8t"));
        p.set ("delay_freeze", 0);
        p.set ("delay_sync", 0);
        CHECK_FALSE (tempo->isEnabled());
        auto* holdSync = button ("Gate Hold Sync");
        p.set ("delay_gate_auto", 1);
        CHECK (p.delayBindings().read().gateAuto);
        CHECK_FALSE (threshold->isEnabled());
        CHECK_FALSE (panel->firstKnob().isEnabled());
        CHECK (holdSync->isEnabled());
        p.set ("delay_hold", 180);
        const auto hold = p.parameter ("delay_hold").getValue();
        holdSync->setToggleState (true, juce::sendNotificationSync);
        CHECK (p.parameter ("delay_hold_sync").getValue() > 0.5f);
        CHECK (tempo->isEnabled());
        CHECK (p.parameter ("delay_sync").getValue() < 0.5f);
        p.set ("delay_hold_note", 12);
        holdSync->setToggleState (false, juce::sendNotificationSync);
        CHECK_FALSE (tempo->isEnabled());
        CHECK (juce::approximatelyEqual (p.parameter ("delay_hold").getValue(), hold));
        p.set ("delay_gate_auto", 0);
        p.set ("delay_channel", 1);
        const auto left = p.parameter ("echo_ms").getValue();
        CHECK_FALSE (time->knob().commitTypedText ("1/8t"));
        CHECK (time->knob().commitTypedText ("0.45 s"));
        CHECK (std::abs (p.delayBindings().read().timeRightMs - 450.0) < 0.01);
        CHECK (p.parameter ("echo_ms").getValue() == left);
        CHECK (threshold->isEnabled());
        auto bindings = p.delayBindings();
        CHECK (std::abs (bindings.read().gateThresholdDb + 24) < 0.01);
        auto* style = harness::findChild<FooterSelector> (*frame, [] (auto& item) { return item.getName() == "Style"; });
        CHECK (style == nullptr);
        CHECK (bindings.loopGain (1000) > 0.999);
        time->choiceDots()->pick (1);
        CHECK (time->choiceDots()->chosen() == 1);
        CHECK (bindings.read().style == DelayVisualizer::Style::tape);
        CHECK (std::abs (bindings.read().lowCutHz - 80) < 0.1);
        CHECK (std::abs (bindings.read().toneHz - 6000) < 0.1);
        session.editHistory().undo();
        CHECK (bindings.read().style == DelayVisualizer::Style::clean);
        CHECK (time->choiceDots()->chosen() == 0);
        CHECK (bindings.loopGain (1000) > 0.999);
    }
}

TEST_CASE ("Gallery Tap Tempo averages four intervals, resets after a pause and edits both channels as one")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    p.set ("delay_sync", 0);
    p.set ("delay_mode", 1);
    const auto bindings = p.delayBindings();
    plugkit::ui::EditHistory history (p);
    gallery::preview::DelayTapTempo counter;
    auto tap = [&] (double time) {
        counter.tap (time, bindings, history, p.parameter ("echo_right"), p.parameter ("echo_right_ms"));
    };
    const auto original = bindings.read();
    tap (0);
    CHECK (history.undoSteps() == 0);
    tap (0.4);
    CHECK (history.undoSteps() == 1);
    CHECK (std::abs (bindings.read().timeLeftMs - 400) < 0.1);
    CHECK (std::abs (bindings.read().timeRightMs - 400) < 0.1);
    history.undo();
    CHECK (std::abs (bindings.read().timeLeftMs - original.timeLeftMs) < 0.1);
    CHECK (std::abs (bindings.read().timeRightMs - original.timeRightMs) < 0.1);
    for (double now : { 1.0, 1.5, 2.0, 2.5 }) tap (now);
    CHECK (std::abs (bindings.read().timeLeftMs - 525) < 0.1);
    tap (6);
    CHECK (std::abs (bindings.read().timeLeftMs - 525) < 0.1);
    p.set ("delay_sync", 1);
    tap (6.5);
    CHECK (std::abs (plugkit::noteSeconds (bindings.read().noteLeft, 120) - 0.5) < 0.001);
    CHECK (std::abs (plugkit::noteSeconds (bindings.read().noteRight, 120) - 0.5) < 0.001);
    CHECK (std::abs (bindings.read().timeRightMs - 525) < 0.1);
}

TEST_CASE ("Gallery Delay1 keeps Duck available and routes each stereo mode to its own controls")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    const auto& pages = gallery::pages();
    const auto info = std::find_if (pages.begin(), pages.end(), [] (const auto& item) { return item.slug == "delay1"; });
    REQUIRE (info != pages.end());
    gallery::Page page (*info, p, gallery::State::rest, 1080);
    page.applyState();
    auto* view = harness::findChild<DelayVisualizer> (page);
    REQUIRE (view != nullptr);
    auto selector = [&] (const char* label) {
        auto* item = harness::findChild<FooterSelector> (page, [label] (auto& c) { return c.getName() == label; });
        REQUIRE (item != nullptr);
        return item;
    };
    auto ring = [&] (const char* name) {
        return harness::findChild<staple::ParameterRing> (page, [name] (auto& c) { return c.getName() == name && c.isVisible(); });
    };
    REQUIRE (ring ("Low Cut") != nullptr);
    CHECK (ring ("Low Cut")->ringValue() == "Off");
    REQUIRE (ring ("Low Cut")->commitTypedText ("1.2 kHz"));
    CHECK_FALSE (ring ("Low Cut")->commitTypedText ("30%"));
    CHECK (std::abs (ring ("Low Cut")->getValue() - 1200.0) < 0.01);
    REQUIRE (ring ("Low Cut")->commitTypedText ("Off"));
    CHECK (ring ("Low Cut")->ringValue() == "Off");
    auto* tone = harness::findChild<staple::LabelledKnob> (page, [] (auto& c) { return c.getName() == "Tone"; });
    REQUIRE (tone != nullptr);
    CHECK (tone->valueText() == "Off");
    auto* start = selector ("Start");
    auto* channel = harness::findChild<staple::SegmentedSwitch> (page, [] (auto& c) { return c.getName() == "Time Channel"; });
    REQUIRE (start != nullptr);
    REQUIRE (channel != nullptr);
    CHECK (selector ("Stereo")->chip().choiceConfig().steps);
    REQUIRE (start->isVisible());
    CHECK_FALSE (channel->isVisible());
    start->chip().pick (1);
    REQUIRE_FALSE (view->drawnEchoes().empty());
    CHECK (view->drawnEchoes().front().channel == 1);
    REQUIRE (ring ("Cross") != nullptr);
    ring ("Cross")->setValue (50, juce::sendNotificationSync);
    REQUIRE (view->drawnEchoes().size() > 2);
    CHECK (view->drawnEchoes()[1].number == view->drawnEchoes()[2].number);
    p.set ("delay_sync", 0);
    p.set ("delay_mode", 0);
    CHECK_FALSE (start->isVisible());
    REQUIRE (ring ("Spread") != nullptr);
    CHECK (ring ("Cross") == nullptr);
    CHECK_FALSE (ring ("Spread")->commitTypedText ("1/8"));
    REQUIRE (ring ("Spread")->commitTypedText ("0.02 s"));
    CHECK (std::abs (view->drawnEchoes().front().seconds - 0.395) < 0.001);
    p.set ("delay_mode", 1);
    REQUIRE (ring ("Spread") != nullptr);
    CHECK_FALSE (ring ("Spread")->isEnabled());
    REQUIRE (channel->isVisible());
    channel->segment (1).onClick();
    auto* right = harness::findChild<staple::Knob> (page, [] (auto& c) { return c.getTitle() == "Time right" && c.getParentComponent()->isVisible(); });
    REQUIRE (right != nullptr);
    right->setValue (640, juce::sendNotificationSync);
    p.set ("bypass", 1);
    CHECK (channel->getWidth() == channel->idealWidth());
    p.set ("bypass", 0);
    const auto settings = p.delayBindings().read();
    CHECK (std::abs (settings.timeLeftMs - 375) < 0.01);
    CHECK (std::abs (settings.timeRightMs - 640) < 0.01);
    auto* strip = harness::findChild<staple::ControlStrip> (page);
    auto* wheel = harness::findChild<staple::Wheel> (page);
    auto* mix = harness::findChild<staple::LabelledKnob> (page, [] (auto& c) { return c.labelText().equalsIgnoreCase ("Mix"); });
    auto* tab = harness::findChild<staple::SectionTab> (page, [] (auto& c) { return c.getName() == "Gate"; });
    auto* card = harness::findChild<staple::SlideOutPanel> (page);
    REQUIRE (strip != nullptr);
    REQUIRE (wheel != nullptr);
    CHECK (mix == nullptr);
    auto* width = harness::findChild<staple::LabelledKnob> (page, [] (auto& c) { return c.labelText().equalsIgnoreCase ("Width"); });
    REQUIRE (width != nullptr);
    REQUIRE (tab != nullptr);
    REQUIRE (card != nullptr);
    REQUIRE (wheel->satellite() != nullptr);
    REQUIRE (wheel->choiceDots() != nullptr);
    CHECK (&wheel->knob() == right);
    CHECK (juce::approximatelyEqual (wheel->knob().getDiameter(), staple::tokens::knob::refined::wheelCompact));
    CHECK (juce::roundToInt (strip->bulgeHeight()) == staple::ControlStrip::bulgeHeightFor (wheel->knob().getDiameter()));
    wheel->satellite()->setValue (53, juce::sendNotificationSync);
    CHECK (std::abs (p.delayBindings().read().feedback - 0.53) < 0.001);
    CHECK (std::abs (p.delayBindings().read().timeRightMs - 640) < 0.01);
    const auto original = wheel->getBounds();
    auto checkAlignment = [&] {
        CHECK (wheel->getBounds() == original);
        CHECK (wheel->getBounds().getCentreX() == strip->getBounds().getCentreX());
        CHECK (tone->getY() + tone->labelTop() == wheel->getY() + wheel->labelTop());
        CHECK (width->getY() + width->labelTop() == wheel->getY() + wheel->labelTop());
        CHECK (tone->getLocalBounds().contains (tone->knob().getBounds()));
        CHECK (strip->getBounds().contains (tone->getBounds()));
    };
    checkAlignment();
    tab->setOpen (true);
    REQUIRE (card->isVisible());
    checkAlignment();
    REQUIRE (ring ("Duck") != nullptr);
    auto& duck = *ring ("Duck");
    REQUIRE (duck.isEnabled());
    duck.setValue (35, juce::sendNotificationSync);
    tab->setOpen (false);
    CHECK_FALSE (card->isVisible());
    CHECK (std::abs (p.delayBindings().read().duck - 0.35) < 0.001);
    REQUIRE (ring ("Low Cut") != nullptr);
    REQUIRE (ring ("Wow") != nullptr);
    width->knob().setValue (35, juce::sendNotificationSync);
    CHECK (std::abs (p.delayBindings().read().width - 0.35) < 0.001);
    p.set ("delay_mode", 2);
    checkAlignment();
    CHECK (std::abs (p.delayBindings().read().cross - 0.5) < 0.001);
    REQUIRE (ring ("Cross") != nullptr);
    CHECK (ring ("Spread") == nullptr);
    wheel->choiceDots()->pick (1);
    CHECK (wheel->choiceDots()->chosen() == 1);
    CHECK (tone->valueText() == valueText::frequency (6000));
    CHECK (ring ("Low Cut")->ringValue() == valueText::frequency (80));
}

TEST_CASE ("Gallery Delay and Gate keep their floating rows and output meters inside the editor")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    for (const auto& info : gallery::pages())
    {
        if (info.slug != "gate1" && info.slug != "delay1") continue;
        gallery::GalleryProcessor processor;
        gallery::Page page (info, processor, gallery::State::rest, 760);
        page.applyState();
        auto* frame = harness::findChild<gallery::preview::EditorFrame<gallery::preview::PreviewShell>> (page);
        REQUIRE (frame != nullptr);
        REQUIRE (harness::findChild<OutputMeter> (*frame) != nullptr);
        auto* wheel = harness::findChild<staple::Wheel> (*frame);
        auto* strip = harness::findChild<staple::ControlStrip> (*frame);
        REQUIRE (wheel != nullptr);
        REQUIRE (strip != nullptr);
        CHECK (strip->getBounds().getCentreX() == wheel->getBounds().getCentreX());
        CHECK (wheel->getParentComponent()->getLocalBounds().contains (wheel->getBounds()));
        CHECK (juce::roundToInt (wheel->knob().getDiameter()) == juce::roundToInt (staple::tokens::knob::refined::wheelCompact));
        CHECK (frame->getWidth() <= 760);
    }
}

TEST_CASE ("Gallery Gate shares a single fixed panel with its isolated study")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    for (const auto& info : gallery::pages())
    {
        if (info.slug != "gate1") continue;
        gallery::GalleryProcessor processor;
        gallery::Page page (info, processor, gallery::State::rest, 760);
        page.applyState();
        auto* frame = harness::findChild<gallery::preview::EditorFrame<gallery::preview::PreviewShell>> (page);
        REQUIRE (frame != nullptr);
        CHECK (harness::findChild<FooterAdvanced> (*frame) == nullptr);
        auto* sourceMenu = harness::findChild<FooterSelector> (*frame, [] (auto& c) { return c.getName() == "Source"; });
        REQUIRE (sourceMenu != nullptr);
        CHECK_FALSE (sourceMenu->chip().choiceConfig().steps);
        auto* panel = harness::findChild<staple::ControlStrip> (*frame);
        auto* wheel = harness::findChild<staple::Wheel> (*frame);
        REQUIRE (panel != nullptr);
        REQUIRE (wheel != nullptr);
        const auto find = [frame] (const char* name) {
            return harness::findChild<staple::LabelledKnob> (*frame, [name] (auto& k) { return k.getName() == name; });
        };
        auto* attack = find ("Attack");
        auto* depth = harness::findChild<staple::HeroControl> (*frame, [] (auto& c) { return c.getTitle() == "Depth"; });
        REQUIRE (depth != nullptr);
        CHECK_FALSE (depth->knob().commitTypedText ("2k"));
        REQUIRE (depth->knob().commitTypedText ("-18 dB"));
        CHECK (std::abs (depth->knob().getValue() - 18.0) < 0.01);
        auto* ratio = harness::findChild<staple::Knob> (*frame, [] (auto& k) { return k.getName() == "Gate Ratio"; });
        REQUIRE (attack != nullptr);
        REQUIRE (ratio != nullptr);
        CHECK (attack->getRight() <= wheel->getX());
        auto* release = find ("Release");
        REQUIRE (release != nullptr);
        CHECK (release->getX() >= depth->getRight());
        CHECK (harness::findChild<staple::ParameterRing> (*release) != nullptr);
        const auto bounds = panel->getBounds();
        CHECK (bounds.contains (attack->getBounds()));
        CHECK (bounds.contains (release->getBounds()));
        auto* copy = harness::findChild<staple::LabelledKnob> (page, [attack] (auto& k) { return &k != attack && k.getName() == "Attack"; });
        REQUIRE (copy != nullptr);
        attack->knob().setValue (0.1, juce::sendNotificationSync);
        CHECK (copy->valueText() == "0.10 ms");
        copy->knob().setValue (0.05, juce::sendNotificationSync);
        CHECK (attack->valueText() == "0.05 ms");
        REQUIRE (ratio->commitTypedText ("2.5:1"));
        CHECK (ratio->textFromValueFunction (ratio->getValue()) == "2.5:1");
        processor.set ("gate_mode", 1);
        CHECK_FALSE (ratio->isEnabled());
        CHECK (panel->getBounds() == bounds);
        processor.set ("gate_mode", 0);
        CHECK (ratio->isEnabled());
        CHECK (ratio->textFromValueFunction (ratio->getValue()) == "2.5:1");
    }
}

TEST_CASE ("Gallery Delay keeps one Feel dial and shares edits with the timing parameter")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    for (const auto& info : gallery::pages())
    {
        if (info.slug != "delay1") continue;
        gallery::GalleryProcessor processor;
        gallery::Page page (info, processor, gallery::State::rest, 760);
        page.applyState();
        auto* frame = harness::findChild<gallery::preview::EditorFrame<gallery::preview::PreviewShell>> (page);
        REQUIRE (frame != nullptr);
        auto* toggle = harness::findChild<FooterAdvanced> (*frame);
        auto* wheel = harness::findChild<staple::Wheel> (*frame);
        auto* panel = harness::findChild<staple::ControlStrip> (*frame);
        CHECK (toggle == nullptr);
        REQUIRE (wheel != nullptr);
        REQUIRE (panel != nullptr);
        const auto original = wheel->getBounds();
        const auto closed = panel->getBounds();
        for (const auto* name : { "Pitch", "Diffuse", "Feel", "Tone", "Drive", "Width" })
        {
            auto* dial = harness::findChild<staple::LabelledKnob> (*frame, [name] (auto& c) { return c.getName() == name; });
            REQUIRE (dial != nullptr);
            if (juce::String (name) == "Pitch") CHECK (dial->knob().paintFaceContent != nullptr);
            CHECK (closed.contains (dial->getBounds()));
        }
        auto matches = [] (auto& k) { return k.getName() == "Feel"; };
        auto* knob = harness::findChild<staple::LabelledKnob> (*frame, matches);
        REQUIRE (knob != nullptr);
        auto* copy = harness::findChild<staple::LabelledKnob> (page, [&] (auto& k) { return &k != knob && matches (k); });
        CHECK (copy == nullptr);
        knob->knob().setValue (12, juce::sendNotificationSync);
        CHECK (std::abs (processor.parameter ("delay_feel").convertFrom0to1 (processor.parameter ("delay_feel").getValue()) - 12) < 0.01);
        CHECK (panel->getBounds() == closed);
        CHECK (wheel->getBounds() == original);
        processor.set ("delay_feel", 7);
        CHECK (std::abs (knob->knob().getValue() - 7) < 0.01);
    }
}

TEST_CASE ("Gallery Delay motion, pitch and resonance shape the simulated repeats")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    processor.set ("delay_sync", 0);
    processor.set ("echo_ms", 100);
    processor.set ("delay_feel", 20);
    processor.set ("delay_tone", 2000);
    auto bindings = processor.delayBindings();
    gallery::preview::DelayPreview signal;
    signal.advance (bindings, -6, false);
    CHECK (std::abs (signal.travel[0] - 3.6) < 0.01);
    signal.change = 1;
    processor.set ("echo_ms", 400);
    signal.advance (bindings, -60, false);
    CHECK (signal.travel[0] > 3.6);
    CHECK (signal.travel[0] < 12.6);
    signal.change = 2;
    signal.advance (bindings, -60, false);
    CHECK (std::abs (signal.travel[0] - 12.6) < 0.01);
    const double flat = bindings.loopGain (2000);
    processor.set ("delay_resonance", 90);
    CHECK (bindings.loopGain (2000) > flat);
    processor.set ("delay_feel", 0);
    processor.set ("echo_ms", 100);
    processor.set ("delay_mode", 0);
    signal = {};
    signal.pitch = 12;
    signal.mirror = true;
    signal.advance (bindings, -12, false);
    for (int i = 0; i < 3; ++i) signal.advance (bindings, -100, false);
    CHECK (signal.frequencies[0][3] == 2000);
    CHECK (signal.frequencies[1][3] == 500);
}

TEST_CASE ("Gallery Gate key listen follows detector filters and bypass restores dry input")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    p.set ("gate_listen", 1);
    p.set ("gate_hp_on", 1);
    p.set ("gate_slope", 2);
    p.set ("gate_ahead_on", 1);
    p.set ("gate_ahead", 5);
    auto key = [&] (float hz) {
        p.set ("gate_hp", hz);
        gallery::preview::GateFeed feed (p);
        std::array<gallery::preview::GateFeed::Record, 512> samples {};
        feed.readLevels (samples.data(), static_cast<int> (samples.size()));
        return samples;
    };
    const auto internal = key (20);
    CHECK (internal.back().outputDb > key (4000).back().outputDb + 10);
    p.set ("gate_key", 1);
    const auto external = key (20);
    CHECK (std::abs (internal.back().inputDb - external.back().inputDb) < 0.001);
    CHECK (std::abs (internal[64].outputDb - external[64].outputDb) > 10);
    p.set ("bypass", 1);
    auto dry = key (4000);
    // With lookahead enabled the dry bypass has the same 10 ms latency
    // as the processed signal, independent of the chosen detection lead.
    constexpr size_t latency = 480 / plugkit::runSamples;
    for (size_t i = latency; i < dry.size(); ++i)
        CHECK (dry[i - latency].inputDb == dry[i].outputDb);
}

TEST_CASE ("Gallery knob faces follow band selection, gate threshold and the active delay time")
{
    juce::ScopedJuceInitialiser_GUI gui;
    for (const auto& info : gallery::pages())
    {
        if (info.slug != "eq1" && info.slug != "gate1" && info.slug != "delay1") continue;
        gallery::GalleryProcessor processor;
        gallery::Page page (info, processor, gallery::State::rest, 1080);
        page.applyState();
        auto* frame = harness::findChild<gallery::preview::EditorFrame<gallery::preview::PreviewShell>> (page);
        REQUIRE (frame != nullptr);
        const auto centre = [] (staple::Knob& k) {
            return k.createComponentSnapshot (k.getLocalBounds().withSizeKeepingCentre (26, 26));
        };
        if (info.slug == "eq1")
        {
            auto* display = harness::findChild<plugkit::ui::eq::EqDisplay> (*frame);
            REQUIRE (display != nullptr);
            for (const auto* name : { "Gain", "Frequency", "Q" })
            {
                auto* knob = harness::findChild<staple::Knob> (*frame, [name] (auto& k) { return k.getName() == name; });
                REQUIRE (knob != nullptr);
                REQUIRE (knob->paintFaceContent != nullptr);
                const auto before = centre (*knob);
                knob->setValue (knob->getMaximum(), juce::sendNotificationSync);
                CHECK (changedPixels (before, centre (*knob)) > 5);
            }
            auto* gain = harness::findChild<staple::Knob> (*frame, [] (auto& k) { return k.getName() == "Gain"; });
            REQUIRE (gain != nullptr);
            const auto band3 = centre (*gain);
            display->selectBand (5);
            CHECK (changedPixels (band3, centre (*gain)) > 5);
            display->selectBand (3);
            CHECK (changedPixels (band3, centre (*gain)) == 0);
            continue;
        }
        if (info.slug == "gate1")
        {
            auto* hero = harness::findChild<staple::Wheel> (*frame);
            REQUIRE (hero != nullptr);
            auto& knob = hero->knob();
            const auto reading = [&] { return hero->createComponentSnapshot (knob.getBounds().withSizeKeepingCentre (100, 36)); };
            auto before = reading();
            auto* ring = harness::findChild<staple::RangeRing> (*hero);
            auto* open = harness::findChild<plugkit::ui::ThresholdLine> (*frame);
            auto* close = harness::findChild<plugkit::ui::CloseLine> (*frame);
            auto* floor = harness::findChild<plugkit::ui::DepthLine> (*frame);
            REQUIRE (ring != nullptr);
            REQUIRE (open != nullptr);
            REQUIRE (close != nullptr);
            REQUIRE (floor != nullptr);
            CHECK (ring->getPlacement() == staple::RangeRing::Placement::belowValue);
            CHECK (std::abs (ring->getMaximum() - 12) < 0.001);
            CHECK (std::abs (floor->getMaximum() - 90) < 0.001);
            CHECK (open->getBounds() == close->getBounds());
            CHECK (open->getBounds() == floor->getBounds());
            CHECK (staple::helpAt (open).title == "Gate Threshold");
            for (auto* guide : std::initializer_list<juce::Component*> { open, close, floor })
            {
                CHECK_FALSE (guide->getWantsKeyboardFocus());
                CHECK_FALSE (guide->isAccessible());
            }
            const auto face = knob.getFaceCentre();
            const auto lane = face.translated (0, -knob.getFaceRadius() - staple::ParameterRing::offset);
            const auto edge = harness::mouseEvent (knob, lane, {}, lane);
            knob.mouseEnter (edge);
            CHECK (close->controlHighlighted);
            CHECK_FALSE (open->controlHighlighted);
            knob.mouseMove (harness::mouseEvent (knob, face, {}, face));
            CHECK (open->controlHighlighted);
            CHECK_FALSE (close->controlHighlighted);
            knob.mouseExit (edge);
            CHECK_FALSE (open->controlHighlighted);
            REQUIRE (close->handleCentre().has_value());
            const auto at = *close->handleCentre();
            const auto guide = harness::mouseEvent (*close, at, {}, at);
            close->mouseEnter (guide);
            CHECK (knob.ringHighlighted());
            CHECK_FALSE (knob.faceHighlighted());
            CHECK_FALSE (knob.isRingLit());
            close->mouseExit (guide);
            CHECK_FALSE (knob.ringHighlighted());
            processor.set ("hysteresis", 3);
            CHECK (changedPixels (before, reading()) == 0);
            processor.set ("threshold", -64);
            CHECK (changedPixels (before, reading()) > 5);
        }
        else
        {
            auto* wheel = harness::findChild<staple::Wheel> (*frame);
            REQUIRE (wheel != nullptr);
            auto& knob = wheel->knob();
            // The Wheel paints its value over the knob and its other children.
            const auto reading = [&] {
                return wheel->createComponentSnapshot (knob.getBounds().withSizeKeepingCentre (100, 36));
            };
            auto before = reading();
            processor.set ("echo_note", 22);
            CHECK (changedPixels (before, reading()) > 5);
            CHECK (knob.tooltipValue().contains ("dotted"));
            processor.set ("delay_tempo", 60);
            CHECK (staple::helpAt (&knob).text.startsWith ("Limited to 8.00 s"));
            processor.set ("delay_tempo", 120);
            CHECK_FALSE (staple::helpAt (&knob).text.startsWith ("Limited"));
            before = reading();
            processor.set ("delay_sync", 0);
            CHECK (changedPixels (before, reading()) > 5);
            processor.set ("delay_mode", 1);
            processor.set ("echo_right_ms", 640);
            before = reading();
            processor.set ("delay_channel", 1);
            CHECK (changedPixels (before, reading()) > 5);
            CHECK (knob.tooltipValue().contains ("640"));
        }
    }
}

TEST_CASE ("Gallery Delay gate follows the selected key independently of the audio input")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    processor.set ("gate_on", 1);
    auto bindings = processor.delayBindings();
    gallery::preview::DelayPreview signal;
    processor.set ("delay_gate_threshold", -20);
    processor.set ("auto_gain", 0);
    processor.set ("width", 100);
    gallery::preview::DelayOutput audio (processor);
    signal.echoes = { 0.5, 0.0 };
    auto wet = [&] (double input, double key) {
        audio.render (signal, bindings, input, key, 1, 30, false);
        return audio.output.readOutputLevel (0).peakDb;
    };
    for (int i = 0; i < 10; ++i) wet (-6, -90);
    CHECK (wet (-6, -90) < -50);
    for (int i = 0; i < 3; ++i) wet (-90, -6);
    CHECK (wet (-90, -6) > -7);
    CHECK (signal.echoes[0] == 0.5);
    processor.set ("gate_on", 0);
    processor.set ("delay_duck", 100);
    for (int i = 0; i < 6; ++i) wet (-90, -3);
    CHECK (wet (-90, -3) < -10);
    processor.set ("delay_key", 1);
    processor.wetListen = true;
    wet (-90, -18);
    CHECK (std::abs (wet (-90, -18) + 18) < 0.1);
    processor.set ("delay_key", 0);
    wet (-12, -18);
    CHECK (std::abs (wet (-12, -18) + 12) < 0.1);
}

TEST_CASE ("Gallery EQ output clips latch until cleared and bypass ignores trim")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    gallery::preview::LiveEq live;
    live.bypass = processor.parameterState().getRawParameterValue ("bypass");
    gallery::preview::EqOutput output (live, processor);
    live.drive = -8;
    processor.set ("output_gain", 24);
    output.advance();
    CHECK (output.isClipLit (0));
    CHECK (output.isClipLit (1));
    processor.set ("bypass", 1);
    output.advance();
    CHECK (output.isClipLit (0));
    output.clearClipLights();
    output.advance();
    CHECK_FALSE (output.isClipLit (0));
    CHECK_FALSE (output.isClipLit (1));
}

TEST_CASE ("Gallery Comp1 external detection and cut slopes affect the key independently of input")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    gallery::preview::Compressor c (p);
    c.chooseSource (0);
    p.set ("gate_on", 0);
    c.advance (0.01);
    const auto input = c.input, internal = c.detector;
    p.set ("comp_key", 1);
    c.advance (0);
    CHECK (std::abs (c.input - input) < 0.001);
    CHECK (std::abs (c.detector - internal) > 1);
    p.set ("comp_hp_slope", 47);
    p.set ("comp_lp_slope", 24);
    CHECK (c.bands.read (1).eq.slope == 48);
    CHECK (c.bands.read (3).eq.slope == 24);
    CHECK (c.response (30) < -50);
}

TEST_CASE ("Gallery Comp1 gate hold keeps the gate open through a short gap")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    gallery::preview::Compressor c (p);
    p.set ("gate_on", 1);
    p.set ("gate_threshold", -30);
    p.set ("comp_gate_hold", 250);
    p.set ("comp_gate_release", 5);
    c.detector = -10;
    c.gateLoss (0.1, c.detector);
    c.detector = -60;
    CHECK (c.gateLoss (0.1, c.detector) < 0.1);
    CHECK (c.gateLoss (0.3, c.detector) > 19);
}

TEST_CASE ("Gallery stereo output uses separate taps, pan, clipping and bypass")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    gallery::preview::Compressor c (p);
    gallery::preview::CompressorOutput out (c);
    p.set ("auto_gain", 0);
    p.set ("output_gain", 0);
    c.input = -3;
    out.render();
    const auto l = out.readOutputLevel (0), r = out.readOutputLevel (1);
    CHECK (std::abs (l.peakDb + 3) < 0.01);
    CHECK (r.peakDb < l.peakDb);
    p.set ("output_pan", -100);
    p.set ("output_gain", 12);
    out.render();
    CHECK (out.readOutputLevel (1).peakDb < -80);
    CHECK (out.isClipLit (0));
    CHECK_FALSE (out.isClipLit (1));
    out.clearClipLights();
    p.set ("bypass", 1);
    out.render();
    CHECK_FALSE (out.isClipLit (0));
    CHECK (std::abs (out.readOutputLevel (1).peakDb - r.peakDb) < 0.01);
}

TEST_CASE ("Gallery Comp1 detector monitoring follows the held button and yields to bypass")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    gallery::preview::Compressor c (p);
    gallery::preview::CompressorOutput out (c);
    staple::IconButton button ("Detection Audition", staple::Icon::headphones);
    button.setSize (28, 24);
    button.addToDesktop (juce::ComponentPeer::windowIsTemporary);
    button.setVisible (true);
    c.listen = &button;
    c.input = -6;
    c.detector = -36;
    p.set ("output_gain", 3);
    p.set ("auto_gain", 1);
    p.set ("comp_placement", 1);
    out.render();
    const auto normal = c.output;
    button.setState (juce::Button::buttonDown);
    out.render();
    CHECK (std::abs (c.output + 33) < 0.01);
    p.set ("bypass", 1);
    out.render();
    CHECK (std::abs (c.output + 6) < 0.01);
    p.set ("bypass", 0);
    button.setState (juce::Button::buttonNormal);
    out.render();
    CHECK (std::abs (c.output - normal) < 0.01);
    button.setState (juce::Button::buttonDown);
    button.setVisible (false);
    CHECK_FALSE (c.auditioning());
}

TEST_CASE ("Gallery Comp1 keeps Colour on the Drive ring with saturation off")
{
    juce::ScopedJuceInitialiser_GUI gui;
    for (const auto& info : gallery::pages())
    {
        if (info.slug != "comp1") continue;
        gallery::GalleryProcessor p;
        gallery::Page page (info, p, gallery::State::rest, 1060);
        page.applyState();
        auto* drive = harness::findChild<staple::HeroControl> (page, [] (auto& k) { return k.getTitle() == "Drive"; });
        REQUIRE (drive != nullptr);
        auto* ring = harness::findChild<staple::ParameterRing> (*drive);
        REQUIRE (ring != nullptr);
        CHECK (ring->getBounds() == drive->knob().getBounds());
        CHECK (drive->knob().getGlyph() == staple::Icon::clip);
        auto* power = harness::findChild<staple::IconButton> (*drive, [] (auto& c) { return c.getTitle() == "Saturation"; });
        REQUIRE (power != nullptr);
        CHECK (power->getX() > drive->getLocalBounds().getCentreX());
        CHECK (drive->getLocalBounds().contains (power->getBounds()));
        auto* release = harness::findChild<staple::HeroControl> (page, [] (auto& c) { return c.getTitle() == "Release"; });
        REQUIRE (release != nullptr);
        auto* automatic = harness::findChild<staple::IconButton> (*release, [] (auto& c) { return c.getTitle() == "Auto Release"; });
        REQUIRE (automatic != nullptr);
        CHECK (automatic->getX() > release->knob().getBounds().getCentreX());
        const auto hold = p.parameter ("comp_hold").getValue();
        p.set ("auto_release", 1);
        CHECK (automatic->getToggleState());
        p.set ("auto_release", 0);
        CHECK_FALSE (automatic->getToggleState());
        CHECK (juce::approximatelyEqual (p.parameter ("comp_hold").getValue(), hold));
        p.set ("saturation", 0);
        CHECK_FALSE (power->getToggleState());
        CHECK (power->isEnabled());
        CHECK_FALSE (drive->knob().isEnabled());
        CHECK (ring->isEnabled());
        const auto original = drive->knob().getValue();
        ring->ringCommitTypedText ("42");
        CHECK (std::abs (p.parameterState().getRawParameterValue ("comp_colour")->load() - 42) < 0.01f);
        CHECK (juce::approximatelyEqual (drive->knob().getValue(), original));
        p.set ("saturation", 1);
        CHECK (power->getToggleState());
        CHECK (drive->knob().isEnabled());
        CHECK (std::abs (ring->getValue() - 42) < 0.01);
    }
}

TEST_CASE ("Gallery Comp1 Colour tracks character and reduction independently of saturation")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    gallery::preview::Compressor c (p);
    gallery::preview::CompressorOutput out (c);
    c.input = -3;
    p.set ("auto_gain", 0);
    p.set ("output_gain", 0);
    p.set ("saturation", 0);
    p.set ("comp_threshold", -30);
    auto peak = [&] (int style, float amount, double reduction) {
        p.set ("comp_style", static_cast<float> (style));
        p.set ("comp_colour", amount);
        c.reduction = c.rightReduction = reduction;
        out.render();
        return c.output;
    };
    const auto dry = peak (0, 100, 12);
    const auto vca = peak (1, 100, 12);
    const auto fet = peak (2, 100, 12);
    const auto opto = peak (3, 100, 12);
    CHECK (fet < vca);
    CHECK (vca < opto);
    CHECK (opto < dry);
    CHECK (std::abs (peak (4, 100, 12) - dry) < 0.001);
    CHECK (std::abs (peak (5, 100, 12) - opto) < 0.001);
    CHECK (std::abs (peak (6, 100, 12) - vca) < 0.001);
    CHECK (std::abs (peak (7, 100, 12) - fet) < 0.001);
    CHECK (std::abs (peak (2, 0, 12) - dry) < 0.001);
    CHECK (std::abs (peak (2, 100, 0) - peak (0, 100, 0)) < 0.001);
    p.set ("comp_threshold", -6);
    CHECK (peak (2, 100, 12) > fet);
}

TEST_CASE ("Gallery Comp1 drive order, placement and stereo link change the processed signal")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    gallery::preview::Compressor c (p);
    gallery::preview::CompressorOutput out (c);
    p.set ("auto_gain", 0);
    p.set ("output_gain", 0);
    p.set ("saturation", 1);
    p.set ("comp_drive", 24);
    c.input = -3;
    c.reduction = c.rightReduction = 12;
    p.set ("comp_position", 0);
    out.render();
    const auto before = c.output;
    p.set ("comp_position", 1);
    out.render();
    CHECK (c.output > before + 5);
    p.set ("saturation", 0);
    p.set ("comp_placement", 1);
    out.render();
    const auto mid = c.output;
    p.set ("comp_placement", 2);
    out.render();
    CHECK (c.output > mid + 3);
    p.set ("comp_placement", 0);
    p.set ("comp_threshold", -50);
    p.set ("ratio", 6);
    p.set ("gate_on", 0);
    p.set ("comp_link", 0);
    c.advance (0.2);
    CHECK (c.reduction > c.rightReduction);
    p.set ("comp_link", 100);
    c.advance (0.1);
    CHECK (std::abs (c.reduction - c.rightReduction) < 0.001);
}

TEST_CASE ("Gallery fits production window sizes inside narrow cards without changing logical dimensions")
{
    juce::ScopedJuceInitialiser_GUI gui;
    for (const auto& info : gallery::pages())
    {
        if (! info.plugin) continue;
        CAPTURE (info.slug.toStdString());
        gallery::GalleryProcessor processor;
        gallery::Page page (info, processor, gallery::State::rest, 760);
        page.applyState();
        auto* editor = harness::findChild<gallery::preview::PreviewShell> (page);
        REQUIRE (editor != nullptr);
        const bool comp = info.slug == "comp1", limiter = info.slug == "limiter1", gate = info.slug == "gate1";
        CHECK (editor->getWidth() == ((comp || limiter) ? 1100 : gate ? 960 : 1200));
        CHECK (editor->getHeight() == ((comp || limiter) ? 700 : gate ? 640 : 760));
        auto* viewport = editor->findParentComponentOfClass<juce::Viewport>();
        REQUIRE (viewport != nullptr);
        const auto narrow = viewport->getLocalBounds();
        constexpr int padding = 2 * (gallery::Page::margin + gallery::Specimen::pad);
        for (int width : { 760, 1080, 1200, 1276, 1550 })
        {
            page.layOut (width);
            const int available = width - padding;
            const float expected = available >= 1200 ? 1.0f : static_cast<float> (available - 1) / 1200.0f;
            CHECK (editor->getTransform() == juce::AffineTransform::scale (expected));
            CHECK (viewport->getWidth() <= available);
            CHECK_FALSE (viewport->getHorizontalScrollBar().isVisible());
            CHECK_FALSE (viewport->getVerticalScrollBar().isVisible());
        }
        const auto logical = editor->getLocalBounds();
        page.layOut (1550);
        CHECK (viewport->getLocalBounds() == logical);
        CHECK (editor->getLocalBounds() == logical);
        page.layOut (760);
        CHECK (viewport->getLocalBounds() == narrow);
        CHECK (viewport->getWidth() <= 760);
        CHECK_FALSE (viewport->getHorizontalScrollBar().isVisible());
        CHECK_FALSE (viewport->getVerticalScrollBar().isVisible());
    }
}

TEST_CASE ("Gallery Delay stereo taps, width and Ping-Pong reach independent output lanes")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    p.set ("delay_sync", 0);
    p.set ("echo_ms", 100);
    p.set ("feedback", 50);
    p.set ("width", 100);
    p.set ("auto_gain", 0);
    auto bindings = p.delayBindings();
    gallery::preview::DelayPreview signal;
    gallery::preview::DelayOutput audio (p);
    auto levels = [&] {
        audio.render (signal, bindings, -90, -90, 1, 100, false);
        return std::array { audio.output.readOutputLevel (0).peakDb, audio.output.readOutputLevel (1).peakDb };
    };
    SECTION ("The first bounce moves to the opposite channel on the next repeat")
    {
        p.set ("delay_mode", 2);
        p.set ("delay_start", 0);
        signal.advance (bindings, -6, false);
        for (int i = 0; i < 3; ++i) signal.advance (bindings, -100, false);
        const auto left = levels();
        CHECK (left[0] > -7);
        CHECK (left[1] < -80);
        for (int i = 0; i < 3; ++i) signal.advance (bindings, -100, false);
        const auto right = levels();
        CHECK (right[1] > -20);
        CHECK (right[0] < -80);
        p.set ("width", 0);
        const auto mono = levels();
        CHECK (std::abs (mono[0] - mono[1]) < 0.001);
    }
    SECTION ("A hard right early tap leaves the feedback line unchanged")
    {
        p.set ("delay_mode", 0);
        p.set ("delay_spread", 0);
        p.set ("delay_taps", 1);
        p.set ("tap_count", 1);
        p.set ("tap_0_time", 0.333f);
        p.set ("tap_0_pan", 1);
        signal.advance (bindings, -6, false);
        signal.advance (bindings, -100, false);
        const auto tap = levels();
        CHECK (tap[0] < -80);
        CHECK (tap[1] > -15);
        CHECK (signal.lines[1][1] < 0.001);
    }
}

TEST_CASE ("Gallery Gate meters follow stereo output, pan and dry bypass")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    p.set ("range", 0);
    p.set ("auto_gain", 0);
    p.set ("output_gain", 24);
    p.set ("output_pan", -100);
    gallery::preview::GateFeed feed (p);
    std::vector<gallery::preview::GateFeed::Record> data (3000);
    feed.readLevels (data.data(), 3000);
    const auto left = feed.output.readOutputLevel (0);
    CHECK (left.peakDb > 0);
    CHECK (left.rmsDb < left.peakDb - 5);
    CHECK (feed.output.readOutputLevel (1).peakDb < -80);
    CHECK (feed.output.isClipLit (0));
    CHECK_FALSE (feed.output.isClipLit (1));
    feed.output.clearClipLights();
    p.set ("bypass", 1);
    feed.readLevels (data.data(), 3000);
    const auto dryRight = feed.output.readOutputLevel (1);
    const auto dryLeft = feed.output.readOutputLevel (0);
    CHECK (dryLeft.peakDb > dryRight.peakDb);
    CHECK (dryRight.peakDb > -30);
    CHECK_FALSE (feed.output.isClipLit (0));
}

TEST_CASE ("Gallery Output study follows the gain parameter when edited from either control")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    const auto& pages = gallery::pages();
    const auto info = std::find_if (pages.begin(), pages.end(), [] (const auto& item) { return item.slug == "footer"; });
    REQUIRE (info != pages.end());
    gallery::Page page (*info, processor, gallery::State::rest, 1080);
    page.applyState();
    auto* readout = harness::findChild<plugkit::ui::OutputReadout> (page, [] (auto& r) { return r.getTitle() == "Output"; });
    REQUIRE (readout != nullptr);
    REQUIRE (readout->isOpen());
    processor.set ("output_gain", -14.0f);
    CHECK (harness::settleUntil ([&] { return readout->getButtonText() == plugkit::ui::outputReadoutText (-14.0); }));
    readout->outputGain().setValue (6.0, juce::sendNotificationSync);
    CHECK (harness::settleUntil ([&] { return readout->getButtonText() == plugkit::ui::outputReadoutText (6.0); }));
    CHECK_FALSE (readout->isShrunk());
}

TEST_CASE ("Gallery Reverb input gain and balance feed the dry signal before metering")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor p;
    p.set ("mix", 0);
    p.set ("auto_gain", 0);
    gallery::preview::ReverbField reference (p);
    reference.advance (-90);
    const auto left = reference.output.readOutputLevel (0).peakDb;
    REQUIRE (left > -60);
    p.set ("input_pan", -100);
    gallery::preview::ReverbField balanced (p);
    balanced.advance (-90);
    CHECK (balanced.output.readOutputLevel (1).peakDb < -80);
    p.set ("input_gain", -6);
    gallery::preview::ReverbField quieter (p);
    quieter.advance (-90);
    CHECK (std::abs (balanced.output.readOutputLevel (0).peakDb - quieter.output.readOutputLevel (0).peakDb - 6) < 0.01);
}

TEST_CASE ("Gallery output follows the production gain, mute, Auto Gain and bypass rules")
{
    juce::ScopedJuceInitialiser_GUI gui;
    using Config = plugkit::ui::PluginFooter::Config;
    gallery::GalleryProcessor p;
    int reads = 0;
    auto standard = Config::standardOutput (p.parameterState(), "bypass", {}, [&reads] { ++reads; return 3.0; });
    p.set ("output_gain", -6);
    p.set ("auto_gain", 0);
    CHECK (std::abs (standard.read().outputDb + 6) < 0.01);
    CHECK (reads == 0);
    p.set ("auto_gain", 1);
    const auto compensated = standard.read();
    CHECK (std::abs (compensated.outputDb + 6) < 0.01);
    CHECK (std::abs (compensated.correctionDb - 3) < 0.01);
    CHECK (reads == 1);
    p.set ("bypass", 1);
    CHECK (standard.read().notApplied);
    p.set ("output_gain", plugkit::ui::outputGainSilentDb);
    CHECK (std::isinf (standard.read().outputDb));

    plugkit::ui::OutputPopover::Options limiter;
    limiter.ids = plugkit::ui::OutputParameterIds::withoutAutoGain();
    auto unity = Config::standardOutput (p.parameterState(), "bypass", limiter, [] { return 3.0; });
    p.set ("output_gain", -6);
    CHECK (std::abs (unity.read().outputDb + 6) < 0.01);
    gallery::GalleryProcessor noise ({}, gallery::GalleryProcessor::Output::gainOnly);
    auto simple = Config::gainOnly (noise.parameterState(), "output_gain", "bypass");
    CHECK_FALSE (simple.popover.has_value());
    noise.set ("output_gain", -6);
    CHECK (std::abs (simple.read().outputDb + 6) < 0.01);
    noise.set ("bypass", 1);
    CHECK (simple.read().notApplied);
}

TEST_CASE ("Gate Key Listen and compressor audition both release on button up")
{
    juce::ScopedJuceInitialiser_GUI gui;
    staple::IconButton key ("Key Listen", staple::Icon::headphones);
    staple::IconButton audition ("Detection Audition", staple::Icon::headphones);
    bool listening = false;
    plugkit::ui::detector::configureAudition (key, [&] (bool held) { listening = held; });
    int transitions = 0;
    plugkit::ui::detector::configureAudition (audition, [&] (bool held) {
        ++transitions;
        CHECK (held == audition.isLit());
    });
    CHECK_FALSE (key.getClickingTogglesState());
    CHECK_FALSE (audition.getClickingTogglesState());
    CHECK (audition.getTooltip().isEmpty());
    key.setState (juce::Button::buttonDown);
    CHECK (listening);
    audition.setState (juce::Button::buttonDown);
    CHECK (audition.isLit());
    audition.setState (juce::Button::buttonOver);
    CHECK_FALSE (audition.isLit());
    audition.setState (juce::Button::buttonNormal);
    CHECK (transitions == 2);
    CHECK (key.isLit());
    key.setState (juce::Button::buttonNormal);
    CHECK_FALSE (listening);
    CHECK_FALSE (key.isLit());
}

TEST_CASE ("Gallery plugin palette follows navigation and keeps explicit ink overrides")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    gallery::GalleryView view (processor);
    auto choose = [&] (const juce::String& name, const juce::String& value) {
        auto* box = harness::findChild<juce::ComboBox> (view, [&] (auto& c) { return c.getName() == name; });
        REQUIRE (box);
        box->setText (value, juce::sendNotificationSync);
        REQUIRE (box->getSelectedId() != 0);
    };
    auto show = [&] (const juce::String& slug) {
        const auto& pages = gallery::pages();
        auto it = std::find_if (pages.begin(), pages.end(), [&] (auto& item) { return item.slug == slug; });
        REQUIRE (it != pages.end());
        view.show (static_cast<int> (it - pages.begin()), gallery::State::rest);
    };
    show ("delay1");
    CHECK (view.findColour (Look::fillId) == colour::graphite);
    choose ("Surface fill", "Plugin palette");
    CHECK (view.findColour (Look::inkId) == colour::anSc);
    CHECK (view.findColour (Look::fillId) == colour::refinedFaceMid);
    choose ("Knob icons and values", "Green");
    show ("comp1");
    CHECK (view.findColour (Look::accentId) == colour::curveMain);
    CHECK (view.findColour (Look::inkId) == colour::greenAccent);
    choose ("Knob icons and values", "Match fill");
    CHECK (view.findColour (Look::inkId) == colour::text1);
    choose ("Surface fill", "Graphite");
    CHECK (view.findColour (Look::accentId) == colour::text1);
}

TEST_CASE ("Gallery manual follows each product and uses the index on component pages")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    gallery::GalleryView view (processor);
    int count = 0;
    for (const auto& page : gallery::pages())
    {
        if (! page.plugin && page.slug != "knobs") continue;
        view.show (static_cast<int> (&page - gallery::pages().data()), gallery::State::rest);
        CHECK (view.manualName() == (page.plugin ? page.slug : juce::String ("README")));
        if (page.plugin) ++count;
    }
    CHECK (count >= 6);
}
