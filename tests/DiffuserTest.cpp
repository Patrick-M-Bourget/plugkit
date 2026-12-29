// The Diffuser (Diffuser.h): at Diffusion 0 it passes its input through bit for bit; at every other Diffusion its
// level stays flat across the spectrum (a long noise burst's averaged spectrum against the input's), with and without
// its modulation, at every sample rate a plugin runs at; its impulse response grows denser as Diffusion rises; its
// left and right come out decorrelated; its tail length reports the longest stages at Size and Diffusion; Diffusion,
// Size and the stage lengths hold to their ranges; and nothing allocates once it is prepared.

#include "plugkit/Diffuser.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Decay.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"
#include "plugkit/test/Spectrum.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <vector>

using namespace plugkit;

namespace
{
// The rates a plugin runs at. Measure.h names no shared list, so the Diffuser's tests name the six a host offers.
constexpr double sampleRates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };

void run (Diffuser& diffuser, test::Channels& audio, const std::vector<int>& cuts = { 512 })
{
    test::processInBlocks ([&] (float* const* channels, int numChannels, int numSamples) { diffuser.process ({ channels, numChannels, numSamples }); },
                           audio, cuts);
}

// The power in each band of bandBins bins, from bin 1 up to Nyquist, averaged over every whole spectrumLength
// segment of samples (rectangular windows: on broadband noise leakage only moves power between neighbouring bins of
// the same band).
std::vector<double> bandPowers (const std::vector<float>& samples, int bandBins)
{
    const auto length = static_cast<std::size_t> (test::spectrumLength);
    std::vector<double> bins (length / 2 + 1, 0.0);
    for (std::size_t start = 0; start + length <= samples.size(); start += length)
    {
        const auto spectrum = test::fft (std::vector<double> (samples.begin() + static_cast<std::ptrdiff_t> (start),
                                                              samples.begin() + static_cast<std::ptrdiff_t> (start + length)));
        for (std::size_t b = 0; b < bins.size(); ++b)
            bins[b] += std::norm (spectrum[b]);
    }
    std::vector<double> bands;
    for (std::size_t b = 1; b + static_cast<std::size_t> (bandBins) <= bins.size(); b += static_cast<std::size_t> (bandBins))
        bands.push_back (std::accumulate (bins.begin() + static_cast<std::ptrdiff_t> (b),
                                          bins.begin() + static_cast<std::ptrdiff_t> (b) + bandBins, 0.0));
    return bands;
}

// The worst difference in level between the diffused burst's bands and the input's, in dB.
double worstBandDifferenceDb (const std::vector<float>& input, const std::vector<float>& output)
{
    constexpr int bandBins = 64;
    const auto in = bandPowers (input, bandBins);
    const auto out = bandPowers (output, bandBins);
    double worst = 0.0;
    for (std::size_t b = 0; b < in.size(); ++b)
        worst = std::max (worst, std::abs (10.0 * std::log10 (out[b] / in[b])));
    return worst;
}

// A Diffuser's impulse response on the left, its first seconds.
std::vector<float> impulseResponse (double diffusion, double sampleRate, double seconds)
{
    Diffuser diffuser;
    diffuser.setDiffusion (diffusion);
    diffuser.prepare (sampleRate, 2);
    test::Channels audio (2, std::vector<float> (static_cast<std::size_t> (seconds * sampleRate)));
    audio[0][0] = audio[1][0] = 1.0f;
    run (diffuser, audio);
    return audio[0];
}
} // namespace

TEST_CASE ("A Diffuser at Diffusion 0 passes its input through bit for bit", "[diffuser]")
{
    for (const auto& cuts : test::blockCuts())
    {
        Diffuser diffuser;
        diffuser.prepare (48000.0, 2, maxDiffuserStages);
        diffuser.setSize (1.7);
        diffuser.setModulation (1.0, 0.8);
        auto audio = test::noise (2, 20000, 3);
        const auto input = audio;
        run (diffuser, audio, cuts);
        CHECK (audio == input);
    }

    // Turned down to 0 from a Diffusion, once its crossfade has settled.
    Diffuser diffuser;
    diffuser.setDiffusion (0.8);
    diffuser.prepare (48000.0, 2);
    auto warm = test::noise (2, 4800, 4);
    run (diffuser, warm);
    diffuser.setDiffusion (0.0);
    auto settle = test::noise (2, 9600, 5); // 0.2 s, past seven glide time constants
    run (diffuser, settle);
    auto audio = test::noise (2, 9600, 6);
    const auto input = audio;
    run (diffuser, audio, { 17, 3, 64, 1000 });
    CHECK (audio == input);
}

