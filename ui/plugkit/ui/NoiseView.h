#pragma once

// Display-thread spectrum, provisional capture and accepted noise profile.
// Drive advance from EditorTick. The audio thread only writes TapRings.
// The slow display average never modifies the saved measurement.
#include "AnalyzerSpectrum.h"
#include "GlobalBypassFade.h"
#include "ValueText.h"
#include "display/CachedGradientFill.h"
#include "display/DisplayFades.h"
#include "display/GridLayer.h"
#include "staple/CachedLayer.h"
#include "staple/Fonts.h"
#include "staple/LookAndFeel.h"
#include "staple/Tokens.h"
#include <plugkit/TapRing.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <optional>
#include <span>

namespace plugkit::ui
{
class NoiseView final : public juce::Component
{
public:
    NoiseView()
    {
        setTitle ("Noise spectrum");
        setDescription ("Input and noise in dBFS, 20 Hz to 20 kHz");
    }

    void prepare (double sampleRate)
    {
        if (! std::isfinite (sampleRate) || sampleRate < 8000 || sampleRate > 384000)
            return;
        rate = sampleRate;
        input.prepare (rate, AnalyzerResolution::high);
        scratch.resize (static_cast<size_t> (TapRing<float, 1>::capacityFor (rate)));
        clearProfile();
        setHum (0, 0);
    }

    // A rolling estimate for consumers without a saved measurement. Capture
    // instead reads a separate tap, for example after hum filtering.
    void showRolling()
    {
        average.prepare (rate, AnalyzerResolution::high);
        rolling = true;
        capturing = false;
        repaint();
    }

    void beginCapture()
    {
        provisional.prepare (rate, AnalyzerResolution::high);
        capturing = true;
        repaint();
    }

    void endCapture()
    {
        capturing = false;
        repaint();
    }

    // One-sided calibrated dB bins, including DC and Nyquist. Own the copy
    // so no pointer into the processor survives the call.
    void setProfile (std::span<const float> bins, double sampleRate)
    {
        // A retained measurement can be sent on every tick. Its own copy is
        // already validated. Leaving capture or rolling mode still changes the layer.
        if (! rolling && ! profile.empty() && juce::exactlyEqual (sampleRate, profileRate)
            && std::equal (bins.begin(), bins.end(), profile.begin(), profile.end()))
            return;
        if (bins.size() < 2 || bins.size() > 32769 || ! std::isfinite (sampleRate) || sampleRate < 8000
            || ! std::all_of (bins.begin(), bins.end(), [] (float x) { return std::isfinite (x); }))
            return clearProfile();
        profile.assign (bins.begin(), bins.end());
        profileRate = sampleRate;
        rolling = false;
        repaint();
    }

    // For a producer publishing calibrated frames directly. Size the ring
    // by the frame stride and consume at most its initial capacity per tick.
    struct ProfileRecord
    {
        std::array<float, 2049> db {};
        int count = 0;
        double sampleRate = 0;
    };

    template<int stride>
    void readProfile (TapRing<ProfileRecord, stride>& records)
    {
        ProfileRecord frame;
        for (int n = records.capacity(); n > 0 && records.pop (&frame, 1); --n)
        {
            if (frame.count < 2 || frame.count > int (frame.db.size()))
                clearProfile();
            else
                setProfile ({ frame.db.data(), static_cast<size_t> (frame.count) }, frame.sampleRate);
        }
    }

    void clearProfile()
    {
        profile.clear();
        rolling = capturing = false;
        repaint();
    }

    // Noise covers exactly the labelled band. EQ leaves additional room at both ends.
    static display::DisplayGeometry frequencyAxis (int width)
    {
        return { .width = width, .lowestFrequency = display::majorFrequencies.front(),
                 .highestFrequency = display::majorFrequencies.back() };
    }

    void setHum (double hz, int count, double certainty = -1)
    {
        const auto previousHz = fundamental;
        const auto previousCount = markers;
        const auto previousConfidence = confidenceValue;
        fundamental = std::isfinite (hz) && hz >= display::majorFrequencies.front() && hz <= display::majorFrequencies.back() ? hz : 0;
        markers = fundamental > 0 ? std::clamp (count, 0, std::min (128, int (display::majorFrequencies.back() / fundamental))) : 0;
        confidenceValue.reset();
        if (markers && certainty >= 0 && certainty <= 1)
            confidenceValue = certainty;
        if (previousCount != markers || ! juce::exactlyEqual (previousHz, fundamental) || previousConfidence != confidenceValue)
            repaint();
    }

    std::optional<double> confidence() const { return confidenceValue; }
    int harmonics() const { return markers; }
    double fundamentalHz() const { return fundamental; }
    bool hasOverlay() const { return capturing || rolling || ! profile.empty(); }
    bool isCapturing() const { return capturing; }

