// The drum-bleed validation harness: the deterministic fixtures the scorer feeds, the manifest that
// records a render's provenance, and the deliberate-failure controls that must fail the harness's own gates.

#include "plugkit/test/Bleed.h"
#include "plugkit/test/BleedMatch.h"
#include "plugkit/test/BleedManifest.h"
#include "plugkit/test/BleedScoring.h"
#include "plugkit/test/BleedWav.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <sstream>
#include <vector>

using namespace plugkit::test::bleed;
using plugkit::test::Channels;
using Catch::Matchers::WithinAbs;

namespace
{

// The fixture shape the harness tests run on: 100 ms of stem at 48 kHz.
constexpr int kFixtureSamples = 4800;
constexpr double kFixtureRate = 48000.0;

// The 40 ms active region of the target at 48 kHz.
constexpr int kActiveRegion = 1920;

// The spill's onset, clear of the target's tail: 0.5 s.
constexpr int kSpillOffset = 24000;

// The fixture: a snare target at 0 dB and a snare spill at -12 dB, offset by half a second, built through the real
// mixture generator so the fixture and the harness agree on what a ratio and an offset mean.
Channels makeFixture ()
{
    const StemSpec target { StemKind::Snare, kFixtureSamples, kFixtureRate, 1, 0.25 };
    const StemSpec bleed { StemKind::Snare, kFixtureSamples, kFixtureRate, 2, 0.25 };
    const auto mixture0 = mixture (drumStem (target, 0.0), drumStem (bleed, -12.0), 0.0, -12.0, kSpillOffset, kFixtureRate);
    return mixture0.audio;
}

// The processed render of `dry` that is a legitimate bleed-suppression render: the target untouched, the spill in
// its region attenuated by `attenuationDb`, and `removed` exactly dry - processed (dry = processed + removed).
Channels goodRender (const Channels& dry, double attenuationDb)
{
    auto processed = dry;
    for (auto& channel : processed)
        for (std::size_t i = 0; i < channel.size(); ++i)
            if (static_cast<int> (i) >= kSpillOffset)
                channel[i] = static_cast<float> (channel[i] * std::pow (10.0, -attenuationDb / 20.0));
    return processed;
}

Channels removedOf (const Channels& dry, const Channels& processed)
{
    auto removed = dry;
    for (std::size_t channelIndex = 0; channelIndex < removed.size(); ++channelIndex)
        for (std::size_t i = 0; i < removed[channelIndex].size(); ++i)
            removed[channelIndex][i] = static_cast<float> (dry[channelIndex][i] - processed[channelIndex][i]);
    return removed;
}

Channels silenceOf (const Channels& dry)
{
    Channels silence;
    for (const auto& channel : dry)
        silence.push_back (std::vector<float> (channel.size(), 0.0f));
    return silence;
}

// Everything shifted by one sample: the sample that was at `i` is now at `i + 1`, the last is dropped.
Channels shiftByOne (const Channels& dry)
{
    Channels shifted;
    for (const auto& channel : dry)
    {
        std::vector<float> out (channel.size(), 0.0f);
        for (std::size_t i = 0; i + 1 < channel.size(); ++i)
            out[i + 1] = channel[i];
        shifted.push_back (out);
    }
    return shifted;
}

} // namespace