TEST_CASE ("A Diffuser keeps a noise burst's spectrum flat within 0.5 dB at every Diffusion and sample rate", "[diffuser]")
{
    for (const double sampleRate : sampleRates)
        for (const double diffusion : { 0.1, 0.4, 0.8, 1.0 })
            for (const double modulationMs : { 0.0, 1.0 })
            {
                // 64 segments of noise, then silence long enough for the tail to ring out, so the output holds all
                // of the burst's energy at every frequency.
                const int burst = 64 * test::spectrumLength;
                Diffuser diffuser;
                diffuser.setDiffusion (diffusion);
                diffuser.setModulation (modulationMs);
                diffuser.prepare (sampleRate, 2);
                const int tail = static_cast<int> (std::ceil (diffuser.tailSeconds() * sampleRate / test::spectrumLength) + 1) * test::spectrumLength;
                auto audio = test::noise (2, burst + tail, 7);
                for (auto& channel : audio)
                    std::fill (channel.begin() + burst, channel.end(), 0.0f);
                const auto input = audio;
                run (diffuser, audio);
                for (std::size_t ch = 0; ch < 2; ++ch)
                {
                    INFO ("fs " << sampleRate << ", Diffusion " << diffusion << ", modulation " << modulationMs << " ms, channel " << ch);
                    CHECK (worstBandDifferenceDb (input[ch], audio[ch]) < 0.5);
                }
            }
}

TEST_CASE ("A Diffuser's echo density rises with Diffusion", "[diffuser]")
{
    for (const double sampleRate : { 44100.0, 96000.0 })
    {
        // Over the first 60 ms, where the chain's first echoes land and spread (its stages add up to 30 ms at Size 1).
        double first = 0.0, last = 0.0;
        for (const double diffusion : { 0.05, 0.2, 0.4, 0.6, 0.8, 1.0 })
        {
            const auto density = test::echoDensity (impulseResponse (diffusion, sampleRate, 0.06), sampleRate, 0.01);
            const double mean = std::accumulate (density.begin(), density.end(), 0.0) / static_cast<double> (density.size());
            INFO ("fs " << sampleRate << ", Diffusion " << diffusion << ": mean echo density " << mean);
            CHECK (mean > last);
            first = first > 0.0 ? first : mean;
            last = mean;
        }
        // Not a token rise: full Diffusion is several times as dense as a touch of it.
        CHECK (last > 5.0 * first);
    }
}

TEST_CASE ("A Diffuser's left and right come out decorrelated", "[diffuser]")
{
    Diffuser diffuser;
    diffuser.setDiffusion (0.8);
    diffuser.prepare (48000.0, 2);
    auto mono = test::noise (1, 48000, 8);
    test::Channels audio { mono[0], mono[0] };
    run (diffuser, audio);
    double lr = 0.0, ll = 0.0, rr = 0.0;
    for (std::size_t n = 4800; n < audio[0].size(); ++n)
    {
        lr += static_cast<double> (audio[0][n]) * audio[1][n];
        ll += static_cast<double> (audio[0][n]) * audio[0][n];
        rr += static_cast<double> (audio[1][n]) * audio[1][n];
    }
    CHECK (std::abs (lr / std::sqrt (ll * rr)) < 0.2);
}

