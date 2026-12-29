// Display-thread checks with deterministic tap input and a separate learned trace.
#include "plugkit/ui/NoiseView.h"
#include "plugkit/test/EditorHarness.h"
#include <catch2/catch_test_macros.hpp>
#include <numbers>

namespace
{
using plugkit::ui::NoiseView;

TEST_CASE ("NoiseView keeps the labelled band calibrated while sharing EQ frequency ticks")
{
    namespace display = plugkit::ui::display;
    const auto axis = NoiseView::frequencyAxis (900);
    const auto ticks = display::gridLines (axis).majorX;
    REQUIRE (ticks.size() == 10);
    CHECK (std::abs (ticks.front()) < 0.001f);
    CHECK (std::abs (ticks.back() - 900) < 0.001f);
    CHECK (std::abs (axis.frequencyAt (300) - 200) < 0.001);
    CHECK (std::abs (axis.xOf (2000) - 600) < 0.001f);
    CHECK (display::showFrequencyLabel (axis, 1));
    const auto narrow = NoiseView::frequencyAxis (640);
    CHECK_FALSE (display::showFrequencyLabel (narrow, 1));
    CHECK (display::showFrequencyLabel (narrow, 2));
}

TEST_CASE ("NoiseView separates the input, rolling average, capture and accepted profile")
{
    juce::ScopedJuceInitialiser_GUI gui;
    NoiseView view;
    plugkit::MeanTap input, capture;
    input.prepare (48000);
    capture.prepare (48000);
    view.prepare (48000);
    view.showRolling();
    for (int frame = 0; frame < 180; ++frame)
    {
        for (int i = 0; i < 800; ++i)
            input.push (float (0.5 * std::sin (2 * std::numbers::pi * 1500 * (800 * frame + i) / 48000)));
        view.advance (input, 1.0 / 60);
    }
    CHECK (std::abs (view.inputDb (1500) + 6.02) < 0.1);
    CHECK (std::abs (view.overlayDb (1500) + 7.12) < 0.2);
    std::array<float, 513> bins {};
    bins.fill (-65);
    bins[32] = -22;
    view.setProfile (bins, 48000);
    bins[32] = -70;
    CHECK (std::abs (view.overlayDb (1500) + 22) < 1e-5);
    view.beginCapture();
    for (int frame = 0; frame < 60; ++frame)
    {
        for (int i = 0; i < 800; ++i)
            capture.push (float (0.25 * std::sin (2 * std::numbers::pi * 750 * (800 * frame + i) / 48000)));
        view.advance (input, 1.0 / 60, &capture);
    }
    CHECK (view.overlayDb (750) > -20);
    view.endCapture();
    CHECK (std::abs (view.overlayDb (1500) + 22) < 1e-5);
    view.clearProfile();
    CHECK_FALSE (view.hasOverlay());
    CHECK (view.inputDb (1500) < -45);
}

TEST_CASE ("NoiseView paints the final quiet frame, sleeps through silence and wakes on either tap")
{
    juce::ScopedJuceInitialiser_GUI gui;
    NoiseView view;
    plugkit::MeanTap input, capture;
    input.prepare (48000);
    capture.prepare (48000);
    view.prepare (48000);
    const auto tone = [] (plugkit::MeanTap& tap) {
        for (int i = 0; i < 4096; ++i)
            tap.push (float (std::sin (2 * std::numbers::pi * 1500 * i / 48000)));
    };
    view.setSize (1062, 312);
    const auto quiet = view.liveTraceBounds();
    REQUIRE_FALSE (quiet.isEmpty());
    CHECK (quiet.getY() > view.getHeight() / 4);
    // A fixed reference above the moving trace does not enlarge its dirty area.
    const std::array<float, 2> profile { -5, -50 };
    view.setProfile (profile, 48000);
    CHECK (view.liveTraceBounds() == quiet);
    CHECK_FALSE (view.advance (input, 1.0 / 60));
    tone (input);
    REQUIRE (view.advance (input, 1.0));
    CHECK (view.inputDb (1500) > -1);
    const auto loud = view.liveTraceBounds();
    CHECK (loud.contains (quiet));
    CHECK (loud.getY() < 10);
    REQUIRE (view.advance (input, 1.0));
    CHECK (view.inputDb (1500) < -90);
    CHECK (view.liveTraceBounds() == quiet);
    CHECK_FALSE (view.advance (input, 1.0 / 60));
    for (int i = 0; i < 4096; ++i)
        input.push (0.0f);
    CHECK_FALSE (view.advance (input, 1.0 / 60));
    CHECK (view.hasOverlay());
    view.beginCapture();
    tone (capture);
    REQUIRE (view.advance (input, 1.0 / 60, &capture));
    CHECK (view.overlayDb (1500) > -20);
    CHECK (view.liveTraceBounds() == loud);
    CHECK_FALSE (view.advance (input, 1.0 / 60, &capture));
    view.endCapture();
    view.showRolling();
    tone (input);
    REQUIRE (view.advance (input, 1.0));
    REQUIRE (view.advance (input, 1.0));
    CHECK (view.inputDb (1500) < -90);
    CHECK (view.overlayDb (1500) > -20);
    CHECK (view.liveTraceBounds() == loud);
    CHECK (view.advance (input, 1.0 / 60));
}

TEST_CASE ("NoiseView trims the unchanged fill below every displayed trace")
{
    juce::ScopedJuceInitialiser_GUI gui;
    NoiseView view;
    plugkit::MeanTap input;
    view.prepare (48000);
    view.setSize (1062, 312);
    input.prepare (48000);
    juce::Random random (470);
    for (int frame = 0; frame < 15; ++frame)
    {
        for (int i = 0; i < 800; ++i)
            input.push (random.nextFloat() - 0.5f);
        REQUIRE (view.advance (input, 1.0 / 60));
    }
    const auto full = view.liveTraceBounds();
    CHECK (full.getBottom() == view.getHeight());
    const auto paint = [&] (const juce::ImageType& type)
    {
        bool software = false;
        harness::paintImage (view.getWidth(), view.getHeight(), [&] (juce::Graphics& g)
        {
            software = dynamic_cast<juce::LowLevelGraphicsSoftwareRenderer*> (&g.getInternalContext()) != nullptr;
            view.paint (g);
        }, type);
        return software;
    };
    const bool nativeUsesSoftware = paint (juce::NativeImageType());
    const auto live = view.liveTraceBounds();
    if (nativeUsesSoftware)
    {
        CHECK (live == full);
        return;
    }
    CHECK (live.getBottom() < view.getHeight() - 60);
    // Keep the clip clear of a deeper stored reference and the start of capture.
    const std::array<float, 2> profile { -60, -85 };
    view.setProfile (profile, 48000);
    CHECK (view.liveTraceBounds().getBottom() > live.getBottom());
    view.beginCapture();
    CHECK (view.liveTraceBounds().getBottom() == view.getHeight());
    view.endCapture();
    view.clearProfile();
    CHECK (view.liveTraceBounds() == live);
    paint (juce::SoftwareImageType());
    CHECK (view.liveTraceBounds() == full);
    paint (juce::NativeImageType());
    CHECK (view.liveTraceBounds() == live);
    for (int i = 0; i < 4096; ++i)
        input.push (0.0f);
    REQUIRE (view.advance (input, 1.0));
    CHECK (view.liveTraceBounds().getBottom() == view.getHeight());
}

TEST_CASE ("NoiseView hides missing confidence and invalid profile data and paints a calibrated display")
{
    juce::ScopedJuceInitialiser_GUI gui;
    NoiseView view;
    view.prepare (48000);
    CHECK_FALSE (view.confidence());
    view.setHum (60, 8, 0.94);
    REQUIRE (view.confidence());
    CHECK (std::abs (*view.confidence() - 0.94) < 1e-5);
    CHECK (view.harmonics() == 8);
    view.setSize (960, 280);
    CHECK (view.createComponentSnapshot (view.getLocalBounds()).isValid());
    harness::writeSnapshot (view, "noise-view");
    view.setHum (50, 6, -1);
    CHECK_FALSE (view.confidence());
    view.setHum (0, 0, 0.7);
    CHECK (view.harmonics() == 0);
    CHECK_FALSE (view.confidence());
    std::array<float, 513> bad {};
    bad[2] = std::numeric_limits<float>::quiet_NaN();
    view.setProfile (bad, 48000);
    CHECK_FALSE (view.hasOverlay());
}
}

TEST_CASE ("NoiseView reads the newest calibrated TapRing record and handles clear")
{
    juce::ScopedJuceInitialiser_GUI gui;
    NoiseView view;
    plugkit::TapRing<NoiseView::ProfileRecord, 512> frames;
    frames.prepare (48000);
    NoiseView::ProfileRecord frame;
    frame.sampleRate = 48000;
    frame.count = 513;
    frame.db.fill (-30);
    frames.push (frame);
    frame.db.fill (-50);
    frames.push (frame);
    view.readProfile (frames);
    REQUIRE (view.hasOverlay());
    CHECK (std::abs (view.overlayDb (1000) + 50) < 1e-5);
    frame.count = 0;
    frames.push (frame);
    view.readProfile (frames);
    CHECK_FALSE (view.hasOverlay());
}
