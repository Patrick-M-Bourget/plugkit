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
    auto& readout = panel.readout();
    CHECK (readout.getButtonText() == panel.summary());
    CHECK (chip.getWantsKeyboardFocus());
    CHECK (chip.menu().getNumItems() == 7);
    chip.pick (2);
    CHECK (history.undoSteps() == 1);
    CHECK (staple::choiceOf (params.depth) == 2);
    CHECK (staple::choiceOf (params.shaping) == 2);
    CHECK (qualityText (params).contains ("24 bit"));
    CHECK (readout.getButtonText() == panel.summary());
    CHECK (readout.getDescription().contains ("dither 24 bit"));
    chip.pick (0);
    CHECK (history.undoSteps() == 2);
    CHECK (staple::choiceOf (params.depth) == 0);
    CHECK (staple::choiceOf (params.shaping) == 2);
    history.undo();
    CHECK (staple::choiceOf (params.depth) == 2);
    history.undo();
    CHECK (staple::choiceOf (params.depth) == 0);
    CHECK (staple::choiceOf (params.shaping) == 1);
    CHECK (readout.getButtonText() == panel.summary());
    CHECK (readout.getDescription().contains ("dither off"));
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
    LimiterStrip::Parameters params { p ("limiter_gain"), p ("ceiling"), p ("limiter_attack"),
        p ("limiter_release"), p ("transient_link"), p ("release_link"), p ("inflate_effect"), p ("inflate_curve"),
        p ("clip"), p ("auto_release"), dynamic_cast<juce::AudioParameterChoice&> (p ("limiter_style")) };
    CeilingLine ceiling (params.ceiling);
    LimiterStrip strip (params, ceiling);
    strip.setVisible (true);
    auto* clip = strip.gain().satellite();
    REQUIRE (clip != nullptr);
    CHECK (clip->getGlyph() == staple::Icon::clip);
    CHECK (clip->parseTypedValue ("Off") == 0.0);
    CHECK (clip->parseTypedValue ("1.5 dB") == 1.5);
    CHECK_FALSE (clip->parseTypedValue ("1.5 ms").has_value());
    CHECK (strip.knob ("clip") == nullptr);
    CHECK (strip.knob ("lookahead") == nullptr);
    processor.set ("inflate_effect", 35);
    processor.set ("clip", 1.5f);
    auto* gain = &strip.gain().knob();
    for (bool compact : { false, true, false })
    {
        strip.setCompact (compact);
        strip.setSize (compact ? strip.gain().idealWidth() : 1100, compact ? 340 : strip.idealHeight());
        CHECK (strip.gain().getBounds().getCentreX() == strip.getWidth() / 2);
        CHECK (strip.gain().isVisible());
        CHECK (strip.gain().satellite() == clip);
        CHECK (strip.gain().satelliteValueText() == "1.5 dB");
        CHECK (strip.getComponentAt (strip.getLocalPoint (clip, clip->getLocalBounds().getCentre())) == clip);
        CHECK (strip.autoReleaseButton().isVisible() == ! compact);
        CHECK (strip.releaseLinkRing().isVisible() == ! compact);
        CHECK (strip.curveRing().isVisible() == ! compact);
        CHECK (strip.knob ("limiter_attack")->isVisible() == ! compact);
        CHECK (strip.getLocalBounds().contains (strip.gain().getBounds()));
        if (compact)
        {
            CHECK (strip.getDescription().contains ("Inflate 35%"));
            CHECK_FALSE (strip.getDescription().contains ("Clip"));
            REQUIRE (strip.tabOrder().size() == 2);
            CHECK (strip.tabOrder().back() == clip);
            CHECK (strip.tabOrder().front() == gain);
        }
        else
        {
            CHECK (strip.getDescription().isEmpty());
            CHECK (strip.knob ("limiter_attack")->getRight() < strip.gain().getX());
            CHECK_FALSE (strip.releaseLinkRing().getBounds().intersects (strip.curveRing().getBounds()));
        }
    }
}

