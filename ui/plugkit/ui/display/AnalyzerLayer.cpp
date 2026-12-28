// Copied from eq1's plugin/display/AnalyzerLayer.cpp (eq1 at dbb1127), in namespace plugkit::ui::display, spectrumLine
// made public, and the Sidechain drawn only when the frame has one; listed in eq1#231.

#include "AnalyzerLayer.h"
#include "CachedGradientFill.h"

#include "../staple/Tokens.h"

namespace plugkit::ui::display
{

namespace colour = staple::tokens::colour;

float spectrumYAt (const DisplayGeometry& geometry, const AnalyzerSettings& settings, const AnalyzerSpectrum& spectrum, float x)
{
    const double level = spectrum.levelDb (geometry.frequencyAt (x), settings.tiltDbPerOctave);
    return static_cast<float> (juce::jlimit (0.0, 1.0, -level / settings.rangeDb) * geometry.height);
}

namespace
{
juce::Path emptyLine (float width)
{
    juce::Path line;
    // One command and two coordinates per sample.
    if (width > 0.0f)
        line.preallocateSpace (3 * (1 + static_cast<int> (width / DisplayGeometry::pixelStep)));
    return line;
}
} // namespace

juce::Path spectrumLine (const DisplayGeometry& geometry, const AnalyzerSettings& settings, const AnalyzerSpectrum& spectrum)
{
    const auto width = static_cast<float> (geometry.width);
    auto line = emptyLine (width);
    for (float x = 0.0f; x <= width; x += DisplayGeometry::pixelStep)
    {
        const juce::Point<float> point { x, spectrumYAt (geometry, settings, spectrum, x) };
        if (juce::exactlyEqual (x, 0.0f))
            line.startNewSubPath (point);
        else
            line.lineTo (point);
    }
    return line;
}

void paintAnalyzer (juce::Graphics& g, const DisplayGeometry& geometry, const AnalyzerFrame& frame,
                    CachedGradientFill* fill, juce::Point<float> origin)
{
    const auto& analyzer = frame.settings;
    const auto width = static_cast<float> (geometry.width), height = static_cast<float> (geometry.height);
    const auto areaUnder = [&] (juce::Path line) {
        line.lineTo (line.getCurrentPosition().withY (height));
        line.lineTo (0.0f, height);
        line.closeSubPath();
        return line;
    };
    // Peak Hold under the spectra, a faint line; nothing where it is below the
    // Analyzer's range, so silence leaves no flat line.
    if (frame.held != nullptr)
    {
        auto line = emptyLine (width);
        bool drawing = false;
        for (float x = 0.0f; x <= width; x += DisplayGeometry::pixelStep)
        {
            const double level = frame.held->heldLevelDb (geometry.frequencyAt (x), analyzer.tiltDbPerOctave);
            if (level <= -analyzer.rangeDb)
            {
                drawing = false;
                continue;
            }
            const juce::Point<float> point { x, static_cast<float> (juce::jlimit (0.0, 1.0, -level / analyzer.rangeDb) * geometry.height) };
            if (drawing)
                line.lineTo (point);
            else
                line.startNewSubPath (point);
            drawing = true;
        }
        g.setColour (colour::anPeak);
        g.strokePath (line, juce::PathStrokeType (1.0f));
    }
    // The main spectrum: post-EQ, or pre-EQ when only it is shown, filled with a gradient and outlined;
    // beside the post one, pre-EQ is a faint line.
    const AnalyzerSpectrum* main = analyzer.showPostEq ? &frame.postEq : analyzer.showPreEq ? &frame.preEq : nullptr;
    if (main != nullptr)
    {
        const auto line = spectrumLine (geometry, analyzer, *main);
        juce::ColourGradient gradient (colour::anFillTop, 0.0f, 0.0f, colour::anFillMid.withAlpha (0.0f), 0.0f, height, false);
        gradient.addColour (0.6, colour::anFillMid);
        const auto area = areaUnder (line);
        if (fill != nullptr)
            fill->fill (g, area, gradient, origin);
        else
        {
            g.setGradientFill (gradient);
            g.fillPath (area);
        }
        if (analyzer.showPostEq && analyzer.showPreEq)
        {
            g.setColour (colour::anPre);
            g.strokePath (spectrumLine (geometry, analyzer, frame.preEq), juce::PathStrokeType (1.0f));
        }
        g.setColour (colour::anLine);
        g.strokePath (line, juce::PathStrokeType (1.0f));
    }
    if (analyzer.showSidechain && frame.sidechain.has_value())
    {
        g.setColour (colour::anScLine);
        g.strokePath (spectrumLine (geometry, analyzer, frame.sidechain->get()), juce::PathStrokeType (1.0f));
    }
}

} // namespace plugkit::ui::display
