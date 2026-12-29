// The loudness meter (Loudness.h) and the shared true-peak estimator (TruePeak.h), new in plugkit for limiter1.
// The loudness cases are EBU Tech 3341's (minimum requirements for an EBU mode meter, cases 1 to 5) and EBU Tech
// 3342's (Loudness Range, cases 1 to 4), played as their stereo 1 kHz sines; the K-weighting at 48 kHz is BS.1770-4's
// printed coefficients. The true peak is read against the 16x reference in test-support's Measure.h.

#include "plugkit/Bessel.h"
#include "plugkit/Loudness.h"
#include "plugkit/TruePeak.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

using namespace plugkit;

namespace
{

using test::Channels;

// EBU's signals: stereo 1 kHz sines at each level (dBFS, a full-scale sine's peak being 0 dBFS) for each length in
// seconds, one after the other.
Channels tones (const std::vector<std::pair<double, double>>& parts, double sampleRate)
{
    Channels audio (2);
    double phase = 0.0;
    for (const auto& [levelDb, seconds] : parts)
    {
        const auto count = static_cast<int> (std::lround (seconds * sampleRate));
        const auto part = test::sine (1000.0, levelDb, sampleRate, count, phase);
        phase += 2.0 * std::numbers::pi * 1000.0 * count / sampleRate;
        for (auto& channel : audio)
            channel.insert (channel.end(), part.begin(), part.end());
    }
    return audio;
}

// Plays audio through a meter in blocks of blockSize; the reading at the end.
loudness::Reading measure (loudness::Meter& meter, const Channels& audio, int blockSize = 512)
{
    const auto length = static_cast<int> (audio.front().size());
    std::vector<const float*> channels (audio.size());
    for (int start = 0; start < length; start += blockSize)
    {
        const int count = std::min (blockSize, length - start);
        for (std::size_t ch = 0; ch < audio.size(); ++ch)
            channels[ch] = audio[ch].data() + start;
        meter.process (channels.data(), static_cast<int> (audio.size()), count);
    }
    return meter.reading();
}

loudness::Reading measure (const Channels& audio, double sampleRate, int blockSize = 512)
{
    loudness::Meter meter;
    meter.prepare (sampleRate, static_cast<int> (audio.size()));
    return measure (meter, audio, blockSize);
}

} // namespace

TEST_CASE ("K-weighting at 48 kHz is BS.1770-4's printed coefficients")
{
    const loudness::KWeighting k (48000.0);
    CHECK (k.shelf.b0 == Catch::Approx (1.53512485958697).margin (1.0e-8));
    CHECK (k.shelf.b1 == Catch::Approx (-2.69169618940638).margin (1.0e-8));
    CHECK (k.shelf.b2 == Catch::Approx (1.19839281085285).margin (1.0e-8));
    CHECK (k.shelf.a1 == Catch::Approx (-1.69065929318241).margin (1.0e-8));
    CHECK (k.shelf.a2 == Catch::Approx (0.73248077421585).margin (1.0e-8));
    CHECK (k.highPass.b0 == 1.0);
    CHECK (k.highPass.b1 == -2.0);
    CHECK (k.highPass.b2 == 1.0);
    CHECK (k.highPass.a1 == Catch::Approx (-1.99004745483398).margin (1.0e-8));
    CHECK (k.highPass.a2 == Catch::Approx (0.99007225036621).margin (1.0e-8));
}

TEST_CASE ("A steady stereo sine reads its level on every window, at every sample rate and block size (EBU 3341 cases 1 and 2)")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    const double levelDb = GENERATE (-23.0, -33.0);
    const int blockSize = GENERATE (1, 64, 4096);
    CAPTURE (sampleRate, levelDb, blockSize);
    const auto reading = measure (tones ({ { levelDb, 20.0 } }, sampleRate), sampleRate, blockSize);
    CHECK (reading.momentary == Catch::Approx (levelDb).margin (0.1));
    CHECK (reading.shortTerm == Catch::Approx (levelDb).margin (0.1));
    CHECK (reading.integrated == Catch::Approx (levelDb).margin (0.1));
    CHECK (reading.seconds == Catch::Approx (20.0).margin (0.1));
}

