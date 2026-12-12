#pragma once

// New in plugkit, lifted from comp1's tests/render/ (Compare.h and RenderTool.cpp, comp1 at 1b33045): render checks, a
// plugin's fixed, seeded scenes rendered through its engine and compared sample for sample against stored renders (a
// reference build's, for a null check). A plugin lists its renders and hands them to runRenderTool, its render tool's
// main; its own test runs the same list. Plain C++, no JUCE.

#include "plugkit/test/Signals.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <set>
#include <string>
#include <vector>

namespace plugkit::test
{

// How a render compares with a stored one: bit-identical is exact; otherwise the worst sample deviation, in dBFS.
struct Comparison
{
    bool exact = false;
    bool sameLength = true;
    double worstDb = -std::numeric_limits<double>::infinity(); // 20 log10 of the largest |a - b|

    // Within the bar: the same length, and exact or every sample within barDb of the other side's.
    bool passes (double barDb) const { return sameLength && (exact || worstDb <= barDb); }

    bool operator== (const Comparison&) const = default;
};

namespace detail
{
template <typename Sample>
Comparison compare (const std::vector<Sample>& a, const std::vector<Sample>& b)
{
    if (a.size() != b.size())
        return { .exact = false, .sameLength = false, .worstDb = std::numeric_limits<double>::infinity() };
    double worst = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i)
        worst = std::max (worst, std::abs (static_cast<double> (a[i]) - static_cast<double> (b[i])));
    if (worst == 0.0)
        return { .exact = true };
    return { .exact = false, .sameLength = true, .worstDb = 20.0 * std::log10 (worst) };
}
} // namespace detail

inline Comparison compare (const std::vector<float>& a, const std::vector<float>& b) { return detail::compare (a, b); }

// Readings kept in double, such as a detector's levels, compare the same way.
inline Comparison compare (const std::vector<double>& a, const std::vector<double>& b) { return detail::compare (a, b); }

// The null check's bar: a deviation under it is far below anything audible, and above the last-bit differences a
// change that only reorders arithmetic makes.
inline constexpr double nullBarDb = -120.0;

// audio's channels interleaved, sample by sample, as a render is stored.
inline std::vector<float> interleaved (const Channels& audio)
{
    std::vector<float> out;
    if (audio.empty())
        return out;
    const auto length = audio.front().size();
    out.reserve (length * audio.size());
    for (std::size_t i = 0; i < length; ++i)
        for (const auto& channel : audio)
            out.push_back (channel[i]);
    return out;
}

// A stored render: raw 32-bit floats in the machine's byte order, as both sides of a null check build on one machine.
inline bool writeRender (const std::filesystem::path& file, const std::vector<float>& samples)
{
    std::ofstream out (file, std::ios::binary);
    out.write (reinterpret_cast<const char*> (samples.data()), static_cast<std::streamsize> (samples.size() * sizeof (float)));
    return static_cast<bool> (out);
}

// A stored render as writeRender wrote it; empty when the file can't be read. A trailing part-sample is dropped.
inline std::vector<float> readRender (const std::filesystem::path& file)
{
    std::ifstream in (file, std::ios::binary);
    const std::vector<char> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    std::vector<float> samples (bytes.size() / sizeof (float));
    std::copy (bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t> (samples.size() * sizeof (float)), reinterpret_cast<char*> (samples.data()));
    return samples;
}

// One render a plugin's render tool writes and compares: its file's name, ending ".raw" (a scene at a sample rate,
// say "defaults-48000.raw"), and how to render it, interleaved.
struct Render
{
    std::string file;
    std::function<std::vector<float>()> render;
};

// Writes every render into dir; 0 when all were written, 1 otherwise. name is the tool's, for its messages.
inline int writeRenders (const char* name, const std::vector<Render>& renders, const std::filesystem::path& dir)
{
    std::filesystem::create_directories (dir);
    int written = 0;
    for (const auto& r : renders)
    {
        if (! writeRender (dir / r.file, r.render()))
        {
            std::fprintf (stderr, "%s: couldn't write %s\n", name, (dir / r.file).string().c_str());
            return 1;
        }
        ++written;
    }
    std::printf ("%d renders in %s\n", written, dir.string().c_str());
    return 0;
}

// Compares each render's file in dir with refDir's, printing its worst deviation in dBFS, or "exact"; 1 above the bar,
// on a length that differs, or on a render in refDir missing from the list; 0 otherwise. A render refDir hasn't is
// "new" and passes.
inline int compareRenders (const std::vector<Render>& renders,
                           const std::filesystem::path& dir,
                           const std::filesystem::path& refDir,
                           double barDb = nullBarDb)
{
    if (! std::filesystem::is_directory (refDir))
    {
        std::printf ("%s: no such folder\n\nNull check failed\n", refDir.string().c_str());
        return 1;
    }
    bool failed = false;
    std::set<std::string> seen;
    for (const auto& r : renders)
    {
        seen.insert (r.file);
        std::printf ("%-40s  ", r.file.c_str());
        if (! std::filesystem::exists (refDir / r.file))
        {
            std::printf ("new\n");
            continue;
        }
        const auto comparison = compare (readRender (dir / r.file), readRender (refDir / r.file));
        if (! comparison.sameLength)
            std::printf ("FAIL: lengths differ\n");
        else if (comparison.exact)
            std::printf ("exact\n");
        else
            std::printf ("%7.1f dBFS%s\n", comparison.worstDb, comparison.passes (barDb) ? "" : "  FAIL: above the bar");
        failed = failed || ! comparison.passes (barDb);
    }
    for (const auto& entry : std::filesystem::directory_iterator (refDir))
    {
        const auto file = entry.path().filename().string();
        if (entry.path().extension() == ".raw" && seen.count (file) == 0)
        {
            std::printf ("%-40s  FAIL: missing from this tree\n", file.c_str());
            failed = true;
        }
    }
    std::printf ("\n%s\n", failed ? "Null check failed" : "Null check passed");
    return failed ? 1 : 0;
}

// A plugin's render tool's main, for its null check:
//
//   <name> render <dir>            writes every render into <dir>
//   <name> compare <dir> <ref dir> compares <dir>'s renders with <ref dir>'s (compareRenders)
//
// Returns the exit code: 0 when it passed, 1 when it failed, 2 on a usage error.
inline int runRenderTool (const char* name, const std::vector<Render>& renders, int argc, char** argv, double barDb = nullBarDb)
{
    const std::string command = argc > 1 ? argv[1] : "";
    if (command == "render" && argc == 3)
        return writeRenders (name, renders, argv[2]);
    if (command == "compare" && argc == 4)
        return compareRenders (renders, argv[2], argv[3], barDb);
    std::fprintf (stderr, "usage: %s render <dir> | compare <dir> <ref dir>\n", name);
    return 2;
}

} // namespace plugkit::test
