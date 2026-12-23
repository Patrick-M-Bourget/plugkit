// New in plugkit: the Decay Response. See DecayResponse.h.

#include "DecayResponse.h"
#include "ValueText.h"

#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Tokens.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace plugkit::ui
{

double DecayResponse::tankDecaySeconds (double hz, double decaySeconds, double lowMultiplier, double highMultiplier, double lowHz,
                                        double highHz)
{
    const double mid = std::max (decaySeconds, 1.0e-3);
    // Loss per second, in dB, for each band; the one-pole crossovers' magnitudes weigh the low and the high band's
    // difference from the mid band's.
    const double midLoss = 60.0 / mid;
    const double lowLoss = 60.0 / (mid * std::max (lowMultiplier, 1.0e-3));
    const double highLoss = 60.0 / (mid * std::max (highMultiplier, 1.0e-3));
    const double low = 1.0 / std::sqrt (1.0 + (hz / lowHz) * (hz / lowHz));
    const double high = (hz / highHz) / std::sqrt (1.0 + (hz / highHz) * (hz / highHz));
    const double loss = std::max (1.0e-6, midLoss + low * (lowLoss - midLoss) + high * (highLoss - midLoss));
    return 60.0 / loss;
}

juce::String DecayResponse::shelfReadout (double factor, double baseSeconds, bool frozen)
{
    const auto ratio = valueText::decayMultiplier (factor);
    if (frozen || std::isinf (baseSeconds))
        return ratio + juce::String::fromUTF8 (frozen ? " · Frozen" : " · Infinite");
    return ratio + juce::String::fromUTF8 (" ≈ ") + valueText::time (baseSeconds * factor * 1000.0);
}

void DecayResponse::setDecay (Decay d)
{
    decay = d ? std::move (d) : Decay ([] (double) { return 2.0; });
    fit();
}

void DecayResponse::setSize (int width, int height)
{
    geometry.width = std::max (width, 0);
    geometry.height = std::max (height, 0);
    fit();
}

double DecayResponse::secondsOf (double hz) const
{
    const double s = decay (hz);
    return std::isfinite (s) ? std::max (s, shortestSeconds) : top;
}

void DecayResponse::fit()
{
    double longest = shortestSeconds;
    for (double hz = lowestHz; hz <= highestHz; hz *= 1.25)
        longest = std::max (longest, secondsOf (hz));
    static constexpr std::array<double, 6> steps { 1.0, 2.0, 5.0, 10.0, 20.0, 50.0 };
    top = steps.back();
    for (const double step : steps)
        if (step >= 1.2 * longest)
        {
            top = step;
            break;
        }
}

float DecayResponse::yOf (double seconds) const
{
    const double span = std::log (top / shortestSeconds);
    const double at = std::log (std::clamp (seconds, shortestSeconds, top) / shortestSeconds);
    return static_cast<float> ((1.0 - at / span) * geometry.height);
}

double DecayResponse::secondsAt (float y) const
{
    if (geometry.height <= 0)
        return top;
    const double proportion = 1.0 - std::clamp (static_cast<double> (y) / geometry.height, 0.0, 1.0);
    return shortestSeconds * std::exp (proportion * std::log (top / shortestSeconds));
}

juce::Path DecayResponse::curve() const
{
    juce::Path path;
    const auto width = static_cast<float> (geometry.width);
    for (float x = 0.0f;; x = std::min (x + display::DisplayGeometry::pixelStep, width))
    {
        const auto y = yOf (secondsOf (hzAt (x)));
        if (x <= 0.0f)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
        if (x >= width)
            break;
    }
    return path;
}

juce::Point<float> DecayResponse::pointOn (double hz) const
{
    return { std::clamp (xOf (hz), 0.0f, static_cast<float> (geometry.width)),
             std::clamp (yOf (secondsOf (hz)), 0.0f, static_cast<float> (geometry.height)) };
}

double DecayResponse::draggedSeconds (double fromSeconds, float pixels, bool fine) const
{
    return secondsAt (yOf (fromSeconds) + pixels * (fine ? 0.25f : 1.0f));
}

void DecayResponse::paint (juce::Graphics& g, juce::Colour colour) const
{
    namespace tokens = staple::tokens;
    if (geometry.width <= 0 || geometry.height <= 0)
        return;
    const auto width = static_cast<float> (geometry.width), height = static_cast<float> (geometry.height);
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (0, 0, geometry.width, geometry.height);

    // The time scale's labels up the left edge, at 0.1, 0.2, 0.5, 1, 2, 5 ... s under the top.
    g.setFont (staple::font (tokens::size::fs1, staple::Weight::medium));
    for (double s = shortestSeconds; s <= top * 1.001; s *= 10.0)
        for (const double m : { 1.0, 2.0, 5.0 })
        {
            const double at = s * m;
            if (at > top * 1.001 || at <= shortestSeconds * 1.001)
                continue;
            const auto y = yOf (at);
            g.setColour (colour.withAlpha (0.10f));
            g.drawHorizontalLine (juce::roundToInt (y), 0.0f, width);
            g.setColour (colour.withAlpha (0.55f));
            const auto text = at < 1.0 ? juce::String (juce::roundToInt (at * 1000.0)) + " ms" : juce::String (juce::roundToInt (at)) + " s";
            g.drawText (text, juce::Rectangle<float> (6.0f, y + 2.0f, 48.0f, 12.0f), juce::Justification::centredLeft, false);
        }

    const auto line = curve();
    juce::Path filled (line);
    filled.lineTo (width, height);
    filled.lineTo (0.0f, height);
    filled.closeSubPath();
    g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.16f), 0.0f, 0.0f, colour.withAlpha (0.0f), 0.0f, height, false));
    g.fillPath (filled);
    g.setColour (colour.withAlpha (0.25f));
    g.strokePath (line, juce::PathStrokeType (tokens::curve::mainHalo, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (colour);
    g.strokePath (line, juce::PathStrokeType (tokens::curve::mainLine, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

} // namespace plugkit::ui
