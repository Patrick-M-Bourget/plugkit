#pragma once

// New in plugkit, for the drum-bleed validation harness: the reproducibility manifest for the fixtures
// and renders the harness produces. A manifest is a line-based list of `key: value` pairs with optional comments
// (lines starting with '#'), one per field, in any order. The validation harness writes the template and validates
// a populated manifest before any render is claimed; the same rules reject an incomplete or sloppy manifest with
// a list of problems instead of silently passing. Authorization fields are required even on synthetic fixtures,
// so a private-pending fixture is never mistake-read as redistributable. The integrity checksums are sha256 of the
// audio bytes of each WAV, recorded as `sha256:<hex>`. Plain C++, no JUCE.

#include <cmath>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace plugkit::test::bleed
{

// --- SHA-256 (portable, no platform crypto dependency) ───────────────────────────────────────────────────────

namespace sha256detail
{

constexpr std::uint32_t kRoundConstants[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u };

inline std::uint32_t rotr (std::uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

inline std::uint32_t ch (std::uint32_t x, std::uint32_t y, std::uint32_t z) { return (x & y) ^ (~x & z); }
inline std::uint32_t maj (std::uint32_t x, std::uint32_t y, std::uint32_t z) { return (x & y) ^ (x & z) ^ (y & z); }
inline std::uint32_t bigSigma0 (std::uint32_t x) { return rotr (x, 2) ^ rotr (x, 13) ^ rotr (x, 22); }
inline std::uint32_t bigSigma1 (std::uint32_t x) { return rotr (x, 6) ^ rotr (x, 11) ^ rotr (x, 25); }
inline std::uint32_t smallSigma0 (std::uint32_t x) { return rotr (x, 7) ^ rotr (x, 18) ^ (x >> 3); }
inline std::uint32_t smallSigma1 (std::uint32_t x) { return rotr (x, 17) ^ rotr (x, 19) ^ (x >> 10); }

inline std::uint32_t messageWord (const std::uint8_t* data, std::size_t offset, std::size_t index)
{
    const std::size_t at = offset + index * 4;
    return (static_cast<std::uint32_t> (data[at]) << 24)
         | (static_cast<std::uint32_t> (data[at + 1]) << 16)
         | (static_cast<std::uint32_t> (data[at + 2]) << 8)
         | static_cast<std::uint32_t> (data[at + 3]);
}

} // namespace sha256detail

// SHA-256 of `size` bytes, hex-encoded lowercase. Correct for any size.
inline std::string sha256Hex (const std::uint8_t* data, std::size_t size)
{
    std::uint32_t state[8] = { 0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                             0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u };

    // The padded message: original bytes, one 0x80, zeros, an 8-byte bit length, rounded to a multiple of 64.
    const std::size_t total = (size + 9 + 63) / 64 * 64;
    std::vector<std::uint8_t> padded (total, 0);
    if (size > 0)
        std::memcpy (padded.data(), data, size);
    padded[size] = 0x80u;
    const std::uint64_t bitLength = static_cast<std::uint64_t> (size) * 8;
    for (int i = 0; i < 8; ++i)
        padded[total - 8 + static_cast<std::size_t> (i)] = static_cast<std::uint8_t> (bitLength >> (56 - 8 * i));

    for (std::size_t offset = 0; offset < total; offset += 64)
    {
        const auto* block = padded.data() + offset;
        std::uint32_t board[64];
        for (std::size_t i = 0; i < 16; ++i)
            board[i] = sha256detail::messageWord (block, 0, i);
        for (std::size_t i = 16; i < 64; ++i)
            board[i] = sha256detail::smallSigma1 (board[i - 2]) + board[i - 7] + sha256detail::smallSigma0 (board[i - 15]) + board[i - 16];

        std::uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
        std::uint32_t e = state[4], f = state[5], g = state[6], h = state[7];
        for (std::size_t i = 0; i < 64; ++i)
        {
            const std::uint32_t t1 = h + sha256detail::bigSigma1 (e) + sha256detail::ch (e, f, g) + sha256detail::kRoundConstants[i] + board[i];
            const std::uint32_t t2 = sha256detail::bigSigma0 (a) + sha256detail::maj (a, b, c);
            h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a;
            a = t1 + t2;
        }
        state[0] += a; state[1] += b; state[2] += c; state[3] += d;
        state[4] += e; state[5] += f; state[6] += g; state[7] += h;
    }

    std::ostringstream out;
    for (std::size_t i = 0; i < 8; ++i)
        out << std::hex << std::setfill ('0') << std::setw (8) << state[i];
    return out.str();
}


// --- The manifest ────────────────────────────────────────────────────────────────────────────────────────────

// One reproducibility manifest. Every field except `checksum` may be "none" (the fixture has no annotations) or a
// real value; `checksum` must be `sha256:<64 lowercase hex>`. A manifest with an unknown key or an unparseable
// value is rejected by parseManifest/validateManifest rather than trusted.
inline std::string trim (std::string_view value)
{
    const auto isSpace = [] (unsigned char c) { return c == ' ' || c == '\t'; };
    std::size_t begin = 0;
    std::size_t end = value.size();
    while (begin < end && isSpace (static_cast<unsigned char> (value[begin]))) ++begin;
    while (end > begin && isSpace (static_cast<unsigned char> (value[end - 1]))) --end;
    return std::string (value.substr (begin, end - begin));
}

// Strict numeric parsing: the whole string must be consumed. A numeric field like "48000abc" or "0.6oops" is
// malformed, never a silently-truncated number, so the parse helpers return nullopt rather than parse a prefix.
inline std::optional<double> parseDouble (const std::string& text)
{
    if (text.empty())
        return std::nullopt;
    std::size_t consumed = 0;
    try
    {
        const auto value = std::stod (text, &consumed);
        if (consumed != text.size())
            return std::nullopt;
        return value;
    }
    catch (const std::exception&)
    {
        return std::nullopt;
    }
}

inline std::optional<int> parseInt (const std::string& text)
{
    if (text.empty())
        return std::nullopt;
    std::size_t consumed = 0;
    try
    {
        const auto value = std::stoi (text, &consumed);
        if (consumed != text.size())
            return std::nullopt;
        return value;
    }
    catch (const std::exception&)
    {
        return std::nullopt;
    }
}

struct Manifest
{
    std::string version;         // the manifest format version, e.g. "1"
    std::string source;          // where the fixture comes from: "synthetic", or a session reference
    std::string permission;      // redistributable | private-pending | unavailable
    std::string authorizedBy;    // the name or org that authorized the material ("none" if unauthorized)
    std::string authorizedAt;    // ISO date or timestamp, e.g. "2026-12-17" ("none" if none)
    std::string sessionId;       // the recording/session identifier ("synthetic" for synthetic fixtures)
    std::string micPosition;     // the microphone position or "n/a" for synthetic fixtures
    std::string sampleRate;      // the rate the fixture is generated/used at, e.g. "48000"
    std::string channelRoles;    // the channel roles, e.g. "mono" or "linked-stereo"
    std::string durationSeconds; // the fixture duration in seconds, e.g. "1.000"
    std::string split;           // synthetic | dev | heldout | unavailable
    std::string velocityClass;   // the velocity class of the hits, e.g. "soft", "medium", "hard" or "n/a"
    std::string offsets;         // the offsets applied (text, e.g. "target@0,hat@+10ms") or "none"
    std::string annotations;     // "none", or comma-separated "<sample>:<label>" coordinates
    std::string checksum;        // "sha256:<64 lowercase hex>" of the dry WAV bytes
    std::string gateChecksum;    // "sha256:<64 lowercase hex>" of the gate WAV bytes
    std::string removedChecksum; // "sha256:<64 lowercase hex>" of the removed WAV bytes
    std::string gateSettings;    // the frozen gate settings, explicitly recorded (see the render command)
    std::string headroomGainDb;  // the common headroom gain applied to the mixture, in dB
    std::string fixtureId;       // the fixture's identifier, e.g. "synthetic/impulse/48k/seed1"
    std::string seeds;           // the seeds recorded for the generator, e.g. "1234"
    std::string generator;       // the generator that produced the fixture, e.g. "drumStem"
};

// The keys the parser accepts, in the order they appear in the template.
inline const std::vector<std::string> kManifestKeys ()
{
    return {
        "version", "source", "permission", "authorized-by", "authorized-at", "session-id",
        "mic-position", "sample-rate", "channel-roles", "duration-seconds", "split",
        "velocity-class", "offsets", "annotations", "checksum", "gate-checksum", "removed-checksum",
        "gate-settings", "headroom-gain-db", "fixture-id", "seeds", "generator"
    };
}

// The annotated template for a real fixture. Every field is shown with its expected shape; replace the placeholders
// with the actual values, then validate before use. The comments are stripped by the parser.
inline std::string manifestTemplate ()
{
    return R"(# Fixture manifest - replace every <placeholder> before use, then validate.
# Permitted source values are "synthetic" and "session:<reference>"; everything else is rejected.
# Synthetic fixtures may use permission: redistributable, split: synthetic, source: synthetic.
# Real fixtures keep permission: private-pending until rights are cleared; never commit private audio.
version: 1
source: <synthetic | session:<reference>>
permission: <redistributable | private-pending | unavailable>
authorized-by: <name or org>
authorized-at: <ISO date or timestamp>
session-id: <session or synthetic identifier>
mic-position: <position or n/a>
sample-rate: <rate in Hz>
channel-roles: <mono | linked-stereo | dual-mono>
duration-seconds: <duration in seconds>
split: <synthetic | dev | heldout | unavailable>
velocity-class: <soft | medium | hard | mixed | n/a>
offsets: <target@0,... or none>
annotations: <none or comma-separated "<sample>:<label>">
checksum: sha256:<64 lowercase hex>
gate-checksum: sha256:<64 lowercase hex>
removed-checksum: sha256:<64 lowercase hex>
gate-settings: <the frozen gate settings, explicitly recorded>
headroom-gain-db: <the common headroom gain applied to the mixture, in dB>
fixture-id: <fixture identifier>
seeds: <generator seeds>
generator: <generator name>
)";
}

// Parse `text` into `out`. Returns false with a message when a line is unparseable, a key is duplicated or
// unknown, or a required key is missing. Values may contain ':' (the split is at the first ':').
inline bool parseManifest (const std::string& text, Manifest& out, std::string& error)
{
    out = Manifest {};
    std::map<std::string, std::string> fields;
    std::istringstream lines (text);
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline (lines, line))
    {
        ++lineNumber;
        const auto trimmed = trim (line);
        if (trimmed.empty() || trimmed.front() == '#')
            continue;
        const auto colon = trimmed.find (':');
        if (colon == std::string::npos)
        {
            error = "line " + std::to_string (lineNumber) + ": expected key: value";
            return false;
        }
        const auto key = trim (std::string_view (trimmed).substr (0, colon));
        const auto value = trim (std::string_view (trimmed).substr (colon + 1));
        if (fields.count (key) != 0)
        {
            error = "line " + std::to_string (lineNumber) + ": duplicate key '" + key + "'";
            return false;
        }
        fields[key] = value;
    }

    static const std::vector<std::string> known = kManifestKeys ();
    for (const auto& [key, value] : fields)
    {
        if (std::find (known.begin(), known.end(), key) == known.end())
        {
            error = "unknown key '" + key + "'";
            return false;
        }
    }

    const auto get = [&fields] (const std::string& key) -> std::string
    {
        const auto found = fields.find (key);
        return found == fields.end() ? std::string {} : found->second;
    };

    out.version       = get ("version");
    out.source        = get ("source");
    out.permission    = get ("permission");
    out.authorizedBy  = get ("authorized-by");
    out.authorizedAt  = get ("authorized-at");
    out.sessionId     = get ("session-id");
    out.micPosition   = get ("mic-position");
    out.sampleRate    = get ("sample-rate");
    out.channelRoles  = get ("channel-roles");
    out.durationSeconds = get ("duration-seconds");
    out.split         = get ("split");
    out.velocityClass = get ("velocity-class");
    out.offsets       = get ("offsets");
    out.annotations   = get ("annotations");
    out.checksum      = get ("checksum");
    out.gateChecksum  = get ("gate-checksum");
    out.removedChecksum = get ("removed-checksum");
    out.gateSettings  = get ("gate-settings");
    out.headroomGainDb = get ("headroom-gain-db");
    out.fixtureId     = get ("fixture-id");
    out.seeds         = get ("seeds");
    out.generator     = get ("generator");

    const auto empty = [&] (const std::string& value) { return value.empty(); };
    if (empty (out.version))          { error = "missing required key 'version'"; return false; }
    if (empty (out.source))           { error = "missing required key 'source'"; return false; }
    if (empty (out.permission))       { error = "missing required key 'permission'"; return false; }
    if (empty (out.authorizedBy))     { error = "missing required key 'authorized-by'"; return false; }
    if (empty (out.authorizedAt))     { error = "missing required key 'authorized-at'"; return false; }
    if (empty (out.sessionId))        { error = "missing required key 'session-id'"; return false; }
    if (empty (out.micPosition))      { error = "missing required key 'mic-position'"; return false; }
    if (empty (out.sampleRate))       { error = "missing required key 'sample-rate'"; return false; }
    if (empty (out.channelRoles))     { error = "missing required key 'channel-roles'"; return false; }
    if (empty (out.durationSeconds))  { error = "missing required key 'duration-seconds'"; return false; }
    if (empty (out.split))            { error = "missing required key 'split'"; return false; }
    if (empty (out.velocityClass))    { error = "missing required key 'velocity-class'"; return false; }
    if (empty (out.checksum))         { error = "missing required key 'checksum'"; return false; }
    if (empty (out.gateChecksum))     { error = "missing required key 'gate-checksum'"; return false; }
    if (empty (out.removedChecksum))  { error = "missing required key 'removed-checksum'"; return false; }
    if (empty (out.gateSettings))     { error = "missing required key 'gate-settings'"; return false; }
    if (empty (out.headroomGainDb))   { error = "missing required key 'headroom-gain-db'"; return false; }
    if (empty (out.fixtureId))        { error = "missing required key 'fixture-id'"; return false; }
    if (empty (out.seeds))            { error = "missing required key 'seeds'"; return false; }
    if (empty (out.generator))        { error = "missing required key 'generator'"; return false; }
    // offsets and annotations are required keys but may legitimately be "none".
    if (! fields.count ("offsets"))   { error = "missing required key 'offsets'"; return false; }
    if (! fields.count ("annotations")) { error = "missing required key 'annotations'"; return false; }
    return true;
}

