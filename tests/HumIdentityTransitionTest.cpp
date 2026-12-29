// A moving notch must retain a coherent state when its depth becomes exactly zero.
// Smooth test tones expose an otherwise two-sample discontinuity at the identity transition.
#include "plugkit/AdaptiveDeHumStage.h"
#include "plugkit/GatedDeHumStage.h"
#include "plugkit/test/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

using namespace plugkit;
using namespace plugkit::dynamics;

namespace
{
constexpr double curvatureCeiling = 1.0e-5;
constexpr double pi = std::numbers::pi;

struct Fixture
{
    double rate, frequency, phase, ramp, peak;
};

std::vector<float> signal (const Fixture& f)
{
    std::vector<float> input (static_cast<std::size_t> (std::round (f.rate * 1.2)));
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        const double t = static_cast<double> (i) / f.rate;
        const double rise = std::clamp ((t - .31) / f.ramp, 0.0, 1.0);
        const double fall = std::clamp ((.76 - t) / .07, 0.0, 1.0);
        const double env = (.5 - .5 * std::cos (pi * rise)) * (.5 - .5 * std::cos (pi * fall));
        const auto wanted = static_cast<float> (std::pow (10.0, f.peak / 20.0) * env
                                               * std::sin (2.0 * pi * f.frequency * t + f.phase));
        double noise = 0;
        for (int h = 1; h <= 4; ++h)
            noise += std::pow (10.0, -77.0 / 20.0) / h * std::sin (2.0 * pi * h * f.frequency * t + .37 * h);
        input[i] = wanted + static_cast<float> (noise);
    }
    return input;
}

struct Render
{
    std::array<std::vector<float>, 2> audio;
    std::array<int, 16> snaps {};
    int snapCount = 0;
    std::size_t allocations = 0;
};

template<class Stage>
Render render (Stage& stage, const std::vector<float>& source, bool singleSample)
{
    Render r { { source, source } };
    const int length = static_cast<int> (source.size());
    test::AllocationGuard guard;
    for (int start = 0; start < length; start += runSamples)
    {
        const double before = stage.slotReadout (0).depthNowDb;
        stage.startRun();
        if (before > 0.0 && stage.slotReadout (0).depthNowDb <= 0.0)
        {
            if (r.snapCount < static_cast<int> (r.snaps.size()))
                r.snaps[static_cast<std::size_t> (r.snapCount)] = start;
            ++r.snapCount;
        }
        const int n = std::min (runSamples, length - start);
        for (int j = 0; j < n;)
        {
            const int count = singleSample ? 1 : n;
            float* channels[] { r.audio[0].data() + start + j, r.audio[1].data() + start + j };
            stage.process ({ channels, 2, count });
            j += count;
        }
    }
    r.allocations = guard.allocations();
    return r;
}

double curvature (const std::vector<float>& a, int start)
{
    double peak = 0;
    for (int i = start; i < start + 8; ++i)
    {
        const auto k = static_cast<std::size_t> (i);
        peak = std::max (peak, std::abs (static_cast<double> (a[k])
                                       - 2.0 * a[k - 1] + a[k - 2]));
    }
    return peak;
}

template<class Stage, class Settings>
void checkFixture (const Fixture& f, const Settings& s, bool expectSnap)
{
    const auto source = signal (f);
    Stage whole, split;
    for (auto* stage : { &whole, &split })
    {
        stage->prepare (f.rate, 2);
        stage->setSettings (s, true);
    }
    const auto a = render (whole, source, false);
    const auto b = render (split, source, true);
    INFO ("rate=" << f.rate << " Hz=" << f.frequency << " phase=" << f.phase
          << " ramp=" << f.ramp << " peak=" << f.peak);
    CHECK (a.allocations == 0);
    CHECK (b.allocations == 0);
    CHECK (whole.latencySamples() == 0);
    CHECK (a.audio == b.audio);
    CHECK (a.audio[0] == a.audio[1]);
    CHECK (a.snapCount == b.snapCount);
    CHECK (a.snaps == b.snaps);
    CHECK (std::all_of (a.audio[0].begin(), a.audio[0].end(), [] (float x) {
        return std::isfinite (x) && std::abs (x) < 1.0f;
    }));
    if (expectSnap)
        CHECK (a.snapCount == 1);
    else
        CHECK (a.snapCount == 0);
    REQUIRE (a.snapCount <= static_cast<int> (a.snaps.size()));
    for (int si = 0; si < a.snapCount; ++si)
    {
        const int k = a.snaps[static_cast<std::size_t> (si)];
        REQUIRE (k >= 2);
        REQUIRE (k + 8 < static_cast<int> (source.size()));
        INFO ("snap sample " << k << " dry curvature " << curvature (source, k)
              << " wet curvature " << curvature (a.audio[0], k));
        CHECK (curvature (source, k) <= curvatureCeiling);
        CHECK (curvature (a.audio[0], k) <= curvatureCeiling);
    }
    // Reset a used bank and compare to its own exact prior fresh render.
    std::size_t retuneAllocations = 0;
    {
        test::AllocationGuard guard;
        whole.retune (s);
        retuneAllocations = guard.allocations();
    }
    CHECK (retuneAllocations == 0);
    const auto reset = render (whole, source, false);
    CHECK (reset.allocations == 0);
    CHECK (reset.audio == a.audio);
}

template<class Function>
void strongFixtures (Function run)
{
    // Original frozen diagnostic, plus preregistered disjoint rates, centres, phases and ramps.
    for (double rate : { 44100., 48000., 96000. })
        for (double hz : { 50., 60. })
            for (double phase : { 0., pi / 2. })
                for (double ramp : { .002, .04 })
                    run (Fixture { rate, hz, phase, ramp, -30. });
    for (double rate : { 88200., 176400., 192000. })
        for (double hz : { 55., 65. })
            for (double phase : { pi / 3., 5. * pi / 6. })
                for (double ramp : { .007, .055 })
                    run (Fixture { rate, hz, phase, ramp, -33. });
}
} // namespace

TEST_CASE ("GatedDeHum: arriving at zero depth preserves a smooth waveform")
{
    strongFixtures ([] (const Fixture& f) {
        checkFixture<GatedDeHumStage> (f, GatedDeHumSettings { true, f.frequency, 4, 30., 12., -60., 3. }, true);
    });
    for (double rate : { 44100., 48000., 96000. })
        for (double hz : { 50., 60. })
            for (double phase : { 0., pi / 2. })
                for (double ramp : { .002, .04 })
                {
                    const Fixture f { rate, hz, phase, ramp, -63. };
                    checkFixture<GatedDeHumStage> (f, GatedDeHumSettings { true, hz, 4, 30., 12., -60., 3. }, false);
                }
}

TEST_CASE ("AdaptiveDeHum: arriving at zero depth preserves a smooth waveform")
{
    strongFixtures ([] (const Fixture& f) {
        checkFixture<AdaptiveDeHumStage> (f, AdaptiveDeHumSettings { true, f.frequency, 30., 120., 4, 30., 12., 3. }, true);
    });
}
