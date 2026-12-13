// The loudness meter (Loudness.h) and the shared true-peak estimator (TruePeak.h), new in plugkit for limiter1.
// The loudness cases are EBU Tech 3341's (minimum requirements for an EBU mode meter, cases 1 to 5) and EBU Tech
// 3342's (Loudness Range, cases 1 to 4), played as their stereo 1 kHz sines; the K-weighting at 48 kHz is BS.1770-4's
// printed coefficients. The true peak is read against the 16x reference in test-support's Measure.h.

#include "plugkit/Loudness.h"
#include "plugkit/TruePeak.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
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