TEST_CASE ("SHA-256 matches the system-verified vectors")
{
    // The three values below are the standard known-good SHA-256 results, each checked against `shasum -a 256`.
    CHECK (sha256Hex (nullptr, 0) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK (sha256Hex (reinterpret_cast<const std::uint8_t*> ("abc"), 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK (sha256Hex (reinterpret_cast<const std::uint8_t*> ("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"), 56) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
}

TEST_CASE ("A synthetic fixture is deterministic for a seed, and differs between seeds")
{
    const auto first = syntheticFixture (SyntheticKind::FilteredBurst, recordedSyntheticSeed, kFixtureRate, 2048);
    const auto second = syntheticFixture (SyntheticKind::FilteredBurst, recordedSyntheticSeed, kFixtureRate, 2048);
    const auto other = syntheticFixture (SyntheticKind::FilteredBurst, recordedSyntheticSeed + 1, kFixtureRate, 2048);
    CHECK (first == second);
    CHECK (first != other);

    // Every kind the tier declares must be produced, of the declared length, and the two recorded stereo kinds stay stereo.
    for (const auto kind : { SyntheticKind::Impulse, SyntheticKind::FilteredBurst, SyntheticKind::SweptResonance, SyntheticKind::DecayingResonance,
                             SyntheticKind::KickBurst, SyntheticKind::PitchedNoise, SyntheticKind::CymbalSustained, SyntheticKind::Dc, SyntheticKind::ExactZeros,
                             SyntheticKind::Minus120Tail, SyntheticKind::ClippedPeaks, SyntheticKind::InvertedStereo, SyntheticKind::PhaseShift, SyntheticKind::SilenceThenRestart })
    {
        const auto fixture = syntheticFixture (kind, recordedSyntheticSeed, kFixtureRate, 1024);
        const int expectedChannels = (kind == SyntheticKind::InvertedStereo || kind == SyntheticKind::PhaseShift) ? 2 : 1;
        REQUIRE (fixture.size() == static_cast<std::size_t> (expectedChannels));
        for (const auto& channel : fixture)
            REQUIRE (channel.size() == 1024u);
    }
}

TEST_CASE ("A drum stem is calibrated to its active-region RMS exactly")
{
    for (const auto kind : { StemKind::Snare, StemKind::Hat, StemKind::Kick })
    {
        const StemSpec spec { kind, kFixtureSamples, kFixtureRate, 7, 0.25 };
        for (const auto level : { -12.0, -6.0, 0.0 })
        {
            const auto stem = drumStem (spec, level);
            const int active = spec.activeRegionSamples();
            CHECK_THAT (rmsDbAt (stem.front(), 0, active), WithinAbs (level, 0.001));
        }
    }
}

TEST_CASE ("A mixture holds its ratio, its offsets and its recorded headroom gain")
{
    const StemSpec target { StemKind::Snare, kFixtureSamples, kFixtureRate, 1, 0.25 };
    const StemSpec bleed { StemKind::Snare, kFixtureSamples, kFixtureRate, 2, 0.25 };
    const double ratioDb = -12.0;
    const auto mixture0 = mixture (drumStem (target, 0.0), drumStem (bleed, ratioDb), 0.0, ratioDb, kSpillOffset, kFixtureRate);

    CHECK (mixture0.targetOnsetSamples == 0);
    CHECK (mixture0.bleedOnsetSamples == kSpillOffset);
    CHECK (mixture0.durationSamples == kSpillOffset + kFixtureSamples);
    CHECK (mixture0.audio.front().size() == static_cast<std::size_t> (kSpillOffset + kFixtureSamples));

    // The mixture's peak is normalized to the headroom target, recorded as one common gain: the ratio is
    // preserved exactly while both regions read nominal level plus the recorded gain.
    CHECK (mixture0.headroomGainDb <= 0.0);
    CHECK (mixture0.headroomGainDb > -30.0); // the fixture peaks at ~+7 dBFS, so the gain is about -10 dB
    double peak = 0.0;
    for (const auto sample : mixture0.audio.front())
        peak = std::max (peak, std::abs (static_cast<double> (sample)));
    CHECK_THAT (20.0 * std::log10 (peak), WithinAbs (-3.0, 0.05));

    // The target region (before the spill reaches it) reads the target's level plus the common gain; the spill
    // region reads the ratio plus the common gain. The isolated stems are the calibrated stems, before any gain.
    CHECK_THAT (rmsDbAt (mixture0.audio.front(), 0, kActiveRegion), WithinAbs (mixture0.headroomGainDb, 0.5));
    CHECK_THAT (rmsDbAt (mixture0.audio.front(), kSpillOffset, kActiveRegion), WithinAbs (ratioDb + mixture0.headroomGainDb, 0.5));
    CHECK (mixture0.isolatedTargetStem.front().size() == static_cast<std::size_t> (kFixtureSamples));
    CHECK (mixture0.isolatedBleedStem.front().size() == static_cast<std::size_t> (kFixtureSamples));
    CHECK_THAT (rmsDbAt (mixture0.isolatedTargetStem.front(), 0, kActiveRegion), WithinAbs (0.0, 0.001));
    CHECK_THAT (rmsDbAt (mixture0.isolatedBleedStem.front(), 0, kActiveRegion), WithinAbs (ratioDb, 0.001));
}

TEST_CASE ("A manifest parses and validates clean when it is complete")
{
    const auto text = R"(
version: 1
source: synthetic
permission: redistributable
authorized-by: plugkit team
authorized-at: 2026-12-17
session-id: synthetic/snare/48k/seed1
mic-position: n/a
sample-rate: 48000
channel-roles: mono
duration-seconds: 0.100
split: synthetic
velocity-class: n/a
offsets: none
annotations: none
checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
gate-checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
removed-checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
gate-settings: Gate on, automatic off, mode Gate, threshold -40.0 dB, range 20.0 dB, inverse ratio 0.0, knee 0.0 dB, attack 1.0 ms, release 100.0 ms, hold 20.0 ms, level hold 10.0 ms, hysteresis 6.0 dB, lookahead off (0.0 ms), Detection EQ: high-pass off, low-pass off, free band off, Detection source: internal, latency 0 samples
headroom-gain-db: -10.240
fixture-id: synthetic/snare/48k/seed1
seeds: 1
generator: drumStem
)";
    Manifest parsed;
    std::string error;
    REQUIRE (parseManifest (text, parsed, error));
    CHECK (validateManifest (parsed).empty());
    CHECK (parsed.version == "1");
    CHECK (parsed.sampleRate == "48000");
    CHECK (parsed.checksum.size() == 7 + 64);
    CHECK (manifestDurationSamples (parsed) == 4800);
}

TEST_CASE ("The manifest template parses, but validates with problems")
{
    // The template carries placeholders: it must parse syntactically, but never validate clean. A harness that
    // treats the template as valid would silently pass incomplete manifests.
    Manifest parsed;
    std::string error;
    REQUIRE (parseManifest (manifestTemplate (), parsed, error));
    CHECK (! validateManifest (parsed).empty());
}

TEST_CASE ("Manifest parse rejects unknown keys, duplicates and missing keys")
{
    Manifest parsed;
    std::string error;

    const auto withUnknown = R"(
version: 1
source: synthetic
permission: redistributable
authorized-by: plugkit team
authorized-at: 2026-12-17
session-id: s
mic-position: n/a
sample-rate: 48000
channel-roles: mono
duration-seconds: 0.100
split: synthetic
velocity-class: n/a
offsets: none
annotations: none
checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
gate-checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
removed-checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
gate-settings: Gate on, automatic off, mode Gate, threshold -40.0 dB, range 20.0 dB, inverse ratio 0.0, knee 0.0 dB, attack 1.0 ms, release 100.0 ms, hold 20.0 ms, level hold 10.0 ms, hysteresis 6.0 dB, lookahead off (0.0 ms), Detection EQ: high-pass off, low-pass off, free band off, Detection source: internal, latency 0 samples
headroom-gain-db: -10.240
fixture-id: s
seeds: 1
generator: drumStem
surprise-key: 1
)";
    CHECK (! parseManifest (withUnknown, parsed, error));
    CHECK (error.find ("unknown key") != std::string::npos);

    auto duplicate = std::string (withUnknown);
    duplicate = std::string ("version: 1\n") + duplicate; // a second version line forces the duplicate
    CHECK (! parseManifest (duplicate, parsed, error));
    CHECK (error.find ("duplicate") != std::string::npos);

    CHECK (! parseManifest ("version: 1\nsource: synthetic\n", parsed, error));
    CHECK (error.find ("missing required key") != std::string::npos);
}

TEST_CASE ("Manifest validation catches bad permission, split and authorization")
{
    const auto base = [] (const std::string& permission, const std::string& split, const std::string& authorizedBy, const std::string& authorizedAt)
    {
        return R"(
version: 1
source: synthetic
permission: )" + permission + R"(
authorized-by: )" + authorizedBy + R"(
authorized-at: )" + authorizedAt + R"(
session-id: s
mic-position: n/a
sample-rate: 48000
channel-roles: mono
duration-seconds: 0.100
split: )" + split + R"(
velocity-class: n/a
offsets: none
annotations: none
checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
gate-checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
removed-checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
gate-settings: Gate on, automatic off, mode Gate, threshold -40.0 dB, range 20.0 dB, inverse ratio 0.0, knee 0.0 dB, attack 1.0 ms, release 100.0 ms, hold 20.0 ms, level hold 10.0 ms, hysteresis 6.0 dB, lookahead off (0.0 ms), Detection EQ: high-pass off, low-pass off, free band off, Detection source: internal, latency 0 samples
headroom-gain-db: -10.240
fixture-id: s
seeds: 1
generator: drumStem
)";
    };

    Manifest parsed;
    std::string error;

    REQUIRE (parseManifest (base ("nonsense", "synthetic", "plugkit team", "2026-12-17"), parsed, error));
    REQUIRE (! validateManifest (parsed).empty());

    // A synthetic source with a non-synthetic split is contradictory.
    REQUIRE (parseManifest (base ("redistributable", "dev", "plugkit team", "2026-12-17"), parsed, error));
    REQUIRE (! validateManifest (parsed).empty());

    // Redistributable material must name an authorizer or it is not authorized.
    REQUIRE (parseManifest (base ("redistributable", "synthetic", "none", "none"), parsed, error));
    REQUIRE (! validateManifest (parsed).empty());

    // Private-pending material is not synthetic.
    REQUIRE (parseManifest (base ("private-pending", "synthetic", "plugkit team", "2026-12-17"), parsed, error));
    REQUIRE (! validateManifest (parsed).empty());

    REQUIRE (parseManifest (base ("redistributable", "synthetic", "plugkit team", "2026-12-17"), parsed, error));
    CHECK (validateManifest (parsed).empty());
}

TEST_CASE ("Manifest validation catches bad checksum, out-of-range annotations and unparseable durations")
{
    const auto base = [] (const std::string& checksum, const std::string& annotations, const std::string& durationSeconds, const std::string& sampleRate)
    {
        return R"(
version: 1
source: synthetic
permission: redistributable
authorized-by: plugkit team
authorized-at: 2026-12-17
session-id: s
mic-position: n/a
sample-rate: )" + sampleRate + R"(
channel-roles: mono
duration-seconds: )" + durationSeconds + R"(
split: synthetic
velocity-class: n/a
offsets: none
annotations: )" + annotations + R"(
checksum: )" + checksum + R"(
gate-checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
removed-checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
gate-settings: Gate on, automatic off, mode Gate
headroom-gain-db: -10.240
fixture-id: s
seeds: 1
generator: drumStem
)";
    };
    const auto goodChecksum = "sha256:" + std::string (64, '0');

    Manifest parsed;
    std::string error;

    REQUIRE (parseManifest (base ("sha256:" + std::string (63, 'a'), "none", "0.100", "48000"), parsed, error));
    REQUIRE (! validateManifest (parsed).empty()); // 63 hex, not 64

    REQUIRE (parseManifest (base ("sha256:" + std::string (64, 'A'), "none", "0.100", "48000"), parsed, error));
    REQUIRE (! validateManifest (parsed).empty()); // uppercase

    // 0.100 s at 48000 Hz is 4800 samples, so 4800 is out of range.
    REQUIRE (parseManifest (base (goodChecksum, "4800:snare", "0.100", "48000"), parsed, error));
    REQUIRE (! validateManifest (parsed).empty());

    REQUIRE (parseManifest (base (goodChecksum, "0:snare,4800:kick", "0.100", "48000"), parsed, error));
    REQUIRE (! validateManifest (parsed).empty()); // the second annotation is out of range

    REQUIRE (parseManifest (base (goodChecksum, "none", "abc", "48000"), parsed, error));
    REQUIRE (! validateManifest (parsed).empty()); // duration unparseable

    REQUIRE (parseManifest (base (goodChecksum, "none", "0.100", "not-a-rate"), parsed, error));
    REQUIRE (! validateManifest (parsed).empty()); // rate unparseable

    REQUIRE (parseManifest (base (goodChecksum, "0:snare,4799:kick", "0.100", "48000"), parsed, error));
    CHECK (validateManifest (parsed).empty());
}

