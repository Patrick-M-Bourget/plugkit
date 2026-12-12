// The Limiter, ported from comp1's tests/engine/LimiterTest.cpp (comp1 at 754016a), read off the stage itself where
// comp1 played its Engine at Ratio 1:1 with Output Gain in front of the Limiter: here Output Gain is the input scaled
// before the stage, the latency is the Limiter's own (its reserve in High Quality, none in Zero Latency), and a
// settings change mid-signal is a call to setOn and setCeiling, gliding, as comp1's Engine makes it. comp1's test of
// the Engine's mode fade back into High Quality is read here off the stage: once its delay has refilled, the quiet
// audio plays as it is. New here: allocations, and the gain the stage hands its callback. dyn-lab's signals and figures
// are comp1's (its tests/engine/Measure.h), here beside the tests that use them.

#include "plugkit/Limiter.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace plugkit;
using plugkit::dynamics::Limiter;

namespace
{

using test::Channels;
using test::gainOf;
using test::samplePeak;
using test::stereo;
using Path = Limiter::Path;

constexpr auto zeroLatency = Path::zeroLatency;
constexpr auto highQuality = Path::highQuality;

int latencySamples (Path path, double sampleRate) { return Limiter::latencySamples (path, sampleRate); }

// --- dyn-lab's signals, as comp1's tests/engine/Measure.h makes them ---------------------------------------------------

// comp1's sample rates (its plugkit.conf's SAMPLE_RATES, which pluginval runs at).
const std::vector<double>& sampleRates()
{
    static const std::vector<double> rates { 44100, 48000, 88200, 96000, 176400, 192000 };
    return rates;
}

// A host: a sample rate, and the block sizes it cuts the audio into, in turn.
struct Host
{
    double sampleRate;
    std::vector<int> cut;
};

// Each sample rate with a block cut in turn, for a sweep that needs every rate but not every rate at every cut.
const std::vector<Host>& hosts()
{
    static const std::vector<Host> all = [] {
        std::vector<Host> h;
        for (std::size_t r = 0; r < sampleRates().size(); ++r)
            h.push_back ({ sampleRates()[r], test::blockCuts()[r % test::blockCuts().size()] });
        return h;
    }();
    return all;
}

// How many samples each of dyn-lab's Limiter reference signals runs, before the latency is added.
constexpr int limiterSignalSamples = 2048;

// dyn-lab's fade-in: a raised cosine over 1 ms (LIMITER_FADE_MS), so a signal is band-limited from its first sample.
double fadeIn (double sampleRate, int n)
{
    const double samples = 1.0e-3 * sampleRate;
    return n >= samples ? 1.0 : 0.5 - 0.5 * std::cos (std::numbers::pi * n / samples);
}

// dyn-lab's limiter_tone: a sine at frequency, its peak at levelDb, faded in, from a phase of 0.3 radians.
std::vector<float> limiterTone (double frequency, double levelDb, double sampleRate, int length)
{
    std::vector<float> tone (static_cast<std::size_t> (length));
    for (int n = 0; n < length; ++n)
        tone[static_cast<std::size_t> (n)] =
            static_cast<float> (gainOf (levelDb) * fadeIn (sampleRate, n) * std::sin (2.0 * std::numbers::pi * frequency * n / sampleRate + 0.3));
    return tone;
}

// dyn-lab's band_limited_noise: 64 sines evenly spaced in log frequency from 20 Hz to 20 kHz, phases from dyn-lab's
// seeded generator (_white), faded in, its sample peak at levelDb.
std::vector<float> bandLimitedNoise (double levelDb, double sampleRate, int length, std::uint32_t seed = 1)
{
    constexpr int tones = 64;
    std::uint32_t state = seed;
    std::vector<double> frequencies, phases;
    for (int k = 0; k < tones; ++k)
    {
        state = 1664525u * state + 1013904223u;
        frequencies.push_back (20.0 * std::pow (1000.0, static_cast<double> (k) / (tones - 1)));
        phases.push_back (std::numbers::pi * (state / 2147483648.0 - 1.0));
    }
    std::vector<double> noise (static_cast<std::size_t> (length));
    double peak = 0.0;
    for (int n = 0; n < length; ++n)
    {
        double sum = 0.0;
        for (std::size_t k = 0; k < frequencies.size(); ++k)
            sum += std::sin (2.0 * std::numbers::pi * frequencies[k] * n / sampleRate + phases[k]);
        noise[static_cast<std::size_t> (n)] = sum * fadeIn (sampleRate, n);
        peak = std::max (peak, std::abs (noise[static_cast<std::size_t> (n)]));
    }
    std::vector<float> out;
    for (const double x : noise)
        out.push_back (static_cast<float> (x * gainOf (levelDb) / peak));
    return out;
}

// dyn-lab's full_scale_burst: 256 samples of silence (BURST_START), then 1 kHz at full scale from its peak.
constexpr int burstStart = 256;
std::vector<float> fullScaleBurst (double sampleRate, int length)
{
    std::vector<float> burst (static_cast<std::size_t> (length));
    for (int n = burstStart; n < length; ++n)
        burst[static_cast<std::size_t> (n)] = static_cast<float> (std::cos (2.0 * std::numbers::pi * 1000.0 * (n - burstStart) / sampleRate));
    return burst;
}

// One of dyn-lab's Limiter reference signals at a Ceiling, the tones and noise 12 dB over it (LIMITER_PUSH_DB),
// length samples long.
struct LimiterSignal
{
    const char* name;
    std::vector<float> (*make) (double ceilingDb, double sampleRate, int length);
};

const std::vector<LimiterSignal>& limiterSignals()
{
    static const std::vector<LimiterSignal> all {
        { "full-scale burst", [] (double, double sampleRate, int length) { return fullScaleBurst (sampleRate, length); } },
        { "10 kHz tone", [] (double ceilingDb, double sampleRate, int length) { return limiterTone (10000.0, ceilingDb + 12.0, sampleRate, length); } },
        { "19 kHz tone", [] (double ceilingDb, double sampleRate, int length) { return limiterTone (19000.0, ceilingDb + 12.0, sampleRate, length); } },
        { "noise", [] (double ceilingDb, double sampleRate, int length) { return bandLimitedNoise (ceilingDb + 12.0, sampleRate, length); } },
    };
    return all;
}

// The Gain Reduction in dB the Limiter gave each sample: how far the output is under the input.
std::vector<double> gainReductionDb (const std::vector<float>& input, const std::vector<float>& output)
{
    std::vector<double> reduction;
    for (std::size_t i = 0; i < input.size(); ++i)
        reduction.push_back (-20.0 * std::log10 (static_cast<double> (output[i]) / static_cast<double> (input[i])));
    return reduction;
}

// --- The stage, played as comp1's Engine plays it ------------------------------------------------------------------

// The Limiter's settings, with Output Gain in front of it, as comp1's Engine at Ratio 1:1 sets them.
struct Settings
{
    bool on = true;
    double ceilingDb = 0.0;
    double outputGainDb = 0.0;
    Path path = zeroLatency;
};

// The Limiter on at a Ceiling, behind Output Gain.
Settings limiting (Path path, double ceilingDb, double outputGainDb = 0.0)
{
    return { .on = true, .ceilingDb = ceilingDb, .outputGainDb = outputGainDb, .path = path };
}

// New settings from sample at on, gliding, as comp1's Engine takes a change of settings mid-signal.
struct SettingsChange
{
    int at;
    Settings settings;
};

// input through a Limiter prepared at sampleRate with settings, snapped, Output Gain scaling it first, cut into blocks
// in turn as cut gives them (each block ending at change's sample, if any, where the settings change): the output,
// and the gain the Limiter handed its callback at each call into gains, if given.
Channels played (const Settings& settings,
                 double sampleRate,
                 Channels input,
                 const std::vector<int>& cut = { 512 },
                 std::optional<SettingsChange> change = {},
                 std::vector<double>* gains = nullptr)
{
    Limiter limiter;
    limiter.prepare (sampleRate, static_cast<int> (input.size()));
    limiter.setOn (settings.on, true);
    limiter.setCeiling (settings.ceilingDb, true);
    if (settings.outputGainDb != 0.0)
        for (auto& channel : input)
            for (auto& sample : channel)
                sample = static_cast<float> (gainOf (settings.outputGainDb) * sample);
    auto path = settings.path;
    std::vector<float*> channels (input.size());
    const auto length = static_cast<int> (input.front().size());
    std::size_t next = 0;
    for (int start = 0; start < length;)
    {
        if (change && start == change->at)
        {
            limiter.setOn (change->settings.on, false);
            limiter.setCeiling (change->settings.ceilingDb, false);
            path = change->settings.path;
        }
        int size = std::min (cut[next++ % cut.size()], length - start);
        if (change && start < change->at)
            size = std::min (size, change->at - start);
        for (std::size_t ch = 0; ch < input.size(); ++ch)
            channels[ch] = input[ch].data() + start;
        limiter.process ({ channels.data(), static_cast<int> (input.size()), size }, path, [gains] (double gain) {
            if (gains != nullptr)
                gains->push_back (gain);
        });
        start += size;
    }
    return input;
}

// The grid the Ceiling is promised over: Output Gain pushing the signals further over, and Ceilings from the top of
// its range to the bottom.
const std::vector<double>& outputGains()
{
    static const std::vector<double> all { 0.0, 12.0, 24.0, 36.0 };
    return all;
}

const std::vector<double>& ceilings()
{
    static const std::vector<double> all { 0.0, -6.0, -30.0 };
    return all;
}

} // namespace

