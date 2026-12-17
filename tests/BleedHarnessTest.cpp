// The drum-bleed validation harness (issue #500): the deterministic fixtures the scorer feeds, the manifest that
// records a render's provenance, and the deliberate-failure controls that must fail the harness's own gates.

#include "plugkit/test/Bleed.h"
#include "plugkit/test/BleedMatch.h"
#include "plugkit/test/BleedManifest.h"
#include "plugkit/test/BleedScoring.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <string>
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

TEST_CASE ("A mixture holds its ratio and its offsets exactly")
{
    const StemSpec target { StemKind::Snare, kFixtureSamples, kFixtureRate, 1, 0.25 };
    const StemSpec bleed { StemKind::Snare, kFixtureSamples, kFixtureRate, 2, 0.25 };
    const double ratioDb = -12.0;
    const auto mixture0 = mixture (drumStem (target, 0.0), drumStem (bleed, ratioDb), 0.0, ratioDb, kSpillOffset, kFixtureRate);

    CHECK (mixture0.targetOnsetSamples == 0);
    CHECK (mixture0.bleedOnsetSamples == kSpillOffset);
    CHECK (mixture0.durationSamples == kSpillOffset + kFixtureSamples);
    CHECK (mixture0.audio.front().size() == static_cast<std::size_t> (kSpillOffset + kFixtureSamples));

    // The target region (before the spill reaches it) reads the target's level; the spill region reads the ratio.
    CHECK_THAT (rmsDbAt (mixture0.audio.front(), 0, kActiveRegion), WithinAbs (0.0, 0.5));
    CHECK_THAT (rmsDbAt (mixture0.audio.front(), kSpillOffset, kActiveRegion), WithinAbs (ratioDb, 0.5));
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
fixture-id: s
seeds: 1
generator: drumStem
)";
    Manifest parsed;
    std::string error;
    REQUIRE (parseManifest (text, parsed, error));
    CHECK (manifestDurationSamples (parsed) == static_cast<int> (std::llround (0.111 * 44100.0)));
}

TEST_CASE ("Events match one-to-one, nearest first, and ghosts never match targets")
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

    // A ghost prediction never matches a target annotation.
    const std::vector<Event> ghostPrediction { { 1000, "snare", true } };
    const std::vector<Event> targetAnnotation { { 1000, "snare", false } };
    const auto rejectedGhost = matchEvents (ghostPrediction, targetAnnotation, 480);
    CHECK (rejectedGhost.truePositives == 0);
    CHECK (rejectedGhost.falsePositives == 1);
    CHECK (rejectedGhost.falseNegatives == 1);

    // A ghost matches a ghost: the reject-every-ghost control is what the ghost metric must catch.
    const std::vector<Event> ghostAnnotation { { 1000, "snare", true } };
    const auto matchedGhost = matchEvents (ghostPrediction, ghostAnnotation, 480);
    CHECK (matchedGhost.truePositives == 1);
    CHECK (matchedGhost.ghostRecall() == 1.0);
    // A non-ghost prediction never matches a ghost annotation: the ghost is left as a false negative, the
    // rejection shows up as a false positive.
    const std::vector<Event> targetPrediction { { 1000, "snare", false } };
    const auto rejectedGhostTarget = matchEvents (targetPrediction, ghostAnnotation, 480);
    CHECK (rejectedGhostTarget.truePositives == 0);
    CHECK (rejectedGhostTarget.ghostRecall() == 0.0);
    CHECK (rejectedGhostTarget.falseNegatives == 1);
    CHECK (rejectedGhostTarget.falsePositives == 1);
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
    CHECK (aligned.trimmedSamples == 4);
    CHECK (aligned.dry.size() == 100);
    CHECK (aligned.wet.size() == 100);
    CHECK (aligned.removed.size() == 100);
    for (int i = 0; i < 100; ++i)
    {
        CHECK (aligned.dry[static_cast<std::size_t> (i)] == 0.5f);
        CHECK (aligned.wet[static_cast<std::size_t> (i)] == 0.5f);
        CHECK (aligned.removed[static_cast<std::size_t> (i)] == 0.1f);
    }

    // Underflow: fewer wet samples than the declared latency leaves an empty alignment.
    const Channels shortWet { std::vector<float> (2, 0.5f) };
    const auto underflow = alignAfterFlush (dry, shortWet, removed, 4, 100);
    CHECK (underflow.wet.empty());
    CHECK (underflow.dry.empty());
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
