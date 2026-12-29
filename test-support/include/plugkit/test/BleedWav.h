#pragma once

// New in plugkit, for the drum-bleed validation harness: 32-bit float WAV read and write. The harness
// produces its fixtures and renders as 32-bit float WAV (format tag 3), and verifies them by validating the file
// structure before scoring: the RIFF/WAVE/fmt signatures, the format tag, the channel layout, the block alignment,
// the declared data size and the declared sample count against what is actually on disk, and the finiteness of every
// sample. A WAV that does not validate is rejected — never scored, never hashed into a manifest, never claimed as
// a render. Plain C++, no JUCE.

#include "plugkit/test/Signals.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace plugkit::test::bleed
{

// A validated 32-bit float WAV: mono or stereo, the rate it was written at, and one channel's worth of samples per
// channel. The struct is only returned by readWav; a failed read fills the error and returns nullopt.
struct WavRead
{
    Channels audio;
    int channels = 0;
    int sampleCount = 0;
    double sampleRate = 0.0;
    std::string error;
};

// The declared duration of a validated channel-count/sample-count pair, in seconds.
inline double durationSeconds (const WavRead& wav)
{
    return wav.sampleRate > 0.0 ? double (wav.sampleCount) / wav.sampleRate : 0.0;
}

namespace detail
{

// Finish a buffered output before reporting success. The stream type permits a deterministic closing-error
// test without relying on a full filesystem or a platform-specific device.
template <typename Output>
bool closeWrittenFile (Output& out, const std::filesystem::path& path, std::string& error)
{
    error.clear();
    out.close();
    if (! out)
    {
        error = "write or close failed on " + path.string();
        return false;
    }
    return true;
}

} // namespace detail

// Write the 32-bit float WAV. Returns false when the WAVs cannot be written: an empty audio, a channel layout
// with mismatched lengths, or any non-finite sample (a NaN or an infinity in the data is rejected, not written).
// Channels with fewer than one sample are rejected.
inline bool writeWav (const std::filesystem::path& path, const Channels& audio, double sampleRate, std::string& error)
{
    if (audio.empty() || audio.front().empty())
    {
        error = "no audio";
        return false;
    }
    const auto numChannels = audio.size();
    const auto numSamples = audio.front().size();
    for (const auto& channel : audio)
    {
        if (channel.size() != numSamples)
        {
            error = "channels with mismatched lengths";
            return false;
        }
        for (const auto sample : channel)
        {
            if (! std::isfinite (static_cast<double> (sample)))
            {
                error = "non-finite sample";
                return false;
            }
        }
    }
    if (! std::isfinite (sampleRate) || sampleRate <= 0.0)
    {
        error = "invalid sample rate";
        return false;
    }

    const auto dataBytes = numSamples * numChannels * sizeof (float);
    if (dataBytes > std::numeric_limits<std::uint32_t>::max() - 36u)
    {
        error = "audio too large for a RIFF data chunk";
        return false;
    }

    const auto byteRate = static_cast<std::uint32_t> (std::lround (sampleRate * numChannels * sizeof (float)));
    const auto blockAlign = static_cast<std::uint16_t> (numChannels * sizeof (float));

    std::ofstream out (path, std::ios::binary | std::ios::trunc);
    if (! out)
    {
        error = "could not open " + path.string();
        return false;
    }

    const auto writeU32 = [&out] (std::uint32_t value)
    {
        out.write (reinterpret_cast<const char*> (&value), sizeof (value));
    };
    const auto writeU16 = [&out] (std::uint16_t value)
    {
        out.write (reinterpret_cast<const char*> (&value), sizeof (value));
    };

    out << "RIFF";
    writeU32 (36u + static_cast<std::uint32_t> (dataBytes));
    out << "WAVE";
    out << "fmt ";
    writeU32 (16);
    writeU16 (3); // IEEE float
    writeU16 (static_cast<std::uint16_t> (numChannels));
    writeU32 (static_cast<std::uint32_t> (std::lround (sampleRate)));
    writeU32 (byteRate);
    writeU16 (blockAlign);
    writeU16 (32);
    out << "data";
    writeU32 (static_cast<std::uint32_t> (dataBytes));

    for (std::size_t i = 0; i < numSamples; ++i)
        for (const auto& channel : audio)
            out.write (reinterpret_cast<const char*> (channel.data() + i), sizeof (float));

    return detail::closeWrittenFile (out, path, error);
}

// Read a 32-bit float WAV back: the bytes are validated (signatures, tag, bits, channels, block alignment, the
// declared data size against the file size, the finite samples) before any sample is returned. A truncated file, a
// non-float or non-32-bit WAV, a misaligned data section, a bad channel count or a non-finite sample is rejected
// with an error naming the failure; never scored, never returned.
inline std::optional<WavRead> readWav (const std::filesystem::path& path, std::string& error)
{
    error.clear();
    std::ifstream in (path, std::ios::binary | std::ios::in);
    if (! in)
    {
        error = "cannot open " + path.string();
        return std::nullopt;
    }
    std::vector<char> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    if (bytes.size() < 44)
    {
        error = "file too short (" + std::to_string (bytes.size()) + " bytes)";
        return std::nullopt;
    }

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

    if (std::string (bytes.begin(), bytes.begin() + 4) != "RIFF") { error = "missing RIFF signature"; return std::nullopt; }
    if (std::string (bytes.begin() + 8, bytes.begin() + 12) != "WAVE") { error = "missing WAVE signature"; return std::nullopt; }
    if (std::string (bytes.begin() + 12, bytes.begin() + 16) != "fmt ") { error = "missing fmt chunk"; return std::nullopt; }

    const auto fmtChunkSize = readU32 (16);
    if (fmtChunkSize < 16) { error = "fmt chunk smaller than 16 bytes"; return std::nullopt; }

    const auto tag = readU16 (20);
    const auto numChannels = readU16 (22);
    const auto sampleRate = readU32 (24);
    const auto bitsPerSample = readU16 (34);
    if (tag != 3) { error = "not a 32-bit IEEE float WAV (format tag " + std::to_string (tag) + ")"; return std::nullopt; }
    if (numChannels == 0) { error = "zero channels"; return std::nullopt; }
    if (bitsPerSample != 32) { error = "not 32-bit (format tag/bits " + std::to_string (bitsPerSample) + ")"; return std::nullopt; }
    if (sampleRate == 0) { error = "zero sample rate"; return std::nullopt; }
    if (std::string (bytes.begin() + 36, bytes.begin() + 40) != "data") { error = "missing data chunk"; return std::nullopt; }

    const auto dataSize = readU32 (40);
    const auto blockAlign = numChannels * sizeof (float);
    if (dataSize % blockAlign != 0) { error = "data size is not a multiple of the block alignment (" + std::to_string (dataSize) + " vs " + std::to_string (blockAlign) + ")"; return std::nullopt; }
    if (44ull + dataSize > static_cast<std::uint64_t> (bytes.size()))
    {
        error = "declared data size " + std::to_string (dataSize) + " exceeds the file size (" + std::to_string (bytes.size()) + " bytes)";
        return std::nullopt;
    }

    const auto sampleCount = static_cast<int> (dataSize / blockAlign);
    if (sampleCount <= 0) { error = "zero samples"; return std::nullopt; }

    Channels audio (numChannels, std::vector<float> (static_cast<std::size_t> (sampleCount), 0.0f));
    for (int i = 0; i < sampleCount; ++i)
        for (std::uint16_t ch = 0; ch < numChannels; ++ch)
        {
            const auto offset = 44 + (static_cast<std::uint64_t> (i) * numChannels + ch) * sizeof (float);
            float value;
            std::memcpy (&value, bytes.data() + offset, sizeof (value));
            if (! std::isfinite (static_cast<double> (value)))
            {
                error = "non-finite sample at channel " + std::to_string (ch) + " sample " + std::to_string (i);
                return std::nullopt;
            }
            audio[ch][static_cast<std::size_t> (i)] = value;
        }

    return WavRead { .audio = std::move (audio), .channels = numChannels, .sampleCount = sampleCount, .sampleRate = static_cast<double> (sampleRate) };
}

} // namespace plugkit::test::bleed
