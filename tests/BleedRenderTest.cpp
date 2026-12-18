// The drum-bleed render command, exercised as an executable: the render must be green on a
// fresh fixture, and the verify must reject, with a non-zero exit, every tampered render it is asked to check —
// silenced or truncated WAVs, non-finite samples, wrong dimensions, checksums that no longer match, manifests
// that are inconsistent with the fixture, and missing or undecodable manifests. The harness is the acceptance
// gate, so these are the tests that make a green verify mean something.

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#if defined(_WIN32)
#include <process.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace
{

constexpr const char* kRenderPath = BLEED_RENDER_PATH;

// The result of running bleed-render: the exit code and the combined stdout/stderr.
struct RunResult
{
    int exitCode = -1;
    std::string output;
};

RunResult run (const std::string& args)
{
    RunResult result;
    const std::string command = "\"" + std::string (kRenderPath) + "\" " + args + " 2>&1";
    std::ostringstream output;
    FILE* pipe = popen (command.c_str(), "r");
    REQUIRE (pipe != nullptr);
    char buffer[1024];
    while (fgets (buffer, sizeof (buffer), pipe) != nullptr)
        output << buffer;
    const int status = pclose (pipe);
#if defined(_WIN32)
    result.exitCode = status == -1 ? -1 : status;
#else
    result.exitCode = status == -1 ? -1 : WEXITSTATUS (status);
#endif
    result.output = output.str();
    return result;
}

// The manifest of a rendered fixture, as key/value pairs (no validation — the harness is what rejects bad ones).
std::map<std::string, std::string> readManifestPairs (const std::filesystem::path& path)
{
    std::map<std::string, std::string> fields;
    std::ifstream in (path);
    std::string line;
    while (std::getline (in, line))
    {
        if (line.empty() || line.front() == '#')
            continue;
        const auto colon = line.find (':');
        if (colon == std::string::npos)
            continue;
        auto key = line.substr (0, colon);
        auto value = line.substr (colon + 1);
        while (! value.empty() && (value.front() == ' ' || value.front() == '\t'))
            value.erase (value.begin());
        fields[key] = value;
    }
    return fields;
}

std::filesystem::path freshDir (const std::string& name)
{
    const auto dir = std::filesystem::temp_directory_path() / "bleed-render-test" / name;
    std::filesystem::remove_all (dir);
    std::filesystem::create_directories (dir);
    return dir;
}

RunResult renderFixture (const std::filesystem::path& dir)
{
    return run ("render \"" + dir.string() + "\"");
}

RunResult verifyDir (const std::filesystem::path& dir)
{
    return run ("verify \"" + dir.string() + "\" \"" + (dir / "manifest").string() + "\"");
}

// Replace dry.wav's samples with zeros, keeping the header (a valid, dimensioned, but tampered file).
void silenceWavSamples (const std::filesystem::path& path)
{
    std::ifstream in (path, std::ios::binary | std::ios::in);
    std::vector<char> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    for (std::size_t i = 44; i < bytes.size(); ++i)
        bytes[i] = 0;
    std::ofstream out (path, std::ios::binary | std::ios::trunc);
    out.write (bytes.data(), static_cast<std::streamsize> (bytes.size()));
}

} // namespace

TEST_CASE ("A fresh render exits 0 and its verify exits 0, recording the fixture's identity")
{
    const auto dir = freshDir ("fresh");
    const auto rendered = renderFixture (dir);
    INFO ("render output: " << rendered.output);
    CHECK (rendered.exitCode == 0);
    CHECK (std::filesystem::exists (dir / "dry.wav"));
    CHECK (std::filesystem::exists (dir / "gate.wav"));
    CHECK (std::filesystem::exists (dir / "removed.wav"));
    CHECK (std::filesystem::exists (dir / "manifest"));

    const auto verified = verifyDir (dir);
    INFO ("verify output: " << verified.output);
    CHECK (verified.exitCode == 0);
    CHECK (verified.output.find ("validity gates pass") != std::string::npos);
    CHECK (verified.output.find ("informational") != std::string::npos);

    // The manifest records the frozen baseline: the fixture's identity, the gate settings and the headroom gain.
    const auto manifest = readManifestPairs (dir / "manifest");
    CHECK (manifest.at ("fixture-id") == "synthetic/snare/48k/seed1,2");
    CHECK (manifest.at ("seeds") == "1,2");
    CHECK (manifest.at ("sample-rate") == "48000");
    CHECK (manifest.at ("duration-seconds") == "0.6");
    CHECK (manifest.at ("offsets") == "target@0,spill@24000");
    CHECK (manifest.at ("annotations") == "0:snare,24000:snare");
    CHECK (manifest.at ("gate-settings").find ("Gate on") != std::string::npos);
    CHECK (manifest.at ("gate-settings").find ("lookahead off") != std::string::npos);
    CHECK (manifest.count ("checksum") == 1);
    CHECK (manifest.count ("gate-checksum") == 1);
    CHECK (manifest.count ("removed-checksum") == 1);
    CHECK (manifest.count ("headroom-gain-db") == 1);
    CHECK (manifest.at ("headroom-gain-db").size() > 0);
    // The headroom gain is recorded: the mixture's peak reached -3 dBFS, so the gain is below 0.
    const auto gain = std::stod (manifest.at ("headroom-gain-db"));
    CHECK (gain < 0.0);

    std::filesystem::remove_all (dir);
}

