// New in plugkit: the Loop-filter Response. See LoopFilterResponse.h.

#include "LoopFilterResponse.h"

#include "plugkit/ui/display/AnalyzerLayer.h"
#include "plugkit/ui/display/GridLayer.h"
#include "plugkit/ui/staple/Tokens.h"

#include <algorithm>
#include <cmath>

namespace plugkit::ui
{

namespace
{
// The dB a pass of silence reads, and the step between the Gain lines.
constexpr double silenceDb = -200.0;
constexpr int gainStepDb = 12;
} // namespace

void LoopFilterResponse::setResponse (Response onePass, int passes)
{
    response = onePass ? std::move (onePass) : Response ([] (double) { return 1.0; });
    passCount = std::clamp (passes, 1, mostPasses);
}

void LoopFilterResponse::setSize (int width, int height)
{
    geometry.width = std::max (width, 0);
    geometry.height = std::max (height, 0);
}

float LoopFilterResponse::yOf (double db) const
{
    const auto height = static_cast<double> (geometry.height);
    return static_cast<float> ((topDb - db) / (topDb - bottomDb) * height);
}

double LoopFilterResponse::dbAt (float y) const
{
    const auto height = static_cast<double> (geometry.height);
    return height <= 0.0 ? topDb : topDb - static_cast<double> (y) / height * (topDb - bottomDb);
}

double LoopFilterResponse::passDb (double hz, int pass) const
{
    const double magnitude = std::abs (response (hz));
    if (! (magnitude > 0.0) || ! std::isfinite (magnitude))
        return silenceDb;
    return std::max (silenceDb, static_cast<double> (std::max (pass, 1)) * 20.0 * std::log10 (magnitude));
}

juce::Path LoopFilterResponse::passCurve (int pass) const
{
    juce::Path curve;
    const auto width = static_cast<float> (geometry.width), height = static_cast<float> (geometry.height);
    // Kept a little past the picture's top and bottom, so a curve leaving it is cut by the edge, not bent along it.
    const auto held = [height] (float y) { return std::clamp (y, -4.0f, height + 4.0f); };
    for (float x = 0.0f;; x = std::min (x + display::DisplayGeometry::pixelStep, width))
    {
        const auto y = held (yOf (passDb (hzAt (x), pass)));
        if (x <= 0.0f)
            curve.startNewSubPath (x, y);
        else
            curve.lineTo (x, y);
        if (x >= width)
            break;
    }
    return curve;
}

float LoopFilterResponse::passAlpha (int pass) { return pass <= 1 ? 1.0f : std::max (0.12f, 0.6f / static_cast<float> (pass - 1)); }

juce::Point<float> LoopFilterResponse::pointOn (double hz) const
{
    const auto x = std::clamp (xOf (hz), 0.0f, static_cast<float> (geometry.width));
    const auto y = std::clamp (yOf (passDb (hz, 1)), 0.0f, static_cast<float> (geometry.height));
    return { x, y };
}

double LoopFilterResponse::draggedHz (double fromHz, float pixels, bool fine) const
{
    const auto x = xOf (std::clamp (fromHz, lowestHz, highestHz)) + pixels * (fine ? 0.25f : 1.0f);
    return std::clamp (hzAt (x), lowestHz, highestHz);
}

void LoopFilterResponse::paint (juce::Graphics& g, juce::Colour accent, const AnalyzerSpectrum* wet, const AnalyzerSettings* settings) const
{
    namespace colour = staple::tokens::colour;
    if (geometry.width <= 0 || geometry.height <= 0)
        return;
    const auto width = static_cast<float> (geometry.width), height = static_cast<float> (geometry.height);
    // Clipped to the picture, so a curve leaving its bottom goes out of sight rather than along the edge.
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (0, 0, geometry.width, geometry.height);

    // The wet signal's spectrum, faint, behind everything.
    if (wet != nullptr && wet->isPrepared())
    {
        const AnalyzerSettings shown = settings != nullptr ? *settings : AnalyzerSettings {};
        auto line = display::spectrumLine (geometry, shown, *wet);
        juce::Path filled (line);
        filled.lineTo (width, height);
        filled.lineTo (0.0f, height);
        filled.closeSubPath();
        g.setColour (colour::text1.withAlpha (0.06f));
        g.fillPath (filled);
        g.setColour (colour::text1.withAlpha (0.16f));
        g.strokePath (line, juce::PathStrokeType (1.0f));
    }

    // The grid: the Grid Layer's Frequency lines, and Gain lines every 12 dB with the 0 dB line.
    auto lines = display::gridLines (geometry);
    lines.gainY.clear();
    lines.minorGainY.clear();
    for (int db = static_cast<int> (bottomDb); db <= static_cast<int> (topDb); db += gainStepDb)
        if (db != 0)
            lines.gainY.push_back (yOf (db));
    lines.zeroY = yOf (0.0);
    display::paintGrid (g, lines, { geometry.width, geometry.height });
    auto labels = display::frequencyLabels (geometry);
    if (! labels.empty())
    {
        const auto look = labels.front();
        for (int db = 0; db > static_cast<int> (bottomDb); db -= gainStepDb)
        {
            const auto y = yOf (db);
            const auto text = db == 0 ? juce::String ("0") : juce::String::fromUTF8 ("\xe2\x88\x92") + juce::String (-db);
            labels.push_back ({ text, { width - 34.0f, y - 14.0f, 28.0f, 12.0f }, juce::Justification::centredRight, look.colour, look.fontSize });
        }
    }
    display::paintLabels (g, labels);

    // The passes, last first so the first lies on top: each after the first fainter, the first filled faintly.
    for (int pass = passCount; pass >= 1; --pass)
    {
        const auto curve = passCurve (pass);
        if (pass == 1)
        {
            juce::Path filled (curve);
            filled.lineTo (width, height);
            filled.lineTo (0.0f, height);
            filled.closeSubPath();
            g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.18f), 0.0f, 0.0f, accent.withAlpha (0.02f), 0.0f, height, false));
            g.fillPath (filled);
        }
        g.setColour (accent.withAlpha (passAlpha (pass)));
        g.strokePath (curve, juce::PathStrokeType (pass == 1 ? 1.8f : 1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

} // namespace plugkit::ui
