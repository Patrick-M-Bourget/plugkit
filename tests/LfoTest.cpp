// The LFO: each shape's values, period, peaks and phase against hand-worked ones at every sample rate; the stereo
// spread; the smoothed shapes' largest step; the random shapes' sequence; sync to the host's beat however the host
// splits its blocks, through a loop and while stopped; retrigger; a run at a time against a sample at a time; a delay
// read it moves, heard as a vibrato with no stepping; and no allocation.

#include "plugkit/DelayLine.h"
#include "plugkit/Lfo.h"
#include "plugkit/Smoother.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Modulation.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

using plugkit::Lfo;
using plugkit::LfoSettings;
using plugkit::LfoShape;
using plugkit::NoteFeel;
using plugkit::NoteLength;
using plugkit::NoteValue;
using plugkit::Transport;

namespace
{

constexpr double pi = std::numbers::pi;
constexpr double sampleRates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };

// Each deterministic shape at phase p (0 up to 1), worked out by hand from its description, a hard square's edges
// apart.
double handWorked (LfoShape shape, double p)
{
    switch (shape)
    {
        case LfoShape::sine: return std::sin (2.0 * pi * p);
        case LfoShape::triangle: return p <= 0.25 ? 4.0 * p : (p <= 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0);
        case LfoShape::sawUp: return -1.0 + 2.0 * p;
        case LfoShape::sawDown: return 1.0 - 2.0 * p;
        case LfoShape::square: return p < 0.5 ? 1.0 : -1.0;
        default: return 0.0;
    }
}

// n samples of channel channel from an LFO prepared at sampleRate with settings, a sample at a time, the transport
// stopped.
std::vector<double> run (const LfoSettings& settings, double sampleRate, std::size_t n, int channel = 0, int numChannels = 1)
{
    Lfo lfo;
    lfo.prepare (sampleRate, numChannels);
    lfo.setSettings (settings);
    lfo.beginBlock ({});
    std::vector<double> out (n);
    for (auto& v : out)
    {
        v = lfo.value (channel);
        lfo.advance();
    }
    return out;
}

// The hand-worked phase of sample n at rate (Hz) and sampleRate, plus offset cycles.
double phaseAt (std::size_t n, double rate, double sampleRate, double offset = 0.0)
{
    const double cycles = static_cast<double> (n) * rate / sampleRate + offset;
    return cycles - std::floor (cycles);
}

// How far phase p is from the nearest of a shape's jumps or corners, in cycles.
double fromCorner (double p)
{
    double nearest = 1.0;
    for (const double corner : { 0.0, 0.25, 0.5, 0.75, 1.0 })
        nearest = std::min (nearest, std::abs (p - corner));
    return nearest;
}

// Renders a synced sine LFO through the host's transport: playing at bpm from beat startPpq, in blocks of the sizes in
// turn, each block's beat position worked out from the samples before it.
std::vector<double> renderSynced (const LfoSettings& settings, double sampleRate, double bpm, double startPpq, std::size_t n,
                                  const std::vector<int>& blockSizes)
{
    Lfo lfo;
    lfo.prepare (sampleRate, 2);
    lfo.setSettings (settings);
    std::vector<double> out;
    std::size_t done = 0, which = 0;
    while (done < n)
    {
        const auto size = std::min<std::size_t> (static_cast<std::size_t> (blockSizes[which++ % blockSizes.size()]), n - done);
        Transport transport;
        transport.bpm = bpm;
        transport.playing = true;
        transport.ppqPosition = startPpq + static_cast<double> (done) * bpm / (60.0 * sampleRate);
        lfo.beginBlock (transport);
        for (std::size_t i = 0; i < size; ++i)
        {
            out.push_back (lfo.value (0));
            lfo.advance();
        }
        done += size;
    }
    return out;
}

} // namespace