    // Only moving traces dirty pixels on an audio tick. Their fill reaches the
    // bottom, but linear power interpolation cannot rise above both adjacent
    // bins. Skip the top third when every live bin is below the -30 dB line.
    juce::Rectangle<int> liveTraceBounds() const
    {
        const auto plot = plotBounds();
        if (plot.isEmpty()) return {};
        const bool reachesTop = input.hasLevelAbove (-30)
                            || ((capturing || rolling) && (capturing ? provisional : average).hasLevelAbove (-30));
        const int top = reachesTop ? plot.getY() : plot.getY() + plot.getHeight() / 3;
        // Preserve the full width for steep joins in the software renderer.
        const auto bounds = getLocalBounds().withTop (top - 4);

        if (! stableGradient) return bounds;

        // Below the lowest moving point both frames have the same gradient.
        // Sample the same vertices as paint, including the two endpoints. The
        // clip must also clear the lowest point of the saved reference.
        const auto axis = frequencyAxis (plot.getWidth());
        double low = 0;
        for (int i = 0; i <= plot.getWidth(); ++i)
        {
            const double hz = axis.frequencyAt (float (i));
            low = std::min (low, inputDb (hz));
            if (hasOverlay())
                low = std::min (low, overlayDb (hz));
            if (low <= floorDb) return bounds;
        }
        // Include stroke and antialiasing on both sides of the old/new union.
        const int bottom = plot.getY() + int (std::ceil (plot.getHeight() * low / floorDb)) + 4;
        return bounds.withBottom (bottom);
    }

    // At most one ringful and one display transform per visible trace.
    // Returns whether this tick requested a repaint. The editor shell repaints
    // its children independently while Global Bypass fades.
    bool advance (TapRing<float, 1>& live, double seconds, TapRing<float, 1>* capture = nullptr)
    {
        if (! input.isPrepared())
            return false;
        // Check both sides of the update so the last frame reaching the floor
        // still draws. A stored profile never moves and capture has its own tap.
        const auto visibleTrace = [&] {
            return input.hasLevelAbove (floorDb) || (rolling && ! capturing && average.hasLevelAbove (floorDb));
        };
        const bool wasVisible = visibleTrace();
        const auto previous = liveTraceBounds();
        bool captureUpdated = false;
        const auto read = [&] (TapRing<float, 1>& ring) {
            return ring.pop (scratch.data(), static_cast<int> (scratch.size()));
        };
        const int n = read (live);
        input.push (scratch.data(), n);
        input.update (seconds, AnalyzerSpeed::veryFast);
        if (capturing && capture)
        {
            const int received = read (*capture);
            if (received > 0)
            {
                captureUpdated = true;
                provisional.push (scratch.data(), received);
                provisional.update (seconds, AnalyzerSpeed::medium);
            }
        }
        else if (rolling && ! capturing)
        {
            average.push (scratch.data(), n);
            average.update (seconds, AnalyzerSpeed::verySlow);
        }
        if (! wasVisible && ! captureUpdated && ! visibleTrace())
            return false;
        repaint (previous.getUnion (liveTraceBounds()));
        return true;
    }

    double inputDb (double hz) const { return input.isPrepared() && hz > 0 && std::isfinite (hz) ? input.levelDb (hz, 0) : -160; }

    double overlayDb (double hz) const
    {
        if (! std::isfinite (hz) || hz <= 0) return -160;
        if (capturing) return provisional.levelDb (hz, 0);
        if (rolling) return average.levelDb (hz, 0);
        if (profile.empty() || hz > profileRate / 2) return -160;
        const double bin = (hz / (profileRate / 2)) * double (profile.size() - 1);
        const auto i = static_cast<size_t> (bin);
        return std::lerp (double (profile[i]), double (profile[std::min (i + 1, profile.size() - 1)]), bin - double (i));
    }

