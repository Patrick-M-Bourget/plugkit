// The Decay Response (plugkit/ui/DecayResponse.h): ReverbTank's decay per Frequency, its time scale, its handles' places
// and drags, and its picture.

#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/DecayResponse.h"
#include "plugkit/ui/LoopFilterResponse.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/Fonts.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using plugkit::ui::DecayResponse;

TEST_CASE ("Decay shelves show a nominal time before damping and name held states in the fixed card")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::SharedResourcePointer<staple::Typefaces> fonts;
    const auto infinite = std::numeric_limits<double>::infinity();
    CHECK (DecayResponse::shelfReadout (1.5, 2.0, false) == juce::String::fromUTF8 ("1.50× ≈ 3.00 s"));
    CHECK (DecayResponse::shelfReadout (2.0, 15.0, false).endsWith ("30.0 s"));
    CHECK (DecayResponse::shelfReadout (0.5, infinite, false).endsWith ("Infinite"));
    CHECK (DecayResponse::shelfReadout (0.5, infinite, true).endsWith ("Frozen"));
    const auto font = staple::font (staple::tokens::size::fs3, staple::Weight::regular);
    constexpr int available = 132 - 2 * staple::tokens::bandHoverCard::padding - 4;
    for (double seconds : { 0.2, 2.0, 19.9, infinite })
        CHECK (staple::textWidth (font, DecayResponse::shelfReadout (2.0, seconds, false)) <= available);
}

TEST_CASE ("The tank's decay is Decay in the mids, Low Decay's multiple in the lows and High Decay's in the highs")
{
    const double decay = 2.0;
    CHECK_THAT (DecayResponse::tankDecaySeconds (1000.0, decay, 1.0, 1.0), WithinRel (2.0, 1.0e-9));
    CHECK_THAT (DecayResponse::tankDecaySeconds (20.0, decay, 1.5, 0.5), WithinRel (3.0, 0.02));
    CHECK_THAT (DecayResponse::tankDecaySeconds (20000.0, decay, 1.5, 0.5), WithinRel (1.0, 0.03));
    // Between the crossovers it is close to Decay.
    CHECK_THAT (DecayResponse::tankDecaySeconds (1000.0, decay, 1.5, 0.5), WithinRel (2.0, 0.25));
    // It falls from the lows to the highs when Low Decay is longer and High Decay shorter.
    double last = 1.0e9;
    for (double hz = 20.0; hz <= 20000.0; hz *= 2.0)
    {
        const double s = DecayResponse::tankDecaySeconds (hz, decay, 1.5, 0.5);
        CHECK (s <= last + 1.0e-9);
        last = s;
    }
}

TEST_CASE ("The time scale fits the curve in steps, log from 0.1 s at the bottom, and a handle's drag moves along it")
{
    DecayResponse response;
    response.setSize (800, 300);
    response.setDecay ([] (double hz) { return DecayResponse::tankDecaySeconds (hz, 2.4, 1.2, 0.6); });
    CHECK (response.topSeconds() == 5.0); // 1.2 x the longest (2.88 s) is under 5 s
    response.setDecay ([] (double) { return 9.0; });
    CHECK (response.topSeconds() == 20.0);
    CHECK_THAT (response.yOf (DecayResponse::shortestSeconds), WithinAbs (300.0, 1.0e-3));
    CHECK_THAT (response.yOf (20.0), WithinAbs (0.0, 1.0e-3));
    CHECK_THAT (response.secondsAt (response.yOf (3.0)), WithinRel (3.0, 1.0e-4));
    // The handle sits on the curve; up is longer, fine a quarter as far.
    const auto at = response.pointOn (1000.0);
    CHECK_THAT (at.y, WithinAbs (response.yOf (9.0), 1.0e-3));
    CHECK (response.draggedSeconds (9.0, -20.0f, false) > 9.0);
    const double coarse = response.draggedSeconds (2.0, 40.0f, false), fine = response.draggedSeconds (2.0, 40.0f, true);
    CHECK (coarse < fine);
    CHECK (fine < 2.0);
    // Held to the scale.
    CHECK (response.draggedSeconds (2.0, 10000.0f, false) == DecayResponse::shortestSeconds);
}

TEST_CASE ("The Decay Response draws its curve in its colour over what is under it")
{
    DecayResponse response;
    response.setSize (400, 200);
    response.setDecay ([] (double) { return 1.0; });
    const auto colour = staple::tokens::band[0];
    const auto image = harness::paintImage (400, 200, [&] (juce::Graphics& g) {
        g.fillAll (juce::Colours::black);
        response.paint (g, colour);
    });
    const auto y = juce::roundToInt (response.yOf (1.0));
    const auto onCurve = image.getPixelAt (200, y);
    CHECK (onCurve.getBlue() > 150);
    CHECK (image.getPixelAt (200, 5).getBrightness() < 0.1f);
}