TEST_CASE ("LFO: each shape's value is its hand-worked one at every sample rate", "[lfo]")
{
    const LfoShape shape = GENERATE (LfoShape::sine, LfoShape::triangle, LfoShape::sawUp, LfoShape::sawDown, LfoShape::square);
    for (const double sampleRate : sampleRates)
        for (const double rate : { 0.3, 3.7, 21.3 })
        {
            const auto n = static_cast<std::size_t> (2.0 * sampleRate);
            const auto out = run ({ .shape = shape, .rateHz = rate, .squareEdgeSeconds = 0.0 }, sampleRate, n);
            for (std::size_t i = 0; i < n; ++i)
            {
                const double p = phaseAt (i, rate, sampleRate);
                // Rounding moves the phase by far less than a millionth of a cycle; a jump can fall either side of it.
                if (fromCorner (p) > 1.0e-6)
                    REQUIRE (std::abs (out[i] - handWorked (shape, p)) < 1.0e-8);
            }
        }
}

TEST_CASE ("LFO: each shape's period, peaks and phase land within one sample of their hand-worked times", "[lfo]")
{
    for (const double sampleRate : sampleRates)
        for (const double rate : { 0.7, 5.0, 13.9 })
        {
            const auto n = static_cast<std::size_t> (3.0 * sampleRate);
            const double period = sampleRate / rate;
            // The first sample at or after each hand-worked time.
            const auto expectedAt = [period] (double cycles) { return static_cast<long> (std::ceil (cycles * period - 1.0e-9)); };

            // A sine's upward zero crossings: cycle starts.
            const auto sine = run ({ .shape = LfoShape::sine, .rateHz = rate }, sampleRate, n);
            int k = 1;
            for (std::size_t i = 1; i < n; ++i)
                if (sine[i - 1] < 0.0 && sine[i] >= 0.0)
                    REQUIRE (std::labs (static_cast<long> (i) - expectedAt (k++)) <= 1);
            CHECK (k - 1 == static_cast<int> (std::floor ((static_cast<double> (n) - 1.0) / period)));

            // A triangle's peaks: a quarter into each cycle, at 1.
            const auto triangle = run ({ .shape = LfoShape::triangle, .rateHz = rate }, sampleRate, n);
            k = 0;
            for (std::size_t i = 1; i + 1 < n; ++i)
                if (triangle[i] >= triangle[i - 1] && triangle[i] > triangle[i + 1])
                {
                    REQUIRE (std::labs (static_cast<long> (i) - expectedAt (k + 0.25)) <= 1);
                    REQUIRE (triangle[i] > 1.0 - 4.0 / period);
                    ++k;
                }
            CHECK (k > 1);

            // A rising saw's jumps back: cycle starts.
            const auto saw = run ({ .shape = LfoShape::sawUp, .rateHz = rate }, sampleRate, n);
            k = 1;
            for (std::size_t i = 1; i < n; ++i)
                if (saw[i] < saw[i - 1])
                    REQUIRE (std::labs (static_cast<long> (i) - expectedAt (k++)) <= 1);
            CHECK (k > 2);

            // A square's falling edges cross 0 half a cycle in.
            const auto square = run ({ .shape = LfoShape::square, .rateHz = rate }, sampleRate, n);
            k = 0;
            for (std::size_t i = 1; i < n; ++i)
                if (square[i - 1] > 0.0 && square[i] <= 0.0)
                    REQUIRE (std::labs (static_cast<long> (i) - expectedAt (k++ + 0.5)) <= 1);
            CHECK (k > 1);
        }
}

TEST_CASE ("LFO: each channel leads the one before by the spread, and in phase they are the same", "[lfo]")
{
    const LfoShape shape = GENERATE (LfoShape::sine, LfoShape::triangle, LfoShape::sawUp, LfoShape::square,
                                     LfoShape::sampleAndHold, LfoShape::smoothRandom);
    const double sampleRate = 48000.0, rate = 2.3;
    const auto n = static_cast<std::size_t> (sampleRate);

    const auto left = run ({ .shape = shape, .rateHz = rate, .spreadCycles = 0.0 }, sampleRate, n, 0, 2);
    const auto right = run ({ .shape = shape, .rateHz = rate, .spreadCycles = 0.0 }, sampleRate, n, 1, 2);
    CHECK (left == right);

    // 90 degrees: the right channel is where the left is a quarter of a cycle later.
    const double spread = 0.25;
    const auto ahead = run ({ .shape = shape, .rateHz = rate, .spreadCycles = spread }, sampleRate, n + n / 2, 1, 2);
    const auto plain = run ({ .shape = shape, .rateHz = rate, .spreadCycles = spread }, sampleRate, n + n / 2, 0, 2);
    const double lag = spread * sampleRate / rate; // 5217.39... samples
    for (std::size_t i = 0; i < n; ++i)
    {
        if (shape == LfoShape::sine)
            REQUIRE (std::abs (ahead[i] - std::sin (2.0 * pi * (phaseAt (i, rate, sampleRate) + spread))) < 1.0e-8);
        // At a whole sample's lag the shapes held per cycle match exactly away from a cycle's edges.
        const auto later = i + static_cast<std::size_t> (std::ceil (lag));
        const double latePhase = phaseAt (later, rate, sampleRate), aheadPhase = phaseAt (i, rate, sampleRate, spread);
        if (shape == LfoShape::sampleAndHold && fromCorner (latePhase) > 0.01 && fromCorner (aheadPhase) > 0.01)
            REQUIRE (ahead[i] == plain[later]);
    }
}

