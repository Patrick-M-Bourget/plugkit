// The drum-bleed offline render command: renders the seeded dry fixture, the frozen-Gate render of
// it and the audio the Gate took out, for one fixture, into a directory of 32-bit float WAVs with a
// reproducibility manifest. The frozen settings are the baseline: the Gate switched on at comp1's Gate defaults,
// written out explicitly here (not inherited from struct defaults) — threshold -40 dB, range 20 dB, inverse ratio
// 0, knee 0, attack 1 ms, release 100 ms, hold 20 ms, level hold 10 ms, hysteresis 6 dB, lookahead off — with
// Detection EQ every band off, internal source, and zero latency. The fixture is recorded synthetic material: a
// snare target at 0 dB and a snare spill at -12 dB, 100 ms stems at 48 kHz, offset by 0.5 s, normalized to a common
// -3 dBFS peak with the recorded headroom gain.
//
// Verify is strict: it parses and validates the manifest, validates every WAV's structure before reading any
// sample, checks all three WAVs against all three checksums recorded in the manifest, cross-checks the manifest's
// metadata against the fixture it re-derives in-process, regenerates the fixture and the frozen Gate output in-process
// and compares every on-disk sample against them (the frozen baseline must match what the harness produces today),
// refuses incomplete alignments, rejects non-finite metrics, and fails with a non-zero exit on any of it. The deliberate-failure-control gates are enforced for the
// render's validity (alignment, startup/final, reconstruction, target loss, attack peak); the spill-reduction gate
// is reported as informational, since the frozen baseline is deliberately un-tuned.

