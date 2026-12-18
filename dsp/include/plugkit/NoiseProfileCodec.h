#pragma once

#include "plugkit/NoiseProfileLearner.h"

#include <bit>
#include <limits>

namespace plugkit::dynamics
{

// V1 is little-endian with IEEE-754 samples. Encode and decode on a control thread.
// Unknown averaging or FFT conventions must never be applied to the current gain computer.
class NoiseProfileCodec
{
public:
    using Bytes = std::vector<std::uint8_t>;
    using View = std::span<const std::uint8_t>;
    static constexpr std::size_t limit = 65536;

    static bool validFormat (double rate, int channels, int w) noexcept
    {
        return std::isfinite (rate) && rate >= 44100 && rate <= 192000
            && (channels == 1 || channels == 2) && (w == 1024 || w == 4096);
    }

    static bool valid (const NoiseProfile& p) noexcept
    {
        if (p.version != 1 || ! validFormat (p.sampleRate, p.numChannels, p.windowSize)
            || p.hopSize != p.windowSize / 2 || p.captureSamples != static_cast<int> (std::round (3 * p.sampleRate))
            || p.frameCount != 1 + (p.captureSamples - p.windowSize) / p.hopSize)
            return false;
        return std::all_of (p.bins().begin(), p.bins().end(), [] (float db) {
            return std::isfinite (db) && db >= -160 && db <= 0;
        });
    }

    // CRC-32/ISO-HDLC over every byte preceding the checksum.
    static std::uint32_t checksum (View bytes) noexcept
    {
        std::uint32_t crc = 0xffffffffu;
        for (auto b : bytes)
        {
            crc ^= b;
            for (int i = 0; i < 8; ++i)
                crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
        }
        return ~crc;
    }

    static Bytes encode (const NoiseProfile& p)
    {
        if (! valid (p))
            return {};
        Bytes out;
        out.reserve (header + p.bins().size() * 4 + 4);
        auto put = [&] (std::uint64_t x, int width = 4) {
            for (int i = 0; i < width; ++i)
                out.push_back (static_cast<std::uint8_t> (x >> (8 * i)));
        };
        put (magic);
        put (p.version);
        put (p.numChannels);
        put (p.windowSize);
        put (p.hopSize);
        put (linkedPower);
        put (periodicHannQuarterWindow);
        put (p.bins().size());
        put (p.frameCount);
        put (p.captureSamples);
        put (std::bit_cast<std::uint64_t> (p.sampleRate), 8);
        put (p.humFingerprint, 8);
        for (float db : p.bins())
            put (std::bit_cast<std::uint32_t> (db));
        put (checksum (out));
        return out;
    }

    static std::optional<NoiseProfile> decode (View bytes) noexcept
    {
        if (bytes.size() < header + 4 || bytes.size() > limit)
            return {};
        auto read = [&] (std::size_t pos, int width = 4) {
            std::uint64_t x = 0;
            for (int i = 0; i < width; ++i)
                x |= std::uint64_t (bytes[pos + i]) << (8 * i);
            return x;
        };
        if (read (0) != magic || read (4) != 1 || read (20) != linkedPower
            || read (24) != periodicHannQuarterWindow || read (12) > NoiseProfile::maxWindow
            || read (28) != read (12) / 2 + 1 || bytes.size() != header + 4 * read (28) + 4
            || read (bytes.size() - 4) != checksum (bytes.first (bytes.size() - 4)))
            return {};

        NoiseProfile p;
        p.numChannels = static_cast<int> (read (8));
        p.windowSize = static_cast<int> (read (12));
        p.hopSize = static_cast<int> (read (16));
        p.frameCount = static_cast<int> (read (32));
        p.captureSamples = static_cast<int> (read (36));
        p.sampleRate = std::bit_cast<double> (read (40, 8));
        p.humFingerprint = read (48, 8);
        for (std::size_t k = 0; k < p.bins().size(); ++k)
            p.profileDb[k] = std::bit_cast<float> (static_cast<std::uint32_t> (read (header + 4 * k)));
        if (! valid (p))
            return {};
        return p;
    }

private:
    static_assert (std::numeric_limits<float>::is_iec559 && std::numeric_limits<double>::is_iec559);
    static constexpr std::size_t header = 56;
    static constexpr std::uint32_t magic = 0x46504b50; // PKPF
    static constexpr std::uint32_t linkedPower = 1, periodicHannQuarterWindow = 1;
};

} // namespace plugkit::dynamics