TEST_CASE ("LFO: a square's edges and a smooth random LFO never step further than their smoothing allows", "[lfo]")
{
    for (const double sampleRate : sampleRates)
    {
        // Square: a half-cosine edge from -1 to 1 over W samples steps at most pi / W a sample. At 400 Hz the 2 ms edge
        // is longer than half a cycle, so it is held at half.
        for (const double rate : { 0.5, 9.0, 400.0 })
            for (const double edge : { 0.0005, 0.002, 0.01 })
            {
                const auto n = static_cast<std::size_t> (sampleRate * std::max (2.0 / rate, 0.2));
                const auto out = run ({ .shape = LfoShape::square, .rateHz = rate, .squareEdgeSeconds = edge }, sampleRate, n);
                const double edgeSamples = std::min (edge, 0.5 / rate) * sampleRate;
                double largest = 0.0;
                for (std::size_t i = 1; i < n; ++i)
                    largest = std::max (largest, std::abs (out[i] - out[i - 1]));
                REQUIRE (largest <= pi / edgeSamples * (1.0 + 1.0e-9));
                REQUIRE (largest > 0.5 * pi / edgeSamples); // it does switch
                if (edge * rate < 0.25)
                    REQUIRE (std::ranges::count (out, 1.0) > 0); // with flat tops at exactly 1
            }

        // Smooth random: a half-cosine from one value to the next over a cycle's N samples steps at most
        // |to - from| pi / (2 N), so under pi / N.
        for (const double rate : { 0.5, 6.0, 30.0 })
        {
            const auto n = static_cast<std::size_t> (sampleRate * 4.0);
            const auto out = run ({ .shape = LfoShape::smoothRandom, .rateHz = rate, .seed = 7 }, sampleRate, n);
            const double cycleSamples = sampleRate / rate;
            for (std::size_t i = 1; i < n; ++i)
            {
                const auto cycle = static_cast<std::int64_t> (std::floor (static_cast<double> (i - 1) * rate / sampleRate));
                const double span = std::abs (plugkit::lfoRandom (7, cycle + 1) - plugkit::lfoRandom (7, cycle));
                REQUIRE (std::abs (out[i] - out[i - 1]) <= span * pi / (2.0 * cycleSamples) * (1.0 + 1.0e-6) + 1.0e-12);
                REQUIRE (std::abs (out[i]) <= 1.0);
            }
        }
    }
}

TEST_CASE ("LFO: sample-and-hold holds one value a cycle, from a sequence the seed fixes", "[lfo]")
{
    const double sampleRate = 48000.0, rate = 7.0;
    const auto n = static_cast<std::size_t> (sampleRate * 2.0);
    const auto out = run ({ .shape = LfoShape::sampleAndHold, .rateHz = rate, .seed = 3 }, sampleRate, n);
    for (std::size_t i = 0; i < n; ++i)
    {
        const double cycles = static_cast<double> (i) * rate / sampleRate;
        if (cycles - std::floor (cycles) > 1.0e-6 && std::ceil (cycles) - cycles > 1.0e-6)
            REQUIRE (out[i] == plugkit::lfoRandom (3, static_cast<std::int64_t> (std::floor (cycles))));
    }
    CHECK (run ({ .shape = LfoShape::sampleAndHold, .rateHz = rate, .seed = 3 }, sampleRate, n) == out);
    CHECK (run ({ .shape = LfoShape::sampleAndHold, .rateHz = rate, .seed = 4 }, sampleRate, n) != out);

    // The sequence spreads evenly over -1 to 1.
    double sum = 0.0, lowest = 1.0, highest = -1.0;
    constexpr int draws = 20000;
    for (std::int64_t cycle = 0; cycle < draws; ++cycle)
    {
        const double v = plugkit::lfoRandom (11, cycle);
        REQUIRE (v >= -1.0);
        REQUIRE (v < 1.0);
        sum += v;
        lowest = std::min (lowest, v);
        highest = std::max (highest, v);
    }
    CHECK (std::abs (sum / draws) < 0.02);
    CHECK (lowest < -0.999);
    CHECK (highest > 0.999);
}

