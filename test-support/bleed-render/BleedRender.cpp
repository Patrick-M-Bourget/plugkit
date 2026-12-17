// The drum-bleed offline render command (issue #500): renders the seeded dry fixture, the frozen-Gate render of
// it and the audio the Gate took out, for one fixture, into a directory of 32-bit float WAVs with a
// reproducibility manifest. The frozen settings are the baseline: the Gate switched on at comp1's Gate defaults
// (a hard gate, threshold -40 dB, range 20 dB, inverse ratio 0, knee 0, attack 1 ms, release 100 ms, hold 20 ms,
// level hold 10 ms, hysteresis 6 dB, lookahead off), Detection EQ all bands off, internal source, no latency. The
// fixture is recorded synthetic material: a snare target at 0 dB and a snare spill at -12 dB, 100 ms stems at
// 48 kHz, offset by 0.5 s.

#include "plugkit/Gate.h"
#include "plugkit/test/Bleed.h"
#include "plugkit/test/BleedManifest.h"
#include "plugkit/test/BleedScoring.h"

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
constexpr double kDurationSeconds = 0.600;  // 100 ms target + 100 ms spill, 0.5 s offset apart
constexpr const char* kFixtureId = "synthetic/snare/48k/seed1,2";

// 32-bit float WAV (format tag 3): the local WAV format the harness produces.
bool writeWav (const std::filesystem::path& path, const plugkit::test::Channels& audio, double sampleRate)
{
    if (audio.empty() || audio.front().empty())
        return false;
    const auto numChannels = audio.size();
    const auto numSamples = audio.front().size();
    for (const auto& channel : audio)
    {
        if (channel.size() != numSamples)
            return false;
    }

    const auto dataBytes = numSamples * numChannels * sizeof (float);
    const auto byteRate = static_cast<std::uint32_t> (sampleRate * numChannels * sizeof (float));
    const auto blockAlign = static_cast<std::uint16_t> (numChannels * sizeof (float));

    std::ofstream out (path, std::ios::binary | std::ios::trunc);
    if (! out)
        return false;

    const auto writeU32 = [&out] (std::uint32_t value)
    {
        out.write (reinterpret_cast<const char*> (&value), sizeof (value));
    };
    const auto writeU16 = [&out] (std::uint16_t value)
    {
        out.write (reinterpret_cast<const char*> (&value), sizeof (value));
    };

    out << "RIFF";
    writeU32 (static_cast<std::uint32_t> (36 + dataBytes));
    out << "WAVE";
    out << "fmt ";
    writeU32 (16);
    writeU16 (3); // IEEE float
    writeU16 (static_cast<std::uint16_t> (numChannels));
    writeU32 (static_cast<std::uint32_t> (sampleRate));
    writeU32 (byteRate);
    writeU16 (blockAlign);
    writeU16 (32);
    out << "data";
    writeU32 (static_cast<std::uint32_t> (dataBytes));

    for (std::size_t i = 0; i < numSamples; ++i)
        for (const auto& channel : audio)
            out.write (reinterpret_cast<const char*> (channel.data() + i), sizeof (float));

    return static_cast<bool> (out);
}

// A 32-bit float WAV read back: interleaved, deinterleaved into channels; nullopt on any mismatch.
std::optional<plugkit::test::Channels> readWav (const std::filesystem::path& path)
{
    std::ifstream in (path, std::ios::binary | std::ios::in);
    if (! in)
        return std::nullopt;
    std::vector<char> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    if (bytes.size() < 44)
        return std::nullopt;

    const auto readU32 = [&bytes] (std::size_t offset)
    {
        std::uint32_t value;
        std::memcpy (&value, bytes.data() + offset, sizeof (value));
        return value;
    };
    const auto readU16 = [&bytes] (std::size_t offset)
    {
        std::uint16_t value;
        std::memcpy (&value, bytes.data() + offset, sizeof (value));
        return value;
    };

    if (std::string (bytes.begin(), bytes.begin() + 4) != "RIFF") return std::nullopt;
    if (std::string (bytes.begin() + 8, bytes.begin() + 12) != "WAVE") return std::nullopt;
    if (std::string (bytes.begin() + 12, bytes.begin() + 16) != "fmt ") return std::nullopt;

    const auto tag = readU16 (20);
    const auto numChannels = readU16 (22);
    const auto bitsPerSample = readU16 (34);
    if (tag != 3 || numChannels == 0 || bitsPerSample != 32)
        return std::nullopt;
    if (std::string (bytes.begin() + 36, bytes.begin() + 40) != "data") return std::nullopt;

    const auto dataSize = readU32 (40);
    if (44 + dataSize > bytes.size() || dataSize % (numChannels * sizeof (float)) != 0)
        return std::nullopt;

    const auto numSamples = dataSize / (numChannels * sizeof (float));
    plugkit::test::Channels audio (numChannels, std::vector<float> (numSamples, 0.0f));
    for (std::size_t i = 0; i < numSamples; ++i)
        for (std::uint16_t ch = 0; ch < numChannels; ++ch)
        {
            const auto offset = 44 + (i * numChannels + ch) * sizeof (float);
            float value;
            std::memcpy (&value, bytes.data() + offset, sizeof (value));
            audio[ch][i] = value;
        }
    return audio;
}