TEST_CASE ("Zero Latency's Limiter never lets a sample past the Ceiling, at any Output Gain, sample rate and block size", "[sweep]")
{
    const auto& host = GENERATE (from_range (hosts()));
    const double ceilingDb = GENERATE (from_range (ceilings()));
    const double outputGainDb = GENERATE (from_range (outputGains()));
    CAPTURE (host.sampleRate, host.cut, ceilingDb, outputGainDb);
    std::vector<std::pair<std::string, std::vector<float>>> signals;
    for (const auto& signal : limiterSignals())
        signals.push_back ({ signal.name, signal.make (ceilingDb, host.sampleRate, limiterSignalSamples) });
    // White noise too: the sample peak is promised whatever the signal's spectrum.
    signals.push_back ({ "seeded noise", test::noise (1, limiterSignalSamples).front() });
    for (const auto& [name, signal] : signals)
    {
        CAPTURE (name);
        const auto out = played (limiting (zeroLatency, ceilingDb, outputGainDb), host.sampleRate, stereo (signal), host.cut);
        CHECK (samplePeak (out) <= gainOf (ceilingDb));
    }
}

TEST_CASE ("High Quality's Limiter never lets the true peak past the Ceiling, at any Output Gain, sample rate and block size", "[sweep]")
{
    const auto& host = GENERATE (from_range (hosts()));
    const double ceilingDb = GENERATE (from_range (ceilings()));
    const double outputGainDb = GENERATE (from_range (outputGains()));
    CAPTURE (host.sampleRate, host.cut, ceilingDb, outputGainDb);
    // Long enough for the whole signal to come out after the latency.
    const int length = limiterSignalSamples + latencySamples (highQuality, host.sampleRate);
    // On one channel: the gain the channels share has its own test below.
    for (const auto& signal : limiterSignals())
    {
        CAPTURE (signal.name);
        const Channels input { signal.make (ceilingDb, host.sampleRate, length) };
        const auto out = played (limiting (highQuality, ceilingDb, outputGainDb), host.sampleRate, input, host.cut);
        CHECK (test::truePeak (out) <= gainOf (ceilingDb));
    }
}

