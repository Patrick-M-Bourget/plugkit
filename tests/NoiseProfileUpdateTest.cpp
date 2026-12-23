#include "plugkit/NoiseProfileExchange.h"
#include "plugkit/SpectralDenoiseStage.h"
#include "plugkit/test/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <initializer_list>
#include <stdexcept>
#include <tuple>
#include <numbers>
#include <thread>

namespace
{
using namespace plugkit::dynamics;

NoiseProfile measurement (int w, std::uint64_t id, float db = -12.0f)
{
    NoiseProfile p;
    p.sampleRate = 48000;
    p.windowSize = w;
    p.hopSize = w / 2;
    p.numChannels = 1;
    p.captureSamples = 144000;
    p.frameCount = 1 + (p.captureSamples - w) / p.hopSize;
    p.humFingerprint = id;
    std::fill_n (p.profileDb.begin(), w / 2 + 1, db);
    return p;
}

TEST_CASE ("Profile updates preserve the V1 wire fields and reject malformed payloads")
{
    for (int w : { 1024, 4096 })
    {
        auto p = measurement (w, 0x123456789abcdef0ULL);
        p.numChannels = 2;
        for (int k = 0; k <= w / 2; ++k)
            p.profileDb[k] = -160.0f * k / (w / 2);
        auto bytes = NoiseProfileCodec::encode (p);
        REQUIRE (bytes.size() == 60 + p.bins().size() * 4);
        CHECK (bytes[4] == 1);
        CHECK (bytes[48] == 0xf0);
        auto decoded = NoiseProfileCodec::decode (bytes);
        REQUIRE (decoded);
        CHECK (NoiseProfileCodec::encode (*decoded) == bytes);
        CHECK (decoded->humFingerprint == p.humFingerprint);
        CHECK (std::equal (p.bins().begin(), p.bins().end(), decoded->bins().begin()));
        for (std::size_t n : { std::size_t (0), std::size_t (55), bytes.size() - 4, bytes.size() - 1 })
            CHECK_FALSE (NoiseProfileCodec::decode (std::span (bytes).first (n)));
        auto bad = bytes;
        bad[58] ^= 1;
        CHECK_FALSE (NoiseProfileCodec::decode (bad));
        bad = bytes;
        bad.push_back (0);
        CHECK_FALSE (NoiseProfileCodec::decode (bad));
        bad.resize (65537);
        CHECK_FALSE (NoiseProfileCodec::decode (bad));
        // Recompute the integrity check so these exercise semantic validation.
        for (int offset : { 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 44, 56 })
        {
            CAPTURE (offset);
            bad = bytes;
            std::fill_n (bad.begin() + offset, 4, 0xff);
            auto crc = NoiseProfileCodec::checksum (std::span (bad).first (bad.size() - 4));
            for (int i = 0; i < 4; ++i)
                bad[bad.size() - 4 + i] = static_cast<std::uint8_t> (crc >> (8 * i));
            CHECK_FALSE (NoiseProfileCodec::decode (bad));
        }
        for (float value : { -161.0f, 0.01f, std::numeric_limits<float>::infinity() })
        {
            p.profileDb[0] = value;
            CHECK (NoiseProfileCodec::encode (p).empty());
        }
    }
}

void render (SpectralDenoiseStage& stage, float* samples, int n)
{
    stage.process ({ &samples, 1, n });
}

TEST_CASE ("Profile updates coalesce at a hop and never reuse a prior session on failed restore")
{
    NoiseProfileExchange exchange (48000, 1, 1024);
    SpectralDenoiseStage stage;
    stage.prepareUpdates (exchange);
    REQUIRE (stage.latencySamples() == 1024);
    std::array<float, 1024> block {};
    for (int i = 1; i <= 3; ++i)
        REQUIRE (exchange.replace (i, measurement (1024, i)));
    render (stage, block.data(), 511);
    CHECK_FALSE (exchange.snapshot().saved);
    render (stage, block.data(), 1);
    REQUIRE (exchange.snapshot().active);
    REQUIRE (exchange.snapshot().saved);
    CHECK (exchange.snapshot().saved->humFingerprint == 3);
    REQUIRE (exchange.replace (4, measurement (1024, 4)));
    REQUIRE (exchange.cancel (5));
    CHECK_FALSE (exchange.replace (4, measurement (1024, 4)));
    render (stage, block.data(), 1024);
    REQUIRE (exchange.snapshot().saved);
    CHECK (exchange.snapshot().saved->humFingerprint == 3);
    auto broken = measurement (1024, 6);
    broken.profileDb[1] = std::numeric_limits<float>::quiet_NaN();
    CHECK_FALSE (exchange.replace (6, broken));
    render (stage, block.data(), 1024);
    CHECK (exchange.snapshot().active);
    for (int i = 0; i < 3; ++i)
    {
        auto incompatible = measurement (i == 0 ? 4096 : 1024, 7 + i);
        if (i == 1) incompatible.numChannels = 2;
        if (i == 2)
        {
            incompatible.sampleRate = 44100;
            incompatible.captureSamples = 132300;
            incompatible.frameCount = 257;
        }
        auto data = NoiseProfileCodec::encode (incompatible);
        REQUIRE_FALSE (data.empty());
        REQUIRE (exchange.restore (7 + i, data));
        render (stage, block.data(), 1024);
        auto state = exchange.snapshot();
        REQUIRE (state.saved);
        CHECK_FALSE (state.active);
        CHECK (NoiseProfileCodec::encode (*state.saved) == data);
    }
    REQUIRE (exchange.replace (10, measurement (1024, 10)));
    render (stage, block.data(), 1024);
    REQUIRE (exchange.snapshot().active);
    CHECK_FALSE (exchange.restore (11, {}));
    REQUIRE (exchange.cancel (12));
    render (stage, block.data(), 1024);
    CHECK_FALSE (exchange.snapshot().saved);
}

std::vector<float> tone (int n)
{
    std::vector<float> data (n);
    for (int i = 0; i < n; ++i)
        data[i] = static_cast<float> (0.25 * std::cos (std::numbers::pi * i / 4));
    return data;
}

TEST_CASE ("Profile updates keep the first and last samples and identical swaps continuous")
{
    for (int w : { 1024, 4096 })
    {
        const int n = 13 * w + 3;
        auto dry = tone (n);
        dry.back() = -0.375f;
        dry.resize (n + w);
        auto run = [&] (bool swap, float amount)
        {
            auto audio = dry;
            NoiseProfileExchange exchange (48000, 1, w);
            SpectralDenoiseStage stage;
            stage.prepareUpdates (exchange);
            stage.setControls ({ amount, 0, 12 });
            for (int i = 0; i < n + w; i += w)
            {
                if (i == 0 || swap)
                    REQUIRE (exchange.replace (i + 1, measurement (w, i + 1)));
                plugkit::test::AllocationGuard guard;
                render (stage, audio.data() + i, std::min (w, n + w - i));
                const auto count = guard.allocations();
                CHECK (count == 0);
            }
            return audio;
        };
        auto reference = run (false, 1);
        auto actual = run (true, 1);
        auto unity = run (true, 0);
        float error = 0;
        for (int i = 0; i < n + w; ++i)
            error = std::max (error, std::abs (reference[i] - actual[i]));
        CAPTURE (w, error);
        CHECK (error < 2e-5f);
        CHECK (std::all_of (unity.begin(), unity.begin() + w, [] (float x) { return x == 0; }));
        CHECK (std::equal (unity.begin() + w, unity.end(), dry.begin()));
        CHECK (std::abs (actual[w]) > 0.01f);
        CHECK (std::abs (actual.back()) > 0.01f);
        CHECK (std::abs (actual[6 * w] - 0.063096f) < 1e-4f);
    }
}

TEST_CASE ("Profile updates fade gains on the same spectrum and clear to aligned dry")
{
    for (int w : { 1024, 4096 })
    {
        NoiseProfileExchange exchange (48000, 1, w);
        SpectralDenoiseStage stage;
        stage.prepareUpdates (exchange);
        auto audio = tone (15 * w);
        const auto dry = audio;
        render (stage, audio.data(), 3 * w);
        CHECK (std::equal (audio.begin() + w, audio.begin() + 3 * w, dry.begin()));

        // A periodic Hann puts half the amplitude in each adjacent bin. Give all
        // three bins the same signal/profile ratio for the analytic fade check.
        auto matched = [w] (int id, float db) {
            auto p = measurement (w, id, db);
            for (int k : { w / 8 - 1, w / 8 + 1 })
                p.profileDb[k] -= 20.0f * std::log10 (2.0f);
            return p;
        };
        REQUIRE (exchange.replace (1, matched (1, -12.0f)));
        render (stage, audio.data() + 3 * w, 3 * w);
        REQUIRE (exchange.replace (2, matched (2, -18.0f)));
        render (stage, audio.data() + 6 * w, 3 * w);
        REQUIRE (exchange.clear (3));
        render (stage, audio.data() + 9 * w, 6 * w);
        CHECK_FALSE (exchange.snapshot().saved);
        const float a = std::pow (10.0f, -24.0f / 20.0f);
        const float b = 0.25f * (1 - std::pow (10.0f, -1.8f) / 0.0625f);
        for (auto [start, before, after] : { std::tuple { 3, 0.25f, a }, { 6, a, b }, { 9, b, 0.25f } })
        {
            const int middle = (start + 1) * w;
            CAPTURE (w, start, before, after);
            CHECK (std::abs (audio[middle - w / 2] - before) < 2e-5f);
            CHECK (std::abs (audio[middle] - 0.5f * (before + after)) < 2e-5f);
            CHECK (std::abs (audio[middle + w / 2] - after) < 2e-5f);
        }
        CHECK (std::equal (audio.begin() + 11 * w, audio.end(), dry.begin() + 10 * w));
    }
}

TEST_CASE ("Profile updates scale power before the floor and interpolate Amount for both algorithms")
{
    NoiseProfileExchange exchange (48000, 1, 1024);
    SpectralDenoiseStage stage;
    stage.prepareUpdates (exchange);
    auto output = [&] (SpectralDenoiseControls controls) {
        auto audio = tone (4096);
        REQUIRE (stage.setControls (controls));
        render (stage, audio.data(), 4096);
        return audio[3072];
    };
    REQUIRE (exchange.replace (1, measurement (1024, 1, -18.0f)));
    const float relative = std::pow (10.0f, -1.8f) / 0.0625f;
    CHECK (std::abs (output ({ 1, 0, 30 }) - 0.25f * (1 - relative)) < 2e-5f);
    CHECK (std::abs (output ({ 1, 0, 30, SpectralDenoiseMode::subtraction })
                     - 0.25f * std::sqrt (1 - relative)) < 2e-5f);
    CHECK (std::abs (output ({ 0.5f, 6, 12 }) - (0.25f + 0.063096f) / 2) < 2e-5f);
    CHECK (output ({ -1, 0, 12 }) == 0.25f);
    CHECK_FALSE (stage.setControls ({ std::numeric_limits<float>::quiet_NaN(), 0, 12 }));
    REQUIRE (exchange.replace (2, measurement (1024, 2, -1.0f)));
    CHECK (std::abs (output ({ 2, 12, 20 }) - 0.1f) < 2e-5f);
    CHECK (output ({ 1, 12, 6 }) == 0.25f);
}

TEST_CASE ("Profile updates serialize stable snapshots during capture and concurrent replacements")
{
    NoiseProfileExchange exchange (48000, 1, 1024);
    SpectralDenoiseStage stage;
    stage.prepareUpdates (exchange);
    NoiseProfileLearner learner;
    REQUIRE (learner.prepare (48000, 1, 1024));
    auto input = tone (1024);
    auto submit = [&] (std::uint64_t id) {
        auto p = measurement (1024, id, -static_cast<float> (id % 100 + 1));
        return exchange.replace (id, p);
    };
    REQUIRE (submit (1));
    render (stage, input.data(), 1024);
    input = tone (1024);
    learner.begin (2);
    std::atomic<bool> bad { false }, done { false };
    std::atomic<int> started { 0 };
    auto read = [&] {
        std::uint64_t last = 0;
        do
        {
            auto s = exchange.snapshot();
            if (s.generation < last || s.active != s.saved.has_value())
                bad = true;
            if (s.saved)
            {
                auto copy = NoiseProfileCodec::decode (NoiseProfileCodec::encode (*s.saved));
                if (! copy || copy->humFingerprint > s.generation)
                    bad = true;
                else
                    for (float v : copy->bins())
                        if (v != -static_cast<float> (copy->humFingerprint % 100 + 1))
                            bad = true;
            }
            if (last == 0)
                ++started;
            last = s.generation;
        } while (! done.load());
    };
    std::thread ui (read), saver (read);
    std::atomic<int> published { 0 }, rendered { 0 };
    std::thread producer ([&] {
        for (int i = 1; i <= 1000; ++i)
        {
            const auto id = static_cast<std::uint64_t> (i + 1);
            if (! (i % 5 == 0 ? exchange.clear (id) : i % 5 == 4 ? exchange.cancel (id) : submit (id)))
                bad = true;
            published = i;
            // Limit the producer lead so the audio thread must actually race it.
            while (i - rendered.load() > 8)
                std::this_thread::yield();
        }
    });
    std::array<float, 1024> block {};
    for (int i = 1; i <= 1000; ++i)
    {
        while (started.load() < 2 || published.load() < i)
            std::this_thread::yield();
        std::copy (input.begin(), input.end(), block.begin());
        const float* channel = block.data();
        plugkit::test::AllocationGuard guard;
        learner.consume ({ &channel, 1, 1024 });
        render (stage, block.data(), 1024);
        if (guard.allocations() != 0)
            bad = true;
        rendered = i;
    }
    producer.join();
    done = true;
    ui.join();
    saver.join();
    CHECK_FALSE (bad.load());
    REQUIRE (learner.pending());
    CHECK (exchange.snapshot().generation == 1001);
    CHECK_FALSE (exchange.snapshot().saved);
    REQUIRE (exchange.replace (1002, *learner.pending()));
    render (stage, block.data(), 1024);
    REQUIRE (exchange.snapshot().active);
    CHECK (exchange.snapshot().generation == 1002);
}

TEST_CASE ("Profile updates pass a completed capture to a worker without borrowing learner storage")
{
    NoiseProfileExchange exchange (48000, 1, 1024);
    SpectralDenoiseStage stage;
    stage.prepareUpdates (exchange);
    NoiseProfileLearner learner;
    REQUIRE (learner.prepare (48000, 1, 1024));
    auto data = tone (144000);
    const float* channel = data.data();
    learner.begin (1, 123);
    CHECK_FALSE (exchange.publishLearned (learner));
    learner.consume ({ &channel, 1, 144000 });
    REQUIRE (exchange.publishLearned (learner));
    REQUIRE (exchange.clear (2));
    CHECK_FALSE (exchange.submitLearned());
    learner.begin (3, 456);
    plugkit::test::AllocationGuard guard;
    learner.consume ({ &channel, 1, 144000 });
    const bool sent = exchange.publishLearned (learner);
    learner.clear();
    const auto allocations = guard.allocations();
    REQUIRE (sent);
    CHECK (allocations == 0);
    REQUIRE (exchange.submitLearned());
    CHECK_FALSE (exchange.submitLearned());
    render (stage, data.data(), 1024);
    auto state = exchange.snapshot();
    REQUIRE (state.saved);
    CHECK (state.saved->humFingerprint == 456);
    CHECK (state.generation == 3);
}

TEST_CASE ("Profile updates restore compatible stereo data synchronously across host partitions")
{
    auto profile = measurement (4096, 77);
    profile.numChannels = 2;
    auto bytes = NoiseProfileCodec::encode (profile);
    auto run = [&] (int partition) {
        NoiseProfileExchange exchange (48000, 2, 4096);
        SpectralDenoiseStage stage;
        stage.prepareUpdates (exchange);
        REQUIRE (exchange.restore (1, bytes));
        auto left = tone (32769);
        auto right = left;
        for (auto& x : right)
            x = -x;
        for (int i = 0; i < 32769; i += partition)
        {
            float* channels[] = { left.data() + i, right.data() + i };
            stage.process ({ channels, 2, std::min (partition, 32769 - i) });
        }
        auto state = exchange.snapshot();
        REQUIRE (state.active);
        REQUIRE (state.saved);
        CHECK (NoiseProfileCodec::encode (*state.saved) == bytes);
        CHECK (std::abs (left.back() - 0.063096f) < 1e-4f);
        CHECK (std::equal (left.begin(), left.end(), right.begin(), [] (float l, float r) { return l == -r; }));
        return left;
    };
    const auto single = run (32769);
    CHECK (single == run (127));
}

void expectBytes (const NoiseProfileCodec::Bytes& bytes, std::size_t offset, std::initializer_list<std::uint8_t> expected)
{
    REQUIRE (offset + expected.size() <= bytes.size());
    for (std::size_t i = 0; i < expected.size(); ++i)
        CHECK (bytes[offset + i] == *(expected.begin() + i));
}

TEST_CASE ("Noise profile codec pins the V1 bytes and a standard CRC-32 and the format limits")
{
    const std::uint8_t ascii[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
    CHECK (NoiseProfileCodec::checksum (std::span (ascii)) == 0xCBF43926u);
    CHECK (NoiseProfileCodec::checksum (std::span<const std::uint8_t> {}) == 0u);

    auto p = measurement (1024, 0x0102030405060708ULL);
    auto bytes = NoiseProfileCodec::encode (p);
    REQUIRE (bytes.size() == 2112);
    expectBytes (bytes, 0, { 'P', 'K', 'P', 'F' });
    expectBytes (bytes, 4, { 0x01, 0x00, 0x00, 0x00 });
    expectBytes (bytes, 8, { 0x01 });
    expectBytes (bytes, 12, { 0x00, 0x04, 0x00, 0x00 });
    expectBytes (bytes, 16, { 0x00, 0x02, 0x00, 0x00 });
    expectBytes (bytes, 20, { 0x01 });
    expectBytes (bytes, 24, { 0x01 });
    expectBytes (bytes, 28, { 0x01, 0x02, 0x00, 0x00 });
    expectBytes (bytes, 32, { 0x18, 0x01, 0x00, 0x00 });
    expectBytes (bytes, 36, { 0x80, 0x32, 0x02, 0x00 });
    expectBytes (bytes, 40, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x70, 0xE7, 0x40 });
    expectBytes (bytes, 48, { 0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01 });
    expectBytes (bytes, 56, { 0x00, 0x00, 0x40, 0xC1 });
    const auto expectedCrc = NoiseProfileCodec::checksum (std::span (bytes).first (bytes.size() - 4));
    std::uint32_t tail = 0;
    for (int i = 0; i < 4; ++i)
        tail |= static_cast<std::uint32_t> (bytes[bytes.size() - 4 + i]) << (8 * i);
    CHECK (tail == expectedCrc);

    CHECK (NoiseProfileCodec::validFormat (44100.0, 1, 1024));
    CHECK (NoiseProfileCodec::validFormat (192000.0, 2, 4096));
    CHECK_FALSE (NoiseProfileCodec::validFormat (44099.0, 1, 1024));
    CHECK_FALSE (NoiseProfileCodec::validFormat (192001.0, 1, 1024));
    CHECK_FALSE (NoiseProfileCodec::validFormat (std::numeric_limits<double>::quiet_NaN(), 1, 1024));
    CHECK_FALSE (NoiseProfileCodec::validFormat (std::numeric_limits<double>::infinity(), 1, 1024));
    CHECK_FALSE (NoiseProfileCodec::validFormat (48000.0, 0, 1024));
    CHECK_FALSE (NoiseProfileCodec::validFormat (48000.0, 3, 1024));
    CHECK_FALSE (NoiseProfileCodec::validFormat (48000.0, 1, 512));
    CHECK_FALSE (NoiseProfileCodec::validFormat (48000.0, 1, 2048));
    CHECK_FALSE (NoiseProfileCodec::validFormat (48000.0, 1, 8192));

    {
        auto q = measurement (1024, 1);
        q.version = 2;
        CHECK (NoiseProfileCodec::encode (q).empty());
    }
    {
        auto q = measurement (1024, 1);
        q.hopSize = 256;
        CHECK (NoiseProfileCodec::encode (q).empty());
    }
    // A hop that also satisfies the frame-count rule is only rejected by the hop rule.
    {
        auto q = measurement (1024, 1);
        q.hopSize = 256;
        q.frameCount = 559;
        CHECK (NoiseProfileCodec::encode (q).empty());
    }
    {
        auto q = measurement (1024, 1);
        q.captureSamples = 143999;
        CHECK (NoiseProfileCodec::encode (q).empty());
    }
    {
        auto q = measurement (1024, 1);
        q.frameCount = 279;
        CHECK (NoiseProfileCodec::encode (q).empty());
    }
    {
        auto q = measurement (1024, 1);
        q.frameCount = 281;
        CHECK (NoiseProfileCodec::encode (q).empty());
    }
    {
        auto q = measurement (1024, 1);
        q.profileDb[0] = 0.0f;
        q.profileDb[1] = -160.0f;
        CHECK (! NoiseProfileCodec::encode (q).empty());
    }
    {
        auto q = measurement (1024, 1);
        q.profileDb[513] = std::numeric_limits<float>::quiet_NaN();
        CHECK (! NoiseProfileCodec::encode (q).empty());
    }
    {
        auto q = measurement (1024, 1);
        q.profileDb[2] = -160.0001f;
        CHECK (NoiseProfileCodec::encode (q).empty());
    }
    {
        auto q = measurement (1024, 1);
        q.profileDb[2] = std::numeric_limits<float>::quiet_NaN();
        CHECK (NoiseProfileCodec::encode (q).empty());
    }
}

TEST_CASE ("Noise profile mailbox hands over only the newest value and an exchange refuses unsupported formats")
{
    profileDetail::NoiseProfileMailbox<int> box;
    CHECK (box.take() == nullptr);
    box.publish (1);
    const auto* taken = box.take();
    REQUIRE (taken != nullptr);
    CHECK (*taken == 1);
    CHECK (box.take() == nullptr);
    CHECK (box.current() == 1);
    box.publish (2);
    box.publish (3);
    const auto* newest = box.take();
    REQUIRE (newest != nullptr);
    CHECK (*newest == 3);
    CHECK (box.take() == nullptr);
    box.publish (4);
    box.publish (5);
    box.publish (6);
    const auto* latest = box.take();
    REQUIRE (latest != nullptr);
    CHECK (*latest == 6);

    CHECK_THROWS_AS (NoiseProfileExchange (48000, 3, 1024), std::invalid_argument);
    CHECK_THROWS_AS (NoiseProfileExchange (32000, 1, 1024), std::invalid_argument);
    CHECK_THROWS_AS (NoiseProfileExchange (48000, 1, 2048), std::invalid_argument);
    CHECK_NOTHROW (NoiseProfileExchange (44100, 2, 4096));
}
}