TEST_CASE ("Manifest duration is exact in samples")
{
    const auto text = R"(
version: 1
source: synthetic
permission: redistributable
authorized-by: plugkit team
authorized-at: 2026-12-17
session-id: s
mic-position: n/a
sample-rate: 44100
channel-roles: mono
duration-seconds: 0.111
split: synthetic
velocity-class: n/a
offsets: none
annotations: none
checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
gate-checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
removed-checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
gate-settings: Gate on, automatic off, mode Gate, threshold -40.0 dB, range 20.0 dB, inverse ratio 0.0, knee 0.0 dB, attack 1.0 ms, release 100.0 ms, hold 20.0 ms, level hold 10.0 ms, hysteresis 6.0 dB, lookahead off (0.0 ms), Detection EQ: high-pass off, low-pass off, free band off, Detection source: internal, latency 0 samples
headroom-gain-db: -10.240
fixture-id: s
seeds: 1
generator: drumStem
)";
    Manifest parsed;
    std::string error;
    REQUIRE (parseManifest (text, parsed, error));
    CHECK (manifestDurationSamples (parsed) == static_cast<int> (std::llround (0.111 * 44100.0)));
}

TEST_CASE ("Events match one-to-one, nearest first, ghost recall from the ground truth")
{
    const std::vector<Event> duplicate { { 1001, "snare", false }, { 1002, "snare", false } };
    const std::vector<Event> single { { 1000, "snare", false } };
    // The duplicate prediction is the false positive; the matched one is one sample off.
    const auto report = matchEvents (duplicate, single, 480);
    CHECK (report.truePositives == 1);
    CHECK (report.falsePositives == 1);
    CHECK (report.falseNegatives == 0);
    CHECK (report.precision() == 0.5);
    CHECK (report.recall() == 1.0);
    CHECK (report.p95DeltaSamples() == 1.0);

    // The ghost flag is never consulted: a ghost prediction matches a ghost annotation, and a non-ghost
    // prediction matches a ghost annotation too — the match is by timing and label, and the ghost recall
    // counts the ground-truth ghost.
    const std::vector<Event> ghostPrediction { { 1000, "snare", true } };
    const std::vector<Event> ghostAnnotation { { 1000, "snare", true } };
    const auto ghostMatchesGhost = matchEvents (ghostPrediction, ghostAnnotation, 480);
    CHECK (ghostMatchesGhost.truePositives == 1);
    CHECK (ghostMatchesGhost.ghostTruePositives == 1);
    CHECK (ghostMatchesGhost.ghostRecall() == 1.0);

    const std::vector<Event> targetPrediction { { 1000, "snare", false } };
    const auto targetMatchesGhost = matchEvents (targetPrediction, ghostAnnotation, 480);
    CHECK (targetMatchesGhost.truePositives == 1);
    CHECK (targetMatchesGhost.ghostTruePositives == 1);
    CHECK (targetMatchesGhost.ghostRecall() == 1.0);

    // A ghost prediction matches a target annotation: the source is the same, the ghost flag is never consulted.
    const std::vector<Event> targetAnnotation { { 1000, "snare", false } };
    const auto ghostMatchesTarget = matchEvents (ghostPrediction, targetAnnotation, 480);
    CHECK (ghostMatchesTarget.truePositives == 1);
    CHECK (ghostMatchesTarget.ghostTruePositives == 0);
    CHECK (ghostMatchesTarget.ghostAnnotations == 0);
}