TEST_CASE ("A paused loudness tap holds every reading, still starts Integrated again on a reset, and goes on")
{
    const double sampleRate = 48000.0;
    loudness::Tap tap;
    tap.prepare (sampleRate, 2);
    // Plays a Channels through the tap in blocks of exactly 4800 samples (one 100 ms step each, so no step is left
    // half done); returns how many blocks gave a non-null reading.
    const auto play = [&tap] (const Channels& audio)
    {
        const auto length = static_cast<int> (audio.front().size());
        std::vector<const float*> channels (audio.size());
        int readings = 0;
        for (int start = 0; start < length; start += 4800)
        {
            for (std::size_t ch = 0; ch < audio.size(); ++ch)
                channels[ch] = audio[ch].data() + start;
            tap.process (channels.data(), static_cast<int> (audio.size()), 4800);
            if (tap.takeLatest() != nullptr)
                ++readings;
        }
        return readings;
    };
    CHECK (play (tones ({ { -23.0, 1.0 } }, sampleRate)) == 10);
    const auto held = tap.audioMeter().reading();
    CHECK (held.seconds == Catch::Approx (1.0).margin (1e-9));
    CHECK (held.momentary == Catch::Approx (-23.0).margin (0.1));
    tap.setPaused (true);
    CHECK (tap.isPaused());
    const auto louder = tones ({ { -10.0, 1.0 } }, sampleRate);
    CHECK (play (louder) == 0);
    const auto paused = tap.audioMeter().reading();
    CHECK (paused.seconds == held.seconds);
    CHECK (paused.momentary == held.momentary);
    CHECK (paused.integrated == held.integrated);
    CHECK (paused.truePeak == held.truePeak);
    // A reset while paused still starts Integrated again.
    tap.askReset();
    const float* first[] = { louder[0].data(), louder[1].data() };
    tap.process (first, 2, 4800);
    const auto* resetReading = tap.takeLatest();
    CHECK (resetReading != nullptr);
    if (resetReading != nullptr)
    {
        CHECK (resetReading->integrated == loudness::silence);
        CHECK (resetReading->seconds == 0.0);
        CHECK (resetReading->truePeak == 0.0);
        CHECK (resetReading->momentary == held.momentary);
    }
    const float* second[] = { louder[0].data() + 4800, louder[1].data() + 4800 };
    tap.process (second, 2, 4800);
    CHECK (tap.takeLatest() == nullptr);
    CHECK (tap.audioMeter().reading().seconds == 0.0);
    // Unpausing measures again, from where the reset left Integrated.
    tap.setPaused (false);
    CHECK (!tap.isPaused());
    tap.process (first, 2, 4800);
    const auto* goingOn = tap.takeLatest();
    CHECK (goingOn != nullptr);
    if (goingOn != nullptr)
        CHECK (goingOn->seconds == Catch::Approx (0.1).margin (1e-9));
}

TEST_CASE ("Integrated loudness gates out the quiet parts (EBU 3341 cases 3 to 5)")
{
    const double sampleRate = GENERATE (44100.0, 48000.0);
    CAPTURE (sampleRate);
    SECTION ("Case 3: -36, -23, -36 dBFS")
    {
        CHECK (measure (tones ({ { -36.0, 10.0 }, { -23.0, 60.0 }, { -36.0, 10.0 } }, sampleRate), sampleRate).integrated
               == Catch::Approx (-23.0).margin (0.1));
    }
    SECTION ("Case 4: -72, -36, -23, -36, -72 dBFS")
    {
        CHECK (measure (tones ({ { -72.0, 10.0 }, { -36.0, 10.0 }, { -23.0, 60.0 }, { -36.0, 10.0 }, { -72.0, 10.0 } }, sampleRate), sampleRate).integrated
               == Catch::Approx (-23.0).margin (0.1));
    }
    SECTION ("Case 5: -26, -20, -26 dBFS")
    {
        CHECK (measure (tones ({ { -26.0, 20.0 }, { -20.0, 20.1 }, { -26.0, 20.0 } }, sampleRate), sampleRate).integrated
               == Catch::Approx (-23.0).margin (0.1));
    }
}