namespace
{

// Full-band signals, unlike dyn-lab's reference signals, which are band-limited: content right up to Nyquist, where
// the estimator under-reads most. Each at full scale, length samples long.
struct FullBandSignal
{
    const char* name;
    std::vector<float> (*make) (double sampleRate, int length);
};

const std::vector<FullBandSignal>& fullBandSignals()
{
    static const std::vector<FullBandSignal> all {
        // Seeded white noise, -0.5 to 0.5, doubled.
        { "white noise", [] (double, int length) {
             auto noise = test::noise (1, length, 7).front();
             for (auto& sample : noise)
                 sample *= 2.0f;
             return noise;
         } },
        // A naive 1 kHz square wave, whose harmonics fold back all over the band, as a hard-clipped synth's do.
        { "1 kHz square wave", [] (double sampleRate, int length) {
             std::vector<float> square (static_cast<std::size_t> (length));
             for (int n = 0; n < length; ++n)
                 square[static_cast<std::size_t> (n)] = std::fmod (1000.0 * n / sampleRate, 1.0) < 0.5 ? 1.0f : -1.0f;
             return square;
         } },
        // White noise, high-passed by a first difference: most of its power near Nyquist.
        { "differenced noise", [] (double, int length) {
             const auto noise = test::noise (1, length + 1, 9).front();
             std::vector<float> high (static_cast<std::size_t> (length));
             for (std::size_t n = 0; n < high.size(); ++n)
                 high[n] = noise[n + 1] - noise[n];
             return high;
         } },
    };
    return all;
}

} // namespace