TEST_CASE ("LFO: synced, it lands on the same phase at the same beat however the host splits its blocks", "[lfo]")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    const NoteValue note = GENERATE (NoteValue { NoteLength::eighth, NoteFeel::dotted }, NoteValue { NoteLength::quarter, NoteFeel::triplet },
                                     NoteValue { NoteLength::bar, NoteFeel::straight });
    const LfoSettings settings { .synced = true, .note = note };
    const double bpm = 128.0, startPpq = 3.3;
    const auto n = static_cast<std::size_t> (4.0 * sampleRate);

    const auto reference = renderSynced (settings, sampleRate, bpm, startPpq, n, { 4096 });
    for (const auto& sizes : std::vector<std::vector<int>> { { 1 }, { 16 }, { 100 }, { 512 }, { 7, 333, 1, 2048, 64 } })
    {
        const auto split = renderSynced (settings, sampleRate, bpm, startPpq, n, sizes);
        for (std::size_t i = 0; i < n; ++i)
            REQUIRE (std::abs (split[i] - reference[i]) < 1.0e-9);
    }

    // And that phase is the beat position over the note's length.
    for (std::size_t i = 0; i < n; i += 97)
    {
        const double cycles = (startPpq + static_cast<double> (i) * bpm / (60.0 * sampleRate)) / plugkit::quarterNotes (note);
        REQUIRE (std::abs (reference[i] - std::sin (2.0 * pi * (cycles - std::floor (cycles)))) < 1.0e-8);
    }
}

TEST_CASE ("LFO: synced, each pass of a loop starts where the last did, and a tempo change keeps it on the beat", "[lfo]")
{
    const double sampleRate = 48000.0;
    const LfoSettings settings { .synced = true, .note = { NoteLength::quarter, NoteFeel::dotted } };
    Lfo lfo;
    lfo.prepare (sampleRate, 2);
    lfo.setSettings (settings);

    // A loop of 2.5 beats from beat 8.2, played twice in blocks of 300, the tempo changing halfway through each pass.
    std::vector<std::vector<double>> passes (2);
    for (auto& pass : passes)
    {
        double ppq = 8.2;
        while (ppq < 10.7)
        {
            const double bpm = ppq < 9.45 ? 100.0 : 140.0;
            Transport transport;
            transport.bpm = bpm;
            transport.playing = true;
            transport.ppqPosition = ppq;
            lfo.beginBlock (transport);
            const double cycles = ppq / plugkit::quarterNotes (settings.note);
            REQUIRE (std::abs (lfo.value (0) - std::sin (2.0 * pi * (cycles - std::floor (cycles)))) < 1.0e-9);
            for (int i = 0; i < 300; ++i)
            {
                pass.push_back (lfo.value (0));
                lfo.advance();
            }
            ppq += 300.0 * bpm / (60.0 * sampleRate);
        }
    }
    REQUIRE (passes[0] == passes[1]);
}

TEST_CASE ("LFO: synced but stopped, it runs on at the note's rate at the host's tempo", "[lfo]")
{
    const double sampleRate = 44100.0;
    Lfo lfo;
    lfo.prepare (sampleRate, 1);
    lfo.setSettings ({ .synced = true, .note = { NoteLength::eighth, NoteFeel::straight } });
    Transport stopped;
    stopped.bpm = 90.0;
    stopped.ppqPosition = 17.0; // a stopped host still gives where it stands
    const double rate = plugkit::noteHz ({ NoteLength::eighth, NoteFeel::straight }, 90.0); // 3 Hz
    CHECK (rate == 3.0);
    std::size_t i = 0;
    for (int block = 0; block < 40; ++block)
    {
        lfo.beginBlock (stopped);
        CHECK (lfo.rate() == rate);
        for (int s = 0; s < 512; ++s, ++i)
        {
            REQUIRE (std::abs (lfo.value (0) - std::sin (2.0 * pi * phaseAt (i, rate, sampleRate))) < 1.0e-8);
            lfo.advance();
        }
    }

    // With no tempo from the host, 120 BPM.
    lfo.beginBlock ({});
    CHECK (lfo.rate() == plugkit::noteHz ({ NoteLength::eighth, NoteFeel::straight }, 120.0));
}

