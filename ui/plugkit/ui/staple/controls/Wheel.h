#pragma once

// New in plugkit for reverb1's move toward FabFilter Pro-R 2's layout (plugkit#345): the strip's centre control.

#include "IconButton.h"
#include "Knob.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <functional>
#include <memory>

namespace staple
{

// The same value and optional caption for wheels and wheel-sized hero knobs.
void paintWheelReadout (juce::Graphics&, juce::Point<float> centre, float diameter, juce::Colour ink,
                        const juce::String& value, const juce::String& caption, bool refined = true);

// A choice parameter as a dot per choice in an arc round a Wheel's rim: the chosen one lit and larger, a click on a dot
// picks it (one gesture, one undo step), and with focus the arrow keys step the choice. A screen reader reads it as
// its parameter's name and the chosen choice's name, as a ranged value it can step. It follows the host.
//
// With stops (reverb1's stepless Space), the parameter is a float from 0 to the number of stops less one,
// each whole value a named stop with its dot: a click on a dot jumps to it, a drag from a dot along the arc moves
// through the values between (one gesture, one undo step), and the arrow keys step to the next stop. Between two stops
// both their dots light, each by how near the value is. The Wheel's face names the nearest stop; a screen reader reads
// the parameter's own text.
class WheelDots final : public juce::Component
{
public:
    WheelDots (juce::RangedAudioParameter& parameter, const juce::String& hint = {});
    WheelDots (juce::RangedAudioParameter& parameter, juce::StringArray stops, const juce::String& hint = {});
    ~WheelDots() override;

    // The chosen choice, or the nearest stop.
    int chosen() const { return choice; }
    int count() const { return choices.size(); }
    juce::String chosenName() const { return choices[choice]; }
    // What a screen reader reads: the chosen choice's name, or with stops the parameter's text.
    juce::String currentName() const;
    // With stops, where the value is, 0 to count() - 1; else the chosen choice.
    float position() const { return stepless ? at : static_cast<float> (choice); }
    bool hasStops() const { return stepless; }
    // Picks a choice, or jumps to a stop, as a click on its dot does.
    // A product choice can update several parameters in one transaction, like its menu.
    std::function<void (int)> onPick;
    void pick (int index);
    // With stops: the value a point on the arc stands for, from the nearest point on the line through the dots.
    float positionAt (juce::Point<float> point) const;
    // Where the dots sit, in the WheelDots' coordinates: a dot per choice at these centres.
    void setCentres (std::vector<juce::Point<float>> centres);
    juce::Point<float> centreOf (int index) const { return centres[static_cast<std::size_t> (index)]; }
    void setAccent (juce::Colour colour);
    // Unchosen dots in colour::structureLine, as a refined Wheel's (Knob::Look::refined).
    void setRefined (bool on);

    void paint (juce::Graphics& g) override;
    bool hitTest (int x, int y) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress& key) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    // The dot under position, else -1.
    int dotAt (juce::Point<float> position) const;
    void setChosen (int index);
    void setAt (float value);

    juce::RangedAudioParameter& parameter;
    juce::StringArray choices;
    juce::ParameterAttachment attachment;
    std::vector<juce::Point<float>> centres;
    juce::Colour accent;
    int choice = 0;
    bool refined = false;
    bool stepless = false;
    float at = 0.0f;
    bool dragging = false;
};

// The centre control of a Pro-R 2-style strip (Pat, 2026-12-14): one large knob that shows its value in its face at
// all times, with its name under it on the row's name line as a LabelledKnob's; a small satellite knob joined to its
// rim at the upper right, its short name in its face (reverb1's Size on its Decay wheel); and WheelDots round its
// upper left for a choice parameter, whose chosen name shows small in the face over the value (reverb1's Space). Each
// is optional but the knob. Each has its help for the help strip (staple::setHelp) and its own Knob Readout. A second
// parameter on the knob's ring (a ParameterRing made on knob(), delay1's Spread on its Time wheel) goes in with addRing;
// the satellite and dots then sit outside the ring's lane.
//
// Tab reaches the wheel's knob, then its ring, then the satellite, then the dots. The Wheel's ideal size holds them all; a plugin
// lets it rise above its row (into the display through the slab's bell) by placing it so, its name kept on the row's
// name line (labelTop).
class Wheel final : public juce::Component
{
public:
    using Reading = std::function<juce::String (double plain)>;

    Wheel (juce::RangedAudioParameter& parameter, const juce::String& name, float diameter = tokens::knob::wheel,
           Reading reading = {}, const juce::String& hint = {});
    ~Wheel() override;

    Knob& knob() { return dial; }
    // Puts the knob on another parameter (delay1's Time wheel, on Time or its Note Value as Sync says, Left's or
    // Right's in Dual), its face reading it as reading says, its titles and help name it. Nothing else moves: the
    // satellite, the ring and the dots stay.
    void setParameter (juce::RangedAudioParameter& parameter, Reading reading = {}, const juce::String& hint = {});
    juce::RangedAudioParameter& currentParameter() const { return *parameter; }
    // The value its face and Knob Readout show: reading() of the parameter's plain value where set, else the
    // parameter's own text.
    juce::String valueText() const;
    juce::String labelText() const { return label; }

    // A small knob on the rim at the upper right, shortName in its face.
    void setSatellite (juce::RangedAudioParameter& parameter, const juce::String& shortName, Reading reading = {},
                       const juce::String& hint = {});
    Knob* satellite() { return satelliteDial.get(); }
    juce::String satelliteValueText() const;