TEST_CASE ("High Quality's Limiter keeps the true peak of white noise and full-band signals under the Ceiling, at any Output Gain", "[sweep]")
{
    const auto& host = GENERATE (from_range (hosts()));
    const double ceilingDb = GENERATE (from_range (ceilings()));
    const double outputGainDb = GENERATE (from_range (outputGains()));
    CAPTURE (host.sampleRate, host.cut, ceilingDb, outputGainDb);
    const int length = 2 * limiterSignalSamples + latencySamples (highQuality, host.sampleRate);
    for (const auto& signal : fullBandSignals())
    {
        CAPTURE (signal.name);
        const Channels input { signal.make (host.sampleRate, length) };
        const auto out = played (limiting (highQuality, ceilingDb, outputGainDb), host.sampleRate, input, host.cut);
        const double overDb = 20.0 * std::log10 (test::truePeak (out)) - ceilingDb;
        CAPTURE (overDb);
        CHECK (overDb <= 0.0);
    }
}

namespace
{

// What each path promises of a peak: the sample peak in Zero Latency, the true peak in High Quality, from sample from
// on, the audio before it heard.
double promisedPeak (Path path, const Channels& audio, int from = 0)
{
    if (path == highQuality)
        return test::truePeak (audio, from);
    double peak = 0.0;
    for (const auto& channel : audio)
        for (auto i = static_cast<std::size_t> (from); i < channel.size(); ++i)
            peak = std::max (peak, static_cast<double> (std::abs (channel[i])));
    return peak;
}

} // namespace

TEST_CASE ("Turned on mid-signal after resting off, each path's Limiter holds its peak under the Ceiling once on", "[sweep]")
{
    // Off and settled, the gain computer rests; turned on in the middle of white noise and full-band signals far over
    // the Ceiling, its Gain Reduction starts afresh and must be whole by the time the crossfade is over.
    const auto path = GENERATE (zeroLatency, highQuality);
    const auto& host = GENERATE (from_range (hosts()));
    const double ceilingDb = GENERATE (from_range (ceilings()));
    CAPTURE (static_cast<int> (path), host.sampleRate, host.cut, ceilingDb);
    const int at = static_cast<int> (0.1 * host.sampleRate);
    // The switch's crossfade settles on full share within 0.2 s (its two stages within 1e-6 of it after 17 of plugkit's
    // 7 ms time constants, 0.12 s): until then the input's share passes unclipped. Past the latency, the audio heard
    // came in after it.
    const int settled = at + static_cast<int> (0.2 * host.sampleRate) + latencySamples (path, host.sampleRate);
    const int length = settled + 2 * limiterSignalSamples;
    auto off = limiting (path, ceilingDb, 12.0);
    off.on = false;
    for (const auto& signal : fullBandSignals())
    {
        CAPTURE (signal.name);
        const Channels input { signal.make (host.sampleRate, length) };
        const auto out = played (off, host.sampleRate, input, host.cut, SettingsChange { .at = at, .settings = limiting (path, ceilingDb, 12.0) });
        const double overDb = 20.0 * std::log10 (promisedPeak (path, out, settled)) - ceilingDb;
        CAPTURE (overDb);
        CHECK (overDb <= 0.0);
    }
}

TEST_CASE ("Zero Latency's Limiter alone lets the true peak past the Ceiling, between samples")
{
    // Why High Quality estimates the true peak: a 19 kHz tone held to the Ceiling sample by sample peaks over it
    // between them (python3 tools/dyn-lab/dynlab.py limiter: 2.1 dB over at 44.1 kHz).
    const auto out = played (limiting (zeroLatency, 0.0), 44100.0, stereo (limiterTone (19000.0, 12.0, 44100.0, 4096)));
    CHECK (test::truePeak (out) > gainOf (1.0));
}

TEST_CASE ("An impulse comes out at the latency each path reports with the Limiter on and off")
{
    const auto path = GENERATE (zeroLatency, highQuality);
    const bool on = GENERATE (false, true);
    const double sampleRate = GENERATE (from_range (sampleRates()));
    CAPTURE (static_cast<int> (path), on, sampleRate);
    // The impulse, 0.5, is over the Ceiling, so on, the Limiter takes it down.
    Channels impulse { test::impulse (4000, 100) };
    impulse[0][100] = 0.5f;
    auto settings = limiting (path, -12.0);
    settings.on = on;
    const auto out = played (settings, sampleRate, impulse);
    const auto first = std::find_if (out[0].begin(), out[0].end(), [] (float sample) { return sample != 0.0f; });
    REQUIRE (first != out[0].end());
    CHECK (first - out[0].begin() - 100 == latencySamples (path, sampleRate));
    CHECK (Limiter::latencySamples (highQuality, sampleRate) == static_cast<int> (std::ceil (sampleRate / 1000.0)));
    if (on)
        CHECK (std::abs (*first) <= gainOf (-12.0));
}