// The frozen Gate settings for the render. The defaults are comp1's Gate defaults; the baseline is the Gate
// switched on at exactly those settings, no tuning.
plugkit::dynamics::GateSettings frozenGate ()
{
    plugkit::dynamics::GateSettings settings;
    settings.on = true;
    return settings;
}

// The fixture: a mono snare target at 0 dB and a mono snare spill at -12 dB, 100 ms stems, offset by 0.5 s.
plugkit::test::Channels dryFixture ()
{
    const plugkit::test::bleed::StemSpec target { plugkit::test::bleed::StemKind::Snare, kStemSamples, kSampleRate, kTargetSeed, 0.25 };
    const plugkit::test::bleed::StemSpec spill { plugkit::test::bleed::StemKind::Snare, kStemSamples, kSampleRate, kSpillSeed, 0.25 };
    const auto mixture = plugkit::test::bleed::mixture (
        plugkit::test::bleed::drumStem (target, 0.0),
        plugkit::test::bleed::drumStem (spill, kRatioDb),
        0.0, kRatioDb, kSpillOffset, kSampleRate);
    return mixture.audio;
}

// Gates the dry: the Gate as a stage, snapped, run in pieces of plugkit::runSamples, in place. Lookahead is off,
// so the stage applies no latency and the output is the sample-for-sample gated dry.
plugkit::test::Channels gateFixture (const plugkit::test::Channels& main)
{
    plugkit::dynamics::GateStage stage;
    stage.prepare (kSampleRate, static_cast<int> (main.size()), plugkit::dynamics::GateSettings {}.levelHoldMs);
    stage.setSettings (frozenGate (), plugkit::dynamics::DetectionSource::Internal, plugkit::dynamics::DetectionEq {}, true);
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

// The manifest's text: every field the strict parser accepts, in the template's order, with the fixture's real
// values. The checksum is the sha256 of the dry WAV bytes; the render then validates the manifest against the
// parser before claiming success.
std::string manifestText (const std::string& dryChecksum)
{
    std::ostringstream out;
    out << "version: 1\n"
        << "source: synthetic\n"
        << "permission: redistributable\n"
        << "authorized-by: plugkit team\n"
        << "authorized-at: 2026-12-17\n"
        << "session-id: synthetic/snare/48k/seed1,2\n"
        << "mic-position: n/a\n"
        << "sample-rate: 48000\n"
        << "channel-roles: mono\n"
        << "duration-seconds: 0.600\n"
        << "split: synthetic\n"
        << "velocity-class: n/a\n"
        << "offsets: target@0,spill@24000\n"
        << "annotations: 0:snare,24000:snare\n"
        << "checksum: " << dryChecksum << "\n"
        << "fixture-id: " << kFixtureId << "\n"
        << "seeds: 1,2\n"
        << "generator: drumStem+mixture\n";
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
};

Metrics computeMetrics (const plugkit::test::Channels& dry, const plugkit::test::Channels& wet, const plugkit::test::Channels& removed)
{
    const auto& dryChannel = dry.front();
    const auto& wetChannel = wet.front();
    const auto& removedChannel = removed.front();
    const int duration = static_cast<int> (dryChannel.size());
    Metrics metrics;
    metrics.spillReduction = plugkit::test::bleed::spillReductionDb (dryChannel, wetChannel, kSpillOffset, kActiveRegion);
    metrics.targetLoss = plugkit::test::bleed::targetLossDb (dryChannel, wetChannel, 0, kActiveRegion);
    metrics.reconstructionError = plugkit::test::bleed::reconstructionError (dryChannel, wetChannel, removedChannel, 0, duration);
    metrics.lag = plugkit::test::bleed::sampleLag (dryChannel, wetChannel);
    metrics.startup = plugkit::test::bleed::startupError (dryChannel, wetChannel, 64);
    metrics.final = plugkit::test::bleed::finalError (dryChannel, wetChannel, 64);
    return metrics;
}

std::string hashFile (const std::filesystem::path& path)
{
    std::ifstream in (path, std::ios::binary | std::ios::in);
    if (! in)
        return std::string {};
    std::vector<char> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    return "sha256:" + plugkit::test::bleed::sha256Hex (
        reinterpret_cast<const std::uint8_t*> (bytes.data()), bytes.size());
}

void printMetrics (const char* name, const Metrics& metrics)
{
    std::printf ("%s: spill reduction %.2f dB, target loss %.2f dB, reconstruction error %.3e, lag %lld, startup %.3e, final %.3e\n",
                name, metrics.spillReduction, metrics.targetLoss, metrics.reconstructionError, metrics.lag, metrics.startup, metrics.final);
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

    const auto dryPath = std::filesystem::path (dir) / "dry.wav";
    const auto gatePath = std::filesystem::path (dir) / "gate.wav";
    const auto removedPath = std::filesystem::path (dir) / "removed.wav";
    const auto dryHash = hashFile (dryPath);
    if (dryHash.empty())
    {
        std::fprintf (stderr, "bleed-render: cannot read %s\n", dryPath.string().c_str());
        return 1;
    }
    if (dryHash != manifest.checksum)
    {
        std::fprintf (stderr, "bleed-render: dry.wav hash mismatch:\n  manifest: %s\n  file:     %s\n", manifest.checksum.c_str(), dryHash.c_str());
        return 1;
    }

    // Re-derive the metrics from the files on disk: whatever the manifest claims, the numbers must be the ones
    // the files give, not the ones the writer once printed.
    const auto dryAudio = readWav (dryPath);
    const auto gateAudio = readWav (gatePath);
    const auto removedAudio = readWav (removedPath);
    if (! dryAudio || ! gateAudio || ! removedAudio)
    {
        std::fprintf (stderr, "bleed-render: could not read dry.wav, gate.wav or removed.wav\n");
        return 1;
    }

    std::printf ("dry.wav:     %s\n", dryHash.c_str());
    std::printf ("gate.wav:    %s\n", hashFile (gatePath).c_str());
    std::printf ("removed.wav: %s\n", hashFile (removedPath).c_str());
    const auto metrics = computeMetrics (*dryAudio, *gateAudio, *removedAudio);
    printMetrics ("verify", metrics);

    return 0;
}

int render (const std::string& directory)
{
    const auto dry = dryFixture ();

    auto outDirectory = std::filesystem::path (directory);
    std::filesystem::create_directories (outDirectory);

    const auto dryPath = outDirectory / "dry.wav";
    const auto gatePath = outDirectory / "gate.wav";
    const auto removedPath = outDirectory / "removed.wav";
    const auto manifestPath = outDirectory / "manifest";

    const auto gated = gateFixture (dry);
    const auto removed = removedOf (dry, gated);

    if (! writeWav (dryPath, dry, kSampleRate) || ! writeWav (gatePath, gated, kSampleRate) || ! writeWav (removedPath, removed, kSampleRate))
    {
        std::fprintf (stderr, "bleed-render: could not write the WAVs in %s\n", directory.c_str());
        return 1;
    }

    const auto dryHash = hashFile (dryPath);
    const auto manifest = manifestText (dryHash);

    {
        std::ofstream out (manifestPath);
        out << manifest;
        if (! out)
        {
            std::fprintf (stderr, "bleed-render: could not write %s\n", manifestPath.string().c_str());
            return 1;
        }
    }

    // Validate the manifest the render just wrote, before claiming success: a manifest that does not pass the
    // parser is a manifest the harness would never trust.
    plugkit::test::bleed::Manifest parsedManifest;
    std::string error;
    if (! plugkit::test::bleed::parseManifest (manifest, parsedManifest, error))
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

    const auto metrics = computeMetrics (dry, gated, removed);
    std::printf ("bleed-render: %s\n", directory.c_str());
    std::printf ("  dry.wav:     %s\n", dryHash.c_str());
    std::printf ("  gate.wav:    %s\n", hashFile (gatePath).c_str());
    std::printf ("  removed.wav: %s\n", hashFile (removedPath).c_str());
    printMetrics ("render", metrics);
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
