#pragma once

#include "GalleryProcessor.h"
#include "CompressorGain.h"
#include "plugkit/Gate.h"
#include "plugkit/Saturation.h"
#include "plugkit/OutputLevelTap.h"
#include "plugkit/ui/OutputLevelSource.h"
#include "plugkit/ui/OutputParameters.h"
#include "plugkit/BandResponse.h"
#include "plugkit/TransferCurve.h"
#include "plugkit/ui/eq/EqHost.h"
#include "plugkit/ui/EditHistory.h"
#include "plugkit/ui/EditorTick.h"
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
    { "comp_attack", "knee", "comp_release", "auto_release", 4, -36, 8, 6, 10, 100, false },
    { "comp_attack", "hp_on", "comp_release", "auto_release", 4, -36, 10, 3, 10, 100, false },
    { "comp_attack", "comp_colour", "comp_release", "comp_hold", 4, -28, 20, 3, 0.5f, 50, false },
    { "comp_colour", "comp_range", "detect_low", "hp_on", 3, -42, 6, 12, 10, 100, false },
    { "gate_threshold", "gate_on", "comp_release", "auto_release", 3, -36, 6, 6, 10, 100, true },
    { "comp_attack", "knee", "comp_release", "auto_release", 4, -36, 8, 6, 10, 100, false },
    { "comp_attack", "hp_on", "comp_release", "auto_release", 2, -30, 4, 6, 30, 100, true },
    { "comp_attack", "comp_hold", "comp_drive", "saturation", 4, -30, 10, 3, 5, 50, false }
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
        processor.set ("comp_attack", s.attack);
        processor.set ("comp_release", s.release);
        processor.set ("comp_hold", 0);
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
        processor.set ("comp_attack", p.attack);
        processor.set ("comp_hold", 0);
        processor.set ("comp_release", p.release);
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
    juce::Component::SafePointer<juce::Button> listen;
    bool auditioning() const
    {
        auto* button = listen.getComponent();
        return button && button->isShowing() && button->getState() == juce::Button::buttonDown && value ("bypass") < 0.5;
    }

    double outputTrim() const { return value ("output_gain") + makeupDb(); }

    double makeupDb() const
    {
        if (auditioning() || value ("auto_gain") < 0.5) return 0;
        return makeup::estimateDb (curve(), { value ("comp_attack"), value ("comp_release"), value ("comp_hold"),
                                                     value ("auto_release") > 0.5, static_cast<size_t> (juce::roundToInt (value ("comp_style"))) });
    }

    // Comp1 defaults to Pre. The simulated detection level already includes
    // the detector EQ, so feed it through GateStage with a flat key filter.
    double gateLoss (double seconds, double keyDb)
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
        const float key = static_cast<float> (plugkit::decibelsToGain (std::max (-100.0, keyDb)));
        const int runs = std::max (1, juce::roundToInt (seconds * 48000 / plugkit::runSamples));
        for (int i = 0; i < runs; ++i)
        {
            block.fill (key);
            gate.startRun();
            gate.process ({ &channel, 1, plugkit::runSamples }, nullptr, [] (double) {});
        }
        return -plugkit::gainToDecibels (block.back() / key);
    }
    std::array<double, 2> inputBalance (bool bypass) const
    {
        const double pan = bypass ? 0.0 : value ("input_pan") / 100.0;
        return { std::min (1.0, 1.0 - pan), std::min (1.0, 1.0 + pan) };
    }

    double advance (double seconds)
    {
        phase = std::fmod (phase + seconds, 24.0);
        const auto [rawDb, hz] = signal();
        const bool bypass = value ("bypass") > 0.5;
        const auto [left, right] = inputBalance (bypass);
        const double balance = rightBalance();
        const double rightPeak = right * std::hypot (balance, 0.28);
        const double peakBalance = std::max (left, rightPeak);
        // Keep the input meter on the same post-trim peak as the internal detector.
        inputOffsetDb = bypass ? 0 : value ("input_gain") + plugkit::gainToDecibels (peakBalance);
        const double db = rawDb + inputOffsetDb;
        input = db;
        // An independent 120 BPM kick drives the detector without replacing the track.
        const bool external = value ("comp_key") > 0.5;
        const double key = external ? std::max (-80.0, -4.0 - 190 * std::fmod (phase + 0.25, 0.5)) : db;
        const double frequency = external ? 90.0 : hz;
        detector = juce::jlimit (-80.0, 0.0, source < 0 && ! external ? db + response (hz) : filteredLevel (key, frequency));
        const bool before = value ("saturation") > 0.5 && value ("comp_position") < 0.5;
        const double drive = plugkit::decibelsToGain (value ("comp_drive"));
        const double peak = plugkit::decibelsToGain (db);
        const int placement = juce::roundToInt (value ("comp_placement"));
        if (bypass)
        {
            rightHold = rightReduction = hold = reduction = gateReduction = 0;
            gateRunning = false;
            output = input;
            return detector;
        }
        const bool gateAfter = value ("comp_gate_position") > 0.5;
        gateReduction = gateAfter ? 0 : gateLoss (seconds, detector);
        detector -= gateReduction;
        // Use the same panned carrier and quadrature component as the stereo meter.
        if (! external)
        {
            const double selected = placement == 0 ? 1.0
                : std::hypot (left + right * (placement == 1 ? balance : -balance), right * 0.28) * 0.5 / peakBalance;
            detector += plugkit::gainToDecibels (selected);
            const double driven = peak * selected * drive * plugkit::decibelsToGain (-gateReduction);
            if (before && driven > 1)
                detector += plugkit::gainToDecibels (plugkit::saturation::shape (driven) / driven);
        }
        const auto settings = curve();
        const double attack = value ("comp_attack"), release = value ("comp_release") * (value ("auto_release") > 0.5 ? 2 : 1);
        auto follow = [&] (double level, double& loss, double& remaining) {
            const auto target = plugkit::dynamics::gainReduction (level, settings);
            double elapsed = seconds;
            if (target >= loss)
                remaining = value ("comp_hold") / 1000;
            else
            {
                const double held = std::min (remaining, elapsed);
                elapsed -= held;
                remaining -= held;
            }
            loss += (target - loss) * (1 - std::exp (-1000 * elapsed / (target >= loss ? attack : release)));
        };
        if (placement == 0 && ! external && value ("comp_link") < 100)
        {
            const double link = value ("comp_link") / 100;
            const auto linked = [&] (double channel) {
                return detector + plugkit::gainToDecibels (std::max (1.0e-6, std::lerp (channel / peakBalance, 1.0, link)));
            };
            follow (linked (left), reduction, hold);
            follow (linked (rightPeak), rightReduction, rightHold);
        }
        else
        {
            follow (detector, reduction, hold);
            rightReduction = reduction;
            rightHold = hold;
        }
        if (gateAfter)
            gateReduction = gateLoss (seconds, external ? detector : detector - reduction);
        const double dry = plugkit::decibelsToGain (gateAfter ? 0 : -gateReduction);
        const double wet = plugkit::decibelsToGain (makeupDb() - gateReduction - reduction);
        output = input + plugkit::gainToDecibels (std::lerp (dry, wet, value ("mix") / 100)) + value ("output_gain");
        return detector;
    }

    double rightBalance() const { return 0.62 + 0.24 * std::sin (phase * 2.5); }
    double inputOffsetDb = 0, rightReduction = 0, rightHold = 0;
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

