// Exercise the shared controls with the same parameter ranges and choice ordering as the Gallery.
#include "../../gallery/GalleryProcessor.h"
#include "plugkit/ui/LimiterDisplay.h"
#include "plugkit/ui/LimiterStrip.h"
#include "plugkit/ui/QualityPopover.h"
#include "plugkit/ui/ReverbVisualizer.h"
#include <catch2/catch_test_macros.hpp>

namespace
{
using namespace plugkit::ui;
struct Controls
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    EditHistory history { processor };
    juce::RangedAudioParameter& p (const char* id) { return processor.parameter (id); }
};

TEST_CASE_METHOD (Controls, "VU display uses a common adjustable reference for independent channels")
{
    VuMeter meter;
    meter.setSize (646, 236);
    meter.setLevels ({ juce::Decibels::decibelsToGain (-14.0f), juce::Decibels::decibelsToGain (-20.0f) });
    CHECK (std::abs (meter.readingDb (0)) < 0.001f);
    CHECK (std::abs (meter.readingDb (1) + 6.0f) < 0.001f);
    meter.calibration().chip().pick (1);
    CHECK (meter.referenceDb() == -18.0f);
    CHECK (std::abs (meter.readingDb (0) - 4.0f) < 0.001f);
    CHECK (std::abs (meter.readingDb (1) + 2.0f) < 0.001f);
    meter.setLevels ({ -1, 0 }, true);
    CHECK (meter.getDescription().contains ("Mono below scale"));
    CHECK_FALSE (meter.getDescription().contains ("right"));
}

TEST_CASE_METHOD (Controls, "Shared quality menu keeps shaping on Off and undoes a pair together")
{
    QualityPopover::Parameters params { p ("true_peak"), p ("oversampling"), p ("dither"), p ("shaping"), p ("dc_filter") };
    QualityPopover panel (params, history);
    auto& chip = panel.ditherSelector().chip();
    CHECK (chip.getWantsKeyboardFocus());
    CHECK (chip.menu().getNumItems() == 7);
    chip.pick (2);
    CHECK (history.undoSteps() == 1);
    CHECK (staple::choiceOf (params.depth) == 2);
    CHECK (staple::choiceOf (params.shaping) == 2);
    CHECK (qualityText (params).contains ("24 bit"));
    chip.pick (0);
    CHECK (history.undoSteps() == 2);
    CHECK (staple::choiceOf (params.depth) == 0);
    CHECK (staple::choiceOf (params.shaping) == 2);
    history.undo();
    CHECK (staple::choiceOf (params.depth) == 2);
    history.undo();
    CHECK (staple::choiceOf (params.depth) == 0);
    CHECK (staple::choiceOf (params.shaping) == 1);
}

TEST_CASE_METHOD (Controls, "Shared reverb views follow onset, decay, width, hit age and resize")
{
    using V = ReverbVisualizer;
    V view ({ p ("pre_delay_ms"), p ("decay"), p ("tone"), p ("character"), p ("size"), p ("distance"),
              p ("width"), p ("low_decay"), p ("high_decay") });
    view.setSize (670, 318);
    CHECK (view.kneeSecondsAt (0.0) < view.kneeSecondsAt (1.0));
    CHECK (view.preDelayPoint().x < view.onsetPoint().x);
    CHECK (view.onsetPoint().x < view.decayPoint().x);
    const auto freePoint = view.preDelayPoint();
    auto& note = dynamic_cast<juce::AudioParameterChoice&> (p ("pre_delay_note"));
    view.setOptions ({ .preDelayNote = &note });
    const auto synced = view.preDelayPoint();
    CHECK (synced.x > freePoint.x);
    REQUIRE (view.handleAt (synced) != nullptr);
    CHECK (&view.handleAt (synced)->parameter() == &note);
    CHECK (view.preDelayReadout().contains (note.getCurrentChoiceName()));
    view.setOptions ({ .preDelayNote = &note, .bpm = 60 });
    CHECK (view.preDelayPoint().x > synced.x);
    view.setOptions ({});
    CHECK (view.preDelayPoint() == freePoint);
    REQUIRE (view.handleAt (freePoint) != nullptr);
    CHECK (&view.handleAt (freePoint)->parameter() == &p ("pre_delay_ms"));
    const auto end = view.decayPoint();
    processor.set ("decay", 1.2f);
    view.update ({ -6, -40, -20 }, 0.01);
    CHECK (view.decayPoint().x < end.x);
    REQUIRE (view.hits().size() == 1);
    view.update ({ -100, -100, -100 }, 0.15);
    CHECK (view.hits().front() > 0.1);
    view.setView (V::View::room);
    view.setOptions ({ .space = V::Space::room });
    const auto corner = view.sizePoint();
    view.setOptions ({ .space = V::Space::plate });
    CHECK (corner != view.sizePoint());
    view.viewSwitch().segment (2).onClick();
    CHECK (view.view() == V::View::field);
    const auto right = view.widthArrow (true);
    CHECK (right.x > view.widthArrow (false).x);
    auto* handle = view.handleAt (right);
    REQUIRE (handle != nullptr);
    CHECK (&handle->parameter() == &p ("width"));
    view.setSize (910, 402);
    CHECK (view.widthArrow (true).x > right.x);
    for (int i = 0; i < 240; ++i)
        view.update ({ -100, -100, -100 }, 1.0 / 60);
    CHECK (view.hits().empty());
    view.setOptions ({ .freeze = true });
    view.update ({ -4, -20, -4 }, 0.02);
    CHECK (view.hits().empty());
}