TEST_CASE ("Event matching is deterministic under ties")
{
    // Two predictions at the same lag: the lower-index prediction wins.
    const std::vector<Event> predictions { { 1000, "snare", false }, { 1000, "snare", false } };
    const std::vector<Event> annotations { { 1000, "snare", false } };
    const auto report = matchEvents (predictions, annotations, 480);
    CHECK (report.truePositives == 1);
    CHECK (report.falsePositives == 1);
    CHECK (report.deltasSamples == std::vector<int> { 0 });
}

TEST_CASE ("alignAfterFlush trims the declared latency and reports it")
{
    const Channels dry { std::vector<float> (100, 0.5f) };
    const Channels removed { std::vector<float> (104, 0.1f) };
    std::vector<float> wetSamples (104, 0.0f);
    for (int i = 0; i < 100; ++i)
        wetSamples[4 + static_cast<std::size_t> (i)] = 0.5f; // the dry, delayed by four silent samples
    const Channels wet { std::move (wetSamples) };
    const auto aligned = alignAfterFlush (dry, wet, removed, 4, 100);
    REQUIRE (aligned.has_value());
    CHECK (aligned->trimmedSamples == 4);
    CHECK (aligned->dry.size() == 100);
    CHECK (aligned->wet.size() == 100);
    CHECK (aligned->removed.size() == 100);
    for (int i = 0; i < 100; ++i)
    {
        CHECK (aligned->dry[static_cast<std::size_t> (i)] == 0.5f);
        CHECK (aligned->wet[static_cast<std::size_t> (i)] == 0.5f);
        CHECK (aligned->removed[static_cast<std::size_t> (i)] == 0.1f);
    }

    // Underflow: a wet shorter than the declared latency (or than the fixture) must not be silently truncated.
    const Channels shortWet { std::vector<float> (2, 0.5f) };
    CHECK (! alignAfterFlush (dry, shortWet, removed, 4, 100).has_value());

    // Too short a dry, too short a removed, or a mismatched fixture length must not be silently shortened either.
    const Channels shortDry { std::vector<float> (50, 0.5f) };
    CHECK (! alignAfterFlush (shortDry, wet, removed, 4, 100).has_value());
    const Channels shortRemoved { std::vector<float> (3, 0.1f) };
    CHECK (! alignAfterFlush (dry, wet, shortRemoved, 4, 100).has_value());

    // A negative latency is a caller error, not an alignment.
    CHECK (! alignAfterFlush (dry, wet, removed, -1, 100).has_value());

    // Empty containers (or an empty first channel) are a caller error too, rejected before any access.
    CHECK (! alignAfterFlush (Channels {}, wet, removed, 4, 100).has_value());
    CHECK (! alignAfterFlush (dry, Channels {}, removed, 4, 100).has_value());
    CHECK (! alignAfterFlush (dry, wet, Channels {}, 4, 100).has_value());
    const Channels emptyChannel { std::vector<float> {} };
    CHECK (! alignAfterFlush (emptyChannel, wet, removed, 4, 100).has_value());
    CHECK (! alignAfterFlush (dry, emptyChannel, removed, 4, 100).has_value());
    CHECK (! alignAfterFlush (dry, wet, emptyChannel, 4, 100).has_value());
}