#include "plugkit/Gate.h"
#include "plugkit/test/Bleed.h"
#include "plugkit/test/BleedManifest.h"
#include "plugkit/test/BleedScoring.h"
#include "plugkit/test/BleedWav.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace
{

// The fixture the render produces. Recorded once, here, and recorded in the manifest.
constexpr double kSampleRate = 48000.0;
constexpr int kStemSamples = 4800;   // 100 ms of stem, at 48 kHz
constexpr int kSpillOffset = 24000;  // 0.5 s, clear of the target's tail
constexpr std::uint32_t kTargetSeed = 1;
constexpr std::uint32_t kSpillSeed = 2;
constexpr double kRatioDb = -12.0;
constexpr int kActiveRegion = 1920;  // 40 ms, at 48 kHz
constexpr int kTargetOnset = 0;
constexpr int kBleedOnset = kSpillOffset;
constexpr const char* kFixtureId = "synthetic/snare/48k/seed1,2";
constexpr const char* kSeeds = "1,2";
constexpr const char* kGenerator = "drumStem+mixture";
constexpr const char* kPermission = "redistributable";
constexpr const char* kAuthorizedBy = "plugkit team";
constexpr const char* kAuthorizedAt = "2026-12-17";

// The frozen Gate settings, written out explicitly: every field the baseline relies on, assigned here, not
// inherited. The same text is recorded in the manifest as `gate-settings`.
plugkit::dynamics::GateSettings frozenGate ()
{
    plugkit::dynamics::GateSettings settings;
    settings.on = true;
    settings.automatic = false;
    settings.mode = plugkit::dynamics::GateMode::Gate;
    settings.thresholdDb = -40.0;
    settings.rangeDb = 20.0;
    settings.inverseRatio = 0.0;
    settings.kneeDb = 0.0;
    settings.attackMs = 1.0;
    settings.releaseMs = 100.0;
    settings.holdMs = 20.0;
    settings.levelHoldMs = 10.0;
    settings.hysteresisDb = 6.0;
    settings.lookaheadOn = false;
    settings.lookaheadMs = 0.0;
    settings.style = plugkit::dynamics::GateStyle::Classic;
    return settings;
}

// The frozen Detection EQ: every band explicitly off.
plugkit::dynamics::DetectionEq frozenDetectionEq ()
{
    plugkit::dynamics::DetectionEq eq;
    for (auto& band : { &eq.highPass, &eq.lowPass, &eq.freeBand })
        band->on = false;
    return eq;
}

// The settings text the manifest records, and the text the verify step cross-checks.
const char* frozenGateSettingsString ()
{
    return "Gate on, automatic off, mode Gate, style Classic, threshold -40.0 dB, range 20.0 dB, inverse ratio 0.0, knee 0.0 dB, "
           "attack 1.0 ms, release 100.0 ms, hold 20.0 ms, level hold 10.0 ms, hysteresis 6.0 dB, lookahead off "
           "(0.0 ms), Detection EQ: high-pass off, low-pass off, free band off, Detection source: internal, latency 0 samples";
}

// The fixture: a mono snare target at 0 dB and a mono snare spill at -12 dB, 100 ms stems, offset by 0.5 s,
// normalized to the common headroom target with the gain recorded in the mixture.
struct Fixture
{
    plugkit::test::bleed::Mixture mixture;
    int targetOnset = 0;
    int bleedOnset = 0;
    std::string fixtureId = kFixtureId;
    std::string seeds = kSeeds;
    std::string generator = kGenerator;
    double headroomGainDb = 0.0;
};

Fixture dryFixture ()
{
    const plugkit::test::bleed::StemSpec target { plugkit::test::bleed::StemKind::Snare, kStemSamples, kSampleRate, kTargetSeed, 0.25 };
    const plugkit::test::bleed::StemSpec spill { plugkit::test::bleed::StemKind::Snare, kStemSamples, kSampleRate, kSpillSeed, 0.25 };
    auto mixture = plugkit::test::bleed::mixture (
        plugkit::test::bleed::drumStem (target, 0.0),
        plugkit::test::bleed::drumStem (spill, kRatioDb),
        0.0, kRatioDb, kSpillOffset, kSampleRate);

    Fixture fixture;
    fixture.mixture = mixture;
    fixture.targetOnset = mixture.targetOnsetSamples;
    fixture.bleedOnset = mixture.bleedOnsetSamples;
    fixture.headroomGainDb = mixture.headroomGainDb;
    return fixture;
}

// Gates the dry: the Gate as a stage, snapped, run in pieces of plugkit::runSamples, in place. Lookahead is off,
// so the stage applies no latency and the output is the sample-for-sample gated dry.
plugkit::test::Channels gateFixture (const plugkit::test::Channels& main)
{
    plugkit::dynamics::GateStage stage;
    stage.prepare (kSampleRate, static_cast<int> (main.size()), frozenGate ().levelHoldMs);
    stage.setSettings (frozenGate (), plugkit::dynamics::DetectionSource::Internal, frozenDetectionEq (), true);
    auto gated = main;
    const int length = static_cast<int> (gated.front().size());
    for (int start = 0; start < length; start += plugkit::runSamples)
    {
        const int size = std::min (plugkit::runSamples, length - start);
        stage.startRun();
        std::vector<float*> channels;
        for (auto& channel : gated)
            channels.push_back (channel.data() + start);
        stage.process ({ channels.data(), static_cast<int> (channels.size()), size }, nullptr);
    }
    return gated;
}

// dry - wet per channel: what the Gate took out.
plugkit::test::Channels removedOf (const plugkit::test::Channels& dry, const plugkit::test::Channels& wet)
{
    plugkit::test::Channels removed;
    for (std::size_t ch = 0; ch < dry.size(); ++ch)
    {
        std::vector<float> out (dry[ch].size(), 0.0f);
        for (std::size_t i = 0; i < dry[ch].size(); ++i)
            out[i] = static_cast<float> (dry[ch][i] - wet[ch][i]);
        removed.push_back (out);
    }
    return removed;
}

// The duration of the fixture, in seconds, from its computed length.
double fixtureDurationSeconds (const Fixture& fixture)
{
    return double (fixture.mixture.durationSamples) / kSampleRate;
}

// The manifest's text: every field the strict parser accepts, in the template's order, with the fixture's real
// values. The checksums are the sha256 of the WAV bytes; the render then validates the manifest against the
// parser before claiming success.
std::string manifestText (const Fixture& fixture, const std::string& dryChecksum, const std::string& gateChecksum,
                         const std::string& removedChecksum)
{
    std::ostringstream out;
    out << "version: 1\n"
        << "source: synthetic\n"
        << "permission: " << kPermission << "\n"
        << "authorized-by: " << kAuthorizedBy << "\n"
        << "authorized-at: " << kAuthorizedAt << "\n"
        << "session-id: " << kFixtureId << "\n"
        << "mic-position: n/a\n"
        << "sample-rate: 48000\n"
        << "channel-roles: mono\n"
        << "duration-seconds: " << fixtureDurationSeconds (fixture) << "\n"
        << "split: synthetic\n"
        << "velocity-class: n/a\n"
        << "offsets: target@" << fixture.targetOnset << ",spill@" << fixture.bleedOnset << "\n"
        << "annotations: " << fixture.targetOnset << ":snare," << fixture.bleedOnset << ":snare\n"
        << "checksum: " << dryChecksum << "\n"
        << "gate-checksum: " << gateChecksum << "\n"
        << "removed-checksum: " << removedChecksum << "\n"
        << "gate-settings: " << frozenGateSettingsString () << "\n"
        << "headroom-gain-db: " << fixture.mixture.headroomGainDb << "\n"
        << "fixture-id: " << kFixtureId << "\n"
        << "seeds: " << kSeeds << "\n"
        << "generator: " << kGenerator << "\n";
    return out.str();
}

// The metrics of a render: spill reduction and target loss in dB, reconstruction error and the absolute lag.
struct Metrics
{
    double spillReduction = 0.0;
    double targetLoss = 0.0;
    double reconstructionError = 0.0;
    long long lag = 0;
    double startup = 0.0;
    double final = 0.0;
    double attackPeakChange = 0.0;
};

Metrics computeMetrics (const std::vector<float>& dryChannel, const std::vector<float>& wetChannel, const std::vector<float>& removedChannel)
{
    const int duration = static_cast<int> (dryChannel.size());
    Metrics metrics;
    metrics.spillReduction = plugkit::test::bleed::spillReductionDb (dryChannel, wetChannel, kSpillOffset, kActiveRegion);
    metrics.targetLoss = plugkit::test::bleed::targetLossDb (dryChannel, wetChannel, 0, kActiveRegion);
    metrics.reconstructionError = plugkit::test::bleed::reconstructionError (dryChannel, wetChannel, removedChannel, 0, duration);
    metrics.lag = plugkit::test::bleed::sampleLag (dryChannel, wetChannel);
    metrics.startup = plugkit::test::bleed::startupError (dryChannel, wetChannel, 64);
    metrics.final = plugkit::test::bleed::finalError (dryChannel, wetChannel, 64);
    metrics.attackPeakChange = plugkit::test::bleed::attackPeakChangeDb (dryChannel, wetChannel, kSampleRate, 0, 12.0);
    return metrics;
}

std::string hashFile (const std::filesystem::path& path)
{
    std::ifstream in (path, std::ios::binary | std::ios::in);
    if (! in)
        return std::string {};
    std::vector<char> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    if (bytes.empty())
        return std::string {};
    return "sha256:" + plugkit::test::bleed::sha256Hex (
        reinterpret_cast<const std::uint8_t*> (bytes.data()), bytes.size());
}

void printMetrics (const char* name, const Metrics& metrics)
{
    std::printf ("%s: spill reduction %.2f dB, target loss %.2f dB, reconstruction error %.3e, lag %lld, startup %.3e, final %.3e, attack peak %.2f dB\n",
                name, metrics.spillReduction, metrics.targetLoss, metrics.reconstructionError, metrics.lag, metrics.startup, metrics.final, metrics.attackPeakChange);
}

bool metricFinite (double value)
{
    return std::isfinite (value);
}

// Every metric of a render, and the harness's own gates for the render's validity. The deliberate-failure-control
// gates are the ones this function enforces; the spill-reduction gate is reported by the caller as informational.
std::vector<std::string> validityProblems (const Metrics& metrics)
{
    std::vector<std::string> problems;
    if (! metricFinite (metrics.spillReduction))
        problems.push_back ("spill reduction is not finite");
    if (! metricFinite (metrics.targetLoss))
        problems.push_back ("target loss is not finite");
    if (! metricFinite (metrics.reconstructionError))
        problems.push_back ("reconstruction error is not finite");
    if (! metricFinite (metrics.startup))
        problems.push_back ("startup error is not finite");
    if (! metricFinite (metrics.final))
        problems.push_back ("final error is not finite");
    if (! metricFinite (metrics.attackPeakChange))
        problems.push_back ("attack peak change is not finite");
    if (std::abs (metrics.lag) > plugkit::test::bleed::harnessMaxLagSamples)
        problems.push_back ("render must not shift: |lag| must be 0");
    if (metrics.startup > plugkit::test::bleed::harnessMaxStartupError)
        problems.push_back ("startup error exceeds the harness gate");
    if (metrics.final > plugkit::test::bleed::harnessMaxFinalError)
        problems.push_back ("final error exceeds the harness gate");
    if (metrics.reconstructionError > plugkit::test::bleed::harnessMaxReconstructionError)
        problems.push_back ("reconstruction error exceeds the harness gate");
    if (metrics.targetLoss > plugkit::test::bleed::harnessMaxTargetLossDb)
        problems.push_back ("target loss exceeds the harness gate");
    if (std::abs (metrics.attackPeakChange) > plugkit::test::bleed::harnessMaxAttackPeakChangeDb)
        problems.push_back ("attack peak change exceeds the harness gate");
    return problems;
}

int verify (const std::string& dir, const std::string& manifestPath)
{
    std::ifstream manifestIn (manifestPath);
    if (! manifestIn)
    {
        std::fprintf (stderr, "bleed-render: no such manifest %s\n", manifestPath.c_str());
        return 1;
    }
    std::ostringstream manifestBytes;
    manifestBytes << manifestIn.rdbuf();
    const auto manifestText = manifestBytes.str();

    plugkit::test::bleed::Manifest manifest;
    std::string error;
    if (! plugkit::test::bleed::parseManifest (manifestText, manifest, error))
    {
        std::fprintf (stderr, "bleed-render: manifest does not parse: %s\n", error.c_str());
        return 1;
    }
    const auto problems = plugkit::test::bleed::validateManifest (manifest);
    if (! problems.empty())
    {
        std::fprintf (stderr, "bleed-render: manifest is invalid:\n");
        for (const auto& problem : problems)
            std::fprintf (stderr, "  %s\n", problem.c_str());
        return 1;
    }

    // Re-derive the fixture the manifest claims, so every manifest value is checked against what the harness
    // would actually produce rather than against the writer's say-so.
    const auto fixture = dryFixture ();

    // Cross-check the manifest's recorded metadata against the fixture it claims, before any WAV is read.
    auto crossCheck = [&] (const std::string& label, const std::string& actual, const std::string& claimed)
    {
        if (claimed != actual)
        {
            std::fprintf (stderr, "bleed-render: manifest does not match the fixture: %s is '%s', expected '%s'\n", label.c_str(), claimed.c_str(), actual.c_str());
            return false;
        }
        return true;
    };
    bool consistent = true;
    constexpr double kTolerance = 1.0e-3;
    if (std::abs (std::stod (manifest.durationSeconds) - fixtureDurationSeconds (fixture)) > kTolerance)
    {
        std::fprintf (stderr, "bleed-render: manifest does not match the fixture: duration-seconds is '%s', expected '%.6f'\n", manifest.durationSeconds.c_str(), fixtureDurationSeconds (fixture));
        consistent = false;
    }
    if (std::abs (std::stod (manifest.sampleRate) - kSampleRate) > kTolerance)
    {
        std::fprintf (stderr, "bleed-render: manifest does not match the fixture: sample-rate is '%s', expected '%s'\n", manifest.sampleRate.c_str(), std::to_string (kSampleRate).c_str());
        consistent = false;
    }
    try
    {
        const auto claimedGain = std::stod (manifest.headroomGainDb);
        if (std::abs (claimedGain - fixture.mixture.headroomGainDb) > 1.0e-3)
        {
            std::fprintf (stderr, "bleed-render: manifest does not match the fixture: headroom-gain-db is '%s', expected '%.6f'\n", manifest.headroomGainDb.c_str(), fixture.mixture.headroomGainDb);
            consistent = false;
        }
    }
    catch (const std::exception&)
    {
        std::fprintf (stderr, "bleed-render: manifest does not match the fixture: headroom-gain-db is not a number\n");
        consistent = false;
    }
    consistent = crossCheck ("fixture-id", kFixtureId, manifest.fixtureId) && consistent;
    consistent = crossCheck ("seeds", kSeeds, manifest.seeds) && consistent;
    consistent = crossCheck ("generator", kGenerator, manifest.generator) && consistent;
    consistent = crossCheck ("gate-settings", frozenGateSettingsString (), manifest.gateSettings) && consistent;
    const auto expectedOffsets = "target@" + std::to_string (fixture.targetOnset) + ",spill@" + std::to_string (fixture.bleedOnset);
    consistent = crossCheck ("offsets", expectedOffsets, manifest.offsets) && consistent;
    const auto expectedAnnotations = std::to_string (fixture.targetOnset) + ":snare," + std::to_string (fixture.bleedOnset) + ":snare";
    consistent = crossCheck ("annotations", expectedAnnotations, manifest.annotations) && consistent;
    // The fixture identity the manifest claims must be the synthetic fixture this harness produces.
    consistent = crossCheck ("source", "synthetic", manifest.source) && consistent;
    consistent = crossCheck ("permission", kPermission, manifest.permission) && consistent;
    consistent = crossCheck ("authorized-by", kAuthorizedBy, manifest.authorizedBy) && consistent;
    consistent = crossCheck ("authorized-at", kAuthorizedAt, manifest.authorizedAt) && consistent;
    consistent = crossCheck ("channel-roles", "mono", manifest.channelRoles) && consistent;
    consistent = crossCheck ("session-id", kFixtureId, manifest.sessionId) && consistent;
    consistent = crossCheck ("split", "synthetic", manifest.split) && consistent;
    if (! consistent)
        return 1;

    const auto dirPath = std::filesystem::path (dir);
    const auto dryPath = dirPath / "dry.wav";
    const auto gatePath = dirPath / "gate.wav";
    const auto removedPath = dirPath / "removed.wav";

    // Every WAV is validated structurally before any sample is read or scored.
    std::string readError;
    const auto dryRead = plugkit::test::bleed::readWav (dryPath, readError);
    if (! dryRead)
    {
        std::fprintf (stderr, "bleed-render: dry.wav is invalid: %s\n", readError.c_str());
        return 1;
    }
    const auto gateRead = plugkit::test::bleed::readWav (gatePath, readError);
    if (! gateRead)
    {
        std::fprintf (stderr, "bleed-render: gate.wav is invalid: %s\n", readError.c_str());
        return 1;
    }
    const auto removedRead = plugkit::test::bleed::readWav (removedPath, readError);
    if (! removedRead)
    {
        std::fprintf (stderr, "bleed-render: removed.wav is invalid: %s\n", readError.c_str());
        return 1;
    }

    // The WAV dimensions must agree with the fixture: same layout, rate and sample count.
    if (dryRead->channels != 1 || gateRead->channels != 1 || removedRead->channels != 1)
    {
        std::fprintf (stderr, "bleed-render: the harness is mono, and the WAV layouts are not\n");
        return 1;
    }
    if (dryRead->sampleRate != kSampleRate || gateRead->sampleRate != kSampleRate || removedRead->sampleRate != kSampleRate)
    {
        std::fprintf (stderr, "bleed-render: the WAVs are not written at the fixture's sample rate (%.0f Hz)\n", kSampleRate);
        return 1;
    }
    const auto expectedSamples = fixture.mixture.durationSamples;
    if (dryRead->sampleCount != expectedSamples || gateRead->sampleCount != expectedSamples || removedRead->sampleCount != expectedSamples)
    {
        std::fprintf (stderr, "bleed-render: the WAVs do not have the fixture's sample count (%d)\n", expectedSamples);
        return 1;
    }

    // All three WAVs are checked against the checksums the manifest records, not against the writer's stdout.
    const auto dryHash = hashFile (dryPath);
    const auto gateHash = hashFile (gatePath);
    const auto removedHash = hashFile (removedPath);
    if (dryHash.empty() || gateHash.empty() || removedHash.empty())
    {
        std::fprintf (stderr, "bleed-render: cannot read dry.wav, gate.wav or removed.wav\n");
        return 1;
    }
    if (dryHash != manifest.checksum)
    {
        std::fprintf (stderr, "bleed-render: dry.wav hash mismatch:\n  manifest: %s\n  file:     %s\n", manifest.checksum.c_str(), dryHash.c_str());
        return 1;
    }
    if (gateHash != manifest.gateChecksum)
    {
        std::fprintf (stderr, "bleed-render: gate.wav hash mismatch:\n  manifest: %s\n  file:     %s\n", manifest.gateChecksum.c_str(), gateHash.c_str());
        return 1;
    }
    if (removedHash != manifest.removedChecksum)
    {
        std::fprintf (stderr, "bleed-render: removed.wav hash mismatch:\n  manifest: %s\n  file:     %s\n", manifest.removedChecksum.c_str(), removedHash.c_str());
        return 1;
    }

    // The frozen baseline must be what the harness would regenerate today: the fixture and the frozen Gate
    // output are rebuilt in-process and every sample is compared against the WAVs on disk. The checksum and
    // metadata checks above catch individual-file tampering; this check catches a renderer regression whose
    // output is internally consistent but wrong — e.g. a unity-output Gate with a correctly re-hashed manifest,
    // which passes every gate and hashes identically. The tolerance is far above cross-platform float drift (the
    // render runs on the same machine the verify reads) and orders of magnitude below any semantic difference.
    constexpr double kSampleTolerance = 1.0e-4;
    const auto expectedDry = fixture.mixture.audio;
    const auto expectedGate = gateFixture (expectedDry);
    const auto expectedRemoved = removedOf (expectedDry, expectedGate);
    bool baselineMatches = true;
    auto compareAgainstBaseline = [&] (const char* name, const plugkit::test::Channels& expected, const plugkit::test::Channels& actual) -> bool
    {
        if (expected.empty() || actual.empty() || expected.front().size() != actual.front().size())
        {
            std::fprintf (stderr, "bleed-render: %s does not match the frozen baseline: layout differs\n", name);
            return false;
        }
        double worst = 0.0;
        for (std::size_t i = 0; i < expected.front().size(); ++i)
            worst = std::max (worst, std::abs (static_cast<double> (expected.front()[i]) - static_cast<double> (actual.front()[i])));
        if (worst > kSampleTolerance)
        {
            std::fprintf (stderr, "bleed-render: %s does not match the frozen baseline: worst deviation %.6g (tolerance %.1g)\n", name, worst, kSampleTolerance);
            return false;
        }
        return true;
    };
    baselineMatches = compareAgainstBaseline ("dry.wav", expectedDry, dryRead->audio) && baselineMatches;
    baselineMatches = compareAgainstBaseline ("gate.wav", expectedGate, gateRead->audio) && baselineMatches;
    baselineMatches = compareAgainstBaseline ("removed.wav", expectedRemoved, removedRead->audio) && baselineMatches;
    if (! baselineMatches)
        return 1;

    std::printf ("verify: regenerated the fixture and the frozen Gate output in-process: the on-disk WAVs match the frozen baseline (tolerance 1.0e-4)\n");

    std::printf ("dry.wav:     %s\n", dryHash.c_str());
    std::printf ("gate.wav:    %s\n", gateHash.c_str());
    std::printf ("removed.wav: %s\n", removedHash.c_str());

    // Re-derive the metrics from the WAVs on disk, with the latency alignment as a hard check: a wet or removed
    // shorter than the fixture must not be silently shortened to pass.
    const auto aligned = plugkit::test::bleed::alignAfterFlush (dryRead->audio, gateRead->audio, removedRead->audio, 0, fixture.mixture.durationSamples);
    if (! aligned.has_value())
    {
        std::fprintf (stderr, "bleed-render: incomplete render: the wet/removed cannot be aligned to the fixture\n");
        return 1;
    }

    const auto metrics = computeMetrics (aligned->dry, aligned->wet, aligned->removed);
    printMetrics ("verify", metrics);

    // The validity gates the render must pass — lag, startup, final, reconstruction, target loss, attack peak —
    // plus finiteness of every metric. The spill-reduction gate is reported as informational only, because the
    // frozen baseline is deliberately un-tuned (see the docs).
    const auto validity = validityProblems (metrics);
    if (! validity.empty())
    {
        std::fprintf (stderr, "bleed-render: render is not valid:\n");
        for (const auto& problem : validity)
            std::fprintf (stderr, "  %s\n", problem.c_str());
        return 1;
    }

    const bool spillGate = metrics.spillReduction >= plugkit::test::bleed::harnessMinSpillReductionDb;
    std::printf ("verify: validity gates pass (lag <= %.0f, startup <= %.1e, final <= %.1e, reconstruction <= %.1e, target loss <= %.1f dB, attack peak <= %.1f dB)\n",
                plugkit::test::bleed::harnessMaxLagSamples, plugkit::test::bleed::harnessMaxStartupError,
                plugkit::test::bleed::harnessMaxFinalError, plugkit::test::bleed::harnessMaxReconstructionError,
                plugkit::test::bleed::harnessMaxTargetLossDb, plugkit::test::bleed::harnessMaxAttackPeakChangeDb);
    std::printf ("verify: spill-reduction gate (informational): %s (%.2f dB, gate >= %.1f dB) - the frozen baseline is deliberately un-tuned\n",
                spillGate ? "pass" : "fail", metrics.spillReduction, plugkit::test::bleed::harnessMinSpillReductionDb);
    return 0;
}

int render (const std::string& directory)
{
    const auto fixture = dryFixture ();
    const auto dry = fixture.mixture.audio;

    auto outDirectory = std::filesystem::path (directory);
    std::filesystem::create_directories (outDirectory);

    const auto dryPath = outDirectory / "dry.wav";
    const auto gatePath = outDirectory / "gate.wav";
    const auto removedPath = outDirectory / "removed.wav";
    const auto manifestPath = outDirectory / "manifest";

    const auto gated = gateFixture (dry);
    const auto removed = removedOf (dry, gated);

    std::string writeError;
    if (! plugkit::test::bleed::writeWav (dryPath, dry, kSampleRate, writeError) ||
        ! plugkit::test::bleed::writeWav (gatePath, gated, kSampleRate, writeError) ||
        ! plugkit::test::bleed::writeWav (removedPath, removed, kSampleRate, writeError))
    {
        std::fprintf (stderr, "bleed-render: could not write the WAVs in %s (%s)\n", directory.c_str(), writeError.c_str());
        return 1;
    }

    // Do not hash a failed or incomplete write into a manifest. Read the actual closed WAVs back and ensure
    // that their structure, dimensions and samples are what the renderer wrote before scoring them.
    const auto matchesWrittenWav = [&] (const std::filesystem::path& path, const plugkit::test::Channels& expected)
    {
        std::string readError;
        const auto actual = plugkit::test::bleed::readWav (path, readError);
        if (! actual || actual->sampleRate != kSampleRate || actual->audio != expected)
        {
            std::fprintf (stderr, "bleed-render: persisted WAV does not match the render: %s (%s)\n",
                          path.string().c_str(), readError.c_str());
            return false;
        }
        return true;
    };
    if (! matchesWrittenWav (dryPath, dry) || ! matchesWrittenWav (gatePath, gated) ||
        ! matchesWrittenWav (removedPath, removed))
        return 1;

    const auto dryHash = hashFile (dryPath);
    const auto gateHash = hashFile (gatePath);
    const auto removedHash = hashFile (removedPath);
    if (dryHash.empty() || gateHash.empty() || removedHash.empty())
    {
        std::fprintf (stderr, "bleed-render: could not hash the WAVs in %s\n", directory.c_str());
        return 1;
    }

    const auto manifest = manifestText (fixture, dryHash, gateHash, removedHash);

    {
        std::ofstream out (manifestPath);
        out << manifest;
        if (! plugkit::test::bleed::detail::closeWrittenFile (out, manifestPath, writeError))
        {
            std::fprintf (stderr, "bleed-render: could not write the manifest (%s)\n", writeError.c_str());
            return 1;
        }
    }

    // Validate the closed, persisted manifest rather than the string we intended to write. Text mode also
    // normalizes the platform's line endings (on Windows the corresponding writer uses text mode).
    std::ifstream manifestIn (manifestPath);
    std::ostringstream persisted;
    if (! manifestIn || ! (persisted << manifestIn.rdbuf()) || manifestIn.bad() ||
        persisted.str() != manifest)
    {
        std::fprintf (stderr, "bleed-render: persisted manifest does not match the render: %s\n",
                      manifestPath.string().c_str());
        return 1;
    }
    plugkit::test::bleed::Manifest parsedManifest;
    std::string error;
    if (! plugkit::test::bleed::parseManifest (persisted.str(), parsedManifest, error))
    {
        std::fprintf (stderr, "bleed-render: the manifest just written does not parse: %s\n", error.c_str());
        return 1;
    }
    const auto problems = plugkit::test::bleed::validateManifest (parsedManifest);
    if (! problems.empty())
    {
        std::fprintf (stderr, "bleed-render: the manifest just written is invalid:\n");
        for (const auto& problem : problems)
            std::fprintf (stderr, "  %s\n", problem.c_str());
        return 1;
    }

    const auto aligned = plugkit::test::bleed::alignAfterFlush (dry, gated, removed, 0, fixture.mixture.durationSamples);
    if (! aligned.has_value())
    {
        std::fprintf (stderr, "bleed-render: the render cannot be aligned to the fixture\n");
        return 1;
    }

    const auto metrics = computeMetrics (aligned->dry, aligned->wet, aligned->removed);
    std::printf ("bleed-render: %s\n", directory.c_str());
    std::printf ("  dry.wav:     %s\n", dryHash.c_str());
    std::printf ("  gate.wav:    %s\n", gateHash.c_str());
    std::printf ("  removed.wav: %s\n", removedHash.c_str());
    printMetrics ("render", metrics);

    const auto validity = validityProblems (metrics);
    if (! validity.empty())
    {
        std::fprintf (stderr, "bleed-render: the render fails its own validity gates:\n");
        for (const auto& problem : validity)
            std::fprintf (stderr, "  %s\n", problem.c_str());
        return 1;
    }
    const bool spillGate = metrics.spillReduction >= plugkit::test::bleed::harnessMinSpillReductionDb;
    std::printf ("render: validity gates pass\n");
    std::printf ("render: spill-reduction gate (informational): %s (%.2f dB, gate >= %.1f dB) - the frozen baseline is deliberately un-tuned\n",
                spillGate ? "pass" : "fail", metrics.spillReduction, plugkit::test::bleed::harnessMinSpillReductionDb);
    return 0;
}

} // namespace

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf (stderr, "usage: bleed-render render <dir> | verify <dir> <manifest>\n");
        return 2;
    }
    const auto command = std::string (argv[1]);
    if (command == "render")
    {
        if (argc != 3)
        {
            std::fprintf (stderr, "usage: bleed-render render <dir>\n");
            return 2;
        }
        return render (argv[2]);
    }
    if (command == "verify")
    {
        if (argc != 4)
        {
            std::fprintf (stderr, "usage: bleed-render verify <dir> <manifest>\n");
            return 2;
        }
        return verify (argv[2], argv[3]);
    }
    std::fprintf (stderr, "usage: bleed-render render <dir> | verify <dir> <manifest>\n");
    return 2;
}