// A silent 5 ms carrier block per envelope step. Use the same waves for all
// three views so changing view cannot change the compressor or meter clock.
struct CompressorOutput final : plugkit::ui::OutputLevelSource
{
    explicit CompressorOutput (Compressor& c) : model (c), reader (c.processor.parameterState())
    {
        stage.prepare (48000, 2);
        for (auto& tap : taps) tap.prepare (48000);
    }

    // Comp1 Style.h and Colour.h. Each 5 ms preview block holds the
    // reduction steady, with independent residuals for the two channels.
    struct Colour
    {
        double weight = 0, drive = 1;
        plugkit::saturation::AntiAliased residual {};
        double apply (double sample)
        {
            if (weight <= 0) return sample;
            return sample + weight * residual.process (sample * drive) / drive;
        }
    };

    Colour colourFor (double reduction) const
    {
        struct Mapping { double weight, driveDb; };
        constexpr Mapping clean { 0, 1 }, vca { 0.11, 5 }, fet { 0.25, 4 }, opto { 0.075, 5 };
        constexpr std::array<Mapping, 8> styles { clean, vca, fet, opto, clean, opto, vca, fet };
        const auto mapping = styles.at (static_cast<size_t> (juce::roundToInt (model.value ("comp_style"))));
        const auto weight = mapping.weight * -std::expm1 (-reduction / 10) * model.value ("comp_colour") / 100;
        if (weight <= 0) return {};
        const auto driveDb = 24 * -std::expm1 (-reduction / mapping.driveDb) - 18 - model.value ("comp_threshold");
        return { weight, plugkit::decibelsToGain (driveDb) };
    }