TEST_CASE ("The Decay Response's tank decay holds a zero Decay and zero multipliers and follows its crossovers")
{
    CHECK_THAT (DecayResponse::tankDecaySeconds (1000.0, 0.0, 1.0, 1.0), WithinRel (0.001, 1.0e-9));
    CHECK_THAT (DecayResponse::tankDecaySeconds (20.0, 2.0, 0.0, 1.0), WithinRel (0.00200638, 1.0e-4));
    CHECK_THAT (DecayResponse::tankDecaySeconds (250.0, 2.0, 2.0, 1.0), WithinRel (3.09384, 1.0e-4));
    CHECK_THAT (DecayResponse::tankDecaySeconds (1000.0, 2.0, 2.0, 1.0, 1000.0, 4000.0), WithinRel (3.09384, 1.0e-4));
    CHECK_THAT (DecayResponse::tankDecaySeconds (4000.0, 2.0, 1.0, 2.0), WithinRel (3.09384, 1.0e-4));
}

TEST_CASE ("The Decay Response's scale steps, its ends, a cleared decay, a zero size, and handles held inside")
{
    DecayResponse r;
    CHECK (r.topSeconds() == 5.0);
    CHECK (r.getWidth() == 0);
    CHECK (r.secondsAt (10.0f) == 5.0); // no height answers the top
    r.setSize (-5, -5);
    CHECK (r.getWidth() == 0);
    CHECK (r.getHeight() == 0);
    r.setSize (800, 300);
    r.setDecay ([] (double) { return 100.0; });
    CHECK (r.topSeconds() == 50.0);
    r.setDecay ([] (double) { return 0.85; });
    CHECK (r.topSeconds() == 2.0);
    r.setDecay ([] (double) { return 0.8; });
    CHECK (r.topSeconds() == 1.0);
    r.setDecay ([] (double) { return 0.01; });
    CHECK (r.topSeconds() == 1.0);
    CHECK (r.secondsOf (1000.0) == 0.1);
    r.setDecay ([] (double) { return 9.0; });
    r.setDecay (nullptr);
    CHECK (r.topSeconds() == 5.0);
    CHECK (r.secondsOf (1000.0) == 2.0);
    r.setDecay ([] (double) { return 2.0; });
    CHECK_THAT (r.yOf (0.01), WithinAbs (300.0, 1.0e-3));
    CHECK_THAT (r.yOf (1000.0), WithinAbs (0.0, 1.0e-3));
    CHECK (r.secondsAt (-50.0f) == 5.0);
    CHECK (r.secondsAt (400.0f) == 0.1);
    CHECK_THAT (r.draggedSeconds (2.0, 40.0f, true), WithinRel (1.75549, 1.0e-4));
    CHECK_THAT (r.draggedSeconds (2.0, 40.0f, false), WithinRel (1.18714, 1.0e-4));
    CHECK_THAT (r.draggedSeconds (2.0, -30.0f, false), WithinRel (2.95752, 1.0e-4));
    CHECK (r.pointOn (10.0).x == 0.0f);
    CHECK (r.pointOn (40000.0).x == 800.0f);
    r.setSize (801, 300);
    CHECK_THAT (r.curve().getBounds().getX(), WithinAbs (0.0, 1.0e-3));
    CHECK_THAT (r.curve().getBounds().getRight(), WithinAbs (801.0, 1.0e-3));
    r.setDecay ([] (double hz) { return hz > 10000.0 ? std::numeric_limits<double>::quiet_NaN() : 1.0; });
    CHECK_THAT (r.pointOn (15000.0).y, WithinAbs (0.0, 1.0e-3));
}

// Renders a Frequency view as reverb1 draws it, for checking by hand (harness::writeSnapshot): decay-response, a Low
// Cut and Tone post EQ under a 2.4 s Decay with longer lows and shorter highs.
TEST_CASE ("Decay Response snapshot: over a post EQ", "[.screens]")
{
    plugkit::ui::LoopFilterResponse post;
    post.setSize (900, 320);
    post.setResponse ([] (double hz) {
        const double low = (hz / 120.0) / std::sqrt (1.0 + std::pow (hz / 120.0, 2.0));
        const double high = 1.0 / std::sqrt (1.0 + std::pow (hz / 7000.0, 2.0));
        return low * high;
    }, 1);
    DecayResponse decay;
    decay.setSize (900, 320);
    decay.setDecay ([] (double hz) { return DecayResponse::tankDecaySeconds (hz, 2.4, 1.4, 0.5); });
    const auto image = harness::paintImage (1800, 640, [&] (juce::Graphics& g) {
        g.fillAll (staple::tokens::colour::bg0);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        post.paint (g, staple::tokens::colour::curveMain);
        decay.paint (g, staple::tokens::band[0]);
    });
    harness::writeSnapshot (image, "decay-response");
}
