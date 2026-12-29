// An inactive bank or retired slot no longer runs its filter. It must not replay
// an old ringing state if enabled or designed again, including at zero depth.
#include "plugkit/AdaptiveDeHumStage.h"
#include "plugkit/GatedDeHumStage.h"
#include "plugkit/test/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <algorithm>
#include <cmath>

using namespace plugkit;
using namespace plugkit::dynamics;

namespace
{
using Block = std::array<std::array<float, runSamples>, 2>;
enum class Retirement { disabled, empty, aboveNyquist, partial };

template<class Stage, class Settings>
void verifyRetirement (Settings normal, int channels, Retirement retirement, bool split)
{
    Stage a, twin;
    auto reference = normal;
    const bool partial = retirement == Retirement::partial;
    if (partial) reference.harmonicCount = 2;
    a.prepare (48000.0, channels);
    twin.prepare (48000.0, channels);
    std::size_t allocations = 0;
    const auto set = [&] (Stage& stage, const Settings& settings) {
        test::AllocationGuard guard;
        stage.setSettings (settings, true);
        allocations += guard.allocations();
    };
    const auto play = [&] (Stage& stage, Block data) {
        test::AllocationGuard guard;
        stage.startRun();
        for (int offset = 0; offset < runSamples;)
        {
            const int n = split ? 1 : runSamples;
            float* p[] { data[0].data() + offset, data[1].data() + offset };
            stage.process ({ p, channels, n });
            offset += n;
        }
        allocations += guard.allocations();
        return data;
    };
    set (a, normal);
    set (twin, reference);
    Block impulse {};
    impulse[0].back() = .5f;
    if (channels == 2) impulse[1].back() = .25f;
    play (a, impulse);
    play (twin, impulse);
    normal.depthDb = reference.depthDb = 0.0;
    set (a, normal);
    set (twin, reference);

    // A live, already ringing slot is not retired by depth zero. Let it drain for one run.
    const auto live = play (a, {});
    play (twin, {});
    CHECK (std::any_of (live[0].begin(), live[0].end(), [] (float x) { return x != 0.0f; }));

    auto inactive = normal;
    switch (retirement)
    {
        case Retirement::disabled: inactive.enabled = false; break;
        case Retirement::empty: inactive.harmonicCount = 0; break;
        case Retirement::aboveNyquist: inactive.fundamentalHz = 22000.0; break;
        case Retirement::partial: inactive.harmonicCount = 2; break;
    }
    set (a, inactive);
    set (twin, partial ? reference : inactive);
    CHECK (a.slotCount() == (partial ? 2 : 0));
    bool inactiveMatches = true;
    for (int i = 0; i < 625; ++i) // 10,000 samples
    {
        const auto out = play (a, {});
        const auto expected = partial ? play (twin, {}) : Block{};
        inactiveMatches &= out == expected;
    }
    CHECK (inactiveMatches);

    // Restore all slots. The twin never held state in the retired upper slots.
    set (a, normal);
    set (twin, normal);
    CHECK (a.slotCount() == 4);
    const auto first = play (a, {});
    const auto twinFirst = partial ? play (twin, {}) : Block{};
    INFO ("channels=" << channels << " split=" << split << " retirement=" << static_cast<int> (retirement)
          << " restart first=" << first[0][0]);
    CHECK (first == twinFirst);

    // A fresh retune or prepare intentionally drops all history.
    auto engaged = normal;
    engaged.depthDb = 30.0;
    set (a, engaged);
    play (a, impulse);
    {
        test::AllocationGuard guard;
        a.retune (normal);
        allocations += guard.allocations();
    }
    CHECK (play (a, {}) == Block{});
    set (a, engaged);
    play (a, impulse);
    a.prepare (48000.0, channels);
    set (a, normal);
    CHECK (play (a, {}) == Block{});
    CHECK (a.latencySamples() == 0);
    CHECK (allocations == 0);
}

template<class Stage, class Settings>
void verifyRetirements (Settings s)
{
    for (int channels : { 1, 2 })
        for (bool split : { false, true })
            for (auto retirement : { Retirement::disabled, Retirement::empty, Retirement::aboveNyquist, Retirement::partial })
                verifyRetirement<Stage> (s, channels, retirement, split);
}
} // namespace

TEST_CASE ("GatedDeHum: inactive slots do not replay a zero-depth tail")
{
    verifyRetirements<GatedDeHumStage> (GatedDeHumSettings { true, 60., 4, 30., 12., -60., 3. });
}

TEST_CASE ("AdaptiveDeHum: inactive slots do not replay a zero-depth tail")
{
    verifyRetirements<AdaptiveDeHumStage> (AdaptiveDeHumSettings { true, 60., 30., 120., 4, 30., 12., 3. });
}