// --- The deliberate-failure controls ────────────────────────────────────────────────────────────────────────

TEST_CASE ("A good render passes every harness gate")
{
    const auto dry = makeFixture();
    const auto processed = goodRender (dry, 12.0);
    const auto removed = removedOf (dry, processed);
    const auto& dryChannel = dry.front();
    const auto& processedChannel = processed.front();
    const auto& removedChannel = removed.front();

    CHECK (spillReductionDb (dryChannel, processedChannel, kSpillOffset, kActiveRegion) >= harnessMinSpillReductionDb);
    CHECK (targetLossDb (dryChannel, processedChannel, 0, kActiveRegion) <= harnessMaxTargetLossDb);
    CHECK (std::abs (attackPeakChangeDb (dryChannel, processedChannel, kFixtureRate, 0, 12.0)) <= harnessMaxAttackPeakChangeDb);
    CHECK (reconstructionError (dryChannel, processedChannel, removedChannel, 0, kFixtureSamples) <= harnessMaxReconstructionError);
    CHECK (startupError (dryChannel, processedChannel, 64) <= harnessMaxStartupError);
    CHECK (finalError (dryChannel, processedChannel, 64, kActiveRegion) <= harnessMaxFinalError);
    CHECK (std::abs (sampleLag (dryChannel, processedChannel)) <= harnessMaxLagSamples);
}

TEST_CASE ("A mute render fails the target-loss and attack-peak gates")
{
    const auto dry = makeFixture();
    const auto processed = silenceOf (dry);
    const auto& dryChannel = dry.front();
    const auto& processedChannel = processed.front();

    CHECK (targetLossDb (dryChannel, processedChannel, 0, kActiveRegion) > harnessMaxTargetLossDb);
    CHECK (std::abs (attackPeakChangeDb (dryChannel, processedChannel, kFixtureRate, 0, 12.0)) > harnessMaxAttackPeakChangeDb);
}

TEST_CASE ("A unity pass-through fails the spill-reduction gate, and nothing else")
{
    const auto dry = makeFixture();
    const auto processed = dry; // pass through
    const auto& dryChannel = dry.front();
    const auto& processedChannel = processed.front();

    CHECK (spillReductionDb (dryChannel, processedChannel, kSpillOffset, kActiveRegion) < harnessMinSpillReductionDb);
    CHECK (targetLossDb (dryChannel, processedChannel, 0, kActiveRegion) <= harnessMaxTargetLossDb);
    CHECK (std::abs (sampleLag (dryChannel, processedChannel)) <= harnessMaxLagSamples);
}

TEST_CASE ("A one-sample offset fails lag, startup, final and reconstruction gates")
{
    const auto dry = makeFixture();
    const auto processed = shiftByOne (dry);
    const auto removed = silenceOf (processed);
    const auto& dryChannel = dry.front();
    const auto& processedChannel = processed.front();
    const auto& removedChannel = removed.front();

    CHECK (std::abs (sampleLag (dryChannel, processedChannel)) > harnessMaxLagSamples);
    CHECK (startupError (dryChannel, processedChannel, 64) > harnessMaxStartupError);
    CHECK (finalError (dryChannel, processedChannel, 64, kActiveRegion) > harnessMaxFinalError);
    CHECK (reconstructionError (dryChannel, processedChannel, removedChannel, 0, kFixtureSamples) > harnessMaxReconstructionError);
}

// --- Named overlapping fixtures ─────────────────────────────────────────────────────────────────────────────────