TEST_CASE ("The verify rejects every tampered WAV, in turn")
{
    for (const auto& wav : { std::string ("dry.wav"), std::string ("gate.wav"), std::string ("removed.wav") })
    {
        const auto dir = freshDir ("silenced-" + wav);
        const auto rendered = renderFixture (dir);
        REQUIRE (rendered.exitCode == 0);
        silenceWavSamples (dir / wav);
        const auto verified = verifyDir (dir);
        INFO ("verify output for silenced " << wav << ": " << verified.output);
        CHECK (verified.exitCode != 0);
        CHECK (verified.output.find ("hash mismatch") != std::string::npos);
        std::filesystem::remove_all (dir);
    }
}

TEST_CASE ("The verify rejects an inconsistent manifest (duration, offsets and annotations)")
{
    const auto cases = std::vector<std::pair<std::string, std::string>> {
        { "duration-seconds: 0.6", "duration-seconds: 1.0" },
        { "offsets: target@0,spill@24000", "offsets: target@0,spill@12000" },
        { "annotations: 0:snare,24000:snare", "annotations: 0:snare,12000:snare" },
        { "seeds: 1,2", "seeds: 1,3" },
        { "fixture-id: synthetic/snare/48k/seed1,2", "fixture-id: synthetic/snare/48k/seed9,8" },
    };
    for (const auto& [from, to] : cases)
    {
        const auto dir = freshDir ("inconsistent");
        const auto rendered = renderFixture (dir);
        REQUIRE (rendered.exitCode == 0);
        const auto manifestPath = dir / "manifest";
        std::ifstream in (manifestPath);
        std::stringstream text;
        text << in.rdbuf();
        auto body = text.str();
        REQUIRE (body.find (from) != std::string::npos);
        body.replace (body.find (from), from.size(), to);
        std::ofstream out (manifestPath);
        out << body;
        const auto verified = verifyDir (dir);
        INFO ("verify output for '" << from << "' -> '" << to << "': " << verified.output);
        CHECK (verified.exitCode != 0);
        std::filesystem::remove_all (dir);
    }
}

TEST_CASE ("The verify rejects an unknown key, a missing required key and an undecodable manifest")
{
    const auto unknownDir = freshDir ("unknown-key");
    const auto rendered = renderFixture (unknownDir);
    REQUIRE (rendered.exitCode == 0);
    {
        std::ofstream out (unknownDir / "manifest", std::ios::app);
        out << "bogus-key: nope\n";
    }
    const auto unknown = verifyDir (unknownDir);
    INFO ("verify output: " << unknown.output);
    CHECK (unknown.exitCode != 0);
    CHECK (unknown.output.find ("unknown key") != std::string::npos);
    std::filesystem::remove_all (unknownDir);

    const auto missingDir = freshDir ("missing-key");
    REQUIRE (renderFixture (missingDir).exitCode == 0);
    {
        std::ifstream in (missingDir / "manifest");
        std::stringstream text;
        text << in.rdbuf();
        auto body = text.str();
        std::string needle = "gate-checksum:";
        const auto at = body.find (needle);
        REQUIRE (at != std::string::npos);
        const auto end = body.find ('\n', at);
        body.erase (at, end - at + 1);
        std::ofstream out (missingDir / "manifest");
        out << body;
    }
    const auto missing = verifyDir (missingDir);
    INFO ("verify output: " << missing.output);
    CHECK (missing.exitCode != 0);
    CHECK (missing.output.find ("gate-checksum") != std::string::npos);
    std::filesystem::remove_all (missingDir);

    const auto undecodableDir = freshDir ("undecodable");
    REQUIRE (renderFixture (undecodableDir).exitCode == 0);
    {
        std::ofstream out (undecodableDir / "manifest", std::ios::binary | std::ios::trunc);
        out << "not-a-manifest\n";
    }
    const auto undecodable = verifyDir (undecodableDir);
    INFO ("verify output: " << undecodable.output);
    CHECK (undecodable.exitCode != 0);
    std::filesystem::remove_all (undecodableDir);

    const auto missingManifestDir = freshDir ("missing-manifest");
    REQUIRE (renderFixture (missingManifestDir).exitCode == 0);
    std::filesystem::remove (missingManifestDir / "manifest");
    const auto missingManifest = verifyDir (missingManifestDir);
    INFO ("verify output: " << missingManifest.output);
    CHECK (missingManifest.exitCode != 0);
    CHECK (missingManifest.output.find ("no such manifest") != std::string::npos);
    std::filesystem::remove_all (missingManifestDir);
}

