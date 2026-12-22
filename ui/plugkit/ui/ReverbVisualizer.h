#pragma once

#include "TimeEffectView.h"
#include "FieldFloor.h"
#include "InputHistory.h"
#include "LevelBallistics.h"
#include "plugkit/OutputLevel.h"
#include <array>
#include <optional>

namespace plugkit::ui
{
// Reverb1's time and spatial views. The editor owns parameters and supplies meter samples on its tick.
class ReverbVisualizer : public TimeEffectView
{
public:
    enum class View { tail, room, field, frequency };
    enum class Space { room, chamber, hall, plate };
    struct Parameters
    {
        // ms, seconds (20 = infinite), Hz, four percentages, two RT60 multipliers.
        juce::RangedAudioParameter &preDelayMs, &decay, &tone, &character, &size, &distance, &width, &lowDecay, &highDecay;
    };
    struct Options
    {
        Space space = Space::hall;
        bool freeze = false, gateOn = false, gateAuto = false;
        double gateHoldMs = 100, gateReleaseMs = 250, gateThresholdDb = -36, shimmer = 0, duck = 0;
        // Non-owning. Supply the host choice while synced, otherwise use milliseconds.
        juce::AudioParameterChoice* preDelayNote = nullptr;
        double bpm = 120;
    };
    struct Levels { double inputDb, keyDb, tailDb; };
    // Enable the fourth tab only when the host supplies its own Frequency EQ layers.
    explicit ReverbVisualizer (Parameters parameters, bool withFrequency = false);
    void setOptions (Options options);
    void update (const Levels& levels, double seconds);
    View view() const { return static_cast<View> (TimeEffectView::view()); }
    void setView (View next);
    static constexpr double spanSteps[] { 1.0, 2.0, 5.0, 10.0, 20.0 };
    bool isMoving() const;
    const std::vector<double>& hits() const { return hitAges; }
    float litAt (double seconds) const;
    float sourceFlash() const;
    juce::Rectangle<float> plotArea() const;
    double span() const { return shownSpan; }
    float tailX (double seconds) const;
    juce::Point<float> preDelayPoint() const;
    juce::Point<float> tonePoint() const;
    juce::Point<float> decayPoint() const;
    juce::Point<float> lowDecayPoint() const;
    juce::Point<float> highDecayPoint() const;
    juce::Point<float> sizePoint() const;
    juce::Point<float> listenerPoint() const;
    juce::Point<float> roomDecayPoint() const;
    juce::Point<float> ringCentre() const;
    juce::Point<float> widthArrow (bool right) const;
    juce::Point<float> onsetPoint() const;
    juce::Point<float> swirlPoint() const;
    double kneeSecondsAt (double character) const;
    juce::Point<float> swirlCentre() const;
    float swirlHalfWidth (double character) const;
    virtual juce::String characterReadout() const;
    virtual juce::String preDelayReadout() const;
    virtual juce::String toneReadout() const;
    virtual juce::String decayReadout() const;
    virtual juce::String lowDecayReadout() const;
    virtual juce::String highDecayReadout() const;
    virtual juce::String sizeReadout() const;
    virtual juce::String distanceReadout() const;
    virtual juce::String widthReadout() const;
    virtual juce::String gateReadout() const;
    double gateReleaseSeconds() const;
    std::optional<double> gateClosesAt() const;
    void resized() override;
protected:
    virtual void layoutFrequency (bool) {}
    void resetSpan() { shownSpan = wantedSpan(); layOut(); }

private:
    void paintView (juce::Graphics&) override;
    void paintOverFades (juce::Graphics&) override;
    void openAreaChanged() override;
    void layOut();
    void setTimeAxis (bool vertical);
    void placeHandles();
    void paintTail (juce::Graphics&);
    void paintControls (juce::Graphics&);
    juce::Point<float> contourPoint (double seconds) const;
    std::optional<std::size_t> readoutSide;
    staple::Tween nodeNames { staple::tokens::motion::hoverFadeMs, 1.0f };
    void paintRoom (juce::Graphics&);
    void paintField (juce::Graphics&);
    void paintPlate (juce::Graphics&);
    struct Settings : Options
    {
        double preDelayMs = 0, decaySeconds = 1, toneHz = 20000, character = 0, size = 0, distance = 0, width = 1, lowDecay = 1, highDecay = 1;
    };
    void paintSparks (juce::Graphics& g, juce::Rectangle<float> over, float scale);