TEST_CASE ("With the Limiter off, the output is its input, delayed in High Quality, bit for bit, whatever the Ceiling")
{
    const auto path = GENERATE (zeroLatency, highQuality);
    const auto& host = GENERATE (from_range (hosts()));
    CAPTURE (static_cast<int> (path), host.sampleRate, host.cut);
    // Noise pushed 12 dB, far over the Ceiling: the Limiter, running, would take it down.
    const auto input = test::noise (2, 6000);
    const Settings off { .on = false, .ceilingDb = -30.0, .outputGainDb = 12.0, .path = path };
    const auto out = played (off, host.sampleRate, input, host.cut);
    auto expected = test::delayed (input, latencySamples (path, host.sampleRate));
    for (auto& channel : expected)
        for (auto& sample : channel)
            sample = static_cast<float> (gainOf (12.0) * sample);
    CHECK (out == expected);
    CHECK (samplePeak (out) > 1.0);
}

TEST_CASE ("Below the Ceiling, once the release has settled, the Limiter on is bit for bit the Limiter off", "[sweep]")
{
    const auto path = GENERATE (zeroLatency, highQuality);
    const auto& host = GENERATE (from_range (hosts()));
    CAPTURE (static_cast<int> (path), host.sampleRate, host.cut);
    // A tone that never reaches the Ceiling.
    const auto quiet = stereo (limiterTone (1000.0, -7.0, host.sampleRate, 6000));
    auto on = limiting (path, -6.0), off = on;
    off.on = false;
    CHECK (played (on, host.sampleRate, quiet, host.cut) == played (off, host.sampleRate, quiet, host.cut));

    // 50 ms 12 dB over it, then the quiet tone: once the release has given back all of the Gain Reduction, down to
    // dyn-lab's LIMITER_SETTLED_DB (from 12 dB, 200 ms × ln 1.2e8: 3.7 s), the two match again. Seconds long, so at
    // the lowest and highest rates only.
    if (host.sampleRate != sampleRates().front() && host.sampleRate != sampleRates().back())
        return;
    const int loud = static_cast<int> (0.05 * host.sampleRate), settle = static_cast<int> (4.0 * host.sampleRate);
    auto audio = stereo (limiterTone (1000.0, 6.0, host.sampleRate, loud));
    const auto after = stereo (limiterTone (1000.0, -7.0, host.sampleRate, settle + 4000));
    for (std::size_t ch = 0; ch < audio.size(); ++ch)
        audio[ch].insert (audio[ch].end(), after[ch].begin(), after[ch].end());
    const auto limited = played (on, host.sampleRate, audio, host.cut), plain = played (off, host.sampleRate, audio, host.cut);
    const auto from = static_cast<std::ptrdiff_t> (loud + settle);
    for (std::size_t ch = 0; ch < audio.size(); ++ch)
    {
        CHECK (std::vector<float> (limited[ch].begin() + from, limited[ch].end()) == std::vector<float> (plain[ch].begin() + from, plain[ch].end()));
        CHECK (limited[ch] != plain[ch]); // the loud part was limited
    }
}

TEST_CASE ("The Limiter takes one gain on every channel, from the loudest, and hands it to its callback")
{
    const auto path = GENERATE (zeroLatency, highQuality);
    CAPTURE (static_cast<int> (path));
    const double sampleRate = 48000.0;
    // The left 12 dB over the Ceiling, the right at half its level: both take the left's Gain Reduction.
    const auto input = stereo (limiterTone (1000.0, 6.0, sampleRate, 8000));
    std::vector<double> gains;
    const auto out = played (limiting (path, -6.0), sampleRate, input, { 512 }, {}, &gains);
    REQUIRE (gains.size() == input[0].size());
    const auto latency = static_cast<std::size_t> (latencySamples (path, sampleRate));
    int compared = 0;
    for (std::size_t i = 4000; i < out[0].size(); ++i)
    {
        const std::size_t heard = i - latency;
        if (std::abs (input[0][heard]) < 0.1f)
            continue;
        const double left = out[0][i] / static_cast<double> (input[0][heard]), right = out[1][i] / static_cast<double> (input[1][heard]);
        REQUIRE (std::abs (left - right) <= 1.0e-6 * left);
        REQUIRE (left < gainOf (-6.0));
        // The gain handed on at the sample that played it.
        REQUIRE (std::abs (gains[i] - left) <= 1.0e-5 * left);
        ++compared;
    }
    CHECK (compared > 1000);
}

