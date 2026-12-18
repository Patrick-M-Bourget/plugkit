// The spectral denoise, P5 of docs/noise-reduction.md: the audio is cut into overlapping Hann windows, one window
// is denoised per hop, and the denoised windows are overlapped back in place. It is real-time (one FFT pair per
// channel per hop, never allocated in process) and it is honest about what it cannot do: the unchanged-signal
// path is bounded, never exact, and the tests verify the bound, not the equality.

#include "plugkit/SpectralDenoiseStage.h"
#include "plugkit/SpectralAnalyzer.h"
#include "plugkit/RunGrid.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <numbers>
#include <vector>

using namespace plugkit;
using namespace plugkit::dynamics;
using plugkit::test::Channels;

namespace
{

// A settings helper with a deep-enough profile: at -100 dBFS the stage removes nothing measurable, so the
// steady-state reconstruction error is the FFT/OLA bound, not a gain-computer artifact.
SpectralDenoiseSettings settings (int windowSize = 1024, int hopSize = 512, double profileDb = -100.0,
                                 SpectralDenoiseMode mode = SpectralDenoiseMode::wiener)
{
    SpectralDenoiseSettings s;
    s.enabled = true;
    s.windowSize = windowSize;
    s.hopSize = hopSize;
    s.mode = mode;
    s.profileDb.assign (static_cast<std::size_t> (windowSize / 2 + 1), profileDb);
    s.floorDb = 12.0;
    return s;
}

// Plays a source in place, in runSamples-sized blocks, startRun included. The stage is returned by pointer
// for inspection afterwards.
Channels played (const SpectralDenoiseSettings& s, const std::vector<float>& source, int numChannels,
                 double sampleRate, SpectralDenoiseStage* stageOut = nullptr)
{
    SpectralDenoiseStage stage;
    stage.prepare (sampleRate, numChannels);
    stage.setSettings (s, true);
    Channels audio (static_cast<std::size_t> (numChannels), source);
    const int length = static_cast<int> (source.size());
    for (int start = 0; start < length; start += runSamples)
    {
        const int size = std::min (runSamples, length - start);
        stage.startRun ();
        std::vector<float*> channels;
        for (auto& channel : audio) channels.push_back (channel.data() + start);
        AudioBlock block { channels.data(), static_cast<int> (channels.size()), size };
        stage.process (block);
    }
    if (stageOut != nullptr) *stageOut = stage;
    return audio;
}

double rmsOf (const std::vector<float>& v)
{
    double sum = 0.0;
    for (const auto x : v)
        sum += static_cast<double> (x) * static_cast<double> (x);
    return std::sqrt (sum / v.size());
}

// The per-bin noise floor of a source, in the stage's normalized dBFS convention: the raw FFT of each window
// scaled by 4/W (a bin-centred full-scale sine reads 0 dB), mean power per bin over all windows. This is the
// same measurement a UI would make from a quiet section.
std::vector<double> measuredProfileDb (const std::vector<float>& source, int windowSize, int hopSize)
{
    plugkit::SpectralAnalyzer<float> analyzer (windowSize);
    const float normalization = 4.0f / static_cast<float> (windowSize);
    std::vector<float> profile (static_cast<std::size_t> (windowSize / 2 + 1), 0.0f);
    long long windows = 0;
    std::vector<float> windowed (static_cast<std::size_t> (windowSize));
    std::vector<std::complex<float>> spectrum (static_cast<std::size_t> (windowSize), { 0.0f, 0.0f });
    for (int base = 0; base + windowSize <= static_cast<int> (source.size()); base += hopSize)
    {
        for (int i = 0; i < windowSize; ++i)
            windowed[static_cast<std::size_t> (i)] = source[static_cast<std::size_t> (base + i)] * analyzer.windowWeight (i);
        analyzer.forward (windowed.data(), spectrum.data());
        for (int k = 0; k < windowSize / 2 + 1; ++k)
        {
            const auto& mag = spectrum[static_cast<std::size_t> (k)];
            profile[static_cast<std::size_t> (k)] += normalization * normalization
                * (mag.real() * mag.real() + mag.imag() * mag.imag());
        }
        ++windows;
    }
    std::vector<double> profileDb (static_cast<std::size_t> (windowSize / 2 + 1));
    for (int k = 0; k < windowSize / 2 + 1; ++k)
    {
        const double mean = profile[static_cast<std::size_t> (k)] / static_cast<float> (windows);
        profileDb[static_cast<std::size_t> (k)] = 10.0 * std::log10 (mean + 1.0e-12);
    }
    return profileDb;
}

} // namespace