TEST_CASE ("The named overlapping fixtures are complete, deterministic and properly offset")
{
    using namespace plugkit::test::bleed;

    const auto isolated = isolatedHiHatFixture (kFixtureRate);
    const auto simultaneous = simultaneousHiHatFixture (kFixtureRate);
    const auto leading = leadingHiHatFixture (kFixtureRate);
    const auto trailing = trailingHiHatFixture (kFixtureRate);
    const auto ghost = ghostSnareLouderHatFixture (kFixtureRate);
    const auto kickSpill = kickSpillFixture (kFixtureRate);

    // Each fixture: deterministic, mono, its stems preserved, the headroom gain recorded and bounded, the
    // target and spill onsets in the fixture's own coordinates, and one annotation per stem.
    for (const auto& fixture : { isolated, simultaneous, leading, trailing, ghost, kickSpill })
    {
        CHECK (fixture.audio.size() == 1u);
        CHECK (fixture.audio.front().size() == static_cast<std::size_t> (fixture.durationSamples));
        CHECK (fixture.durationSamples == fixture.audio.front().size());
        CHECK (fixture.headroomGainDb <= 0.0);
        CHECK (fixture.headroomGainDb > -30.0);
        CHECK (fixture.isolatedTargetStem.front().size() == 4800u);
        CHECK (fixture.isolatedBleedStem.front().size() == 4800u);
        REQUIRE (fixture.annotations.size() == 2u);
        CHECK (fixture.targetOnsetSamples >= 0);
        CHECK (fixture.bleedOnsetSamples >= 0);
        CHECK (fixture.targetOnsetSamples + 4800 <= fixture.durationSamples);
        CHECK (fixture.bleedOnsetSamples + 4800 <= fixture.durationSamples);
        CHECK (fixture.annotations[0].sample == fixture.targetOnsetSamples);
        CHECK (fixture.annotations[1].sample == fixture.bleedOnsetSamples);

        // The mixture's peak is normalized to the headroom target, and every sample in it is finite.
        double peak = 0.0;
        for (const auto sample : fixture.audio.front())
        {
            CHECK (std::isfinite (static_cast<double> (sample)));
            peak = std::max (peak, std::abs (static_cast<double> (sample)));
        }
        CHECK_THAT (20.0 * std::log10 (peak), WithinAbs (-3.0, 0.05));
    }

    // Determinism: the same call returns the same samples.
    const auto isolatedAgain = isolatedHiHatFixture (kFixtureRate);
    CHECK (isolatedAgain.audio.front().size() == isolated.audio.front().size());
    CHECK (isolatedAgain.audio.front() == isolated.audio.front());
    CHECK (isolatedAgain.headroomGainDb == isolated.headroomGainDb);

    // The isolated hi-hat: 0.5 s apart, target first.
    CHECK (isolated.targetOnsetSamples == 0);
    CHECK (isolated.bleedOnsetSamples == 24000);
    CHECK (isolated.ratioDb == -12.0);

    // The simultaneous hi-hat: both stems at onset 0.
    CHECK (simultaneous.targetOnsetSamples == 0);
    CHECK (simultaneous.bleedOnsetSamples == 0);

    // The leading hi-hat (−20 ms): the hat starts first and both stems are preserved.
    CHECK (leading.bleedOnsetSamples == 0);
    CHECK (leading.targetOnsetSamples == leading.bleedOnsetSamples + 960);
    CHECK (leading.annotations[1].sample == leading.bleedOnsetSamples); // the hat annotation
    CHECK (leading.audio.front().size() == static_cast<std::size_t> (leading.targetOnsetSamples + 4800));

    // The trailing hi-hat (+50 ms): target first, hat 50 ms later.
    CHECK (trailing.targetOnsetSamples == 0);
    CHECK (trailing.bleedOnsetSamples == 2400);
    CHECK (trailing.annotations[0].sample == 0);
    CHECK (trailing.annotations[1].sample == 2400);

    // The ghost snare: a deliberately quiet target that must still be detected.
    CHECK (ghost.targetIsGhost);
    CHECK (ghost.targetLevelDb == -18.0);
    CHECK (ghost.annotations[0].ghost);
    CHECK (! ghost.annotations[1].ghost);

    // The kick spill: kick as spill, 0.5 s apart, snare target first.
    CHECK (kickSpill.annotations[0].label == "snare");
    CHECK (kickSpill.annotations[1].label == "kick");
    CHECK (kickSpill.targetOnsetSamples == 0);
    CHECK (kickSpill.bleedOnsetSamples == 24000);
}

TEST_CASE ("Negative-offset mixtures keep both complete stems and shift the origin")
{
    const StemSpec target { StemKind::Snare, kFixtureSamples, kFixtureRate, 1, 0.25 };
    const StemSpec bleed { StemKind::Hat, kFixtureSamples, kFixtureRate, 3, 0.25 };

    // 20 ms: the spill starts 960 samples before the target (at −20 ms).
    const auto leading = mixture (drumStem (target, 0.0), drumStem (bleed, -12.0), 0.0, -12.0, -960, kFixtureRate);
    CHECK (leading.bleedOnsetSamples == 0);
    CHECK (leading.targetOnsetSamples == 960);
    CHECK (leading.durationSamples == 960 + kFixtureSamples);
    CHECK (leading.audio.front().size() == static_cast<std::size_t> (960 + kFixtureSamples));

    // Both isolated stems are complete: the bleed starts before the target, both are fully present, each
    // calibrated to its nominal level (the isolated stems are stored pre-headroom, so a frozen-gain attribution
    // can compare them directly).
    CHECK (leading.isolatedTargetStem.front().size() == 4800u);
    CHECK (leading.isolatedBleedStem.front().size() == 4800u);
    CHECK_THAT (rmsDbAt (leading.isolatedTargetStem.front(), 0, kActiveRegion), WithinAbs (0.0, 0.05));
    CHECK_THAT (rmsDbAt (leading.isolatedBleedStem.front(), 0, kActiveRegion), WithinAbs (-12.0, 0.05));

    // The mixture contains both stems: its peak is normalized to the headroom target, and both onsets are in
    // fixture coordinates.
    CHECK (leading.targetOnsetSamples + 4800 <= leading.durationSamples);
    CHECK (leading.bleedOnsetSamples + 4800 <= leading.durationSamples);

    // Nothing is silently dropped: the whole fixture is finite, and the peak is normalized.
    double peak = 0.0;
    for (const auto sample : leading.audio.front())
    {
        CHECK (std::isfinite (static_cast<double> (sample)));
        peak = std::max (peak, std::abs (static_cast<double> (sample)));
    }
    CHECK_THAT (20.0 * std::log10 (peak), WithinAbs (-3.0, 0.05));
}

// --- Matching policies ────────────────────────────────────────────────────────────────────────────────────────

