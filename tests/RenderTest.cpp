// New in plugkit: the tests of test_support's render checks (plugkit/test/Render.h): how two renders compare, how a
// render is stored, and what a render tool writes, compares and reports.

#include "plugkit/test/Render.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace plugkit;
namespace fs = std::filesystem;

namespace
{

// A folder of its own under the system's temporary folder, removed when the test ends.
struct ScratchFolder
{
    fs::path path;

    explicit ScratchFolder (const std::string& name)
        : path (fs::temp_directory_path() / ("plugkit-render-test-" + name))
    {
        fs::remove_all (path);
        fs::create_directories (path);
    }
    ~ScratchFolder() { fs::remove_all (path); }
};

// Two scenes at one rate: seeded noise, and the noise at a gain, interleaved as a render tool stores them.
std::vector<test::Render> renders (float gain = 0.5f)
{
    return {
        { "noise-48000.raw", [] { return test::interleaved (test::noise (2, 4800, 1)); } },
        { "quieter-48000.raw", [gain] {
             auto audio = test::noise (2, 4800, 1);
             for (auto& channel : audio)
                 for (auto& x : channel)
                     x *= gain;
             return test::interleaved (audio);
         } },
    };
}

int tool (const std::vector<test::Render>& list, std::vector<std::string> args)
{
    args.insert (args.begin(), "plugkit_render");
    std::vector<char*> argv;
    for (auto& arg : args)
        argv.push_back (arg.data());
    return test::runRenderTool ("plugkit_render", list, static_cast<int> (argv.size()), argv.data());
}

} // namespace

TEST_CASE ("Two renders compare as exact, within the bar, over it, or of different lengths")
{
    const std::vector<float> a { 0.1f, -0.2f, 0.3f };
    CHECK (test::compare (a, a) == test::Comparison { .exact = true });
    CHECK (test::compare (a, a).passes (test::nullBarDb));

    auto near = a;
    near[1] += 1.0e-7f;
    const auto close = test::compare (a, near);
    CHECK (! close.exact);
    CHECK (std::abs (close.worstDb - 20.0 * std::log10 (std::abs (static_cast<double> (near[1]) - a[1]))) < 1.0e-9);
    CHECK (close.passes (test::nullBarDb));

    auto far = a;
    far[2] += 1.0e-4f;
    CHECK (std::abs (test::compare (a, far).worstDb - -80.0) < 0.1);
    CHECK (! test::compare (a, far).passes (test::nullBarDb));
    CHECK (test::compare (a, far).passes (-60.0));

    const auto shorter = test::compare (a, { 0.1f, -0.2f });
    CHECK (! shorter.sameLength);
    CHECK (! shorter.passes (0.0));
}

TEST_CASE ("Readings in double compare the same way as float samples")
{
    const std::vector<double> a { 0.1, -0.2, 0.3 };
    CHECK (test::compare (a, a) == test::Comparison { .exact = true });
    // A difference below float's precision still counts: double readings compare in double.
    auto near = a;
    near[1] += 1.0e-9;
    const auto close = test::compare (a, near);
    CHECK_FALSE (close.exact);
    CHECK (std::abs (close.worstDb - -180.0) < 0.1);
    CHECK (close.passes (test::nullBarDb));
    const auto shorter = test::compare (a, std::vector<double> { 0.1, -0.2 });
    CHECK_FALSE (shorter.sameLength);
    CHECK_FALSE (shorter.passes (test::nullBarDb));
}

TEST_CASE ("A render is stored interleaved, and reads back bit for bit")
{
    CHECK (test::interleaved ({ { 1.0f, 2.0f }, { -1.0f, -2.0f } }) == std::vector<float> { 1.0f, -1.0f, 2.0f, -2.0f });
    CHECK (test::interleaved ({}).empty());

    const ScratchFolder folder ("round-trip");
    const auto samples = test::interleaved (test::noise (2, 1000, 9));
    REQUIRE (test::writeRender (folder.path / "noise.raw", samples));
    CHECK (fs::file_size (folder.path / "noise.raw") == samples.size() * sizeof (float));
    CHECK (test::readRender (folder.path / "noise.raw") == samples);
    CHECK (test::readRender (folder.path / "missing.raw").empty());
}

TEST_CASE ("A render tool writes every render, and its null check passes a tree against itself")
{
    const ScratchFolder folder ("tool");
    const auto ref = folder.path / "ref", tree = folder.path / "tree";
    REQUIRE (tool (renders(), { "render", ref.string() }) == 0);
    REQUIRE (tool (renders(), { "render", tree.string() }) == 0);
    CHECK (fs::exists (ref / "noise-48000.raw"));
    CHECK (test::readRender (ref / "quieter-48000.raw") == renders()[1].render());
    CHECK (tool (renders(), { "compare", tree.string(), ref.string() }) == 0);

    SECTION ("a render over the bar fails")
    {
        REQUIRE (tool (renders (0.6f), { "render", tree.string() }) == 0);
        CHECK (tool (renders (0.6f), { "compare", tree.string(), ref.string() }) == 1);
    }
    SECTION ("a render under the bar passes")
    {
        REQUIRE (tool (renders (std::nextafter (0.5f, 1.0f)), { "render", tree.string() }) == 0);
        CHECK (tool (renders (std::nextafter (0.5f, 1.0f)), { "compare", tree.string(), ref.string() }) == 0);
    }
    SECTION ("a render the reference hasn't is new, and passes")
    {
        auto more = renders();
        more.push_back ({ "louder-48000.raw", [] { return test::interleaved (test::noise (2, 4800, 2)); } });
        REQUIRE (tool (more, { "render", tree.string() }) == 0);
        CHECK (tool (more, { "compare", tree.string(), ref.string() }) == 0);
    }
    SECTION ("a render the reference has and the tree's list hasn't fails")
    {
        auto fewer = renders();
        fewer.pop_back();
        CHECK (tool (fewer, { "compare", tree.string(), ref.string() }) == 1);
    }
    SECTION ("a render of another length fails")
    {
        auto longer = renders();
        longer[0].render = [] { return test::interleaved (test::noise (2, 4801, 1)); };
        REQUIRE (tool (longer, { "render", tree.string() }) == 0);
        CHECK (tool (longer, { "compare", tree.string(), ref.string() }) == 1);
    }
    SECTION ("a reference folder that isn't there fails")
    {
        CHECK (tool (renders(), { "compare", tree.string(), (folder.path / "nowhere").string() }) == 1);
    }
}

TEST_CASE ("A render tool asked for something else prints its usage and exits 2")
{
    CHECK (tool (renders(), {}) == 2);
    CHECK (tool (renders(), { "render" }) == 2);
    CHECK (tool (renders(), { "compare", "a" }) == 2);
    CHECK (tool (renders(), { "null", "a", "b" }) == 2);
}
