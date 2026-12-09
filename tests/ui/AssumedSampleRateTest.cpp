// What sampleRateOrAssumed does: the processor's rate once the host has given one, and assumedSampleRate (48000) before it has (and for a missing, zero or negative rate).

#include "TestProcessor.h"
#include "plugkit/ui/AssumedSampleRate.h"

#include <catch2/catch_test_macros.hpp>

#include <limits>

namespace
{
constexpr double assumed = plugkit::ui::assumedSampleRate;
}

TEST_CASE ("The assumed rate is 48 kHz, the one the editor assumes before the host gives one")
{
    CHECK (assumed == 48000.0);
}

TEST_CASE ("Before the host has given a rate, the assumed one stands in")
{
    plugkit::test::TestProcessor processor;
    // Unset by the host: getSampleRate reads 0, which the helper must not treat as a rate.
    CHECK (processor.getSampleRate() == 0.0);
    CHECK (plugkit::ui::sampleRateOrAssumed (processor) == assumed);
}

TEST_CASE ("A NaN rate is treated as missing, a rate of infinity is kept")
{
    plugkit::test::TestProcessor processor;
    processor.setRateAndBufferSizeDetails (std::numeric_limits<double>::quiet_NaN(), 512);
    CHECK (processor.getSampleRate() != processor.getSampleRate()); // NaN
    CHECK (plugkit::ui::sampleRateOrAssumed (processor) == assumed);

    processor.setRateAndBufferSizeDetails (std::numeric_limits<double>::infinity(), 512);
    CHECK (plugkit::ui::sampleRateOrAssumed (processor) == std::numeric_limits<double>::infinity());
}

TEST_CASE ("A rate just above zero is kept, not the assumed one")
{
    plugkit::test::TestProcessor processor;
    processor.setRateAndBufferSizeDetails (1e-9, 512);
    CHECK (plugkit::ui::sampleRateOrAssumed (processor) == 1e-9);

    processor.setRateAndBufferSizeDetails (1.0, 512);
    CHECK (plugkit::ui::sampleRateOrAssumed (processor) == 1.0);
}

TEST_CASE ("A rate at or below zero is treated as missing")
{
    plugkit::test::TestProcessor processor;
    processor.setRateAndBufferSizeDetails (0.0, 512);
    CHECK (plugkit::ui::sampleRateOrAssumed (processor) == assumed);

    processor.setRateAndBufferSizeDetails (-1.0, 512);
    CHECK (plugkit::ui::sampleRateOrAssumed (processor) == assumed);

    processor.setRateAndBufferSizeDetails (-44100.0, 512);
    CHECK (plugkit::ui::sampleRateOrAssumed (processor) == assumed);
}

TEST_CASE ("A real rate is kept, at and around the assumed one")
{
    plugkit::test::TestProcessor processor;
    for (const auto rate : { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        processor.setRateAndBufferSizeDetails (rate, 512);
        CHECK (plugkit::ui::sampleRateOrAssumed (processor) == rate);
    }
}