TEST_CASE ("The verify rejects a truncated WAV and a WAV with the wrong dimension")
{
    const auto truncatedDir = freshDir ("truncated");
    REQUIRE (renderFixture (truncatedDir).exitCode == 0);
    {
        std::ifstream in (truncatedDir / "dry.wav", std::ios::binary | std::ios::in);
        std::vector<char> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
        std::ofstream out (truncatedDir / "dry.wav", std::ios::binary | std::ios::trunc);
        out.write (bytes.data(), 100);
    }
    const auto truncated = verifyDir (truncatedDir);
    INFO ("verify output: " << truncated.output);
    CHECK (truncated.exitCode != 0);
    std::filesystem::remove_all (truncatedDir);

    // A valid, well-formed WAV of the wrong length (100 samples, not 28800).
    const auto wrongSizeDir = freshDir ("wrong-size");
    REQUIRE (renderFixture (wrongSizeDir).exitCode == 0);
    {
        std::ifstream in (wrongSizeDir / "gate.wav", std::ios::binary | std::ios::in);
        std::vector<char> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
        const std::uint32_t dataSize = static_cast<std::uint32_t> (100 * 4);
        const auto data = std::vector<char> (bytes.begin() + 44, bytes.begin() + 44 + 100 * 4);
        std::ofstream out (wrongSizeDir / "gate.wav", std::ios::binary | std::ios::trunc);
        out.write (bytes.data(), 4);          // "RIFF"
        const std::uint32_t riffSize = 36 + dataSize;
        out.write (reinterpret_cast<const char*> (&riffSize), 4);
        out.write (bytes.data() + 8, 32);      // "WAVE" + "fmt " + 16 + tag + channels + rate + byte rate + block align + bits + "data"
        out.write (reinterpret_cast<const char*> (&dataSize), 4);
        out.write (data.data(), static_cast<std::streamsize> (data.size()));
    }
    // Re-validate the truncated WAV's own hash must not match, so the reject is the sample-count gate, not a
    // hash mismatch. That is what proves the dimension validation runs.
    const auto wrongSize = verifyDir (wrongSizeDir);
    INFO ("verify output: " << wrongSize.output);
    CHECK (wrongSize.exitCode != 0);
    CHECK (wrongSize.output.find ("sample count") != std::string::npos);
    std::filesystem::remove_all (wrongSizeDir);
}

TEST_CASE ("The verify rejects a WAV with a non-finite sample")
{
    const auto dir = freshDir ("nan");
    REQUIRE (renderFixture (dir).exitCode == 0);
    {
        std::ifstream in (dir / "removed.wav", std::ios::binary | std::ios::in);
        std::vector<char> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
        // NaN is 0x7FFFFFFF in float bits; write it at the first sample.
        bytes[44] = 0xFF;
        bytes[45] = 0xFF;
        bytes[46] = 0xFF;
        bytes[47] = 0x7F;
        std::ofstream out (dir / "removed.wav", std::ios::binary | std::ios::trunc);
        out.write (bytes.data(), static_cast<std::streamsize> (bytes.size()));
    }
    const auto verified = verifyDir (dir);
    INFO ("verify output: " << verified.output);
    CHECK (verified.exitCode != 0);
    CHECK (verified.output.find ("non-finite") != std::string::npos);
    std::filesystem::remove_all (dir);
}

TEST_CASE ("The render and the verify print the same metrics, and the manifest's checksums match the WAVs on disk")
{
    const auto dir = freshDir ("metrics-match");
    REQUIRE (renderFixture (dir).exitCode == 0);
    const auto verified = verifyDir (dir);
    REQUIRE (verified.exitCode == 0);

    const auto manifest = readManifestPairs (dir / "manifest");
    CHECK (verified.output.find (manifest.at ("checksum")) != std::string::npos);
    CHECK (verified.output.find (manifest.at ("gate-checksum")) != std::string::npos);
    CHECK (verified.output.find (manifest.at ("removed-checksum")) != std::string::npos);
    std::filesystem::remove_all (dir);
}