TEST_CASE ("Loudness Range reads EBU 3342's cases 1 to 4")
{
    const double sampleRate = 48000.0;
    CHECK (measure (tones ({ { -20.0, 20.0 }, { -30.0, 20.0 } }, sampleRate), sampleRate).range == Catch::Approx (10.0).margin (1.0));
    CHECK (measure (tones ({ { -20.0, 20.0 }, { -15.0, 20.0 } }, sampleRate), sampleRate).range == Catch::Approx (5.0).margin (1.0));
    CHECK (measure (tones ({ { -40.0, 20.0 }, { -20.0, 20.0 } }, sampleRate), sampleRate).range == Catch::Approx (20.0).margin (1.0));
    CHECK (measure (tones ({ { -50.0, 20.0 }, { -35.0, 20.0 }, { -20.0, 20.0 }, { -35.0, 20.0 }, { -50.0, 20.0 } }, sampleRate), sampleRate).range
           == Catch::Approx (15.0).margin (1.0));
}

TEST_CASE ("Integrated loudness reads a stereo sine louder than +30 LUFS at its level")
{
    // Blocks over +30 LUFS share the histogram's top bin, so the relative gate cannot tell them apart.
    const double sampleRate = 48000.0;
    const auto reading = measure (tones ({ { 40.0, 10.0 } }, sampleRate), sampleRate);
    CHECK (reading.momentary == Catch::Approx (40.0).margin (0.1));
    CHECK (reading.integrated == Catch::Approx (40.0).margin (0.1));
}

TEST_CASE ("Momentary and short-term loudness follow their windows")
{
    const double sampleRate = 48000.0;
    loudness::Meter meter;
    meter.prepare (sampleRate, 2);
    // 5 s at -20, then 0.5 s at -40: the last 400 ms are all -40, the last 3 s mostly -20.
    const auto reading = measure (meter, tones ({ { -20.0, 5.0 }, { -40.0, 0.5 } }, sampleRate));
    CHECK (reading.momentary == Catch::Approx (-40.0).margin (0.1));
    const double expectedShort = loudness::lufsOf ((2.5 * std::pow (10.0, (-20.0 + 0.691) / 10.0) + 0.5 * std::pow (10.0, (-40.0 + 0.691) / 10.0)) / 3.0);
    CHECK (reading.shortTerm == Catch::Approx (expectedShort).margin (0.1));
}

TEST_CASE ("Silence reads no loudness and no range")
{
    const auto reading = measure (Channels (2, std::vector<float> (48000 * 5, 0.0f)), 48000.0);
    CHECK (reading.momentary == loudness::silence);
    CHECK (reading.shortTerm == loudness::silence);
    CHECK (reading.integrated == loudness::silence);
    CHECK (reading.range == 0.0);
    CHECK (reading.truePeak == 0.0);
}

TEST_CASE ("Mono weighs its one channel as BS.1770 does: 3 dB under the same sine on two")
{
    const double sampleRate = 48000.0;
    const auto stereoTone = tones ({ { -20.0, 10.0 } }, sampleRate);
    const Channels mono { stereoTone.front() };
    CHECK (measure (mono, sampleRate).integrated == Catch::Approx (-20.0 - 10.0 * std::log10 (2.0)).margin (0.1));
}

TEST_CASE ("Loudness gating histogram keeps blocks over -70 LUFS and gates on the summed mean squares")
{
    const auto ms = [] (double lufs) { return std::pow (10.0, (lufs - loudness::offsetDb) / 10.0); };
    loudness::GatingHistogram histogram;
    histogram.prepare();
    CHECK (histogram.count() == 0);
    CHECK (histogram.gatedLufs (-10.0) == loudness::silence);
    CHECK (histogram.range() == 0.0);
    histogram.add (ms (-70.005));
    histogram.add (0.0);
    CHECK (histogram.count() == 0);
    histogram.add (ms (-69.995));
    CHECK (histogram.count() == 1);
    histogram.reset();
    histogram.add (ms (-20.0));
    histogram.add (ms (-40.0));
    // The mean of both is -22.967 LUFS, so the -10 relative gate sits at -32.967 and -40 is out; the -20 gate keeps both.
    CHECK (std::abs (histogram.gatedLufs (loudness::integratedRelativeGateLu) - (-20.0)) < 1.0e-9);
    CHECK (std::abs (histogram.gatedLufs (loudness::rangeRelativeGateLu) - loudness::lufsOf ((ms (-20.0) + ms (-40.0)) / 2.0)) < 1.0e-9);
    histogram.reset();
    histogram.add (ms (40.0));
    CHECK (histogram.count() == 1);
}