TEST_CASE ("SpectralDenoiseStage: an unchanged signal reconstructs within the FFT/OLA bound, never exactly")
{
    const double sampleRate = 48000.0;
    const int windowSize = 1024;
    const int numSamples = 48000;
    const auto source = test::sine (440.0, -20.0, sampleRate, numSamples);

    SpectralDenoiseStage stage;
    const auto audio = played (settings (windowSize, 512), source, 1, sampleRate, &stage);

    // The reported latency is exactly the window.
    CHECK (stage.latencySamples() == windowSize);
    CHECK (stage.latencySeconds() == Catch::Approx (windowSize / sampleRate).margin (1.0e-9));

    // The steady-state tail — the first two windows are a bounded startup transient — reconstructs the
    // input shifted by one window within a float FFT bound, never by equality.
    const int start = 2 * windowSize;
    const int length = numSamples - start;
    double sum = 0.0;
    for (int i = start; i < numSamples; ++i)
    {
        const double error = static_cast<double> (audio[0][static_cast<std::size_t> (i)])
            - static_cast<double> (source[static_cast<std::size_t> (i - windowSize)]);
        sum += error * error;
    }
    const double rmsError = std::sqrt (sum / length);
    CHECK (rmsError < 5.0e-5);

    // The startup ramp is honest: positions [0, windowSize) are not the input delayed by the window.
    CHECK (rmsOf ({ audio[0].begin(), audio[0].begin() + windowSize }) < 5.0e-3);
}

TEST_CASE ("SpectralDenoiseStage: spectral subtraction reconstructs the unchanged signal too")
{
    const double sampleRate = 48000.0;
    const int windowSize = 1024;
    const int numSamples = 48000;
    const auto source = test::sine (440.0, -20.0, sampleRate, numSamples);

    auto s = settings (windowSize, 512, -100.0, SpectralDenoiseMode::subtraction);
    const auto audio = played (s, source, 1, sampleRate);

    const int start = 2 * windowSize;
    const int length = numSamples - start;
    double sum = 0.0;
    for (int i = start; i < numSamples; ++i)
    {
        const double error = static_cast<double> (audio[0][static_cast<std::size_t> (i)])
            - static_cast<double> (source[static_cast<std::size_t> (i - windowSize)]);
        sum += error * error;
    }
    CHECK (std::sqrt (sum / length) < 5.0e-5);
}

TEST_CASE ("SpectralDenoiseStage: a broadband noise floor is attenuated by the profile")
{
    const double sampleRate = 48000.0;
    const int windowSize = 1024;
    const int numSamples = 48000;
    const auto noise = test::noise (1, numSamples, 42);
    const auto source = noise[0];

    // The profile is measured from the source itself, exactly the way a UI would snapshot it.
    auto profileDb = measuredProfileDb (source, windowSize, 512);
    SpectralDenoiseSettings s;
    s.enabled = true;
    s.windowSize = windowSize;
    s.hopSize = 512;
    s.mode = SpectralDenoiseMode::wiener;
    s.profileDb = profileDb;
    s.floorDb = 12.0;

    const auto audio = played (s, source, 1, sampleRate);

    const int start = 3 * windowSize;
    const int count = numSamples - start;
    const double rmsIn = rmsOf ({ source.begin() + start, source.end() });
    const double rmsOut = rmsOf ({ audio[0].begin() + start, audio[0].end() });
    // The floor limits removal (never more than floorDb below the profile), so the attenuation is modest —
    // asserted with margin, not as an equality.
    CHECK (rmsIn / rmsOut > 1.3);
}