// The duration of a manifest in samples, or -1 when it cannot be parsed.
inline int manifestDurationSamples (const Manifest& manifest)
{
    const auto rate = parseDouble (manifest.sampleRate);
    const auto duration = parseDouble (manifest.durationSeconds);
    if (! rate || ! duration || *rate <= 0.0 || *duration <= 0.0)
        return -1;
    return static_cast<int> (std::llround (*duration * *rate));
}

// Validate a parsed manifest. Returns the list of problems (empty = clean). Authorization and checksum rules are
// enforced here so a manifest is never silently trusted.
inline std::vector<std::string> validateManifest (const Manifest& m)
{
    std::vector<std::string> problems;

    // The version must be an integer this harness actually supports; anything else is a manifest from a different
    // schema, not a manifest to be trusted.
    const auto version = parseInt (m.version);
    if (! version)
        problems.push_back ("version must be an integer");
    else if (*version != 1)
        problems.push_back ("unsupported manifest version '" + m.version + "' (this harness supports version 1)");

    // The source is either the synthetic tier or an explicit session reference; anything else (e.g. "live") is an
    // unrecognized source class.
    if (m.source != "synthetic" && m.source.rfind ("session:", 0) != 0)
        problems.push_back ("source must be 'synthetic' or a 'session:<reference>'");

    if (m.permission != "redistributable" && m.permission != "private-pending" && m.permission != "unavailable")
        problems.push_back ("permission must be redistributable | private-pending | unavailable");

    if (m.split != "synthetic" && m.split != "dev" && m.split != "heldout" && m.split != "unavailable")
        problems.push_back ("split must be synthetic | dev | heldout | unavailable");

    if (m.channelRoles != "mono" && m.channelRoles != "linked-stereo" && m.channelRoles != "dual-mono")
        problems.push_back ("channel-roles must be mono | linked-stereo | dual-mono");

    if (m.source == "synthetic" && m.split != "synthetic")
        problems.push_back ("a synthetic source must use split: synthetic");

    // Authorization: any real material must carry an authorized-by and an authorized-at; an unauthorized fixture is
    // marked unavailable, never "redistributable".
    if (m.permission == "redistributable" && (m.authorizedBy == "none" || m.authorizedAt == "none"))
        problems.push_back ("redistributable material must name an authorized-by and an authorized-at");

    if (m.permission == "private-pending" && m.split == "synthetic")
        problems.push_back ("private-pending material is not a synthetic fixture");

    const auto rate = parseDouble (m.sampleRate);
    if (! rate)
        problems.push_back ("sample-rate must be a number");
    else if (*rate <= 0.0)
        problems.push_back ("sample-rate must be > 0");

    const auto duration = parseDouble (m.durationSeconds);
    if (! duration)
        problems.push_back ("duration-seconds must be a number");
    else if (*duration <= 0.0)
        problems.push_back ("duration-seconds must be > 0");

    const auto durationSamples = manifestDurationSamples (m);

    // The checksums must be sha256 of 64 lowercase hex characters.
    const auto validChecksum = [] (const std::string& text)
    {
        if (text.size() != 7 + 64 || text.substr (0, 7) != "sha256:")
            return false;
        for (std::size_t i = 7; i < text.size(); ++i)
        {
            const auto c = text[i];
            const bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
            if (! hex)
                return false;
        }
        return true;
    };
    if (! validChecksum (m.checksum))
        problems.push_back ("checksum must be 'sha256:<64 lowercase hex>'");
    if (! validChecksum (m.gateChecksum))
        problems.push_back ("gate-checksum must be 'sha256:<64 lowercase hex>'");
    if (! validChecksum (m.removedChecksum))
        problems.push_back ("removed-checksum must be 'sha256:<64 lowercase hex>'");

    // The frozen gate settings must be recorded as a settings string (the render command writes the frozen form).
    if (m.gateSettings.empty())
        problems.push_back ("gate-settings must not be empty");

    // The headroom gain is recorded in dB; it must parse as a finite number.
    const auto gain = parseDouble (m.headroomGainDb);
    if (! gain)
        problems.push_back ("headroom-gain-db must be a number");
    else if (! std::isfinite (*gain))
        problems.push_back ("headroom-gain-db must be a finite number");

    // Annotations, when present, must be "<sample>:<label>" pairs with sample < durationSamples.
    if (m.annotations != "none")
    {
        if (durationSamples < 0)
            problems.push_back ("annotations cannot be validated: duration/sample-rate unparseable");
        else
        {
            std::istringstream parts (m.annotations);
            std::string part;
            while (std::getline (parts, part, ','))
            {
                const auto trimmed = trim (part);
                if (trimmed.empty())
                    continue;
                const auto colon = trimmed.find (':');
                if (colon == std::string::npos)
                {
                    problems.push_back ("annotation '" + trimmed + "' must be '<sample>:<label>'");
                    continue;
                }
                const auto sampleText = trim (std::string_view (trimmed).substr (0, colon));
                const auto label = trim (std::string_view (trimmed).substr (colon + 1));
                const auto sample = parseInt (sampleText);
                if (! sample)
                {
                    problems.push_back ("annotation '" + trimmed + "' has a non-numeric sample");
                    continue;
                }
                if (label.empty())
                    problems.push_back ("annotation '" + trimmed + "' has no label");
                if (*sample < 0 || *sample >= durationSamples)
                    problems.push_back ("annotation '" + trimmed + "' has a sample out of range (0.." + std::to_string (durationSamples) + ")");
            }
        }
    }

    // A held-out or dev fixture is real material: it must name a mic position, not "n/a".
    if ((m.split == "dev" || m.split == "heldout") && m.micPosition == "n/a")
        problems.push_back ("dev/heldout fixtures must name a mic position, not 'n/a'");

    return problems;
}

} // namespace plugkit::test::bleed