TEST_CASE ("Loudness gating histogram reads the range by nearest rank, over its relative gate")
{
    const auto ms = [] (double lufs) { return std::pow (10.0, (lufs - loudness::offsetDb) / 10.0); };
    loudness::GatingHistogram histogram;
    histogram.prepare();
    for (const double lufs : { -30.0, -29.0, -28.0, -27.0, -26.0, -25.0, -24.0, -23.0, -22.0, -18.0 })
        histogram.add (ms (lufs));
    // n = 10: ranks llround (9 * 0.10) = 1 -> -29 and llround (9 * 0.95) = 9 -> -18.
    CHECK (histogram.range() == Catch::Approx (11.0).margin (0.02));
    histogram.add (ms (-60.0));
    // The range gate is about -43.7 LUFS, so -60 is out; kept, it would read 12.
    CHECK (histogram.range() == Catch::Approx (11.0).margin (0.02));
}

TEST_CASE ("Starting Integrated loudness again forgets what came before and keeps the momentary window")
{
    const double sampleRate = 48000.0;
    loudness::Meter meter;
    meter.prepare (sampleRate, 2);
    measure (meter, tones ({ { -14.0, 10.0 } }, sampleRate));
    meter.resetIntegrated();
    CHECK (meter.reading().integrated == loudness::silence);
    CHECK (meter.reading().truePeak == 0.0);
    CHECK (meter.reading().momentary == Catch::Approx (-14.0).margin (0.1));
    const auto reading = measure (meter, tones ({ { -30.0, 10.0 } }, sampleRate));
    // Only blocks wholly after the reset count, so none straddling the change.
    CHECK (reading.integrated == Catch::Approx (-30.0).margin (0.1));
    CHECK (reading.seconds == Catch::Approx (10.0).margin (0.1));
}

TEST_CASE ("Restarting the loudness meter forgets its true peak and counts Integrated blocks afresh")
{
    const double sampleRate = 48000.0;
    loudness::Meter meter;
    meter.prepare (sampleRate, 2);
    const auto loud = measure (meter, tones ({ { -6.0, 1.0 } }, sampleRate));
    CHECK (loud.truePeak > 0.4);
    meter.restart();
    const auto quiet = measure (meter, tones ({ { -30.0, 0.4 } }, sampleRate));
    CHECK (quiet.truePeak == Catch::Approx (std::pow (10.0, -30.0 / 20.0)).epsilon (0.05));
    // Only the one window wholly after the restart counts.
    CHECK (quiet.integrated == Catch::Approx (-30.0).margin (0.1));
}

TEST_CASE ("The loudness meter's true peak reads the 16x reference within +0.2 and -0.4 dB")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    CAPTURE (sampleRate);
    // A sine near Nyquist between samples and loud noise, where the true peak passes the sample peak.
    const auto near = test::stereo (test::sine (sampleRate / 4.0, -6.0, sampleRate, 4800, std::numbers::pi / 4.0));
    const auto noisy = test::noise (2, 9600, 7);
    for (const auto* audio : { &near, &noisy })
    {
        const double reference = test::truePeak (*audio);
        const double read = measure (*audio, sampleRate).truePeak;
        CHECK (20.0 * std::log10 (read / reference) <= 0.2);
        CHECK (20.0 * std::log10 (read / reference) >= -0.4);
    }
    CHECK (test::truePeak (near) > test::samplePeak (near) * 1.2);
}

TEST_CASE ("The true-peak meter holds the loudest until taken")
{
    truepeak::Meter meter;
    meter.prepare (1);
    std::vector<float> loud (200, 0.0f), quiet (200, 0.0f);
    loud[10] = 0.5f;
    quiet[10] = 0.1f;
    const float* channel = loud.data();
    meter.process (&channel, 1, 200);
    channel = quiet.data();
    meter.process (&channel, 1, 200);
    CHECK (meter.peak() == Catch::Approx (0.5).margin (1.0e-6));
    CHECK (meter.take() == Catch::Approx (0.5).margin (1.0e-6));
    CHECK (meter.peak() == 0.0);
}