    void render()
    {
        const bool bypass = model.value ("bypass") > 0.5;
        const bool saturate = ! bypass && model.value ("saturation") > 0.5;
        const bool before = model.value ("comp_position") < 0.5;
        const double drive = plugkit::decibelsToGain (model.value ("comp_drive"));
        const int placement = juce::roundToInt (model.value ("comp_placement"));
        const bool audition = model.auditioning();
        const auto [leftBalance, rightBalance] = model.inputBalance (bypass || audition);
        const double level = model.input - model.inputOffsetDb + (bypass ? 0.0 : model.value ("input_gain"));
        const double amplitude = plugkit::decibelsToGain (audition ? model.detector : level);
        const double mix = model.value ("mix") / 100.0;
        const double makeupGain = plugkit::decibelsToGain (model.makeupDb());
        const double gate = plugkit::decibelsToGain (-model.gateReduction);
        const bool gateAfter = model.value ("comp_gate_position") > 0.5;
        const double leftGain = plugkit::decibelsToGain (-model.reduction);
        const double rightGain = plugkit::decibelsToGain (-model.rightReduction);
        const double balance = model.rightBalance();
        auto leftColour = colourFor (model.reduction);
        auto rightColour = colourFor (model.rightReduction);
        auto process = [=] (double sample, double gain, Colour& colour) {
            if (saturate && before) sample = plugkit::saturation::shape (sample * drive) / drive;
            sample = colour.apply (sample * gain);
            if (saturate && ! before) sample = plugkit::saturation::shape (sample * drive) / drive;
            return gateAfter ? sample * gate : sample;
        };
        constexpr int count = 240;
        std::array<float, count> left, right;
        for (int i = 0; i < count; ++i)
        {
            const double angle = juce::MathConstants<double>::twoPi * i / count;
            double l = amplitude * std::sin (angle);
            double r = balance * l + amplitude * 0.28 * std::cos (angle);
            const double pre = ! gateAfter && ! audition && ! bypass ? gate : 1.0;
            const double dryLeft = l *= pre * leftBalance;
            const double dryRight = r *= pre * rightBalance;
            if (audition)
            {
                if (placement != 0) r = placement == 1 ? l : -l;
            }
            else if (! bypass && placement == 0)
            {
                l = process (l, leftGain, leftColour);
                r = process (r, rightGain, rightColour);
            }
            else if (! bypass)
            {
                double mid = (l + r) * 0.5, side = (l - r) * 0.5;
                if (placement == 1) mid = process (mid, leftGain, leftColour);
                else side = process (side, leftGain, leftColour);
                l = mid + side;
                r = mid - side;
            }
            if (! bypass && ! audition)
            {
                l = std::lerp (dryLeft, l * makeupGain, mix);
                r = std::lerp (dryRight, r * makeupGain, mix);
            }
            left[static_cast<size_t> (i)] = static_cast<float> (l);
            right[static_cast<size_t> (i)] = static_cast<float> (r);
        }
        const auto settings = reader.read();
        stage.setSettings (bypass ? plugkit::OutputSettings {} : settings, 0, true);
        float* channels[] { left.data(), right.data() };
        stage.process ({ channels, 2, count });
        float peak = 0;
        for (size_t ch = 0; ch < 2; ++ch)
        {
            taps[ch].process (channels[ch], count);
            for (float v : ch == 0 ? left : right)
            {
                peak = std::max (peak, std::abs (v));
                if (std::abs (v) > 1) clips[ch] = true;
            }
        }
        model.output = juce::Decibels::gainToDecibels (peak);
    }
    int outputLevelChannels() const override { return 2; }
    plugkit::OutputLevel readOutputLevel (int ch) override { return taps.at (static_cast<size_t> (ch)).read(); }
    bool isClipLit (int ch) const override { return clips.at (static_cast<size_t> (ch)); }
    void clearClipLights() override { clips.fill (false); }
    Compressor& model;
    plugkit::ui::OutputParameterReader reader;
    plugkit::OutputStage stage;
    std::array<plugkit::OutputLevelTap, 2> taps;
    std::array<bool, 2> clips {};
};

// Keep the envelopes and stereo meter on one clock, independent of the view.
struct CompressorFeed final : plugkit::ui::EditorTick::Client
{
    CompressorFeed (juce::Component& owner, CompressorOutput& out) : Client (owner), output (out) {}
    bool isActive() const override { return true; }
    void tick (double seconds) override
    {
        pending += seconds;
        while (pending >= 0.005)
        {
            output.model.advance (0.005);
            output.render();
            pending -= 0.005;
        }
    }
    CompressorOutput& output;
    double pending = 0;
};
}
