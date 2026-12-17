#pragma once

#include "GalleryProcessor.h"
#include "plugkit/BandResponse.h"
#include "plugkit/TransferCurve.h"
#include "plugkit/ui/eq/EqHost.h"
#include "plugkit/ui/EditHistory.h"
#include <array>
#include <cmath>

namespace gallery::preview
{
// Comp1's CompactView slot table and engine Style defaults. Each curve passes
// through 0 dB / 1:1 at 0% and -18 dB at 50%, interpolating inverse ratio.
struct CompressorStyle
{
    const char *primaryA, *secondaryA, *primaryB, *secondaryB;
    float midRatio, endThreshold, endRatio, knee, attack, release;
    bool automatic;
};
inline constexpr std::array<CompressorStyle, 8> compressorStyles {{
    { "attack", "knee", "release", "auto_release", 4, -36, 8, 6, 10, 100, false },
    { "attack", "hp_on", "release", "auto_release", 4, -36, 10, 3, 10, 100, false },
    { "attack", "comp_colour", "release", "hold", 4, -28, 20, 3, 0.5f, 50, false },
    { "comp_colour", "comp_range", "detect_low", "hp_on", 3, -42, 6, 12, 10, 100, false },
    { "gate_threshold", "gate_on", "release", "auto_release", 3, -36, 6, 6, 10, 100, true },
    { "attack", "knee", "release", "auto_release", 4, -36, 8, 6, 10, 100, false },
    { "attack", "hp_on", "release", "auto_release", 2, -30, 4, 6, 30, 100, true },
    { "attack", "hold", "drive", "saturation", 4, -30, 10, 3, 5, 50, false }
}};

struct Compressor final : plugkit::ui::eq::EqHost
{
    explicit Compressor (GalleryProcessor& p) : processor (p), history (p), bands (p.parameterState(), 3, idFor)
    {
        bands.setFixed (1, { .inUse = true, .shape = plugkit::Shape::LowCut, .q = 0.7071 });
        bands.setFixed (2, { .inUse = true, .shape = plugkit::Shape::Bell });
        bands.setFixed (3, { .inUse = true, .shape = plugkit::Shape::HighCut, .q = 0.7071 });
    }
    static juce::String idFor (int slot, const juce::String& field)
    {
        namespace f = plugkit::ui::eq::field;
        if (slot == 2 && (field == f::gain || field == f::q || field == f::frequency))
            return "band3_" + field;
        if (field == f::frequency) return slot == 1 ? "detect_low" : "detect_high";
        if (field == f::bypass) return slot == 1 ? "hp_bypass" : slot == 2 ? "band3_bypass" : "lp_bypass";
        return {};
    }
    plugkit::ui::EditHistory& editHistory() override { return history; }
    int displayRangeDb() const override { return 30; }
    double sampleRate() const override { return 48000; }
    double value (const char* id) const
    {
        auto& p = processor.parameter (id);
        return p.convertFrom0to1 (p.getValue());
    }
    plugkit::dynamics::Curve curve() const
    {
        return { value ("threshold"), 1 / value ("ratio"), value ("knee"), value ("comp_range") };
    }
    void follow (float amount)
    {
        const auto& style = compressorStyles.at (static_cast<size_t> (juce::roundToInt (value ("comp_style"))));
        const float t = (amount - 50) / 50;
        const float middle = 1 / style.midRatio;
        processor.set ("threshold", -18 + t * (t < 0 ? -18 : style.endThreshold + 18));
        processor.set ("ratio", 1 / (middle + t * (t < 0 ? middle - 1 : 1 / style.endRatio - middle)));
    }
    void select (size_t index)
    {
        const auto& s = compressorStyles.at (index);
        processor.set ("knee", s.knee);
        processor.set ("attack", s.attack);
        processor.set ("release", s.release);
        processor.set ("hold", 0);
        processor.set ("auto_release", s.automatic ? 1 : 0);
        processor.set ("comp_range", 60);
        processor.set ("comp_colour", 100);
        processor.set ("gate_on", index == 4 ? 1 : 0);
        processor.set ("comp", 50);
    }
    double response (double hz) const
    {
        double db = 0;
        for (int i = 1; i <= 3; ++i)
        {
            auto band = bands.read (i).eq;
            if (! band.bypass)
                db += plugkit::bandResponseDb (band, hz, sampleRate());
        }
        return db;
    }
    // Sweep a synthetic detector tone through the real band responses.
    double advance (double seconds)
    {
        phase = std::fmod (phase + seconds, 8.0);
        const double hz = 50 * std::pow (240, phase / 8);
        const double db = -21 + 15 * std::sin (phase * 4.7) + response (hz);
        const double level = juce::jlimit (-80.0, 0.0, db);
        const auto target = plugkit::dynamics::gainReduction (level, curve());
        if (target >= reduction)
            hold = value ("hold") / 1000;
        else if (hold > 0)
        {
            const double held = std::min (hold, seconds);
            seconds -= held;
            hold -= held;
        }
        const auto ms = target >= reduction ? value ("attack") : value ("release") * (value ("auto_release") > 0.5 ? 2 : 1);
        reduction += (target - reduction) * (1 - std::exp (-1000 * seconds / ms));
        return level;
    }

    GalleryProcessor& processor;
    plugkit::ui::EditHistory history;
    plugkit::ui::eq::BandParameters bands;
    double reduction = 0, phase = 3, hold = 0;
};
}