TEST_CASE ("The true-peak estimator agrees with a scalar interpolation at every winning phase")
{
    // Reference each point separately, normalising after its dot product. This
    // avoids relying on the estimator's coefficient layout or phase indexing.
    using E = truepeak::Estimator;
    const auto audio = test::noise (1, E::taps + 512, 37);
    std::array<bool, E::factor> won {};
    for (int start = 0; start < 512; ++start)
    {
        std::array<double, E::taps> window {};
        std::copy_n (audio[0].begin() + start, E::taps, window.begin());
        std::array<double, E::factor> levels {};
        levels[0] = std::abs (window[E::delay - 1]);
        for (std::size_t phase = 1; phase < levels.size(); ++phase)
        {
            const double position = E::delay - 1 + static_cast<double> (phase) / E::factor;
            double sum = 0.0, weight = 0.0;
            for (std::size_t j = 0; j < window.size(); ++j)
            {
                const double distance = position - static_cast<double> (j);
                const double u = distance / E::delay;
                const double angle = std::numbers::pi * distance;
                const double tap = std::sin (angle) / angle * besselI0 (truepeak::estimatorBeta * std::sqrt (1.0 - u * u));
                sum += tap * window[j];
                weight += tap;
            }
            levels[phase] = std::abs (sum / weight);
        }
        const auto peak = std::max_element (levels.begin(), levels.end());
        won[static_cast<std::size_t> (peak - levels.begin())] = true;
        CAPTURE (start);
        CHECK (truepeak::estimator().peak (window.data(), 0.0) == Catch::Approx (*peak).margin (1.0e-12));
    }
    CHECK (std::all_of (won.begin(), won.end(), [] (bool value) { return value; }));
}

TEST_CASE ("The true-peak estimator reads a constant as itself, under a floor the most it could, and its history oldest first")
{
    const auto& e = truepeak::estimator();
    CHECK (e.mostReading() == Catch::Approx (2.7401888616).margin (1.0e-6));

    std::array<double, truepeak::Estimator::taps> w {};
    w.fill (0.25);
    CHECK (e.peak (w.data(), 0.0) == Catch::Approx (0.25).margin (1.0e-12));

    w.fill (0.1);
    CHECK (e.peak (w.data(), 1.0) == 0.1 * e.mostReading());

    truepeak::History<4> h;
    h.push (1.0);
    h.push (2.0);
    h.push (3.0);
    h.push (4.0);
    h.push (5.0);
    h.push (6.0);
    const double* window = h.window();
    CHECK (window[0] == 3.0);
    CHECK (window[1] == 4.0);
    CHECK (window[2] == 5.0);
    CHECK (window[3] == 6.0);
}

TEST_CASE ("The true-peak floor includes every tap and equality uses the bound")
{
    const auto& estimator = truepeak::estimator();
    std::array<double, truepeak::Estimator::taps> window {};
    const double bound = 0.25 * estimator.mostReading();
    for (auto& sample : window)
    {
        sample = -0.25;
        CHECK (estimator.peak (window.data(), bound) == bound);
        CHECK (estimator.peak (window.data(), std::nextafter (bound, 0.0)) == estimator.peak (window.data(), 0.0));
        sample = 0.0;
    }
}

TEST_CASE ("The true-peak meter reads the loudest prepared channel, and reset forgets its history")
{
    truepeak::Meter meter;
    meter.prepare (2);
    std::vector<std::vector<float>> channels (3, std::vector<float> (200, 0.0f));
    channels[0][10] = 0.3f;
    channels[1][50] = 0.6f;
    channels[2][20] = 0.9f;
    const float* channelPointers[3] = { channels[0].data(), channels[1].data(), channels[2].data() };
    meter.process (channelPointers, 3, 200);
    CHECK (meter.peak() == Catch::Approx (0.6).margin (1.0e-6));
    meter.reset();
    CHECK (meter.peak() == 0.0);

    std::vector<std::vector<float>> impulse (2, std::vector<float> (30, 0.0f));
    impulse[0][25] = 0.6f;
    const float* impulsePointers[2] = { impulse[0].data(), impulse[1].data() };
    meter.process (impulsePointers, 2, 30);
    meter.reset();

    std::vector<std::vector<float>> zeros (2, std::vector<float> (30, 0.0f));
    const float* zeroPointers[2] = { zeros[0].data(), zeros[1].data() };
    meter.process (zeroPointers, 2, 30);
    CHECK (meter.peak() == 0.0);
}