TEST_CASE ("LFO: free-running, it restarts at phase 0 as the transport starts, unless retrigger is off", "[lfo]")
{
    for (const bool retrigger : { true, false })
    {
        Lfo lfo;
        lfo.prepare (48000.0, 1);
        lfo.setSettings ({ .shape = LfoShape::sawUp, .rateHz = 1.7, .retrigger = retrigger });
        Transport transport;
        transport.playing = false;
        for (int block = 0; block < 37; ++block)
        {
            lfo.beginBlock (transport);
            lfo.skip (480);
        }
        const double before = lfo.value (0);
        REQUIRE (before != -1.0);

        transport.playing = true;
        lfo.beginBlock (transport);
        CHECK (lfo.value (0) == (retrigger ? -1.0 : before));
        // Only as it starts: playing on, it runs on.
        lfo.skip (480);
        const double running = lfo.value (0);
        lfo.beginBlock (transport);
        CHECK (lfo.value (0) == running);
    }
}

TEST_CASE ("LFO: a rate change carries on from the same phase", "[lfo]")
{
    Lfo lfo;
    lfo.prepare (48000.0, 1);
    lfo.setSettings ({ .rateHz = 1.0 });
    lfo.beginBlock ({});
    lfo.skip (10000);
    const double phase = lfo.phase();
    const double value = lfo.value (0);
    lfo.setSettings ({ .rateHz = 9.0 });
    CHECK (lfo.phase() == phase);
    CHECK (lfo.value (0) == value);
    lfo.advance();
    CHECK (std::abs (lfo.phase() - (phase + 9.0 / 48000.0)) < 1.0e-12);
}

// A rate of 0 or below clamps to 0, so the phase never moves.
TEST_CASE ("LFO: a rate of 0 or below holds it still", "[lfo]")
{
    Lfo lfo;
    lfo.prepare (48000.0, 1);
    for (const double rate : { 0.0, -3.0 })
    {
        lfo.setSettings ({ .shape = LfoShape::sawUp, .rateHz = rate });
        lfo.reset();
        lfo.beginBlock ({});
        CHECK (lfo.rate() == 0.0);
        lfo.skip (48000);
        CHECK (lfo.phase() == 0.0);
        CHECK (lfo.cycle() == 0);
        CHECK (lfo.value (0) == -1.0);
    }
}

// A prepare restarts at phase 0 and forgets that the transport was playing, so the first playing block after it
// retriggers.
TEST_CASE ("LFO: prepare restarts at phase 0 and forgets that the transport was playing", "[lfo]")
{
    Lfo lfo;
    lfo.prepare (48000.0, 1);
    lfo.setSettings ({ .shape = LfoShape::sawUp, .rateHz = 1.7 });
    Transport transport;
    transport.playing = true;
    lfo.beginBlock (transport);
    lfo.skip (4800);
    REQUIRE (lfo.phase() > 0.1);

    lfo.prepare (96000.0, 1);
    CHECK (lfo.phase() == 0.0);
    CHECK (lfo.cycle() == 0);

    lfo.setSettings ({ .shape = LfoShape::sawUp, .rateHz = 1.7 });
    lfo.skip (4800);
    REQUIRE (lfo.phase() > 0.05);

    lfo.beginBlock (transport);
    CHECK (lfo.phase() == 0.0);
    CHECK (lfo.value (0) == -1.0);
}

