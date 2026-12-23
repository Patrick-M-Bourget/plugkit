#pragma once

#include "StereoOutput.h"
#include "plugkit/Ducker.h"
#include "plugkit/WetGate.h"
#include "plugkit/ui/DelayVisualizer.h"
#include "plugkit/NoteValue.h"
#include "plugkit/Saturation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include "plugkit/ui/SetTogether.h"
#include "plugkit/ui/EditHistory.h"

namespace gallery::preview
{
// Match delay1's four-interval average and logarithmic note selection.
struct DelayTapTempo
{
    std::optional<double> previous;
    std::array<double, 4> intervals {};
    size_t next = 0, count = 0;

    void tap (double seconds, const plugkit::ui::DelayVisualizer::Bindings& bindings, plugkit::ui::EditHistory& history,
              juce::RangedAudioParameter& rightNote, juce::RangedAudioParameter& rightTime)
    {
        const double gap = seconds - previous.value_or (seconds);
        previous = seconds;
        if (gap <= 0 || gap > 2)
        {
            count = next = 0;
            return;
        }
        intervals[next] = gap;
        next = (next + 1) % intervals.size();
        count = std::min (count + 1, intervals.size());
        double mean = 0;
        for (size_t i = 0; i < count; ++i)
            mean += intervals[i] / static_cast<double> (count);

        const auto settings = bindings.read();
        float value = std::clamp (static_cast<float> (1000 * mean), 1.0f, 4000.0f);
        if (settings.sync)
        {
            constexpr int notes = plugkit::ui::DelayVisualizer::noteCount;
            double best = 100;
            for (int i = 0; i < notes; ++i)
            {
                const double duration = plugkit::noteSeconds (plugkit::noteValueAt (i, notes), settings.tempo);
                const double distance = std::abs (std::log (duration / mean));
                if (distance < best)
                {
                    best = distance;
                    value = static_cast<float> (i);
                }
            }
        }
        auto& left = settings.sync ? bindings.note : bindings.milliseconds;
        auto& right = settings.sync ? rightNote : rightTime;
        history.beginTransaction();
        plugkit::ui::setTogether ({ { &left, left.convertTo0to1 (value) }, { &right, right.convertTo0to1 (value) } });
        history.endTransaction();
    }
};

// Silent peak envelopes at the Gallery's display rate. Keep a separate
// delay line per side so changing the right time leaves the left intact.
struct DelayPreview
{
    using Display = plugkit::ui::DelayVisualizer;
    static constexpr int rate = 30;
    static constexpr int capacity = 8 * rate + 1;
    std::array<std::array<double, capacity>, 2> lines {};
    // Track the frequency of the loudest simulated repeat in each slot.
    // This lets pitch affect the next filter pass without synthesising audio.
    std::array<std::array<double, capacity>, 2> frequencies {};
    std::array<double, 2> travel {};
    int change = 0;
    double pitch = 0;
    double inputGainDb = 0, inputPan = 0;

    // Apply the same L/R balance to new sends and the direct carrier. Existing echoes keep ringing.
    std::array<double, 2> inputBalance (bool bypass) const
    {
        const double pan = bypass ? 0.0 : std::clamp (inputPan, -1.0, 1.0);
        return { std::min (1.0, 1.0 - pan), std::min (1.0, 1.0 + pan) };
    }
    bool mirror = false, inLoop = true;
    int cursor = 0;
    std::array<double, 2> echoes {};
    std::array<double, 2> smear {};