TEST_CASE ("The loudness meter and its tap allocate nothing as they play and start again")
{
    const double sampleRate = 48000.0;
    loudness::Tap tap;
    tap.prepare (sampleRate, 2);
    const auto audio = test::noise (2, 512, 3);
    const float* channels[] = { audio[0].data(), audio[1].data() };
    int readings = 0;
    {
        test::AllocationGuard guard;
        for (int block = 0; block < 2000; ++block)
        {
            if (block == 1000)
                tap.askReset();
            tap.process (channels, 2, 512);
            if (tap.takeLatest() != nullptr)
                ++readings;
        }
        CHECK (guard.allocations() == 0);
    }
    // 2000 blocks of 512 at 48 kHz is about 213 steps of 100 ms, one more for the reset.
    CHECK (readings >= 200);
    CHECK (tap.audioMeter().reading().seconds == Catch::Approx (1000.0 * 512.0 / sampleRate).margin (0.11));
}

TEST_CASE ("Restarting the loudness meter clears its windows and readings; a step is 100 ms of samples")
{
    const double sampleRate = 48000.0;
    loudness::Meter meter;
    meter.prepare (sampleRate, 2);
    CHECK (meter.samplesPerStep() == 4800);
    measure (meter, tones ({ { -14.0, 4.0 } }, sampleRate));
    meter.restart();
    CHECK (meter.reading().momentary == loudness::silence);
    CHECK (meter.reading().shortTerm == loudness::silence);
    CHECK (meter.reading().integrated == loudness::silence);
    CHECK (meter.reading().seconds == 0.0);
    CHECK (meter.reading().truePeak == 0.0);
    const auto reading = measure (meter, tones ({ { -30.0, 0.4 } }, sampleRate));
    // Exactly 4 steps, so the momentary window holds them all while the short-term window holds the 4 plus 26 silent steps.
    CHECK (reading.momentary == Catch::Approx (-30.0).margin (0.1));
    CHECK (reading.shortTerm == Catch::Approx (-30.0 + 10.0 * std::log10 (4.0 / 30.0)).margin (0.1));
    CHECK (reading.seconds == Catch::Approx (0.4).margin (1.0e-9));
    meter.prepare (44100.0, 2);
    CHECK (meter.samplesPerStep() == 4410);
    meter.prepare (4.0, 1);
    CHECK (meter.samplesPerStep() == 1);
}

TEST_CASE ("The loudness tap publishes on prepare, and at once when a reset is asked")
{
    const double sampleRate = 48000.0;
    loudness::Tap tap;
    tap.prepare (sampleRate, 2);
    const auto* first = tap.takeLatest();
    REQUIRE (first != nullptr);
    CHECK (first->momentary == loudness::silence);
    CHECK (tap.takeLatest() == nullptr);

    const auto audio = tones ({ { -14.0, 1.0 } }, sampleRate);
    const std::size_t length = audio.front().size();
    std::vector<const float*> channels (audio.size(), nullptr);
    for (std::size_t start = 0; start < length; start += 512)
    {
        const auto count = std::min<std::size_t> (512, length - start);
        for (std::size_t ch = 0; ch < audio.size(); ++ch)
            channels[ch] = audio[ch].data() + start;
        tap.process (channels.data(), static_cast<int> (audio.size()), static_cast<int> (count));
    }
    // 48000 samples at 48 kHz end exactly on the 10th step, so one reading was published.
    CHECK (tap.takeLatest() != nullptr);
    CHECK (tap.takeLatest() == nullptr);

    tap.askReset();
    // A reset asks, but publishes only once the audio thread has taken it.
    CHECK (tap.takeLatest() == nullptr);
    const std::vector<float> silenceSample (1, 0.0f);
    const float* const zeros[] = { silenceSample.data(), silenceSample.data() };
    tap.process (zeros, 2, 1);
    const auto* reset = tap.takeLatest();
    REQUIRE (reset != nullptr);
    CHECK (reset->integrated == loudness::silence);
    CHECK (reset->truePeak == 0.0);
    CHECK (reset->seconds == 0.0);
    // The momentary window survives the reset, so the steady tone still reads.
    CHECK (reset->momentary == Catch::Approx (-14.0).margin (0.1));
    CHECK (tap.takeLatest() == nullptr);

    // One more sample of silence: the reset was used once, and no step ends, so nothing publishes.
    tap.process (zeros, 2, 1);
    CHECK (tap.takeLatest() == nullptr);
}