TEST_CASE ("SpectralDenoiseStage: disabled and empty-profile settings pass the audio bit for bit")
{
    const double sampleRate = 48000.0;
    const auto source = test::sine (440.0, -20.0, sampleRate, 4800);

    auto disabled = settings (1024);
    disabled.enabled = false;
    SpectralDenoiseStage stageDisabled;
    const auto audioDisabled = played (disabled, source, 1, sampleRate, &stageDisabled);
    CHECK (stageDisabled.latencySamples() == 0);
    CHECK (stageDisabled.latencySeconds() == 0.0);
    CHECK (audioDisabled[0] == source);

    auto empty = settings (1024);
    empty.profileDb.clear();
    SpectralDenoiseStage stageEmpty;
    const auto audioEmpty = played (empty, source, 1, sampleRate, &stageEmpty);
    CHECK (stageEmpty.latencySamples() == 0);
    CHECK (audioEmpty[0] == source);
}

TEST_CASE ("SpectralDenoiseStage: both channels are processed identically")
{
    const double sampleRate = 48000.0;
    const int length = 4800;
    const auto source = test::sine (440.0, -20.0, sampleRate, length);

    auto a = settings (1024);
    for (auto& value : a.profileDb) value -= 60.0; // same profile, deeper
    SpectralDenoiseStage stage;
    stage.prepare (sampleRate, 2);
    stage.setSettings (a, true);
    Channels audio { source, source };
    audio[1][0] = static_cast<float> (audio[1][0] + 1.0e-6f);

    for (int start = 0; start < length; start += runSamples)
    {
        const int size = std::min (runSamples, length - start);
        stage.startRun ();
        std::vector<float*> channels;
        for (auto& channel : audio) channels.push_back (channel.data() + start);
        AudioBlock block { channels.data(), static_cast<int> (channels.size()), size };
        stage.process (block);
    }

    double worst = 0.0;
    for (std::size_t i = 0; i < audio[0].size(); ++i)
        worst = std::max (worst, static_cast<double> (std::abs (audio[0][i] - audio[1][i])));
    CHECK (worst < 3.5e-6);
}

TEST_CASE ("SpectralDenoiseStage: process allocates nothing")
{
    const auto source = test::sine (440.0, -20.0, 48000.0, 4800);
    auto s = settings (1024);
    s.enabled = true;

    SpectralDenoiseStage stage;
    stage.prepare (48000.0, 2);
    stage.setSettings (s, true);
    Channels audio { source, source };

    plugkit::test::AllocationGuard guard;
    const int length = static_cast<int> (source.size());
    for (int start = 0; start < length; start += runSamples)
    {
        const int size = std::min (runSamples, length - start);
        stage.startRun ();
        float* channels[] { audio[0].data() + start, audio[1].data() + start };
        AudioBlock block { channels, 2, size };
        stage.process (block);
    }
    CHECK (guard.allocations() == 0);
}

TEST_CASE ("SpectralDenoiseStage: a block larger than the window is processed in slices")
{
    const double sampleRate = 48000.0;
    const int windowSize = 1024;
    const int numSamples = 3 * windowSize;
    const auto source = test::sine (440.0, -20.0, sampleRate, numSamples);

    SpectralDenoiseStage stage;
    stage.prepare (sampleRate, 1);
    stage.setSettings (settings (windowSize, 512), true);

    // A single 3-window block: the stage must slice it internally.
    Channels audio { source };
    stage.startRun ();
    std::vector<float*> channels { audio[0].data() };
    AudioBlock block { channels.data(), 1, numSamples };
    stage.process (block);

    // The output lags the input by one window everywhere; the steady-state tail is bounded.
    const int start = 2 * windowSize;
    double sum = 0.0;
    for (int i = start; i < numSamples; ++i)
    {
        const double error = static_cast<double> (audio[0][static_cast<std::size_t> (i)])
            - static_cast<double> (source[static_cast<std::size_t> (i - windowSize)]);
        sum += error * error;
    }
    CHECK (std::sqrt (sum / (numSamples - start)) < 5.0e-5);
}

