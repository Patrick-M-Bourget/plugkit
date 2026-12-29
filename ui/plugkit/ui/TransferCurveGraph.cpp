// New in plugkit, lifted from comp1's plugin/TransferCurveGraph.cpp (comp1 at 754016a): see TransferCurveGraph.h.

#include "plugkit/ui/GlobalBypassFade.h"
#include "plugkit/ui/staple/LookAndFeel.h"
#include "TransferCurveGraph.h"

#include "ValueText.h"
#include "display/DisplayFades.h"
#include "staple/Tokens.h"

#include <algorithm>
#include <vector>

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;
namespace curveTokens = staple::tokens::curve;

// The dB labels: the output's right-aligned this far in from the right edge, the input's this far up from the
// bottom, each this big, kept inside the graph.
constexpr float labelInset = 6.0f, labelWidth = 32.0f, labelHeight = 12.0f;
constexpr float dotRadius = 4.0f;

// Exactly equal: settings that changed nothing repaint nothing.
bool same (const dynamics::Curve& a, const dynamics::Curve& b)
{
    return juce::exactlyEqual (a.thresholdDb, b.thresholdDb) && juce::exactlyEqual (a.inverseRatio, b.inverseRatio)
           && juce::exactlyEqual (a.kneeDb, b.kneeDb) && juce::exactlyEqual (a.rangeDb, b.rangeDb);
}
} // namespace

TransferCurveGraph::TransferCurveGraph (std::function<dynamics::Curve()> playedCurve,
                                        std::unique_ptr<LevelReading> detectionLevel,
                                        const std::atomic<float>& globalBypass,
                                        SettingsText settingsText)
    : EditorTick::Client (static_cast<juce::Component&> (*this)),
      played (std::move (playedCurve)),
      level (std::move (detectionLevel)),
      spoken (std::move (settingsText)),
      bypassFade (globalBypass)
{
    jassert (played != nullptr && level != nullptr && spoken != nullptr);
    drawn = played();
    setName ("Transfer Curve");
    setWantsKeyboardFocus (false);
    setInterceptsMouseClicks (false, false);
}

std::optional<double> TransferCurveGraph::dotDb() const
{
    if (shown <= -scaleDb)
        return std::nullopt;
    return shown;
}

std::optional<juce::Point<double>> TransferCurveGraph::dot() const
{
    if (const auto inputDb = dotDb())
        return juce::Point<double> { *inputDb, outputAt (*inputDb) };
    return std::nullopt;
}

juce::Point<float> TransferCurveGraph::pointAt (double inputDb, double outputDb) const
{
    return { static_cast<float> ((inputDb + scaleDb) / scaleDb) * static_cast<float> (getWidth()),
             static_cast<float> (-outputDb / scaleDb) * static_cast<float> (getHeight()) };
}

void TransferCurveGraph::tick (double seconds)
{
    // Held on the scale, as a reading made from a level history already is.
    const double levelDb = std::clamp (level->next (seconds), -scaleDb, 0.0);
    const auto now = played();
    const bool faded = bypassFade.step (seconds);
    if (juce::exactlyEqual (levelDb, shown) && same (now, drawn) && ! faded)
        return;
    shown = levelDb;
    drawn = now;
    repaint();
}

void TransferCurveGraph::paint (juce::Graphics& g)
{
    const int width = getWidth(), height = getHeight();
    if (width <= 0 || height <= 0)
        return;
    const auto w = static_cast<float> (width), h = static_cast<float> (height);
    const auto xOf = [this] (double db) { return pointAt (db, 0.0).x; };
    const auto yOf = [this] (double db) { return pointAt (-scaleDb, db).y; };
    // The grid: a line every gridStepDb on both axes; the 0 dB output line, at the top, the zero line, and the 0 dB input
    // line, at the right edge, drawn as it is.
    display::GridLines lines;
    for (double db = -gridStepDb; db > -scaleDb; db -= gridStepDb)
    {
        lines.majorX.push_back (xOf (db));
        lines.gainY.push_back (yOf (db));
    }
    lines.zeroY = yOf (0.0);
    display::paintGrid (g, lines, { width, height });
    g.setColour (colour::gridZero);
    g.drawVerticalLine (juce::roundToInt (xOf (0.0)) - 1, 0.0f, h);

    // The curve, a point every pixel column.
    juce::Path curvePath;
    for (int column = 0; column <= width; ++column)
    {
        const double input = -scaleDb + scaleDb * column / width;
        const juce::Point<float> at { static_cast<float> (column), yOf (outputAt (input)) };
        if (column == 0)
            curvePath.startNewSubPath (at);
        else
            curvePath.lineTo (at);
    }
    // Staple's main curve: the outer halo, the halo, then the line.
    const auto ink = staple::LookAndFeel::accent (*this, colour::curveMain);
    const auto halo = ink.withAlpha (colour::curveMainHalo.getFloatAlpha());
    const float alpha = curveAlpha();
    g.setColour (halo.withMultipliedAlpha (curveTokens::mainOuterHaloAlpha * alpha));
    g.strokePath (curvePath, juce::PathStrokeType (curveTokens::mainOuterHalo));
    g.setColour (halo.withMultipliedAlpha (alpha));
    g.strokePath (curvePath, juce::PathStrokeType (curveTokens::mainHalo));
    g.setColour (ink.withMultipliedAlpha (alpha));
    g.strokePath (curvePath, juce::PathStrokeType (curveTokens::mainLine));

    plugkit::ui::GlobalBypassFade::paintSignal (*this, g, [&] {
        if (const auto at = dot())
        {
            g.setColour (colour::anSc.withMultipliedAlpha (alpha));
            g.fillEllipse (juce::Rectangle<float> (2.0f * dotRadius, 2.0f * dotRadius).withCentre ({ xOf (at->x), yOf (at->y) }));
        }

    });
    // The dB labels: the output's at the right, the input's along the bottom.
    std::vector<display::Label> scale;
    for (double db = 0.0; db > -scaleDb; db -= gridStepDb)
    {
        const auto text = valueText::signedDb (db, { .decimals = 0, .unit = false });
        const float y = std::clamp (yOf (db), labelHeight / 2.0f, h - labelHeight / 2.0f);
        scale.push_back ({ text, { w - labelInset - labelWidth, y - labelHeight / 2.0f, labelWidth, labelHeight }, juce::Justification::centredRight,
                           colour::text3, size::fs1 });
        if (db < 0.0)
        {
            const float x = std::clamp (xOf (db), labelWidth / 2.0f, w - labelWidth / 2.0f);
            scale.push_back ({ text, { x - labelWidth / 2.0f, h - labelInset - labelHeight, labelWidth, labelHeight }, juce::Justification::centred,
                               colour::text3, size::fs1 });
        }
    }
    labels.paint (g, display::DisplayFades::originInWindow (*this), scale);
}

} // namespace plugkit::ui