namespace
{

// dyn-lab's timing signal (timing_signal): a quiet level, alternating samples at -40 dBFS, for 256 samples; the
// full-scale burst, 1 kHz from its peak, for 50 ms; then the quiet level for 600 ms. With the burst's first sample
// and the first after it.
struct TimingSignal
{
    std::vector<float> samples;
    int start = 0, end = 0;
};

TimingSignal timingSignal (double sampleRate)
{
    TimingSignal t;
    t.start = burstStart;
    t.end = t.start + static_cast<int> (std::lround (0.05 * sampleRate));
    const int length = t.end + static_cast<int> (std::lround (0.6 * sampleRate));
    const auto quiet = static_cast<float> (gainOf (-40.0));
    for (int n = 0; n < length; ++n)
        t.samples.push_back (n < t.start || n >= t.end ? (n % 2 == 0 ? quiet : -quiet)
                                                       : static_cast<float> (std::cos (2.0 * std::numbers::pi * 1000.0 * (n - t.start) / sampleRate)));
    return t;
}

// The figures of python3 tools/dyn-lab/dynlab.py limiter's timing table, at its Ceiling of -12 dBFS: the release's
// 63% and 90% in ms, counted from the first quiet sample heard after the burst.
struct TimingRow
{
    double sampleRate;
    Path path;
    double release63, release90;
};

const std::vector<TimingRow>& timingTable()
{
    static const std::vector<TimingRow> rows {
        { 44100, zeroLatency, 200.0227, 460.5215 }, { 44100, highQuality, 200.2494, 460.7710 },
        { 48000, zeroLatency, 200.0208, 460.5208 }, { 48000, highQuality, 200.2708, 460.7708 },
        { 96000, zeroLatency, 200.0000, 460.5208 }, { 96000, highQuality, 200.3854, 460.8958 },
    };
    return rows;
}

} // namespace

TEST_CASE ("The Limiter's gain is fully down when a full-scale burst arrives, and releases as dyn-lab's does")
{
    const auto& row = GENERATE (from_range (timingTable()));
    CAPTURE (row.sampleRate, static_cast<int> (row.path));
    const auto signal = timingSignal (row.sampleRate);
    const auto out = played (limiting (row.path, -12.0), row.sampleRate, { signal.samples });
    // The Gain Reduction heard on each sample: against the input sample it carries, the latency earlier.
    const auto latency = static_cast<std::ptrdiff_t> (latencySamples (row.path, row.sampleRate));
    const std::vector<float> carried (signal.samples.begin(), signal.samples.end() - latency);
    const auto heard = gainReductionDb (carried, { out[0].begin() + latency, out[0].end() });
    const auto at = [] (int i) { return static_cast<std::size_t> (i); };

    // Fully down on the burst's first sample: as much as the burst ever asks for, at least the 12 dB it is over.
    const double most = *std::max_element (heard.begin() + signal.start, heard.begin() + signal.end);
    CHECK (heard[at (signal.start)] >= most - 1.0e-4);
    CHECK (most >= 12.0 - 1.0e-4);

    const auto c = test::crossings (heard, heard[at (signal.end - 1)], 0.0, at (signal.end));
    REQUIRE (c.sixtyThree);
    REQUIRE (c.ninety);
    const double ms = 1000.0 / row.sampleRate;
    CHECK (std::abs (*c.sixtyThree * ms - row.release63) <= ms);
    CHECK (std::abs (*c.ninety * ms - row.release90) <= ms);
}

TEST_CASE ("With the Limiter on, the output is the same however the audio is cut into blocks")
{
    const auto path = GENERATE (zeroLatency, highQuality);
    const auto& cut = GENERATE (from_range (test::blockCuts()));
    CAPTURE (static_cast<int> (path), cut);
    const auto input = test::noise (2, 20000);
    const auto settings = limiting (path, -12.0, 6.0);
    CHECK (played (settings, 44100.0, input, cut) == played (settings, 44100.0, input, { 4096 }));
}