    double wantedSpan() const;
    double preDelaySeconds() const;
    double preDelaySecondsAt (double value) const;
    double preDelayValueFor (double seconds) const;
    double shownDecay() const;
    double shownDecayAt (double value) const;
    double tailDb (double seconds, double rt60) const;
    double bloomSeconds() const;
    double onsetSeconds (double character) const;
    double toneSeconds() const;
    float tailHeight (double toneNormalised) const;
    float tallestTail() const;
    juce::Point<float> bandPoint (double rt60, double share, float scale) const;
    double bandDraggedBy (const juce::RangedAudioParameter& multiplier, double share, double scale, double from, float pixels, bool fine) const;
    double timeAtX (float x) const;
    juce::Rectangle<float> controlArea() const;
    juce::Rectangle<float> roomArea() const;
    juce::Rectangle<float> roomBack() const;
    void paintSource (juce::Graphics&);
    float backHalfWidth (double size) const;
    float listenerY (double distance) const;
    juce::Point<float> soundPoint() const;
    float ringReach (double decaySeconds) const;
    float shortestReach() const;
    float longestReach() const;
    float ringAspect() const;
    void paintEchoRings (juce::Graphics& g);
    float hazeDim() const;
    juce::Point<float> preDelayAnchor() const;
    juce::Point<float> decayAnchor() const;
    juce::Point<float> fieldPoint (double seconds, double pan) const;

    juce::RangedAudioParameter &preDelayMs, &decay, &tone, &character, &size, &distance, &width, &lowDecay, &highDecay;
    Settings settings;

    plugkit::ui::InputHistory history;
    plugkit::ui::LevelBallistics tailBallistics, keyBallistics;
    double tailLevelDb = plugkit::levelFloorDb, keyLevelDb = plugkit::levelFloorDb;
    double sparkPhase = 0.0;
    std::vector<double> hitAges;
    double inputFollowDb = plugkit::levelFloorDb, sinceHit = 1.0;
    plugkit::ui::FieldFloor floor;

    double shownSpan = 5.0;            // the span drawn, easing to the one wanted
    std::optional<double> heldSpan;    // the span a drag started with, held until it ends
    bool layingOut = false;

    Handle &decayHandle, &toneHandle, &preDelayHandle, &sizeHandle, &distanceHandle, &widthLeft, &widthRight, &lowDecayHandle,
        &highDecayHandle, &roomDecayHandle, &onsetHandle,
        &swirlHandle;

    // Bind gestures and draw labels from the same list of controls.
    struct Node
    {
        Handle* handle;
        juce::String (ReverbVisualizer::*readout)() const;
    };
    static constexpr std::size_t nodeCount = 12;
    const std::array<Node, nodeCount> nodes {{
        { &preDelayHandle, &ReverbVisualizer::preDelayReadout }, { &onsetHandle, &ReverbVisualizer::characterReadout },
        { &toneHandle, &ReverbVisualizer::toneReadout }, { &decayHandle, &ReverbVisualizer::decayReadout },
        { &lowDecayHandle, &ReverbVisualizer::lowDecayReadout }, { &highDecayHandle, &ReverbVisualizer::highDecayReadout },
        { &sizeHandle, &ReverbVisualizer::sizeReadout }, { &distanceHandle, &ReverbVisualizer::distanceReadout },
        { &roomDecayHandle, &ReverbVisualizer::decayReadout }, { &swirlHandle, &ReverbVisualizer::characterReadout },
        { &widthLeft, &ReverbVisualizer::widthReadout }, { &widthRight, &ReverbVisualizer::widthReadout }
    }};
};

} // namespace plugkit::ui
