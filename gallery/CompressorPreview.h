#pragma once

#include "GalleryProcessor.h"
#include "CompressorGain.h"
#include "plugkit/Gate.h"
#include "plugkit/BandResponse.h"
#include "plugkit/TransferCurve.h"
#include "plugkit/ui/eq/EqHost.h"
#include "plugkit/ui/EditHistory.h"
#include "plugkit/ui/LevelGraph.h"
#include <array>
#include <cmath>
#include <functional>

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
        gate.prepare (48000, 1);
        bands.setFixed (1, { .inUse = true, .shape = plugkit::Shape::LowCut, .q = 0.7071 });
        bands.setFixed (2, { .inUse = true, .shape = plugkit::Shape::Bell });
        bands.setFixed (3, { .inUse = true, .shape = plugkit::Shape::HighCut, .q = 0.7071 });
    }
    static juce::String idFor (int slot, const juce::String& field)
    {
        namespace f = plugkit::ui::eq::field;
        if (slot == 2 && (field == f::gain || field == f::q || field == f::frequency))
            return "band3_" + field;
        if (field == f::slope && slot != 2) return slot == 1 ? "comp_hp_slope" : "comp_lp_slope";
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
        return { value ("comp_threshold"), 1 / value ("ratio"), value ("knee"), value ("comp_range") };
    }
    void follow (float amount)
    {
        const auto& style = compressorStyles.at (static_cast<size_t> (juce::roundToInt (value ("comp_style"))));
        const float t = (amount - 50) / 50;
        const float middle = 1 / style.midRatio;
        processor.set ("comp_threshold", -18 + t * (t < 0 ? -18 : style.endThreshold + 18));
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
        processor.set ("gate_threshold", -40);
        processor.set ("comp", 50);
    }
    // Starting points for auditioning the UI. Keep the user's threshold and
    // avoid the style default callback re-linking the macro during the change.
    struct Profile
    {
        int style;
        float ratio, attack, release, knee, highPass, bell, boost;
    };
    static constexpr std::array<Profile, 5> profiles {{
        { 4, 3, 7, 115, 8, 85, 2200, 1.5f },
        { 3, 4, 22, 190, 10, 32, 110, 0 },
        { 5, 3.5f, 14, 105, 6, 100, 1200, 0 },
        { 7, 5, 24, 65, 3, 65, 900, 0 },
        { 6, 2, 30, 180, 8, 95, 700, 0 }
    }};
    void chooseSource (size_t index)
    {
        const auto& p = profiles.at (index);
        const juce::ScopedValueSetter<bool> changing (loadingSource, true);
        processor.set ("comp_style", static_cast<float> (p.style));
        processor.set ("comp_follow", 0);
        processor.set ("gate_on", p.style == 4 ? 1 : 0);
        processor.set ("gate_threshold", -40);
        gateRunning = false;
        processor.set ("ratio", p.ratio);
        processor.set ("knee", p.knee);
        processor.set ("attack", p.attack);
        processor.set ("hold", 0);
        processor.set ("release", p.release);
        processor.set ("auto_release", compressorStyles[static_cast<size_t> (p.style)].automatic ? 1 : 0);
        processor.set ("comp_range", 60);
        processor.set ("hp_bypass", 0);
        processor.set ("detect_low", p.highPass);
        processor.set ("detect_high", 14000);
        processor.set ("lp_bypass", 0);
        processor.set ("band3_frequency", p.bell);
        processor.set ("band3_gain", p.boost);
        processor.set ("band3_q", 1.2f);
        processor.set ("band3_bypass", 0);
        hold = reduction = 0;
        source = static_cast<int> (index);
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
    // Generated envelopes and detector frequencies, one for each source.
    std::pair<double, double> signal() const
    {
        const double beat = std::fmod (phase, 0.375);
        switch (source)
        {
            case 0: return { -22 + 7 * std::sin (phase * 4.1) + 5 * std::sin (phase * 11) + 2 * std::cos (phase * 54)
                             - 12 * std::exp (-std::pow ((std::fmod (phase, 1.5) - 1.32) / 0.105, 2)), 420 + 185 * std::sin (phase * 7) };
            case 1: return { -19 + 8 * std::exp (-8 * beat) - 16 * beat + 2 * std::sin (phase * 3), 64 + 32 * std::sin (phase * 3) };
            case 2: return { -26 + 17 * std::exp (-8 * beat) + 4 * std::cos (phase * 7) + std::sin (phase * 87), 540 + 260 * std::sin (phase * 3) };
            case 3: return { -38 + 34 * std::exp (-22 * beat) + 7 * std::sin (phase * 17), beat < 0.08 ? 100.0 : 2300.0 };
            case 4: return { -15 + 6 * std::exp (-13 * beat) + 2 * std::cos (phase * 6) + std::sin (phase * 71), 260 };
            default: return { -21 + 15 * std::sin (phase * 4.7), 50 * std::pow (240, phase / 8) };
        }
    }
    static constexpr int bins = 48;
    static double frequencyAt (int i) { return 20 * std::pow (1000.0, static_cast<double> (i) / bins); }
    std::array<double, bins + 1> levels {};
    plugkit::ui::AnalyzerSettings analyzerSettings() const override
    {
        plugkit::ui::AnalyzerSettings settings;
        settings.showPostEq = settings.peakHold = false;
        return settings;
    }
    int analysisCapacity() const override { return 800; }
    int readAnalysis (plugkit::ui::eq::Tap tap, float* data, int count) override
    {
        if (tap != plugkit::ui::eq::Tap::preEq || source < 0)
            return 0;
        // Feed each Gallery EQ display the same pre-filter preview at the current frame.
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
            const double shape = ripple - std::abs (distance) * (source == 1 ? 9 : 5) - 9;
            levels[n] = db + shape;
            double gain = 0;
            for (const auto& band : filters)
                if (! band.bypass)
                    gain += plugkit::bandResponseDb (band, f, sampleRate());
            dry += std::pow (10, shape / 10);
            wet += std::pow (10, (shape + gain) / 10);
        }
        return db + 10 * std::log10 (wet / dry);
    }
    double outputTrim() const
    {
        const auto gain = value ("output_gain");
        if (value ("auto_gain") < 0.5) return gain;
        return gain + makeup::estimateDb (curve(), { value ("attack"), value ("release"), value ("hold"),
                                                     value ("auto_release") > 0.5, static_cast<size_t> (juce::roundToInt (value ("comp_style"))) });
    }

    // Comp1 defaults to Pre. The simulated detection level already includes
    // the detector EQ, so feed it through GateStage with a flat key filter.
    double gateLoss (double seconds)
    {
        using namespace plugkit::dynamics;
        if (value ("gate_on") < 0.5)
        {
            gateRunning = false;
            return 0;
        }
        GateSettings settings;
        settings.on = true;
        settings.thresholdDb = value ("gate_threshold");
        settings.rangeDb = value ("comp_gate_range");
        settings.attackMs = value ("comp_gate_attack");
        settings.holdMs = value ("comp_gate_hold");
        settings.releaseMs = value ("comp_gate_release");
        gate.setSettings (settings, DetectionSource::Internal, {}, ! gateRunning);
        gateRunning = true;
        std::array<float, plugkit::runSamples> block;
        float* channel = block.data();
        const float key = static_cast<float> (plugkit::decibelsToGain (detector));
        const int runs = std::max (1, juce::roundToInt (seconds * 48000 / plugkit::runSamples));
        for (int i = 0; i < runs; ++i)
        {
            block.fill (key);
            gate.startRun();
            gate.process ({ &channel, 1, plugkit::runSamples }, nullptr, [] (double) {});
        }
        return -plugkit::gainToDecibels (block.back() / key);
    }
    double advance (double seconds)
    {
        phase = std::fmod (phase + seconds, 24.0);
        const auto [db, hz] = signal();
        input = db;
        // An independent 120 BPM kick drives the detector without replacing the track.
        const bool external = value ("comp_key") > 0.5;
        const double key = external ? std::max (-80.0, -4.0 - 190 * std::fmod (phase + 0.25, 0.5)) : db;
        const double frequency = external ? 90.0 : hz;
        detector = juce::jlimit (-80.0, 0.0, source < 0 && ! external ? db + response (hz) : filteredLevel (key, frequency));
        if (value ("bypass") > 0.5)
        {
            hold = reduction = gateReduction = 0;
            gateRunning = false;
            output = input;
            return detector;
        }
        gateReduction = gateLoss (seconds);
        detector -= gateReduction;
        const auto settings = curve();
        const auto target = plugkit::dynamics::gainReduction (detector, settings);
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
        output = input - gateReduction - reduction + outputTrim();
        return detector;
    }

    GalleryProcessor& processor;
    plugkit::ui::EditHistory history;
    plugkit::ui::eq::BandParameters bands;
    plugkit::dynamics::GateStage gate;
    bool gateRunning = false;
    double gateReduction = 0;
    bool loadingSource = false;
    int source = -1;
    double reduction = 0, phase = 3, hold = 0, input = -60, detector = -60, output = -60;
};

// One clock for the graph, transfer dot, fader and both meters. Generate a
// sample every 5 ms and hold it over the 16-sample runs the graph consumes.
struct CompressorFeed final : plugkit::ui::LevelHistorySource<plugkit::ui::LevelGraph::Levels>
{
    using Record = plugkit::ui::LevelGraph::Levels;
    explicit CompressorFeed (Compressor& c) : model (c) {}
    void skipLevels() override {}
    int levelHistoryCapacity() const override { return 50; }
    int readLevels (Record* dest, int capacity) override
    {
        for (int i = 0; i < capacity; ++i)
        {
            if (remaining == 0)
            {
                model.advance (0.005);
                if (onOutput) onOutput (model.output);
                remaining = 15;
            }
            dest[i] = { model.input, model.output, model.reduction };
            --remaining;
        }
        return capacity;
    }
    Compressor& model;
    std::function<void (double)> onOutput;
    int remaining = 0;
};
}