TEST_CASE ("Programme restart starts a fresh step even partway through a block of loud audio")
{
    const double rate = GENERATE (44100.0, 48000.0, 96000.0);
    loudness::Meter meter;
    meter.prepare (rate, 2);
    const auto before = measure (meter, tones ({ { -3, 3.15 } }, rate), 8192);
    REQUIRE (before.rangeReady);
    meter.resetIntegrated();
    CHECK (meter.reading().shortTerm == before.shortTerm);
    CHECK (meter.reading().history.size() == 0);
    CHECK_FALSE (meter.reading().rangeReady);
    const auto partial = measure (meter, tones ({ { -42, 0.35 } }, rate));
    CHECK (partial.integrated == loudness::silence);
    CHECK (partial.seconds == Catch::Approx (0.3));
    const auto first = measure (meter, tones ({ { -42, 0.05 } }, rate));
    CHECK (first.integrated == Catch::Approx (-42).margin (0.1));
    const auto three = measure (meter, tones ({ { -42, 2.60 } }, rate), 8192);
    REQUIRE (three.history.size() == 30);
    CHECK (three.history[29].shortTerm == Catch::Approx (-42).margin (0.1));
    CHECK_FALSE (three.rangeReady);
    const auto ready = measure (meter, tones ({ { -42, 0.1 } }, rate));
    CHECK (ready.rangeReady);
    CHECK (ready.range < 0.1);
}

TEST_CASE ("Loudness history preserves every complete window across host block boundaries")
{
    const auto signal = tones ({ { -6, 3.0 }, { -42, 1.0 } }, 48000);
    for (const int block : { 128, 16384, 192000 })
    {
        const auto reading = measure (signal, 48000, block);
        REQUIRE (reading.history.size() == 40);
        CHECK (reading.history[2].momentary == loudness::silence);
        CHECK (reading.history[3].momentary == Catch::Approx (-6).margin (0.1));
        CHECK (reading.history[28].shortTerm == loudness::silence);
        CHECK (reading.history[29].shortTerm == Catch::Approx (-6).margin (0.1));
        CHECK (reading.history[39].shortTerm == reading.shortTerm);
        CHECK (reading.history[39].momentary == reading.momentary);
        CHECK (reading.shortTerm < reading.history[29].shortTerm - 1.5);
    }
    CHECK_FALSE (measure (tones ({ { -100, 4.0 } }, 48000), 48000).rangeReady);
}

TEST_CASE ("Loudness history retains the newest 30 seconds when an editor skips publications")
{
    loudness::Tap tap;
    tap.prepare (48000, 2);
    const auto signal = tones ({ { -6, 4 }, { -40, 27 }, { -23, 3 } }, 48000);
    // Leave the reader disconnected until the history has wrapped.
    for (int second = 0; second < 34; ++second)
    {
        const float* channels[] { signal[0].data() + second * 48000, signal[1].data() + second * 48000 };
        tap.process (channels, 2, 48000);
    }
    const auto* latest = tap.takeLatest();
    REQUIRE (latest != nullptr);
    REQUIRE (latest->history.size() == 300);
    CHECK (latest->history[0].shortTerm > -7.0);
    CHECK (latest->history[29].shortTerm == Catch::Approx (-40).margin (0.1));
    CHECK (latest->history[269].momentary == Catch::Approx (-40).margin (0.1));
    CHECK (latest->history[299].shortTerm == Catch::Approx (-23).margin (0.1));
    tap.askReset();
    tap.setPaused (true);
    tap.process (nullptr, 0, 0);
    const auto* restart = tap.takeLatest();
    REQUIRE (restart != nullptr);
    CHECK (restart->history.size() == 0);
}

TEST_CASE ("A last-sample peak reaches the programme readout before a transport pause")
{
    loudness::Tap tap;
    tap.prepare (48000, 1);
    REQUIRE (tap.takeLatest() != nullptr);
    std::array<float, 32> samples {};
    samples.back() = -0.75f;
    const float* p = samples.data();
    tap.process (&p, 1, 32);
    const auto* latest = tap.takeLatest();
    REQUIRE (latest != nullptr);
    CHECK (latest->truePeak == 0.75);
    CHECK (latest->seconds == 0.0);
    tap.setPaused (true);
    tap.process (&p, 1, 32);
    CHECK (tap.takeLatest() == nullptr);
}
