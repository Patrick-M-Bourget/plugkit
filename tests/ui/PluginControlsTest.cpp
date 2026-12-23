// Exercise the shared controls with the same parameter ranges and choice ordering as the Gallery.
#include "../../gallery/GalleryProcessor.h"
#include "plugkit/ui/LimiterDisplay.h"
#include "plugkit/ui/LimiterStrip.h"
#include "plugkit/ui/QualityPopover.h"
#include "plugkit/ui/staple/Help.h"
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

TEST_CASE_METHOD (Controls, "Reverb Tail keeps each visible node individually reachable")
{
    using V = ReverbVisualizer;
    V view ({ p ("pre_delay_ms"), p ("decay"), p ("reverb_tone"), p ("character"), p ("size"), p ("distance"),
              p ("width"), p ("low_decay"), p ("high_decay") });
    CHECK (view.toneReadout().startsWith ("Brightness"));
    CHECK (view.lowDecayReadout().containsChar (0x00d7));
    CHECK (view.highDecayReadout().containsChar (0x00d7));
    for (int width : { 380, 670, 1120 })
        for (float seconds : { 0.2f, 0.5f, 2.4f, 19.0f })
            for (bool gated : { false, true })
            {
                CAPTURE (width, seconds, gated);
                view.setSize (width, width == 380 ? 220 : 318);
                processor.set ("decay", seconds);
                view.setOptions ({ .gateOn = gated, .gateHoldMs = 300 });
                for (int frame = 0; frame < 20; ++frame)
                    view.update ({ -6, -40, -20 }, 0.05);
                std::vector<juce::Point<float>> centres;
                auto check = [&] (juce::Point<float> at, const char* id)
                {
                    CAPTURE (id);
                    auto* handle = view.handleAt (at);
                    REQUIRE (handle != nullptr);
                    CHECK (&handle->parameter() == &p (id));
                    for (auto other : centres)
                        CHECK (at.getDistanceFrom (other) >= 26.0f);
                    centres.push_back (at);
                };
                check (view.preDelayPoint(), "pre_delay_ms");
                check (view.onsetPoint(), "character");
                check (view.tonePoint(), "reverb_tone");
                if (! gated)
                {
                    check (view.decayPoint(), "decay");
                    check (view.lowDecayPoint(), "low_decay");
                    check (view.highDecayPoint(), "high_decay");
                }
            }
}