TEST_CASE_METHOD (Controls, "Limiter Attack and Release flank Gain with Auto beside the editable base release")
{
    LimiterStrip::Parameters params { p ("limiter_gain"), p ("ceiling"), p ("limiter_attack"),
        p ("limiter_release"), p ("transient_link"), p ("release_link"), p ("inflate_effect"), p ("inflate_curve"),
        p ("clip"), p ("auto_release"), dynamic_cast<juce::AudioParameterChoice&> (p ("limiter_style")) };
    CeilingLine ceiling (params.ceiling);
    juce::Component root;
    root.setSize (960, 640);
    LimiterStrip strip (params, ceiling);
    root.addAndMakeVisible (strip);
    strip.setBounds (0, 340, 960, strip.idealHeight());
    auto& automatic = strip.autoReleaseButton();
    auto& attack = *strip.knob ("limiter_attack");
    auto& release = *strip.knob ("limiter_release");
    REQUIRE (release.getParentComponent() == &strip);
    for (int width : { 960, 1100 })
    {
        strip.setSize (width, strip.idealHeight());
        CHECK (attack.getRight() <= strip.gain().getX());
        CHECK (release.getX() >= strip.gain().getRight());
        CHECK (release.getY() + release.labelTop() == strip.gain().getY() + strip.gain().labelTop());
        CHECK (automatic.getBounds() == staple::Wheel::cornerBounds (release.knob(), strip, staple::Wheel::Corner::upperRight));
        CHECK (strip.getComponentAt (automatic.getBounds().getCentre()) == &automatic);
    }
    release.knob().setValue (175.0, juce::sendNotificationSync);
    for (const bool active : { false, true })
    {
        processor.set ("auto_release", active ? 1.0f : 0.0f);
        CHECK (release.knob().isEnabled());
        CHECK (release.hintText().contains ("base time") == active);
        CHECK (staple::helpAt (&automatic).text.startsWith (active ? "On." : "Off."));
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
        display.setHistorySpeed (PeakHistoryGraph::Speed::off);
        CHECK (graph.speed() == PeakHistoryGraph::Speed::off);
        display.setHistorySpeed (PeakHistoryGraph::Speed::fast);
        CHECK (graph.speed() == PeakHistoryGraph::Speed::fast);
        display.ceilingLine().setValue (-4.0, juce::sendNotificationSync);
        CHECK (juce::roundToInt (p ("ceiling").convertFrom0to1 (p ("ceiling").getValue())) == -4);
        for (auto* button : std::initializer_list<juce::Button*> { &display.unityButton(), &display.deltaButton() })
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
TEST_CASE_METHOD (Controls, "Quality popover names each Dither code, lists the menu in order, and writes the readout and latency")
{
    const auto times = juce::String::charToString (0xd7);
    const auto dot = juce::String (" ") + juce::String::charToString (0xb7) + juce::String (" ");

    QualityPopover::Parameters params { p ("true_peak"), p ("oversampling"), p ("dither"), p ("shaping"), p ("dc_filter") };

    SECTION ("ditherCode names every (depth, shaping)")
    {
        for (int shaping : { 0, 1, 2 })
            CHECK (QualityPopover::ditherCode (0, shaping) == 0);
        CHECK (QualityPopover::ditherCode (1, 0) == 3);
        CHECK (QualityPopover::ditherCode (1, 1) == 4);
        CHECK (QualityPopover::ditherCode (1, 2) == 1);
        CHECK (QualityPopover::ditherCode (2, 0) == 5);
        CHECK (QualityPopover::ditherCode (2, 1) == 6);
        CHECK (QualityPopover::ditherCode (2, 2) == 2);
    }

    SECTION ("ditherText names each code, clamped to 0..6")
    {
        CHECK (QualityPopover::ditherText (0) == "Off");
        CHECK (QualityPopover::ditherText (1) == "16 bit (Strong)");
        CHECK (QualityPopover::ditherText (2) == "24 bit (Strong)");
        CHECK (QualityPopover::ditherText (3) == "16 bit (Flat)");
        CHECK (QualityPopover::ditherText (4) == "16 bit (Light)");
        CHECK (QualityPopover::ditherText (5) == "24 bit (Flat)");
        CHECK (QualityPopover::ditherText (6) == "24 bit (Light)");
        CHECK (QualityPopover::ditherText (-1) == "Off");
        CHECK (QualityPopover::ditherText (7) == "24 bit (Light)");
    }

    SECTION ("the menu lists every code in order")
    {
        QualityPopover panel (params, history);
        auto menu = panel.ditherSelector().chip().menu();
        std::vector<juce::String> texts;
        juce::PopupMenu::MenuItemIterator iter (menu);
        while (iter.next())
            texts.push_back (iter.getItem().text);
        CHECK (texts == std::vector<juce::String> ({ "Off", "16 bit (Flat)", "16 bit (Light)", "16 bit (Strong)",
                                                    "24 bit (Flat)", "24 bit (Light)", "24 bit (Strong)" }));
    }

    SECTION ("qualityText shows the peak mode, the oversampling and the dither depth when it is on")
    {
        CHECK (qualityText (params) == "TP" + dot + "4" + times);
        processor.set ("true_peak", 0);
        processor.set ("oversampling", 0);
        processor.set ("dither", 1);
        CHECK (qualityText (params) == "Sample Peak" + dot + "No OS" + dot + "16 bit");
        processor.set ("oversampling", 3);
        processor.set ("dither", 2);
        processor.set ("shaping", 0);
        CHECK (qualityText (params) == "Sample Peak" + dot + "8" + times + dot + "24 bit");
    }

    SECTION ("updateReadout sets the button text and the description, and only when the text changes")
    {
        QualityPopover panel (params, history);
        FooterReadout readout ("Quality", "Q", "tip");
        CHECK (panel.updateReadout (readout));
        CHECK (readout.getButtonText() == panel.summary());
        CHECK (readout.getDescription() == "True Peak on, oversampling 4 times, dither off");
        CHECK_FALSE (panel.updateReadout (readout));
        processor.set ("shaping", 0);
        CHECK_FALSE (panel.updateReadout (readout));
        processor.set ("dc_filter", 0);
        CHECK_FALSE (panel.updateReadout (readout));
        processor.set ("true_peak", 0);
        processor.set ("oversampling", 0);
        processor.set ("dither", 1);
        CHECK (panel.updateReadout (readout));
        CHECK (readout.getDescription() == "True Peak off, oversampling off, dither 16 bit");
    }

    SECTION ("the latency line")
    {
        double rate = 48000.0;
        auto paramsWithLookahead = [&]
        {
            return QualityPopover::Parameters { p ("true_peak"), p ("oversampling"), p ("dither"), p ("shaping"), p ("dc_filter"),
                                                &p ("lookahead"), [&rate] { return rate; } };
        };
        {
            QualityPopover panel (paramsWithLookahead(), history);
            CHECK (panel.latencyText() == "2.83 ms  (136 samples)");
            CHECK (panel.getDescription() == "Latency " + panel.latencyText());
        }
        processor.set ("oversampling", 0);
        processor.set ("true_peak", 0);
        processor.set ("lookahead", 1);
        {
            QualityPopover panel (paramsWithLookahead(), history);
            CHECK (panel.latencyText() == "1.00 ms  (48 samples)");
        }
        processor.set ("lookahead", 0.02f);
        {
            QualityPopover panel (paramsWithLookahead(), history);
            CHECK (panel.latencyText() == "0.02 ms  (1 sample)");
        }
        processor.set ("lookahead", 0);
        {
            QualityPopover panel (paramsWithLookahead(), history);
            CHECK (panel.latencyText().endsWith (" ms  (0 samples)"));
        }
        rate = 96000.0;
        processor.set ("oversampling", 3);
        {
            QualityPopover panel (paramsWithLookahead(), history);
            CHECK (panel.latencyText() == "0.42 ms  (40 samples)");
        }
        rate = 0.0;
        {
            QualityPopover panel (paramsWithLookahead(), history);
            CHECK (panel.latencyText().isEmpty());
            CHECK (panel.getDescription().isEmpty());
        }
        {
            QualityPopover panel (params, history);
            CHECK (panel.latencyText().isEmpty());
            CHECK (panel.getDescription().isEmpty());
        }
    }
}
} // namespace