    Display::Levels advance (const Display::Bindings& bindings, double inputDb, bool bypass,
                             double driveDb = 0, double diffuse = 0,
                             std::optional<double> sidechainDb = {})
    {
        const auto s = bindings.read();
        const bool single = s.delayMode == Display::DelayMode::single;
        const bool dual = s.delayMode == Display::DelayMode::dual;
        const auto frames = [&] (bool rightChannel) {
            const bool right = dual && rightChannel;
            const auto seconds = s.sync ? plugkit::noteSeconds (right ? s.noteRight : s.noteLeft, s.tempo)
                                        : (right ? s.timeRightMs : s.timeLeftMs) / 1000.0;
            const double offset = single ? s.spreadMs * (rightChannel ? -0.001 : 0.001) : 0.0;
            const double target = std::clamp ((seconds + offset + s.feelMs * 0.001) * rate, 1.0, double (capacity - 1));
            const bool glide = change == 1 || (change == 0 && (s.style == Display::Style::tape || s.style == Display::Style::analog));
            auto& current = travel[rightChannel ? 1 : 0];
            current = glide && current > 0 ? std::lerp (current, target, 0.25) : target;
            return juce::roundToInt (current);
        };
        const auto read = [&] (int channel, int delay) {
            return lines[static_cast<size_t> (channel)][static_cast<size_t> ((cursor + capacity - delay) % capacity)];
        };
        const bool bounce = s.delayMode == Display::DelayMode::pingPong;
        const int left = frames (false), right = frames (true);
        const auto [leftBalance, rightBalance] = inputBalance (bypass);
        if (! bypass) inputDb += inputGainDb;
        const double peakDb = inputDb + plugkit::gainToDecibels (std::max (leftBalance, 0.76 * rightBalance));
        const double keyDb = sidechainDb.value_or (peakDb);
        // Bypass stops the send but the tail (including Freeze) keeps playing.
        const double input = s.freeze || bypass ? 0 : plugkit::decibelsToGain (inputDb);
        auto shifted = [&] (size_t channel, int delay) {
            const double prior = frequencies[channel][static_cast<size_t> ((cursor + capacity - delay) % capacity)];
            const double base = prior > 0 ? prior : 1000.0;
            if (s.freeze || (! inLoop && prior > 0)) return base;
            const double semitones = mirror && channel == 1 ? -pitch : pitch;
            return std::clamp (base * std::exp2 (semitones / 12.0), 20.0, 20000.0);
        };
        const double leftHz = shifted (0, left), rightHz = shifted (1, right);
        // The first echo reaches the meter before the loop stage. Filter and
        // soft-limit only the feedback, bypassing both while frozen.
        // Approximate Drive and Diffuse on the feedback envelope only.
        const double drive = std::pow (10.0, driveDb / 20);
        const auto stage = [&] (double sample, double& tail, double hz) {
            if (s.freeze) return sample;
            const double shaped = plugkit::saturation::shape (sample * bindings.loopGain (hz) * drive) / drive;
            tail = std::lerp (shaped, tail, diffuse * 0.8);
            return tail;
        };
        const double rawLeft = read (0, left), rawRight = read (1, right);
        const double l = stage (rawLeft, smear[0], leftHz), r = stage (rawRight, smear[1], rightHz);
        const auto feedback = s.freeze ? 1.0 : s.feedback;
        const auto at = static_cast<size_t> (cursor);
        const double cross = bounce ? s.cross : 0.0;
        auto write = [&] (size_t ch, double dry, double fromLeft) {
            const double a = l * fromLeft, b = r * (1.0 - fromLeft);
            const double wet = feedback * (a + b);
            lines[ch][at] = std::max (dry, wet);
            frequencies[ch][at] = dry >= wet ? 0.0 : (a >= b ? leftHz : rightHz);
        };
        const double mono = input * (leftBalance + rightBalance) * 0.5;
        write (0, bounce ? (s.startRight ? 0.0 : mono) : input * leftBalance, 1.0 - cross);
        write (1, bounce ? (s.startRight ? mono : 0.0) : input * rightBalance, cross);
        // Echo history is tapped before the early taps, width and wet dynamics.
        const double peak = std::max (rawLeft, rawRight);
        echoes = { rawLeft, rawRight };
        if (s.taps)
        {
            const auto value = [] (const auto& p) { return p.convertFrom0to1 (p.getValue()); };
            const int count = juce::roundToInt (value (bindings.tapCount));
            for (int i = 0; i < count; ++i)
            {
                const auto& tap = bindings.taps[static_cast<size_t> (i)];
                const double fraction = value (*tap.fraction);
                const int offset = std::max (1, juce::roundToInt (left * fraction));
                const double level = value (*tap.level), pan = value (*tap.pan);
                echoes[0] += read (0, offset) * level * std::min (1.0, 1.0 - pan);
                echoes[1] += read (1, offset) * level * std::min (1.0, 1.0 + pan);
            }
        }
        cursor = (cursor + 1) % capacity;
        return { peakDb, keyDb, 20 * std::log10 (std::max (1.0e-5, peak)) };
    }
};

// Turn the display-rate envelopes into silent 48 kHz blocks. Distinct wet
// carriers keep Width audible to the meters even for equal delay times.
struct DelayOutput
{
    explicit DelayOutput (GalleryProcessor& p) : processor (p), output (p)
    {
        gate.prepare (48000, 2);
        ducker.prepare (48000);
    }