TEST_CASE_METHOD (Controls, "Reverb Room and Field keep their nodes reachable across shapes and sizes")
{
    using V = ReverbVisualizer;
    using Axis = TimeEffectView::Handle::Axis;
    V view ({ p ("pre_delay_ms"), p ("decay"), p ("reverb_tone"), p ("character"), p ("size"), p ("distance"),
              p ("reverb_width"), p ("low_decay"), p ("high_decay") });
    auto verify = [&] (juce::Point<float> at, const char* id, Axis axis)
    {
        CAPTURE (id, at.x, at.y);
        auto* handle = view.handleAt (at);
        REQUIRE (handle != nullptr);
        CHECK (&handle->parameter() == &p (id));
        CHECK (handle->dragAxis() == axis);
        CHECK (view.openArea().contains (at));
    };
    for (int width : { 380, 670, 1120 })
        for (auto space : { V::Space::hall, V::Space::plate })
            for (float size : { 50.0f, 200.0f })
            {
                CAPTURE (width, size);
                view.setSize (width, width == 380 ? 220 : 318);
                processor.set ("size", size);
                processor.set ("distance", 100);
                processor.set ("decay", 0.2f);
                view.setOptions ({ .space = space });
                view.setView (V::View::room);
                verify (view.sizePoint(), "size", Axis::horizontal);
                verify (view.listenerPoint(), "distance", Axis::vertical);
                verify (view.roomDecayPoint(), "decay", Axis::horizontal);
                CHECK (view.sizePoint().y > view.viewSwitch().getBottom());
                view.setView (V::View::field);
                view.update ({ -6, -40, -20 }, 0.2);
                verify (view.preDelayPoint(), "pre_delay_ms", Axis::vertical);
                verify (view.decayPoint(), "decay", Axis::vertical);
                verify (view.swirlPoint(), "character", Axis::horizontal);
                for (bool right : { false, true })
                    verify (view.widthArrow (right), "reverb_width", Axis::horizontal);
                CHECK (staple::helpTextOf (*view.handleAt (view.decayPoint())).contains ("up"));
                view.setView (V::View::tail);
                verify (view.decayPoint(), "decay", Axis::horizontal);
                CHECK (staple::helpTextOf (*view.handleAt (view.decayPoint())).contains ("right"));
            }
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
        CHECK (strip.timingButton().isVisible() == ! compact);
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

TEST_CASE_METHOD (Controls, "Limiter Timing stays anchored to Lookahead and describes the editable base release")
{
    LimiterStrip::Parameters params { p ("limiter_gain"), p ("ceiling"), p ("lookahead"), p ("limiter_attack"),
        p ("limiter_release"), p ("transient_link"), p ("release_link"), p ("inflate_effect"), p ("inflate_curve"),
        p ("clip"), p ("auto_release"), p ("true_peak"), dynamic_cast<juce::AudioParameterChoice&> (p ("limiter_style")) };
    CeilingLine ceiling (params.ceiling);
    juce::Component root;
    root.setSize (960, 640);
    LimiterStrip strip (params, ceiling);
    root.addAndMakeVisible (strip);
    strip.setBounds (0, 340, 960, strip.idealHeight());
    auto& timing = strip.timingButton();
    const auto anchor = strip.knob ("lookahead")->getBounds();
    CHECK (timing.getBounds().getCentreX() < anchor.getCentreX());
    CHECK (timing.getBounds().getCentreY() < anchor.getCentreY());
    CHECK (timing.getWantsKeyboardFocus());
    CHECK (timing.getIcon() == staple::Icon::dynamicsOpen);
    const auto wheel = strip.gain().getBounds();
    timing.onClick();
    auto& release = *strip.knob ("limiter_release");
    auto* panel = dynamic_cast<staple::SlideOutPanel*> (release.getParentComponent());
    REQUIRE (panel != nullptr);
    REQUIRE (strip.timingOpen());
    CHECK (panel->isVisible());
    CHECK_FALSE (panel->hasThreshold());
    CHECK (panel->getNumChildComponents() == 3);
    CHECK (&panel->firstKnob() == &strip.knob ("limiter_attack")->knob());
    CHECK (&panel->secondKnob() == &release.knob());
    CHECK (strip.getLocalBounds().contains (panel->getBounds()));
    CHECK (panel->getRight() <= anchor.getX());
    CHECK (strip.knob ("lookahead")->getBounds() == anchor);
    CHECK (strip.gain().getBounds() == wheel);
    CHECK (strip.getLocalPoint (&release, juce::Point<int> (0, release.labelTop())).y == strip.gain().getY() + strip.gain().labelTop());
    strip.setSize (1100, strip.idealHeight());
    CHECK (strip.timingOpen());
    CHECK (panel->getRight() < strip.knob ("lookahead")->getX());
    release.knob().setValue (175.0, juce::sendNotificationSync);
    for (const bool active : { false, true })
    {
        processor.set ("auto_release", active ? 1.0f : 0.0f);
        CHECK (release.knob().isEnabled());
        CHECK (release.hintText().contains ("base time") == active);
        const auto help = staple::helpAt (&timing).text;
        CHECK (help == timing.getDescription());
        CHECK (help.contains ("175 ms"));
        CHECK (help.contains (active ? "Auto Release on" : "Auto Release off"));
    }
    CHECK (strip.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));
    CHECK_FALSE (strip.timingOpen());
    CHECK_FALSE (panel->isVisible());
    strip.setCompact (true);
    strip.setTimingOpen (true);
    CHECK_FALSE (strip.timingOpen());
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
        display.setHistorySpeed (PeakHistoryGraph::Speed::off);
        CHECK (graph.speed() == PeakHistoryGraph::Speed::off);
        display.setHistorySpeed (PeakHistoryGraph::Speed::fast);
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
