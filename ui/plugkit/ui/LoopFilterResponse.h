#pragma once

// New in plugkit, for delay1's Loop view (plugkit#275, from delay1's study of FabFilter Timeless 3) and reverb1's
// damping: the Loop-filter Response, a picture of a filter that sits in a feedback loop, so each repeat runs through it
// again. Seeing the 2nd, 3rd and 4th passes darken and narrow is what makes a tape echo easy to set.
//
// The plugin gives the filter's magnitude for one pass (a function from Frequency to a gain, 1 for flat) and how many
// passes to draw; the picture draws the rest, over a size it is given, from (0, 0):
// - the wet signal's spectrum behind, from the Analyzer (AnalyzerSpectrum, drawn as the Analyzer draws it: a faint
//   filled line, the top of the picture 0 dB on the Analyzer's scale);
// - the Grid Layer's Frequency lines (20 Hz to 20 kHz on a log scale, as eq1's) and its labels along the bottom, with
//   Gain lines every 12 dB from +6 dB at the top to -36 dB at the bottom, and the 0 dB line;
// - the filter's curve after one pass as a solid line in the accent, and after each further pass (the magnitude to the
//   power of the pass) as a fainter one.
//
// It is a picture, not a component: a Time-effect View paints it in its paintView as a third view (its View Switch
// takes a segment for it, "Loop"), translated to where it stands, and its edges dissolve with the view's. What the user
// drags are the view's own Handles (TimeEffectView::addHandle, horizontal), one on each cutoff, placed on the one-pass
// curve (pointOn) and dragged along Frequency (draggedHz); their pills show only while lit, as every handle's.
//
//   LoopFilterResponse loop;
//   loop.setResponse ([this] (double hz) { return lowCutAndTone.magnitude (hz); }, 4);
//   auto& lowCut = addHandle (lowCutParameter, "Low Cut", Handle::Axis::horizontal,
//                             [this] (double from, float pixels, bool fine) { return loop.draggedHz (from, pixels, fine); });
//   // resized():    loop.setSize (area.getWidth(), area.getHeight()); lowCut.place (area.getPosition() + loop.pointOn (lowCutHz));
//   // paintView():  g.setOrigin (area.getPosition()); loop.paint (g, accent(), &wetSpectrum, &analyzerSettings);

#include "plugkit/ui/AnalyzerSettings.h"
#include "plugkit/ui/AnalyzerSpectrum.h"
#include "plugkit/ui/display/DisplayGeometry.h"

#include <juce_graphics/juce_graphics.h>

#include <functional>

namespace plugkit::ui
{

class LoopFilterResponse
{
public:
    // One pass's magnitude at a Frequency in Hz: a gain, 1 for flat.
    using Response = std::function<double (double hz)>;

    // The Frequency range across the picture, the dB at its top and bottom, and the most passes it draws.
    static constexpr double lowestHz = 20.0, highestHz = 20000.0, topDb = 6.0, bottomDb = -36.0;
    static constexpr int mostPasses = 8;

    // The filter, and how many passes to draw (1 to mostPasses; delay1 draws 4).
    void setResponse (Response onePass, int passes);
    int passes() const { return passCount; }

    // The picture's size in px; it draws from (0, 0).
    void setSize (int width, int height);
    int getWidth() const { return geometry.width; }
    int getHeight() const { return geometry.height; }

    // Frequency along x (log), and dB down y (+6 at the top, -36 at the bottom).
    float xOf (double hz) const { return geometry.xOf (hz); }
    double hzAt (float x) const { return geometry.frequencyAt (x); }
    float yOf (double db) const;
    double dbAt (float y) const;

    // The filter's level after pass passes at hz, in dB: pass times one pass's. Silence reads -200.
    double passDb (double hz, int pass) const;
    // The curve after pass passes across the picture, a point every DisplayGeometry::pixelStep, kept to the picture.
    juce::Path passCurve (int pass) const;
    // How strongly the curve after pass passes is drawn: 1 for the first, fainter for each after it.
    static float passAlpha (int pass);

    // A cutoff's handle on the one-pass curve at hz, inside the picture.
    juce::Point<float> pointOn (double hz) const;
    // Where a handle at fromHz lands after a drag of pixels to the right (a quarter as far while fine), kept to the
    // Frequency range: a TimeEffectView::Handle's Dragged for a cutoff.
    double draggedHz (double fromHz, float pixels, bool fine) const;

    // The picture: the wet spectrum (if given), the grid and its labels, the passes' curves in accent (each after the
    // first fainter), the first filled faintly down to the bottom.
    void paint (juce::Graphics& g, juce::Colour accent, const AnalyzerSpectrum* wet = nullptr, const AnalyzerSettings* settings = nullptr) const;

private:
    display::DisplayGeometry geometry { .width = 0, .height = 0, .rangeDb = 12, .lowestFrequency = lowestHz, .highestFrequency = highestHz };
    Response response = [] (double) { return 1.0; };
    int passCount = 4;
};

} // namespace plugkit::ui