// What the tail length reports: over the prepared stages, the longer base length per stage, scaled by Size, times
// 1 + 3 / -log10 (g) at g = 0.75 Diffusion; stages beyond the prepared count do not ring.
TEST_CASE ("A Diffuser reports its tail from its longest stages, Size and Diffusion", "[diffuser]")
{
    // Stereo, default four stages, at the default sample rate, full Diffusion.
    {
        Diffuser diffuser;
        diffuser.setDiffusion (1.0);
        diffuser.prepare (48000.0, 2);
        CHECK (std::abs (diffuser.tailSeconds() - 0.7998763514797259) < 1.0e-9);
    }
    // Mono, whose stages use the left's base length.
    {
        Diffuser diffuser;
        diffuser.setDiffusion (1.0);
        diffuser.prepare (48000.0, 1);
        CHECK (std::abs (diffuser.tailSeconds() - 0.7605578516508913) < 1.0e-9);
    }
    // Half Diffusion.
    {
        Diffuser diffuser;
        diffuser.setDiffusion (0.5);
        diffuser.prepare (48000.0, 2);
        CHECK (std::abs (diffuser.tailSeconds() - 0.2572077989706407) < 1.0e-9);
    }
    // The same chain, at Size 2.
    {
        Diffuser diffuser;
        diffuser.setDiffusion (1.0);
        diffuser.prepare (48000.0, 2);
        diffuser.setSize (2.0);
        CHECK (diffuser.getSize() == 2.0);
        CHECK (std::abs (diffuser.tailSeconds() - 1.5997527029594518) < 1.0e-9);
    }
    // All eight stages.
    {
        Diffuser diffuser;
        diffuser.setDiffusion (1.0);
        diffuser.prepare (48000.0, 2, maxDiffuserStages);
        CHECK (std::abs (diffuser.tailSeconds() - 1.3818001536538131) < 1.0e-9);
    }
    // An over-long stage length is held at 50 ms.
    {
        Diffuser diffuser;
        diffuser.setDiffusion (1.0);
        diffuser.prepare (48000.0, 2);
        diffuser.setStageLengths (0, 80.0, 1.0);
        CHECK (std::abs (diffuser.tailSeconds() - 1.9201784671497826) < 1.0e-9);
    }
    // A different sample rate: the tail runs in seconds, so it is unchanged.
    {
        Diffuser diffuser;
        diffuser.setDiffusion (1.0);
        diffuser.prepare (44100.0, 2);
        CHECK (std::abs (diffuser.tailSeconds() - 0.7998763514797259) < 1.0e-9);
    }
    // At Diffusion 0 the chain does not ring.
    {
        Diffuser diffuser;
        diffuser.prepare (48000.0, 2);
        CHECK (diffuser.tailSeconds() == 0.0);
    }
}

// Diffusion, Size and each stage's length are held to their ranges, at set time and at prepare time.
TEST_CASE ("A Diffuser holds Diffusion, Size and stage lengths to their ranges", "[diffuser]")
{
    // Diffusion: held to 0..1, and the tail follows it.
    {
        Diffuser diffuser;
        diffuser.setDiffusion (1.5);
        diffuser.prepare (48000.0, 2);
        CHECK (diffuser.getDiffusion() == 1.0);
        CHECK (std::abs (diffuser.tailSeconds() - 0.7998763514797259) < 1.0e-9);
        diffuser.setDiffusion (-0.5);
        CHECK (diffuser.getDiffusion() == 0.0);
        CHECK (diffuser.tailSeconds() == 0.0);
    }
    // Size, at prepare with the default maxSize: held to 0.1 .. 2.0.
    {
        Diffuser diffuser;
        diffuser.prepare (48000.0, 2);
        diffuser.setSize (5.0);
        CHECK (diffuser.getSize() == 2.0);
        diffuser.setSize (0.01);
        CHECK (diffuser.getSize() == 0.1);
    }
    // Size set before prepare, at a prepare with a smaller maxSize: prepare clamps it.
    {
        Diffuser diffuser;
        diffuser.setSize (2.0);
        diffuser.prepare (48000.0, 2, defaultDiffuserStages, 1.5);
        CHECK (diffuser.getSize() == 1.5);
    }
}

TEST_CASE ("A Diffuser allocates nothing once prepared", "[diffuser][realtime]")
{
    Diffuser diffuser;
    diffuser.prepare (96000.0, 2, maxDiffuserStages);
    auto audio = test::noise (2, 4096, 9);
    float* channels[] = { audio[0].data(), audio[1].data() };
    test::AllocationGuard guard;
    diffuser.setDiffusion (0.7);
    diffuser.setSize (1.5);
    diffuser.setStageLengths (2, 10.0, 11.0);
    diffuser.setModulation (0.5, 1.2);
    diffuser.process ({ channels, 2, 4096 });
    diffuser.setDiffusion (0.0);
    diffuser.process ({ channels, 2, 4096 });
    diffuser.reset();
    diffuser.process ({ channels, 1, 100 });
    CHECK (guard.allocations() == 0);
}