TEST_CASE_METHOD (Controls, "The shared limiter strip keeps the same Gain wheel when Compact hides fine tuning")
{
    LimiterStrip::Parameters params { p ("limiter_gain"), p ("ceiling"), p ("lookahead"), p ("limiter_attack"),
        p ("limiter_release"), p ("transient_link"), p ("release_link"), p ("inflate_effect"), p ("inflate_curve"),
        p ("clip"), p ("auto_release"), p ("true_peak"), dynamic_cast<juce::AudioParameterChoice&> (p ("limiter_style")) };
    CeilingLine ceiling (params.ceiling);
    LimiterStrip strip (params, ceiling);
    processor.set ("inflate_effect", 35);
    processor.set ("clip", 1.5f);
    auto* gain = &strip.gain().knob();
    for (bool compact : { false, true, false })
    {
        strip.setCompact (compact);
        strip.setSize (compact ? 184 : 1100, compact ? 340 : strip.idealHeight());
        CHECK (strip.gain().getBounds().getCentreX() == strip.getWidth() / 2);
        CHECK (strip.gain().isVisible());
        CHECK (strip.timingTab().isVisible() == ! compact);
        CHECK (strip.releaseLinkRing().isVisible() == ! compact);
        CHECK (strip.curveRing().isVisible() == ! compact);
        CHECK (strip.knob ("lookahead")->isVisible() == ! compact);
        CHECK (strip.getLocalBounds().contains (strip.gain().getBounds()));
        if (compact)
        {
            CHECK (strip.getDescription().contains ("Inflate 35%"));
            CHECK (strip.getDescription().contains ("Clip 1.5 dB"));
            REQUIRE (strip.tabOrder().size() == 1);
            CHECK (strip.tabOrder().front() == gain);
        }
        else
        {
            CHECK (strip.getDescription().isEmpty());
            CHECK (strip.knob ("lookahead")->getRight() < strip.gain().getX());
            CHECK_FALSE (strip.releaseLinkRing().getBounds().intersects (strip.curveRing().getBounds()));
        }
    }
}

TEST_CASE_METHOD (Controls, "Shared limiter monitor follows speed, ceiling edits and monitor states")
{
    struct Record { double input, output; };
    struct Feed final : LevelHistorySource<Record>
    {
        int readLevels (Record* dest, int) override { *dest = { 2.0, -1.0 }; return 1; }
        void skipLevels() override {}
        int levelHistoryCapacity() const override { return 1; }
    } feed;
    juce::Component root;
    std::atomic<float> bypass { 0.0f };
    LevelHistory<Record> levels (root, feed);
    PeakHistoryGraph graph (levels, &Record::output, &Record::output, &Record::input, &Record::input, processor, bypass);
    bool unity = false, delta = false;
    {
        LimiterDisplay display (graph, p ("ceiling"), {
            [&] { return unity; }, [&] { return delta; }, [] { return true; },
            [&] (bool on) { unity = on; }, [&] (bool on) { delta = on; } });
        display.setSize (670, 260);
        CHECK (graph.layout() == PeakHistoryGraph::Layout::combined);
        CHECK (graph.mono());
        display.speedSelector().chip().pick (3);
        CHECK (graph.speed() == PeakHistoryGraph::Speed::off);
        display.speedSelector().chip().pick (0);
        CHECK (graph.speed() == PeakHistoryGraph::Speed::fast);
        display.ceilingLine().setValue (-4.0, juce::sendNotificationSync);
        CHECK (juce::roundToInt (p ("ceiling").convertFrom0to1 (p ("ceiling").getValue())) == -4);
        for (auto* button : { &display.unityButton(), &display.deltaButton() })
        {
            button->setToggleState (true, juce::dontSendNotification);
            button->onClick();
        }
        CHECK (unity);
        CHECK (delta);
        CHECK (graph.delta());
        bypass.store (1.0f);
        levels.tick (0.016);
    }
    CHECK (graph.getParentComponent() == nullptr);
}
} // namespace