    void paint (juce::Graphics& g) override
    {
        using namespace staple::tokens::colour;
        const auto plot = plotBounds();
        const int left = plot.getX(), width = plot.getWidth(), height = plot.getHeight();
        if (width < 1 || height < 1) return;
        const auto axis = frequencyAxis (width);
        auto x = [&axis, left] (double hz) { return float (left) + axis.xOf (hz); };
        auto y = [=] (double db) { return float (height * std::clamp (db / floorDb, 0.0, 1.0)); };
        g.setFont (staple::captionFont());
        for (int db = 0; db >= floorDb; db -= 15)
        {
            const int row = int (y (db)) + 10;
            g.setColour (gridMajor);
            g.fillRect (left, row, width, 1);
            g.setColour (text3);
            g.drawText (valueText::signedDb (db, { 0, false }), left + width, row - 10, 42, 20, juce::Justification::centredRight);
        }
        for (size_t i = 0; i < display::majorFrequencies.size(); ++i)
        {
            const double hz = display::majorFrequencies[i];
            const int column = juce::roundToInt (x (hz));
            g.setColour (gridMajor);
            g.fillRect (column, 10, 1, height);
            if (! display::showFrequencyLabel (axis, i)) continue;
            g.setColour (text3);
            g.drawText (valueText::frequencyLabel (hz), std::max (0, column - 20), height + 10, 40, 20, juce::Justification::centred);
        }
        g.setColour (text3);
        g.drawText ("Hz", left + width, height + 10, 42, 20, juce::Justification::centredRight);
        // A stored profile is a reference. Only the live traces and
        // confidence reading follow the same bypass fade as the meters.
        const auto origin = display::DisplayFades::originInWindow (*this);
        // Only a device-aligned tile stays identical under a shorter clip.
        // Software switches to a direct gradient when the clip cuts the fill.
        stableGradient = staple::imageScaleFor (g, origin).has_value()
                      && dynamic_cast<juce::LowLevelGraphicsSoftwareRenderer*> (&g.getInternalContext()) == nullptr;
        const auto activity = GlobalBypassFade::signalActivity (*this);
        for (int layer = 0; layer < (hasOverlay() ? 2 : 1); ++layer)
        {
            const float opacity = layer && ! capturing && ! rolling ? 1.0f : activity;
            if (opacity <= 0) continue;
            juce::Path path;
            path.preallocateSpace (3 * (width + 3) + 1);
            for (int i = 0; i <= width; ++i)
            {
                const double hz = axis.frequencyAt (float (i));
                const float row = 10 + y (layer ? overlayDb (hz) : inputDb (hz));
                if (i == 0) path.startNewSubPath (float (left), row);
                else path.lineTo (float (left + i), row);
            }
            const auto ink = layer ? anSc : anLine;
            const float bottom = float (height + 10);
            auto fill = path;
            fill.lineTo (float (left + width), bottom);
            fill.lineTo (float (left), bottom);
            fill.closeSubPath();
            gradients[static_cast<size_t> (layer)].fill (g, fill, (layer ? ink.withAlpha (0.23f) : anFillTop).withMultipliedAlpha (opacity),
                                                        ink.withAlpha (0.01f * opacity), bottom, origin, bottom * 0.45f);
            g.setColour ((layer ? ink : ink.withAlpha (0.78f)).withMultipliedAlpha (opacity));
            g.strokePath (path, juce::PathStrokeType (layer ? 1.45f : 1.15f, juce::PathStrokeType::curved));
        }
        if (! markers || activity <= 0) return;
        const auto marker = staple::LookAndFeel::accent (*this, curveMain).withMultipliedAlpha (activity);
        for (int n = 1; n <= markers; ++n)
        {
            const float column = x (fundamental * n);
            g.setColour (marker.withMultipliedAlpha (0.23f));
            g.fillRect (column, 10.0f, 1.0f, float (height));
            g.setColour (marker);
            g.fillEllipse (column - 2.5f, 10, 5, 5);
        }
        g.setFont (staple::labelFont());
        g.drawText (valueText::frequency (fundamental), std::min (int (x (fundamental)) + 7, width - 50),
                    16, 70, 22, juce::Justification::centredLeft);
        if (confidenceValue && width >= 320)
        {
            const int start = x (fundamental) < 170 ? left + width - 150 : left + 8;
            g.setFont (staple::captionFont());
            g.setColour (text2.withMultipliedAlpha (activity));
            g.drawText ("Confidence", start, 16, 91, 22, juce::Justification::centredLeft);
            g.setColour (text1.withMultipliedAlpha (activity));
            g.drawText (valueText::percent (*confidenceValue * 100), start + 94, 16, 44, 22, juce::Justification::centredRight);
            g.setColour (gridMajor.withMultipliedAlpha (activity));
            g.fillRoundedRectangle (float (start), 44, 138, 3, 1.5f);
            g.setColour (marker);
            g.fillRoundedRectangle (float (start), 44, float (*confidenceValue * 138), 3, 1.5f);
        }
    }

private:
    juce::Rectangle<int> plotBounds() const
    {
        return getLocalBounds().withTrimmedLeft (staple::tokens::layout::outerPadding)
                               .withTrimmedRight (54).withTrimmedTop (10).withTrimmedBottom (20);
    }

    static constexpr int floorDb = -90;
    std::array<display::CachedGradientFill, 2> gradients;
    AnalyzerSpectrum input, average, provisional;
    std::vector<float> scratch, profile;
    double rate = 48000, profileRate = 48000, fundamental = 0;
    int markers = 0;
    bool capturing = false, rolling = false;
    bool stableGradient = false;
    std::optional<double> confidenceValue;
};
} // namespace plugkit::ui
