#include <plugkit/LearnLevels.h>

#include <array>
#include <limits>
#include <stdexcept>
#include <type_traits>

#ifndef PLUGKIT_LEARN_STANDALONE
#include <catch2/catch_test_macros.hpp>
#endif

namespace
{
using namespace plugkit::learn;

void requireLevel (bool condition)
{
    if (! condition) throw std::runtime_error ("Learn level regression");
}

// Gate1 opening fixture only. Feed marked key levels. Closing is a separate policy.
std::optional<double> opening (const Levels& levels)
{
    if (levels.quality != Quality::measured || levels.frames.size() != 300) return {};
    double wanted = 0.0, background = -150.0;
    for (std::size_t i = 0; i < levels.frames.size(); ++i)
    {
        const auto peak = levels.frames[i].peakDb;
        if (i % 50 < 25) background = std::max (background, peak);
        else wanted = std::min (wanted, peak);
    }
    if (wanted - background < 12.0) return {};
    return (wanted + background + 6.0) / 2.0;
}

static_assert (! std::is_copy_constructible_v<Capture> && ! std::is_copy_assignable_v<Capture>);
static_assert (! std::is_move_constructible_v<Capture> && ! std::is_move_assignable_v<Capture>);

void verifyOwnership()
{
    Capture first (3), second (3);
    const std::array<float, 3> full { 1, 2, 3 };
    const std::array<float, 1> next { 4 };
    requireLevel (first.push (full) && second.push (next));
    requireLevel (first.view().data() != second.view().data());

    // Exercise the external owner's serialized handoff contract. A delayed
    // request holds identity only, never a span across a reset.
    struct Ticket { const Capture* slot; unsigned generation; };
    Ticket current { &first, 1 };
    const auto borrow = [&current] (Ticket request) -> std::span<const float>
    {
        if (request.slot != current.slot || request.generation != current.generation) return {};
        return request.slot->view();
    };
    const auto stale = current;
    requireLevel (borrow (current).size() == 3 && borrow ({ &second, 1 }).empty());
    first.reset();
    ++current.generation;
    requireLevel (first.view().empty() && first.push (next));
    requireLevel (borrow (stale).empty() && borrow (current).size() == 1 && borrow (current).front() == 4);

    // Two samples still fit, but no writes are accepted after an overrun.
    requireLevel (! first.push (full) && first.overflow() && first.view().empty());
    requireLevel (! first.push (next) && first.overflow() && first.view().empty());
    requireLevel (second.view().size() == 1 && second.view().front() == 4 && ! second.overflow());
    first.reset();
    ++current.generation;
    requireLevel (! first.overflow() && first.push (full) && borrow (current).back() == 3);
}

void verifyLevels()
{
    verifyOwnership();
    for (const int rate : { 44100, 48000, 96000 })
    {
        Levels reference;
        for (const double shift : { 0.0, -12.0, 12.0 })
        {
            const auto gain = [shift] (double db) { return static_cast<float> (std::pow (10.0, (db + shift) / 20.0)); };
            std::vector<float> signal (static_cast<std::size_t> (6 * rate));
            for (int i = 0; i < 6 * rate; ++i)
                signal[static_cast<std::size_t> (i)] = gain (i % rate < rate / 2 ? -48.0 : -20.0);
            Capture capture (signal.size());
            for (std::size_t i = 0; i < signal.size(); i += 509)
                requireLevel (capture.push (std::span<const float> (signal).subspan (i, std::min<std::size_t> (509, signal.size() - i))));
            const auto a = measure (capture.view(), rate, 6);
            const auto b = measure (signal, rate, 6);
            requireLevel (a.quality == Quality::measured && a.active == 150 && a.frames.size() == 300);
            requireLevel (a.anchor == b.anchor && a.stableRms == b.stableRms && a.activePeak == b.activePeak);
            requireLevel (std::abs (a.anchor - (-20.0 + shift)) < 0.0001);
            requireLevel (std::abs (a.range - 28.0) < 0.0001);
            const auto threshold = opening (a);
            requireLevel (threshold && std::abs (*threshold - (-31.0 + shift)) < 0.0001);
            if (shift == 0.0) reference = a;
            requireLevel (a.exceeds (reference, 1.0) == (shift > 1.0));
            requireLevel (! capture.push (signal) && capture.overflow() && capture.view().empty());
        }
        std::vector<float> x (static_cast<std::size_t> (6 * rate), 0.0f);
        requireLevel (measure (x, rate).quality == Quality::incomplete);
        requireLevel (measure (std::span<const float> (x).first (10), rate).quality == Quality::incomplete);
        requireLevel (measure (x, rate, 6).quality == Quality::silent);
        std::fill (x.begin(), x.end(), 0.00001f);
        const auto quiet = measure (x, rate, 6);
        requireLevel (quiet.quality == Quality::measured && quiet.aboveMinus60 == 0 && quiet.frames.size() == 300);
        std::fill (x.begin(), x.end(), 0.1f);
        const auto flat = measure (x, rate, 6);
        requireLevel (flat.quality == Quality::measured && flat.stableRms && flat.range == 0 && flat.active == 300);
        requireLevel (! opening (flat));
        std::fill (x.begin(), x.end(), 0.0f);
        x.front() = 0.5f;
        const auto sparse = measure (x, rate, 6);
        requireLevel (sparse.quality == Quality::measured && sparse.frames.front().peakDb > -7);
        for (int i = 0; i < 6 * rate; ++i)
            x[static_cast<std::size_t> (i)] = i % rate < rate / 2 ? 0.04f : 0.10f;
        const auto overlap = measure (x, rate, 6);
        requireLevel (overlap.quality == Quality::measured && ! opening (overlap));
        x.front() = 1.0f;
        requireLevel (measure (x, rate, 6).clipped);
        x.front() = std::numeric_limits<float>::quiet_NaN();
        requireLevel (measure (x, rate, 6).quality == Quality::invalid);
    }
}
} // namespace

#ifdef PLUGKIT_LEARN_STANDALONE
int main() { verifyLevels(); }
#else
TEST_CASE ("Shared Learn measurements preserve levels and decline ambiguous openings")
{
    REQUIRE_NOTHROW (verifyLevels());
}
#endif