TEST_CASE ("LFO: a run at a time is a sample at a time, and through a Smoother tracks it closely", "[lfo]")
{
    const double sampleRate = 48000.0;
    Lfo perSample, perRun;
    for (auto* lfo : { &perSample, &perRun })
    {
        lfo->prepare (sampleRate, 2);
        lfo->setSettings ({ .shape = LfoShape::triangle, .rateHz = 2.0 });
        lfo->beginBlock ({});
    }
    plugkit::Smoother smoother;
    smoother.configure (plugkit::runSamples / 2.0, 1.0e-9);
    smoother.reset (perRun.value (1));
    double worst = 0.0;
    for (int run = 0; run < 6000; ++run)
    {
        REQUIRE (std::abs (perRun.value (1) - perSample.value (1)) < 1.0e-9);
        smoother.setTarget (perRun.value (1));
        for (int i = 0; i < plugkit::runSamples; ++i)
        {
            worst = std::max (worst, std::abs (smoother.next() - perSample.value (1)));
            perSample.advance();
        }
        perRun.skip (plugkit::runSamples);
    }
    // A triangle at 2 Hz moves 16 / 48000 a sample; the Smoother runs about a run and a half behind.
    CHECK (worst < 4.0 * 2.0 * 4.0 * plugkit::runSamples / sampleRate);
}

TEST_CASE ("LFO: moving a delay read a sample at a time is a clean vibrato of the depth and rate it sets", "[lfo]")
{
    const double sampleRate = 48000.0, tone = 440.0, rate = 3.0, centre = 0.010, swing = 0.002; // seconds
    const auto n = static_cast<std::size_t> (3.0 * sampleRate);

    Lfo lfo;
    lfo.prepare (sampleRate, 1);
    lfo.setSettings ({ .rateHz = rate });
    lfo.beginBlock ({});
    plugkit::DelayLine line;
    line.prepare (1, 0.05, sampleRate);

    std::vector<float> input (n), output (n);
    std::vector<double> delays (n);
    for (std::size_t i = 0; i < n; ++i)
        input[i] = static_cast<float> (0.5 * std::sin (2.0 * pi * tone * static_cast<double> (i) / sampleRate));
    const float* in[] = { input.data() };
    float* out[] = { output.data() };
    line.process ({ in, 1, static_cast<int> (n) }, { out, 1, static_cast<int> (n) },
                  [&] (int i) {
                      const double d = (centre + swing * lfo.value (0)) * sampleRate;
                      delays[static_cast<std::size_t> (i)] = d;
                      lfo.advance();
                      return d;
                  },
                  plugkit::Interpolation::hermite);

    // Each sample is the tone as it was the moving delay earlier, so the read adds no stepping of its own.
    double worst = 0.0;
    for (std::size_t i = static_cast<std::size_t> (0.05 * sampleRate); i < n; ++i)
        worst = std::max (worst, std::abs (output[i] - 0.5 * std::sin (2.0 * pi * tone * (static_cast<double> (i) - delays[i]) / sampleRate)));
    CHECK (worst < 1.0e-4); // under -74 dB against the tone

    // Heard as a vibrato at the LFO's rate, its depth the delay's swing times 2 pi rate, in cents.
    const std::vector<float> settled (output.begin() + static_cast<long> (0.05 * sampleRate), output.end());
    const auto reading = plugkit::test::vibrato (plugkit::test::pitchTrack (settled, sampleRate, { 200.0, 1000.0, 0.002 }));
    const double expectedCents = 1200.0 * std::log2 (1.0 + swing * 2.0 * pi * rate);
    CHECK (std::abs (reading.rate - rate) < 0.01 * rate);
    CHECK (std::abs (reading.depth - expectedCents) < 0.02 * expectedCents);
    CHECK (std::abs (reading.mean - tone) < 0.5);
}

TEST_CASE ("LFO: allocates nothing once prepared", "[lfo]")
{
    Lfo lfo;
    lfo.prepare (48000.0, 2);
    plugkit::test::AllocationGuard guard;
    double sum = 0.0;
    for (int block = 0; block < 64; ++block)
    {
        lfo.setSettings ({ .shape = static_cast<LfoShape> (block % 7), .rateHz = 0.1 + block, .synced = block % 3 == 0 });
        Transport transport;
        transport.playing = block % 2 == 0;
        transport.ppqPosition = block * 0.5;
        lfo.beginBlock (transport);
        for (int i = 0; i < 256; ++i)
        {
            sum += lfo.value (0) + lfo.value (1);
            lfo.advance();
        }
    }
    REQUIRE (guard.allocations() == 0);
    CHECK (std::isfinite (sum));
}