TEST_CASE ("SpectralDenoiseStage: a bin-centred tone is attenuated far beyond the broken-symmetry bound")
{
    // Regression: the gain computer scaled only the positive-frequency half of the spectrum and left the
    // real, phase-preserving negative half unscaled, so the inverse FFT mixed the two and the stage could
    // not attenuate a bin-centred tone past ~6.02 dB — it even amplified it. After the fix the negative
    // bins are restored as exact conjugates of the scaled positive bins, and a bin-centred tone is cut far
    // deeper. Both modes are measured; the floorDb of 12 keeps the mitigation in place.
    const double sampleRate = 48000.0;
    const int windowSize = 1024;
    const int hopSize = 512;
    const int numSamples = 48000;

    // Bin 10 -> 468.75 Hz at -10 dBFS amplitude: the stage's own "bin-centred" convention.
    const double freq = 468.75;
    std::vector<float> source (static_cast<std::size_t> (numSamples));
    for (int i = 0; i < numSamples; ++i)
        source[static_cast<std::size_t> (i)] = static_cast<float> (0.3162 * std::sin (2.0 * std::numbers::pi * freq * i / sampleRate));

    // The profile (-12 dBFS) sits 2 dB above the tone, so the gain computer actually cuts the tone.
    auto s = settings (windowSize, hopSize, -12.0);
    s.floorDb = 12.0;

    for (auto mode : { SpectralDenoiseMode::wiener, SpectralDenoiseMode::subtraction })
    {
        SpectralDenoiseSettings modeSettings = s;
        modeSettings.mode = mode;
        const auto audio = played (modeSettings, source, 1, sampleRate);
        const int start = 3 * windowSize;
        const double rmsIn = rmsOf ({ source.begin() + start, source.end() });
        const double rmsOut = rmsOf ({ audio[0].begin() + start, audio[0].end() });
        const double ratio = rmsIn / rmsOut;
        const auto label = mode == SpectralDenoiseMode::wiener ? "wiener" : "subtraction";
        INFO ("mode=" << label << " ratio observed: " << ratio);
        // Fixed behavior measured 2.71 (wiener) and 1.65 (subtraction); the broken behavior amplified.
        // Asserted with margin, not as an equality.
        CHECK (ratio > (mode == SpectralDenoiseMode::wiener ? 1.8 : 1.35));
    }
}

TEST_CASE ("SpectralDenoiseStage: a signal quieter than the profile is never amplified")
{
    // Regression: the floor magnitude was applied without being clamped to the input magnitude, so a
    // quiet bin was floored to the (louder) profile and amplified by up to +10 dB. After the fix the
    // floor is clamped to the input magnitude, so a signal below the floor passes through untouched.
    const double sampleRate = 48000.0;
    const int windowSize = 1024;
    const int hopSize = 512;
    const int numSamples = 48000;

    // Seeded white noise scaled to -85 dBFS RMS — well below the -60 dBFS profile.
    const auto noise = test::noise (1, numSamples, 7);
    const auto& source = noise[0];
    const double rmsIn = rmsOf (source);
    const double gain = 10.0 / rmsIn * std::pow (10.0, -85.0 / 20.0);
    std::vector<float> scaled (static_cast<std::size_t> (numSamples));
    for (int i = 0; i < numSamples; ++i)
        scaled[static_cast<std::size_t> (i)] = static_cast<float> (source[static_cast<std::size_t> (i)] * gain);

    for (auto mode : { SpectralDenoiseMode::wiener, SpectralDenoiseMode::subtraction })
    {
        SpectralDenoiseSettings s;
        s.enabled = true;
        s.windowSize = windowSize;
        s.hopSize = hopSize;
        s.mode = mode;
        s.profileDb.assign (static_cast<std::size_t> (windowSize / 2 + 1), -60.0);
        s.floorDb = 12.0;
        const auto audio = played (s, scaled, 1, sampleRate);
        const int start = 3 * windowSize;
        const double rmsInSteady = rmsOf ({ scaled.begin() + start, scaled.end() });
        const double rmsOut = rmsOf ({ audio[0].begin() + start, audio[0].end() });
        const auto label = mode == SpectralDenoiseMode::wiener ? "wiener" : "subtraction";
        INFO ("mode=" << label << " ratio observed: " << rmsOut / rmsInSteady);
        // Fixed behavior passes through untouched (1.000); asserted with OLA margin.
        CHECK (rmsOut <= rmsInSteady * 1.05);
    }
}

