#pragma once

// The EQ display's rules for adding, deleting and moving Bands, over any plugin's parameters (BandParameters). Copied
// from eq1's plugin/BandEditing.h (eq1 at d715e43), which edited eq1's Parameters, made generic: the Band set's size,
// its parameter IDs, Gain Scale and fixed Bands come from BandParameters, and a copied Band is its fields' values by
// name. Listed in eq1#231.
//
// Every edit goes to the host parameters as a gesture, so hosts record it as Host Automation. Message thread only. The
// display shows Gains as heard, under Gain Scale, so the Gains add() and dragBy() take are heard Gains: each is stored
// divided by Gain Scale. At 0 % every Gain is heard as 0 dB, so a Band is added at Gain 0 and a vertical drag changes
// nothing. A fixed Band (BandParameters::setFixed) moves, Bypasses and takes Q, Slope and Gain like any other, but is
// never deleted, added over, Split or given another Shape or Stereo Placement.

#include "plugkit/ui/EditHistory.h"
#include "plugkit/ui/eq/BandParameters.h"

#include <functional>
#include <map>
#include <optional>
#include <vector>

namespace plugkit::ui::eq
{

// A Band as Copy holds it: each field's stored plain value by name, In Use aside.
using CopiedBand = std::map<juce::String, double>;

class BandEditing
{
public:
    BandEditing (BandParameters& parameters, EditHistory& history);
    // Ends a drag still going, so the host sees every gesture finish.
    ~BandEditing();

    BandParameters& parameters() const { return bands; }
    int slots() const { return bands.slots(); }

    // Adds a Band at the lowest free Band Slot, at frequency and gain, with the defaults for the rest: Bell, Q 1, Slope
    // 12, Stereo, not Bypassed, no dynamics. Returns its slot, or nothing when every slot is in use.
    std::optional<int> add (double frequency, double gain);
    // Spectrum Grab on a peak with no Band nearby: a Bell at frequency, Gain 0, added as add() does, and a drag of it
    // begun, which then sets its Gain. Nothing when every slot is in use.
    std::optional<int> grab (double frequency);

    // Deletes a Band: its slot becomes free and keeps its settings. A fixed Band isn't deleted.
    void deleteBand (int slot);
    void deleteBands (const std::vector<int>& slots);

    bool isFull() const;
    int freeSlots() const;
    bool canDelete (int slot) const { return ! bands.isFixed (slot); }
    bool canChangeShape (int slot) const { return bands.isDetector (slot) ? bands.detector (slot).shape != nullptr : ! bands.isFixed (slot) && bands.find (slot, field::shape) != nullptr; }

    // Called inside a single-band edit after confirming a real value change.
    void activate (int slot);

    // A drag of the given Bands. dragBy is relative to where the drag began: Frequency times frequencyRatio and Gain
    // plus gainOffset. The Bands move together, so when one reaches the edge of a range they all stop there. A Band
    // whose Shape has no Gain, or with no Gain parameter, keeps it.
    void beginDrag (std::vector<int> slotsToDrag);
    void dragBy (double frequencyRatio, double gainOffset);
    void endDrag();

    // The Dynamic Range Handle's drag, as one gesture and one undo step: Gain + Dynamic Range heard at heardEnd,
    // rounded to 0.5 dB. Below 1 % Gain Scale nothing is heard to follow, so it changes nothing.
    void beginDynamicRangeDrag (int slot);
    void dragDynamicRangeTo (double heardEnd);
    void endDynamicRangeDrag();
    void setDynamicRange (int slot, double dynamicRange);

    // The arrow keys: Frequency by semitones and Gain by gainOffset as heard, as one edit, stopping together.
    void nudge (const std::vector<int>& slots, double semitones, double gainOffset);
    // Multiplies Q by factor within its range: the mouse wheel.
    void scaleQ (int slot, double factor);
    void scaleQ (const std::vector<int>& slots, double factor);

    void setShape (int slot, Shape shape);

    // The context menu's edits on a selection. Each is one edit, on every given Band it applies to.
    void setBypass (const std::vector<int>& slots, bool bypass);
    // Negates Gain and Dynamic Range on the Bands whose Shape has Gain.
    void invertGain (const std::vector<int>& slots);
    // Dynamic Range, Dynamics Bypass and every extra dynamics field back to its default.
    void clearDynamics (const std::vector<int>& slots);
    void setShape (const std::vector<int>& slots, Shape shape);
    // Slope on the Bands that have one; it turns Brickwall off on a Cut.
    void setSlope (const std::vector<int>& slots, double slope);
    void setBrickwall (const std::vector<int>& slots);
    void setPlacement (const std::vector<int>& slots, StereoPlacement placement);
    // Turns each Stereo Band into a Left Band in its slot and a Right Band in the lowest free one; returns the Left
    // halves, in slot order. With too few free slots, the lowest-Frequency Stereo Bands are split.
    std::vector<int> split (const std::vector<int>& slots);
    // Adds Bands with every stored field as given into the lowest free slots, as one edit: Paste. With too few, the
    // lowest-Frequency ones. Returns their slots, in order.
    std::vector<int> paste (const std::vector<CopiedBand>& copied);

    // A Band as stored, and as Copy holds it.
    DisplayBand band (int slot) const { return bands.read (slot); }
    CopiedBand copy (int slot) const;

private:
    std::vector<int> lowestFreeSlots() const;
    juce::RangedAudioParameter* parameter (int slot, const juce::String& name) const { return bands.find (slot, name); }
    // Sets a parameter, if the Band has it, to a plain value within its range, as one gesture.
    void set (int slot, const juce::String& name, double value);
    void setWithinGesture (int slot, const juce::String& name, double value);
    double storedGain (double heard) const;
    void editEach (const std::vector<int>& slots, const std::function<void (int, const DisplayBand&)>& edit);
    // Every field but Frequency, Gain and In Use at its default; adding, the extra fields set on add only.
    void setDefaults (int slot, bool adding);

    struct Dragged
    {
        int slot;
        double frequency, gain;
        bool movesGain;
        bool pendingActivation;
    };

    BandParameters& bands;
    EditHistory& history;
    bool grabbing = false; // a Spectrum Grab's transaction is open until its drag ends
    std::vector<Dragged> dragged;
    int rangeDragged = 0;
};

} // namespace plugkit::ui::eq