// One stage at a whole-sample length: the allpass read is the plain one, so a unit impulse answers with -g at 0, then
// (1 - g^2) g^(k-1) at every k M samples, and nothing between. Prepare snaps every setting to its target, so g and
// the lengths are exact and the values check with ==.
TEST_CASE ("A Diffuser of one stage at a whole-sample length gives the allpass's exact echo train", "[diffuser]")
{
    SECTION ("mono, one stage, Diffusion 1")
    {
        Diffuser diffuser;
        diffuser.setDiffusion (1.0);
        diffuser.setStageLengths (0, 1.0, 1.0);
        diffuser.prepare (48000.0, 1, 1);
        test::Channels audio { test::impulse (240) };
        run (diffuser, audio);
        struct Echo { int index; float value; };
        const std::vector<Echo> expected {
            { 0, -0.75f }, { 48, 0.4375f }, { 96, 0.328125f }, { 144, 0.24609375f }, { 192, 0.1845703125f }
        };
        for (std::size_t n = 0; n < audio[0].size(); ++n)
        {
            const auto hit = std::find_if (expected.begin(), expected.end(),
                                          [n] (const Echo& echo) { return echo.index == static_cast<int> (n); });
            if (hit != expected.end())
                CHECK (audio[0][n] == hit->value);
            else
                CHECK (audio[0][n] == 0.0f);
        }
    }

    SECTION ("stereo, one stage, Diffusion 0.5")
    {
        Diffuser diffuser;
        diffuser.setDiffusion (0.5);
        diffuser.setStageLengths (0, 1.0, 1.5);
        diffuser.prepare (48000.0, 2, 1);
        test::Channels audio { test::impulse (200), test::impulse (200) };
        run (diffuser, audio);
        struct Echo { int index; float value; };
        const std::vector<std::vector<Echo>> expected {
            {
                { 0, -0.375f }, { 48, 0.859375f }, { 96, 0.322265625f },
                { 144, 0.120849609375f }, { 192, 0.045318603515625f }
            },
            { { 0, -0.375f }, { 72, 0.859375f }, { 144, 0.322265625f } }
        };
        for (std::size_t ch = 0; ch < audio.size(); ++ch)
            for (std::size_t n = 0; n < audio[ch].size(); ++n)
            {
                const auto hits = expected[ch];
                const auto hit = std::find_if (hits.begin(), hits.end(),
                                              [n] (const Echo& echo) { return echo.index == static_cast<int> (n); });
                if (hit != hits.end())
                    CHECK (audio[ch][n] == hit->value);
                else
                    CHECK (audio[ch][n] == 0.0f);
            }
    }
}

TEST_CASE ("Modulated Diffuser stages advance identically at single-sample and block boundaries", "[diffuser]")
{
    for (const int stages : { 1, defaultDiffuserStages, maxDiffuserStages - 1, maxDiffuserStages })
    {
        Diffuser diffuser;
        diffuser.setDiffusion (0.7);
        diffuser.setModulation (0.5);
        diffuser.prepare (48000.0, 2, stages);
        const auto input = test::noise (2, 8192, 17);
        auto singles = input;
        run (diffuser, singles, { 1 });
        diffuser.reset();
        auto blocks = input;
        run (diffuser, blocks, { 5, 16, 63, 129 });
        CHECK (singles == blocks);
    }
}

TEST_CASE ("Diffuser feedback frames match blocks through dry, gliding and settled diffusion", "[diffuser]")
{
    for (const int channels : { 1, 2 })
    {
        Diffuser frames, blocks;
        for (auto* diffuser : { &frames, &blocks })
        {
            diffuser->setModulation (0.5);
            diffuser->prepare (48000.0, channels);
        }
        for (const double amount : { 0.0, 0.7, 0.0, 0.3 })
        {
            frames.setDiffusion (amount);
            blocks.setDiffusion (amount);
            auto audio = test::noise (channels, 16384, 19);
            auto expected = audio;
            run (blocks, expected, { 7, 128 });
            for (std::size_t i = 0; i < audio[0].size(); ++i)
            {
                float frame[] { audio[0][i], channels == 2 ? audio[1][i] : 0.0f };
                frames.processFrame (frame, channels);
                audio[0][i] = frame[0];
                if (channels == 2)
                    audio[1][i] = frame[1];
            }
            CHECK (audio == expected);
        }
    }
}