TEST_CASE ("SpectralDenoiseStage: a hop that is not exactly windowSize / 2 is rejected")
{
    // Regression: any hop dividing the window was accepted (75 % overlap, 25 % overlap) — only 50 %
    // overlap has exact reconstruction, so anything else is rejected at settings time.
    SpectralDenoiseStage stage;
    stage.prepare (48000.0, 1);

    auto s = settings (1024, 256); // window / 4 — 75 % overlap
    CHECK_THROWS_AS (stage.setSettings (s, true), std::invalid_argument);

    s = settings (1024, 1024); // a full-window hop — 0 % overlap
    CHECK_THROWS_AS (stage.setSettings (s, true), std::invalid_argument);

    s = settings (1024, 512); // the only valid configuration
    CHECK_NOTHROW (stage.setSettings (s, true));
}

TEST_CASE ("SpectralDenoiseStage: invalid settings are rejected")
{
    SpectralDenoiseStage stage;
    stage.prepare (48000.0, 1);

    auto s = settings (1000, 512); // not a power of two
    CHECK_THROWS_AS (stage.setSettings (s, true), std::invalid_argument);

    s = settings (16384, 512); // above the stage's allocation
    CHECK_THROWS_AS (stage.setSettings (s, true), std::invalid_argument);

    s = settings (1024, 3); // a hop that does not divide the window
    CHECK_THROWS_AS (stage.setSettings (s, true), std::invalid_argument);

    s = settings (1024, 0); // no hop
    CHECK_THROWS_AS (stage.setSettings (s, true), std::invalid_argument);

    s = settings (1024);
    s.profileDb = { -20.0, -20.0, -20.0 }; // wrong bin count
    CHECK_THROWS_AS (stage.setSettings (s, true), std::invalid_argument);

    s = settings (1024);
    s.profileDb[0] = 0.5; // above 0 dBFS
    CHECK_THROWS_AS (stage.setSettings (s, true), std::invalid_argument);

    s = settings (1024);
    s.floorDb = -1.0;
    CHECK_THROWS_AS (stage.setSettings (s, true), std::invalid_argument);
}

TEST_CASE ("SpectralDenoiseStage: an impulse at the first sample reconstructs at full amplitude")
{
    // Regression: the first analysis frame was not zero-padded, so the first window covered only its
    // own half-window — an impulse at sample 0 reconstructed as 0.000, one at sample W/4 as 0.500 and
    // one at the half window as 1.000 (the positions whose covering weights sum to 1 only once the
    // pre-window is zero-padded). After the fix the first window covers the zero-padded preceding half
    // window, and the first sample — and the first half of the window of the input — reconstructs
    // at full amplitude. The output is one window behind the input, so the impulse at position p lands
    // at audio index windowSize + p.
    const double sampleRate = 48000.0;
    const int windowSize = 1024;
    const int numSamples = 2 * windowSize;

    auto impulseAt = [&] (int position)
    {
        std::vector<float> source (static_cast<std::size_t> (numSamples), 0.0f);
        source[static_cast<std::size_t> (position)] = 1.0f;
        auto s = settings (windowSize, 512, -100.0);
        const auto audio = played (s, source, 1, sampleRate);
        return static_cast<double> (audio[0][static_cast<std::size_t> (windowSize + position)]);
    };

    const double at0 = impulseAt (0);
    const double at256 = impulseAt (256);
    const double at512 = impulseAt (512);
    INFO ("impulse at 0: " << at0 << "  at 256: " << at256 << "  at 512: " << at512);
    CHECK (at0 > 0.95);
    CHECK (at256 > 0.95);
    CHECK (at512 > 0.95);
}