TEST_CASE ("Back on High Quality, the Limiter doesn't hear what the path played before it was left")
{
    // High Quality limiting loud noise, a switch to Zero Latency while it is still loud, then quiet, and a switch back:
    // High Quality's delay still holds its loud audio for one reserve (comp1's mode fade keeps that in silence). Once
    // it has passed, the quiet audio plays as it is, delayed, with no Gain Reduction left from the loud.
    const double sampleRate = 48000.0;
    constexpr int toZeroLatency = 4000, quietFrom = 6000, toHighQuality = 9000, length = 14000;
    auto input = test::noise (2, length);
    for (std::size_t ch = 0; ch < input.size(); ++ch)
        for (std::size_t i = 0; i < input[ch].size(); ++i)
            input[ch][i] *= i < quietFrom ? 4.0f : 0.25f; // 12 dB over a -12 dBFS Ceiling, then under it
    Limiter limiter;
    limiter.prepare (sampleRate, 2);
    limiter.setOn (true, true);
    limiter.setCeiling (-12.0, true);
    auto out = input;
    std::vector<float*> channels (2);
    for (int start = 0; start < length; start += 100)
    {
        for (std::size_t ch = 0; ch < 2; ++ch)
            channels[ch] = out[ch].data() + start;
        limiter.process ({ channels.data(), 2, 100 }, start >= toZeroLatency && start < toHighQuality ? zeroLatency : highQuality);
    }
    const int latency = latencySamples (highQuality, sampleRate);
    const auto expected = test::delayed (input, latency);
    const int settled = toHighQuality + latency;
    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        CHECK (std::vector<float> (out[ch].begin() + settled, out[ch].end()) == std::vector<float> (expected[ch].begin() + settled, expected[ch].end()));
        // Before the switch to Zero Latency it was limiting.
        CHECK (samplePeak ({ std::vector<float> (out[ch].begin() + 2000, out[ch].begin() + toZeroLatency) }) <= gainOf (-12.0));
    }
}

TEST_CASE ("While the Ceiling glides, no peak passes the higher of the two Ceilings, and once settled the new one holds")
{
    const auto path = GENERATE (zeroLatency, highQuality);
    const auto [fromDb, toDb] = GENERATE (table<double, double> ({ { 0.0, -30.0 }, { -30.0, 0.0 }, { -6.0, -12.0 } }));
    // One rate: the glide is a time, and the bound per sample is the other tests' at every rate.
    const double sampleRate = 48000.0;
    CAPTURE (static_cast<int> (path), fromDb, toDb, sampleRate);
    // Noise 12 dB over the higher Ceiling, limited throughout.
    const Channels input { bandLimitedNoise (12.0, sampleRate, static_cast<int> (0.9 * sampleRate)) };
    const int at = static_cast<int> (0.1 * sampleRate);
    const SettingsChange jumped { .at = at, .settings = limiting (path, toDb) };
    const auto out = played (limiting (path, fromDb), sampleRate, input, { 512 }, jumped);
    CHECK (promisedPeak (path, out) <= gainOf (std::max (fromDb, toDb)));
    // The Ceiling's glide settles within 0.7 s (24 of its time constants, 28 ms); then, past the latency, the audio
    // heard came in after it.
    const int settled = at + static_cast<int> (0.7 * sampleRate) + latencySamples (path, sampleRate);
    CHECK (promisedPeak (path, out, settled) <= gainOf (toDb));
    CHECK (promisedPeak (path, out, settled) > gainOf (toDb - 1.0));
}

TEST_CASE ("Once the Limiter has switched on, the Ceiling holds")
{
    const auto path = GENERATE (zeroLatency, highQuality);
    const double sampleRate = 48000.0;
    CAPTURE (static_cast<int> (path));
    const Channels input { bandLimitedNoise (6.0, sampleRate, static_cast<int> (0.3 * sampleRate)) };
    auto off = limiting (path, -6.0);
    off.on = false;
    const int at = static_cast<int> (0.1 * sampleRate);
    const auto out = played (off, sampleRate, input, { 512 }, SettingsChange { .at = at, .settings = limiting (path, -6.0) });
    // Over the Ceiling before the switch; the switch's crossfade settles within 0.1 s.
    CHECK (promisedPeak (path, out) > gainOf (0.0));
    CHECK (promisedPeak (path, out, at + static_cast<int> (0.1 * sampleRate) + latencySamples (path, sampleRate)) <= gainOf (-6.0));
}

TEST_CASE ("At a sample rate a plugin may not support, the Limiter still plays, at the latency each path reports")
{
    // Hosts and validators try rates down to 1 kHz, where the Limiter reserve, 1 ms rounded up, is shorter than the
    // estimator's delay: the Limiter keeps the reserve, with no window, and the output stays finite.
    const double sampleRate = GENERATE (1000.0, 4000.0, 7999.0, 768000.0);
    const auto path = GENERATE (zeroLatency, highQuality);
    CAPTURE (sampleRate, static_cast<int> (path));
    const auto out = played (limiting (path, -6.0, 12.0), sampleRate, test::noise (2, 4000));
    for (const auto& channel : out)
        for (const float sample : channel)
            REQUIRE (std::isfinite (sample));
    // An impulse under the Ceiling comes out whole at the latency.
    Channels impulse { std::vector<float> (4000) };
    impulse[0][100] = 0.25f;
    const auto heard = played (limiting (path, 0.0), sampleRate, impulse);
    CHECK (heard == test::delayed (impulse, latencySamples (path, sampleRate)));
}