TEST_CASE ("Onset matching is timing only, target matching requires the source and articulation matching requires the articulation")
{
    const Event annotation { 100, "snare", false, "hard" };

    // OnsetOnly: any label at the same sample matches.
    const Event wrongSource { 102, "hat", false, "" };
    const auto onsetOnly = matchEvents ({ wrongSource }, { annotation }, 10, MatchPolicy::OnsetOnly);
    CHECK (onsetOnly.truePositives == 1);
    CHECK (onsetOnly.ghostRecall() == 1.0);

    // Target: the source must agree.
    const auto target = matchEvents ({ wrongSource }, { annotation }, 10, MatchPolicy::Target);
    CHECK (target.truePositives == 0);
    CHECK (target.falsePositives == 1);
    CHECK (target.falseNegatives == 1);

    // Target: the same source matches.
    const Event rightSource { 100, "snare", false, "" };
    const auto targetOk = matchEvents ({ rightSource }, { annotation }, 10, MatchPolicy::Target);
    CHECK (targetOk.truePositives == 1);

    // Articulation: the articulation must agree, even from the right source.
    const auto articulation = matchEvents ({ rightSource }, { annotation }, 10, MatchPolicy::Articulation);
    CHECK (articulation.truePositives == 0);
    CHECK (articulation.falsePositives == 1);
    const Event rightArticulation { 100, "snare", false, "hard" };
    const auto articulationOk = matchEvents ({ rightArticulation }, { annotation }, 10, MatchPolicy::Articulation);
    CHECK (articulationOk.truePositives == 1);
}

TEST_CASE ("Ghost recall is computed from ground-truth annotations, never from the prediction's ghost flag")
{
    // A ground-truth ghost snare (annotation ghost = true) predicted as a plain snare: the match is by timing
    // and label, and the ground-truth ghost is counted in ghost recall.
    const Event groundTruthGhost { 100, "snare", true, "" };
    const Event predictionNotGhost { 100, "snare", false, "" };
    const auto report = matchEvents ({ predictionNotGhost }, { groundTruthGhost }, 10, MatchPolicy::Target);
    CHECK (report.truePositives == 1);
    CHECK (report.ghostAnnotations == 1);
    CHECK (report.ghostTruePositives == 1);
    CHECK (report.ghostRecall() == 1.0);

    // The same prediction, with no ground-truth ghost, is not ghost-counted.
    const Event groundTruthNotGhost { 100, "snare", false, "" };
    const auto report2 = matchEvents ({ predictionNotGhost }, { groundTruthNotGhost }, 10, MatchPolicy::Target);
    CHECK (report2.ghostAnnotations == 0);
    CHECK (report2.ghostRecall() == 1.0);

    // A control: the predictor drops ghost predictions entirely (a gating rule that throws ghosts away).
    const auto groundTruth = std::vector<Event> { groundTruthGhost, { 200, "snare", false, "" } };
    const auto prediction = std::vector<Event> { { 200, "snare", false, "" } }; // the ghost prediction is dropped
    const auto control = matchEvents (prediction, groundTruth, 10, MatchPolicy::Target);
    CHECK (control.ghostTruePositives == 0);
    CHECK (control.ghostAnnotations == 1);
    CHECK (control.ghostRecall() == 0.0);
    CHECK (control.falseNegatives == 1);
}

// --- Manifest validation for the new keys ──────────────────────────────────────────────────────────────────────

TEST_CASE ("Manifest validation rejects bad gate-checksum, missing gate-settings and implausible headroom gain")
{
    const auto base = [] (const std::string& gateChecksum, const std::string& removedChecksum,
                          const std::string& gateSettings, const std::string& headroomGainDb)
    {
        return R"(
version: 1
source: synthetic
permission: redistributable
authorized-by: plugkit team
authorized-at: 2026-12-17
session-id: s
mic-position: n/a
sample-rate: 48000
channel-roles: mono
duration-seconds: 0.100
split: synthetic
velocity-class: n/a
offsets: none
annotations: none
checksum: sha256:0000000000000000000000000000000000000000000000000000000000000000
gate-checksum: )" + gateChecksum + R"(
removed-checksum: )" + removedChecksum + R"(
gate-settings: )" + gateSettings + R"(
headroom-gain-db: )" + headroomGainDb + R"(
fixture-id: s
seeds: 1
generator: drumStem
)";
    };

    constexpr const char* goodChecksum = "sha256:0000000000000000000000000000000000000000000000000000000000000000";

    Manifest parsed;
    std::string error;

    // A bad gate checksum is rejected (and so is a bad removed checksum).
    REQUIRE (parseManifest (base ("sha256:00000000", goodChecksum, "settings", "-10.0"), parsed, error));
    CHECK (validateManifest (parsed).size() >= 1);

    REQUIRE (parseManifest (base (goodChecksum, "not-a-checksum", "settings", "-10.0"), parsed, error));
    CHECK (validateManifest (parsed).size() >= 1);

    // An empty gate-settings string is rejected at parse time (a missing-required-key error).
    CHECK (! parseManifest (base (goodChecksum, goodChecksum, "", "-10.0"), parsed, error));

    // A non-numeric headroom-gain-db is rejected; an infinite gain is rejected (the parser accepts the string,
    // the validator catches the non-finite number).
    REQUIRE (parseManifest (base (goodChecksum, goodChecksum, "settings", "abc"), parsed, error));
    CHECK (validateManifest (parsed).size() >= 1);

    REQUIRE (parseManifest (base (goodChecksum, goodChecksum, "settings", "1e999"), parsed, error));
    CHECK (validateManifest (parsed).size() >= 1);

    // All valid.
    REQUIRE (parseManifest (base (goodChecksum, goodChecksum, "settings", "-10.24"), parsed, error));
    CHECK (validateManifest (parsed).empty());
}