    void render (const DelayPreview& delay, const DelayPreview::Display::Bindings& bindings,
                 double inputDb, double keyDb, double mix, double releaseMs, bool bypass)
    {
        using namespace plugkit::dynamics;
        const auto settings = bindings.read();
        const auto read = [this] (const char* id) { return processor.parameterState().getRawParameterValue (id)->load(); };
        const auto hold = gateHoldMs (read ("delay_hold"), read ("delay_hold_sync") > 0.5f,
                                      juce::roundToInt (read ("delay_hold_note")), settings.tempo);
        gate.setSettings (wetGateSettings (settings.gateOn, settings.gateThresholdDb, releaseMs, hold, settings.gateAuto),
                          DetectionSource::External, {}, first);
        DuckerSettings duck;
        duck.depthDb = settings.duck * 24;
        ducker.setSettings (duck, first);
        first = false;
        const bool listen = processor.wetListen.get() && ! bypass;
        const bool external = read ("delay_key") > 0.5f;
        const bool missing = external && processor.send() == GalleryProcessor::Send::disconnected;
        output.begin (bypass, listen);
        const auto [leftBalance, rightBalance] = delay.inputBalance (bypass);
        const double dryLevel = plugkit::decibelsToGain (inputDb + (bypass ? 0.0 : delay.inputGainDb));
        const double keyLevel = external && processor.send() != GalleryProcessor::Send::offbeat ? 0 : plugkit::decibelsToGain (keyDb);
        constexpr int count = plugkit::runSamples, samples = 48000 / DelayPreview::rate;
        static_assert (samples % count == 0);
        for (int start = 0; start < samples; start += count)
        {
            float l[count], r[count], dl[count], dr[count], key[count];
            float* wet[] { l, r };
            float* dry[] { dl, dr };
            float* detector[] { key };
            for (int i = 0; i < count; ++i)
            {
                const double phase = juce::MathConstants<double>::twoPi * (start + i) / samples;
                const double tone = std::sin (phase * 8);
                dl[i] = static_cast<float> (dryLevel * leftBalance * tone);
                dr[i] = static_cast<float> (dryLevel * rightBalance * 0.76 * std::sin (phase * 8 + 0.5));
                key[i] = static_cast<float> (keyLevel * tone);
                const double left = delay.echoes[0] * std::sin (phase * 6);
                const double right = delay.echoes[1] * std::sin (phase * 7);
                const double mid = (left + right) * 0.5, side = (left - right) * 0.5 * settings.width;
                l[i] = static_cast<float> (mid + side);
                r[i] = static_cast<float> (mid - side);
            }
            const plugkit::ConstAudioBlock keyBlock { detector, 1, count };
            gate.startRun();
            ducker.startRun();
            gate.process ({ wet, 2, count }, missing ? nullptr : &keyBlock);
            ducker.process ({ wet, 2, count }, missing ? nullptr : &keyBlock);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < count; ++i)
                    wet[ch][i] = listen ? (external ? key[i] : dry[ch][i]) : static_cast<float> ((bypass ? 1.0 : 1.0 - mix) * dry[ch][i] + mix * wet[ch][i]);
            output.process ({ dry, 2, count }, { wet, 2, count });
        }
    }

    GalleryProcessor& processor;
    StereoOutput output;
    plugkit::dynamics::GateStage gate;
    plugkit::dynamics::Ducker ducker;
    bool first = true;
};
} // namespace gallery::preview