namespace
{

// Plays audio through limiter on path, in blocks of 512, in place.
void playLimiter (Limiter& limiter, Path path, Channels& audio)
{
    std::vector<float*> channels (audio.size());
    const auto length = static_cast<int> (audio.front().size());
    for (int start = 0; start < length; start += 512)
    {
        for (std::size_t ch = 0; ch < audio.size(); ++ch)
            channels[ch] = audio[ch].data() + start;
        limiter.process ({ channels.data(), static_cast<int> (audio.size()), std::min (512, length - start) }, path);
    }
}

} // namespace

TEST_CASE ("Off and settled, the Limiter's gain computer does no work; turned on, it runs again")
{
    const auto path = GENERATE (zeroLatency, highQuality);
    const double sampleRate = 48000.0;
    CAPTURE (static_cast<int> (path));
    Limiter limiter;
    limiter.prepare (sampleRate, 2);
    limiter.setCeiling (-30.0, true);
    // Noise far over the Ceiling: the gain computer, running, would have Gain Reduction to work out on every sample.
    auto audio = test::noise (2, 4800);
    playLimiter (limiter, path, audio);
    CHECK (limiter.gainSamplesComputed() == 0);

    limiter.setOn (true, false);
    audio = test::noise (2, 4800);
    playLimiter (limiter, path, audio);
    CHECK (limiter.gainSamplesComputed() == 4800);

    // Off again: it works through the glide down, then stops once the share has settled at 0.
    limiter.setOn (false, false);
    audio = test::noise (2, static_cast<int> (sampleRate));
    playLimiter (limiter, path, audio);
    const auto computed = limiter.gainSamplesComputed();
    CHECK (computed > 4800);
    audio = test::noise (2, 4800);
    playLimiter (limiter, path, audio);
    CHECK (limiter.gainSamplesComputed() == computed);
}

TEST_CASE ("Settled off, the Limiter hands its callback a gain of 1 once a block")
{
    const auto path = GENERATE (zeroLatency, highQuality);
    CAPTURE (static_cast<int> (path));
    std::vector<double> gains;
    auto off = limiting (path, -30.0, 12.0);
    off.on = false;
    played (off, 48000.0, test::noise (2, 2000), { 512 }, {}, &gains);
    CHECK (gains == std::vector<double> (4, 1.0));
}

TEST_CASE ("The Limiter allocates nothing as it plays, switching on and off, between paths and Ceilings")
{
    const double sampleRate = 96000.0;
    Limiter limiter;
    limiter.prepare (sampleRate, 2);
    const auto input = test::noise (2, 256);
    auto audio = input;
    std::vector<float*> channels (2);
    double lowest = 1.0;
    test::AllocationGuard guard;
    for (int block = 0; block < 400; ++block)
    {
        if (block % 50 == 0)
        {
            limiter.setOn (block % 100 == 0, false);
            limiter.setCeiling (block % 150 == 0 ? -30.0 : -6.0, block % 200 == 0);
        }
        audio = input;
        for (std::size_t ch = 0; ch < 2; ++ch)
            channels[ch] = audio[ch].data();
        limiter.process ({ channels.data(), 2, 256 }, block % 70 < 35 ? highQuality : zeroLatency, [&lowest] (double gain) { lowest = std::min (lowest, gain); });
    }
    CHECK (guard.allocations() == 0);
    CHECK (lowest < 1.0);
}

TEST_CASE ("Zero Latency's safety clip keeps every sample at or under the Ceiling to the last bit, at any Ceiling")
{
    // A square wave 12 dB over the Ceiling: every sample is a peak the gain computer brings to the Ceiling, where the
    // gain times the sample can round a float over it; the clip is the largest float at or under the Ceiling. Over a
    // fine grid of Ceilings, so some round up.
    const double sampleRate = 48000.0;
    for (int step = 0; step <= 300; ++step)
    {
        const double ceilingDb = -0.1 * step - 0.0137 * (step % 7);
        CAPTURE (ceilingDb);
        std::vector<float> square (512);
        for (std::size_t n = 0; n < square.size(); ++n)
            square[n] = static_cast<float> ((n / 24) % 2 == 0 ? gainOf (ceilingDb + 12.0) : -gainOf (ceilingDb + 7.0));
        const auto out = played (limiting (zeroLatency, ceilingDb), sampleRate, { square });
        REQUIRE (samplePeak (out) <= gainOf (ceilingDb));
    }
}