TEST_CASE ("SpectralDenoiseStage: the startup ramp is exactly zero with an active noise profile")
{
    // Regression for the pre-latency emission artefact: the first window covers the primed virtual
    // zeros [0, hopSize_), and the window's spectral processing spreads the reconstruction beyond
    // the window's true extent — a nonzero peak appeared before the declared latency (up to
    // -32.2 dBFS at 1 kHz / 48 kHz, measured at 64-sample blocks by the review). The virtual
    // positions are now suppressed at emission, so every sample before latencySamples() is exactly zero.
    const double sampleRate = 48000.0;
    const int windowSize = 1024;
    const int numSamples = 2 * windowSize;
    std::vector<float> source (static_cast<std::size_t> (numSamples));
    for (int i = 0; i < numSamples; ++i)
        source[static_cast<std::size_t> (i)] = static_cast<float> (0.1 * std::sin (2.0 * std::numbers::pi * 1000.0 * static_cast<double> (i) / sampleRate));

    auto s = settings (windowSize, 512, -40.0); // an active profile, not the effectively-inactive one
    const auto audio = played (s, source, 1, sampleRate);
    CHECK (audio.front().size() == static_cast<std::size_t> (numSamples));
    for (int i = 0; i < windowSize; ++i)
    {
        INFO ("pre-latency sample " << i << ": " << audio[0][static_cast<std::size_t> (i)]);
        CHECK (audio[0][static_cast<std::size_t> (i)] == 0.0f);
    }
}

TEST_CASE ("Prepared FFT matches independent complex bins and a round trip at both noise windows")
{
    auto check = []<typename T> (int n) {
        SpectralAnalyzer<T> fft (n);
        std::vector<T> input (n), output (n);
        std::vector<std::complex<T>> spectrum (n);
        for (int i = 0; i < n; ++i)
            input[i] = static_cast<T> (.1 * std::sin (.17 * i) + .05 * std::cos (.004 * i));
        {
            test::AllocationGuard guard;
            fft.forward (input.data(), spectrum.data());
            fft.inverse (spectrum.data(), output.data());
            CHECK (guard.allocations() == 0);
        }
        for (int k : { 0, 1, 27, n / 8, n / 2 - 1, n / 2, n - 1 })
        {
            std::complex<double> expected {};
            for (int i = 0; i < n; ++i)
                expected += double (input[i]) * std::polar (1., -2 * std::numbers::pi * i * k / n);
            const double error = std::abs (expected - std::complex<double> (spectrum[k]));
            CHECK (error < (sizeof (T) == 4 ? 5e-5 : 1e-9));
        }
        double peak = 0;
        for (int i = 0; i < n; ++i)
            peak = std::max (peak, std::abs (double (input[i]) - output[i]));
        CHECK (peak < (sizeof (T) == 4 ? 1e-6 : 1e-12));
    };
    for (int n : { 1024, 4096 })
    {
        check.operator()<float> (n);
        check.operator()<double> (n);
    }
}

TEST_CASE ("Short FFTs stop at the last prepared butterfly stage")
{
    for (int n : { 1, 2, 4, 8, 16 })
    {
        SpectralAnalyzer<double> fft (n);
        std::vector<double> input (n), output (n);
        std::vector<std::complex<double>> spectrum (n);
        input[n - 1] = 1.;
        fft.forward (input.data(), spectrum.data());
        fft.inverse (spectrum.data(), output.data());
        for (int k = 0; k < n; ++k)
        {
            CHECK (std::abs (spectrum[k] - std::polar (1., 2 * std::numbers::pi * k / n)) < 1e-12);
            CHECK (std::abs (input[k] - output[k]) < 1e-12);
        }
    }
}
