#pragma once

#include "GalleryProcessor.h"
#include "plugkit/ui/DetectorActions.h"
#include "plugkit/BandResponse.h"
#include "plugkit/TransferCurve.h"
#include "plugkit/ui/eq/EqHost.h"
#include "plugkit/ui/EditHistory.h"
#include "plugkit/ui/EditorTick.h"
#include <array>
#include <limits>
#include <cmath>

namespace gallery::preview
{
// Standalone curve and EQ studies use a synthetic sweep. The editor runs Comp1.
struct Compressor final : plugkit::ui::eq::EqHost
{
    explicit Compressor (GalleryProcessor& p) : processor (p), history (p), bands (p.parameterState(), 3, idFor)
    {
        plugkit::ui::detector::configureCompressorBands (bands, p.parameter ("comp_hp_on"), p.parameter ("comp_band_on"),
            p.parameter ("comp_lp_on"), p.parameter ("comp_band_shape"));
    }
    static juce::String idFor (int slot, const juce::String& field)
    {
        namespace f = plugkit::ui::eq::field;
        if (slot == 2 && (field == f::gain || field == f::q || field == f::frequency))
            return "comp_band_" + field;
        if (field == f::slope && slot != 2) return slot == 1 ? "comp_hp_slope" : "comp_lp_slope";
        if (field == f::frequency) return slot == 1 ? "comp_hp_frequency" : "comp_lp_frequency";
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
        return { value ("comp_threshold"), 1 / value ("ratio"), value ("knee"), std::numeric_limits<double>::infinity() };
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
    static constexpr int bins = 48;
    static double frequencyAt (int i) { return 20 * std::pow (1000.0, static_cast<double> (i) / bins); }
    std::array<double, bins + 1> levels {};
    plugkit::ui::AnalyzerSettings analyzerSettings() const override
    {
        plugkit::ui::AnalyzerSettings settings;
        settings.showPreEq = settings.showSidechain = settings.peakHold = false;
        settings.showPostEq = true;
        return settings;
    }
    int analysisCapacity() const override { return 800; }
    int readAnalysis (plugkit::ui::eq::Tap tap, float* data, int count) override
    {
        if (tap != plugkit::ui::eq::Tap::postEq)
            return 0;
        // Feed each Gallery EQ display the same filtered key at the current frame.
        std::fill_n (data, count, 0.0f);
        for (int i = 0; i <= bins; ++i)
        {
            const double step = juce::MathConstants<double>::twoPi * frequencyAt (i) / sampleRate();
            const double amplitude = std::pow (10, levels[static_cast<size_t> (i)] / 20);
            double angle = phase * sampleRate() * step;
            for (int j = 0; j < count; ++j, angle += step)
                data[j] += static_cast<float> (amplitude * std::sin (angle));
        }
        return count;
    }
    // A simulated source spread over logarithmic bands. Sum the energy after
    // detector filtering, keeping the audible input independent of the cuts.
    double filteredLevel (double db, double hz)
    {
        const std::array filters { bands.read (1).eq, bands.read (2).eq, bands.read (3).eq };
        double dry = 0, wet = 0;
        for (int i = 0; i <= bins; ++i)
        {
            const auto n = static_cast<size_t> (i);
            const double f = frequencyAt (i);
            const double distance = std::log2 (f / hz);
            const double ripple = 4 * std::sin (i * 1.6 + phase * 4) + 3 * std::sin (i * 5.2 - phase * 8);
            const double shape = ripple - std::abs (distance) * 5 - 9;
            double gain = 0;
            for (const auto& band : filters)
                if (! band.bypass)
                    gain += plugkit::bandResponseDb (band, f, sampleRate());
            levels[n] = db + shape + gain;
            dry += std::pow (10, shape / 10);
            wet += std::pow (10, (shape + gain) / 10);
        }
        return db + 10 * std::log10 (wet / dry);
    }
    double advance (double seconds)
    {
        phase = std::fmod (phase + seconds, 8.0);
        input = -21 + 15 * std::sin (phase * 4.7);
        const bool external = value ("comp_key") > 0.5;
        if (external && processor.send() != GalleryProcessor::Send::offbeat) return detector = -80.0;
        const double key = external ? std::max (-80.0, -4.0 - 190 * std::fmod (phase + 0.25, 0.5)) : input;
        return detector = juce::jlimit (-80.0, 0.0, filteredLevel (key, external ? 90.0 : 50 * std::pow (240.0, phase / 8)));
    }

    GalleryProcessor& processor;
    plugkit::ui::EditHistory history;
    plugkit::ui::eq::BandParameters bands;
    double phase = 3, input = -60, detector = -60;
};
}