    // A control over the knob that sets its ring (ParameterRing), kept on the knob's bounds.
    void addRing (juce::Component& ring);

    // A dot per choice of a choice parameter round the upper left.
    void setChoiceDots (juce::RangedAudioParameter& parameter, const juce::String& hint = {});
    // A dot per named stop of a float parameter (0 to stops.size() - 1) round the upper left, dragged between
    // (WheelDots with stops).
    void setStopDots (juce::RangedAudioParameter& parameter, juce::StringArray stops, const juce::String& hint = {});
    WheelDots* choiceDots() { return dots.get(); }

    void setAccent (juce::Colour colour);

    // A small UPPERCASE caption in the face over the value (plugkit#393: limiter1's GAIN and CEILING on the refined
    // look's large tier, knob::refined::large). Shown only while the wheel has no choice dots, whose chosen name takes
    // that spot. An empty caption (the default) draws nothing, so the face is as before.
    void setFaceCaption (const juce::String& caption);
    juce::String faceCaption() const { return caption; }

    // attachPowerToggle (wheel.knob(), stage) replaces the caption with a power glyph.
    // A click here toggles the stage. The value below still drags, resets and edits as usual.
    // Wheel-local hit area, empty without a toggle.
    juce::Rectangle<float> powerBounds() const;

    // The look of the knob, the satellite and the dots (Knob::Look). refined draws them all in the refined look: the
    // satellite at knob::refined::satellite, sunk less into the rim, with its value in its face in place of its short
    // name; the name UPPERCASE and lit while the knob is; the value in the face lighter. Give a refined Wheel
    // knob::refined::wheel as its diameter. A glyph goes in the satellite's face where given.
    void setLook (Knob::Look look, std::optional<Icon> satelliteGlyph = std::nullopt);
    Knob::Look getLook() const { return look; }

    // Small icon toggles at the knob's corners (plugkit#371, after the four round Timeless 3's Delay knob: Freeze,
    // Ping-Pong, Sync and its read mode), each an IconButton the plugin owns and attaches, on the diagonal just outside
    // the rim (the ring's lane, with a ring). A corner the satellite (upper right) or the dots (upper left) take is
    // refused (false). Tab reaches them after the dots, clockwise from the upper left. nullptr clears a corner.
    enum class Corner
    {
        upperLeft,
        upperRight,
        lowerRight,
        lowerLeft
    };
    bool setCornerIcon (Corner corner, IconButton* button);
    IconButton* cornerIcon (Corner corner) const { return corners[static_cast<std::size_t> (corner)]; }
    // A corner icon's centre, in the Wheel's coordinates, once laid out.
    juce::Point<float> cornerCentre (Corner corner) const;
    // Place a sibling icon around a standalone knob using the same clearance and hit area as a Wheel.
    static juce::Rectangle<int> cornerBounds (const Knob& knob, const juce::Component& parent, Corner corner, float outerRadius = 0);
    static constexpr int cornerSide = 22;
    static constexpr float cornerGap = 3.0f;

    // A component in place of the drawn name on the name line (plugkit#370 and plugkit#374: a TapLabel or a SplitReadout), height
    // tall (the line's own height unless taller); the Wheel no longer draws its name. nullptr goes back to the name.
    void setNameComponent (juce::Component* component, int height = labelHeight);
    juce::Component* nameComponent() const { return nameLine.getComponent(); }

    // The square it needs side by side: the knob with the satellite and dots round it, and the name's line under it.
    int idealWidth() const;
    int idealHeight() const;
    // Where the name's line starts, from the top.
    int labelTop() const;
    // The face's centre, in the Wheel's coordinates, once laid out.
    juce::Point<float> faceCentre() const;

    void resized() override;
    void paint (juce::Graphics& g) override;
    void paintOverChildren (juce::Graphics& g) override;

    static constexpr int labelHeight = 16, gap = 4;

private:
    // How far each side of the face's centre the satellite and dots reach: right, up and left.
    float reachRight() const;
    float reachUp() const;
    float reachLeft() const;
    float satelliteDistance() const;
    // The radius the satellite and dots sit out from: the face's, or the ring lane's outer edge.
    float rim() const;
    void orderFocus();
    float dotDistance() const;
    // How far out from the face's centre a corner icon's centre sits, and how far it reaches across and up from there.
    static juce::Point<float> cornerPoint (juce::Point<float> centre, float distance, Corner corner);
    float cornerDistance() const;
    float cornerReach() const;
    bool hasCornerIcons() const;
    int nameHeight() const;

    juce::RangedAudioParameter* parameter;
    Knob dial;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
    juce::String label, caption;
    Reading reading;
    juce::Colour accent;

    std::unique_ptr<Knob> satelliteDial;
    std::unique_ptr<juce::SliderParameterAttachment> satelliteAttachment;
    juce::RangedAudioParameter* satelliteParameter = nullptr;
    juce::String satelliteName, satelliteHint;
    Reading satelliteReading;
    Knob::Look look = Knob::Look::standard;
    std::optional<Icon> satelliteGlyph;

    std::unique_ptr<WheelDots> dots;
    juce::Component* ring = nullptr;
    juce::Component nameSpot;

    std::array<IconButton*, 4> corners {};
    juce::Component::SafePointer<juce::Component> nameLine;
    int nameLineHeight = labelHeight;
};

} // namespace staple