// --- WAV dimension validation (Finding 2) ─────────────────────────────────────────────────────────────────────

namespace
{

std::string tmpWavFile (const std::string& name)
{
    const auto dir = std::filesystem::temp_directory_path() / "bleed-harness-wav-test";
    std::filesystem::create_directories (dir);
    return (dir / name).string();
}

} // namespace

TEST_CASE ("WAV validation rejects malformed files and non-finite samples, and accepts a well-formed one")
{
    using namespace plugkit::test::bleed;

    // A well-formed mono 32-bit float WAV: written through writeWav, it reads back clean.
    const auto goodPath = tmpWavFile ("good.wav");
    const Channels goodMono { std::vector<float> (4800, 0.5f) };
    std::string error;
    REQUIRE (writeWav (std::filesystem::path (goodPath), goodMono, 48000.0, error));
    auto readBack = readWav (std::filesystem::path (goodPath), error);
    REQUIRE (readBack.has_value());
    CHECK (readBack->channels == 1);
    CHECK (readBack->sampleCount == 4800);
    CHECK (readBack->sampleRate == 48000.0);
    CHECK (readBack->audio.front() == goodMono.front());

    // A truncated file (half of the bytes) is rejected.
    std::vector<char> bytes;
    {
        std::ifstream in (goodPath, std::ios::binary | std::ios::in);
        bytes = std::vector<char> ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    }
    const auto truncatedPath = tmpWavFile ("truncated.wav");
    {
        std::ofstream out (truncatedPath, std::ios::binary | std::ios::trunc);
        out << std::string (bytes.begin(), bytes.begin() + 100);
    }
    CHECK (! readWav (std::filesystem::path (truncatedPath), error).has_value());
    CHECK (error.find ("exceeds") != std::string::npos);

    // A non-float tag is rejected.
    {
        auto bytes2 = bytes;
        bytes2[20] = 0x01; // format tag 1, PCM
        bytes2[21] = 0x00;
        std::ofstream out (tmpWavFile ("badtag.wav"), std::ios::binary | std::ios::trunc);
        out.write (bytes2.data(), static_cast<std::streamsize> (bytes2.size()));
    }
    CHECK (! readWav (std::filesystem::path (tmpWavFile ("badtag.wav")), error).has_value());
    CHECK (error.find ("format tag") != std::string::npos);

    // A non-finite sample is rejected (the file parses but the sample is NaN).
    {
        std::ofstream out (tmpWavFile ("nan.wav"), std::ios::binary | std::ios::trunc);
        out << std::string (bytes.begin(), bytes.begin() + 44);
        out.write (reinterpret_cast<const char*> ("\xFF\xFF\xFF\x7F"), 4); // NaN
        out << std::string (bytes.begin() + 48, bytes.begin() + bytes.size());
    }
    CHECK (! readWav (std::filesystem::path (tmpWavFile ("nan.wav")), error).has_value());
    CHECK (error.find ("non-finite") != std::string::npos);

    // An empty file is rejected.
    {
        std::ofstream out (tmpWavFile ("empty.wav"), std::ios::binary | std::ios::trunc);
        out << "";
    }
    CHECK (! readWav (std::filesystem::path (tmpWavFile ("empty.wav")), error).has_value());

    // A mono channel with mismatched lengths: writeWav refuses to write it.
    const Channels mismatched { std::vector<float> (10, 0.1f), std::vector<float> (5, 0.2f) };
    CHECK (! writeWav (std::filesystem::path (tmpWavFile ("mismatched.wav")), mismatched, 48000.0, error));
    CHECK (error.find ("mismatched") != std::string::npos);

    // A non-finite sample is refused by writeWav.
    Channels withNan { std::vector<float> (10, 0.1f) };
    withNan.front()[3] = std::numeric_limits<float>::quiet_NaN();
    CHECK (! writeWav (std::filesystem::path (tmpWavFile ("write-nan.wav")), withNan, 48000.0, error));
    CHECK (error.find ("non-finite") != std::string::npos);

    std::filesystem::remove (goodPath);
    std::filesystem::remove (tmpWavFile ("truncated.wav"));
    std::filesystem::remove (tmpWavFile ("badtag.wav"));
    std::filesystem::remove (tmpWavFile ("nan.wav"));
    std::filesystem::remove (tmpWavFile ("empty.wav"));
    std::filesystem::remove (tmpWavFile ("mismatched.wav"));
    std::filesystem::remove (tmpWavFile ("write-nan.wav"));
}

TEST_CASE ("A buffered output reports a late write failure on close")
{
    // A portable stream whose writes appear successful, but whose buffered sync fails on close.
    // No file, disk quota, platform device or destructive setup is involved.
    struct Buffer : std::stringbuf
    {
        bool failOnSync = false;
        int sync () override { return failOnSync ? -1 : std::stringbuf::sync(); }
    };
    struct Output : std::ostream
    {
        explicit Output (Buffer& buffer) : std::ostream (&buffer) {}
        void close () { closed = true; flush(); }
        bool closed = false;
    };
    for (const bool fail : { false, true })
    {
        Buffer buffer;
        buffer.failOnSync = fail;
        Output out (buffer);
        out << "buffered bytes";
        REQUIRE (out.good());
        CHECK (buffer.str() == "buffered bytes");
        std::string error;
        CHECK (plugkit::test::bleed::detail::closeWrittenFile (out, "test-output", error) == ! fail);
        CHECK (out.closed);
        CHECK (out.good() == ! fail);
        if (fail)
            CHECK (error.find ("test-output") != std::string::npos);
        else
            CHECK (error.empty());
    }
}
