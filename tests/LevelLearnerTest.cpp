#include "plugkit/LevelLearner.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <limits>

using plugkit::LevelLearner;

TEST_CASE ("LevelLearner counts active audio across sample rates, run boundaries and rests")
{
    for (const int rate : { 44100, 48000, 96000, 192000 })
    {
        LevelLearner learner;
        learner.reset (rate);
        learner.push (-24, rate * 3 / 2);
        learner.push (-80, rate);
        learner.push (-120, rate);
        learner.push (std::numeric_limits<double>::quiet_NaN(), rate);
        learner.push (std::numeric_limits<double>::infinity(), rate);
        learner.push (-6, -1);
        CHECK (learner.progress() == 0.5);
        for (int left = rate * 3 / 2 - 1; left > 0; left -= 16)
            learner.push (-24, std::min (left, 16));
        CHECK_FALSE (learner.ready());
        learner.push (-24, 1);
        CHECK (learner.ready());
        CHECK (learner.progress() == 1.0);
        CHECK (learner.levelDb() == -24);
        learner.push (0, rate * 10);
        CHECK (learner.levelDb() == -24);
    }
}

TEST_CASE ("LevelLearner ignores a spike but follows repeated accents and recording gain")
{
    LevelLearner learner;
    for (const double offset : { -18.0, 0.0, 6.0 })
    {
        learner.reset (48000);
        REQUIRE_FALSE (learner.ready());
        REQUIRE (learner.progress() == 0.0);
        for (int i = 0; i < 60; ++i)
        {
            const double level = (i % 5 == 0 ? -12 : -30) + offset;
            learner.push (i == 1 ? 0.0 : level, 16);
            learner.push (level, 2400 - 16);
        }
        CHECK (learner.levelDb() == -12 + offset);
    }
}

TEST_CASE ("LevelLearner needs a valid clock and discards partial peaks on reset")
{
    LevelLearner learner;
    learner.push (-6, 144000);
    CHECK (learner.progress() == 0.0);
    learner.reset (0);
    learner.push (-6, 144000);
    CHECK_FALSE (learner.ready());
    learner.reset (48000);
    learner.push (-6, 47999);
    learner.reset (48000);
    learner.push (-30, 144000);
    CHECK (learner.levelDb() == -30);
}

TEST_CASE ("LevelLearner reads the 90th percentile window from the seventh loudest up")
{
    LevelLearner learner;
    learner.reset (48000);
    for (int i = 0; i < 60; ++i)
        learner.push (i < 7 ? -12 : -30, 2400);
    CHECK (learner.ready());
    CHECK (learner.levelDb() == -12);

    learner.reset (48000);
    for (int i = 0; i < 60; ++i)
        learner.push (i < 6 ? -12 : -30, 2400);
    CHECK (learner.ready());
    CHECK (learner.levelDb() == -30);
}

TEST_CASE ("LevelLearner rounds its 50 ms window and keeps one sample at a very low rate")
{
    LevelLearner learner;
    learner.reset (22050);
    learner.push (-24, 66179);
    CHECK_FALSE (learner.ready());
    learner.push (-24, 1);
    CHECK (learner.ready());
    CHECK (learner.levelDb() == -24);

    learner.reset (5);
    learner.push (-24, 59);
    CHECK_FALSE (learner.ready());
    CHECK (learner.progress() == 59.0 / 60.0);
    learner.push (-24, 1);
    CHECK (learner.ready());
}
