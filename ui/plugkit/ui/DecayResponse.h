#pragma once

// New in plugkit for reverb1's Frequency view (after FabFilter Pro-R 2's Decay Rate display): the Decay Response, a
// picture of how long a reverb rings at each Frequency. Drawn over a LoopFilterResponse (which draws the spectrum, the
// Frequency grid and the post EQ's curve), on the same log Frequency axis, with a time scale of its own up its left edge.
//
// The plugin gives the decay time at a Frequency (tankDecaySeconds gives ReverbTank's: Decay, times Low Decay below its
// low crossover and High Decay above its high one, blended as the tank's one-pole crossovers blend them); the picture
// fits its time scale to the curve in steps (1, 2, 5, 10, 20 or 50 s at the top, 0.1 s at the bottom, log) and draws
// the curve in its colour with a soft halo and a faint fill under it, and the scale's labels.
//
// It is a picture, not a component: a Time-effect View paints it in its paintView, translated to where it stands. What
// the user drags are the view's own Handles, placed on the curve (pointOn) and dragged up and down along the time scale
// (draggedSeconds): reverb1's Low Decay and High Decay at the shelves.
//
//   DecayResponse decay;
//   decay.setDecay ([this] (double hz) { return DecayResponse::tankDecaySeconds (hz, decaySeconds, low, high); });
//   // resized():   decay.setSize (area.getWidth(), area.getHeight()); lowDecay.place (area.getPosition() + decay.pointOn (100.0));
//   // paintView(): g.setOrigin (area.getPosition()); decay.paint (g, staple::tokens::band[0]);

#include "plugkit/ui/display/DisplayGeometry.h"

#include <juce_graphics/juce_graphics.h>

#include <functional>

namespace plugkit::ui
{

class DecayResponse
{
public:
    // The decay time (RT60) at a Frequency in Hz, in seconds.
    using Decay = std::function<double (double hz)>;
    static constexpr double lowestHz = 20.0, highestHz = 20000.0, shortestSeconds = 0.1;

    // ReverbTank's RT60 at hz for a Decay of decaySeconds and its Low Decay and High Decay multipliers, with its
    // crossovers at lowHz and highHz: the loss per second blended between the three bands by the one-pole crossovers'
    // magnitudes, as the tank blends its line gains.
    static double tankDecaySeconds (double hz, double decaySeconds, double lowMultiplier, double highMultiplier,
                                    double lowHz = 250.0, double highHz = 4000.0);

    // The shelf's requested time before damping and gating. Infinite is a property
    // of the base decay, never a threshold applied to the multiplied result.
    static juce::String shelfReadout (double factor, double baseSeconds, bool frozen);

    void setDecay (Decay decay);
    // The picture's size in px; it draws from (0, 0).
    void setSize (int width, int height);
    int getWidth() const { return geometry.width; }
    int getHeight() const { return geometry.height; }

    // The time at the scale's top: the smallest step of 1, 2, 5, 10, 20 and 50 s over 1.2 times the curve's longest.
    double topSeconds() const { return top; }
    // Frequency along x (log), and seconds up y (log, shortestSeconds at the bottom, topSeconds at the top).
    float xOf (double hz) const { return geometry.xOf (hz); }
    double hzAt (float x) const { return geometry.frequencyAt (x); }
    float yOf (double seconds) const;
    double secondsAt (float y) const;
    double secondsOf (double hz) const;
    // The curve across the picture, a point every DisplayGeometry::pixelStep.
    juce::Path curve() const;
    // A handle on the curve at hz, inside the picture.
    juce::Point<float> pointOn (double hz) const;
    // Where a handle at fromSeconds lands after a drag of pixels down (a quarter as far while fine), on the scale.
    double draggedSeconds (double fromSeconds, float pixels, bool fine) const;
    // The scale's labels up the left edge, and the curve in colour with its halo and a faint fill under it.
    void paint (juce::Graphics& g, juce::Colour colour) const;

private:
    void fit();

    display::DisplayGeometry geometry { .width = 0, .height = 0, .rangeDb = 12, .lowestFrequency = lowestHz, .highestFrequency = highestHz };
    Decay decay = [] (double) { return 2.0; };
    double top = 5.0;
};

} // namespace plugkit::ui
