#pragma once

// New in plugkit, lifted from gate1's plugin/Body.h (gate1 at bb30112) and delay1's plugin/Controls.h (delay1 at
// 7ada278), which had each copied it: one version for the suite, its text in eq1's look (tokens::readout).

#include "Knob.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace staple
{

// One of a main row's large controls: a large knob with its title under it, a step larger than a small knob's name
// (paintKnobName), with words at the knob's two ends where they help (gate1's "Tight" and "Natural"). Its value shows in
// the Knob Readout (as the owner sets it, else the knob's own text), and its hint, what it does, is its help
// (staple::setHelp), which the help strip shows. The owner attaches the knob and sets the value's text. Its width is the
// owner's (each plugin's row lays it out).
//
// Toggles that belong to the knob sit above it as icons (Pat, 2026-12-14: Sync, Auto and such are icons, above the
// knobs), side by side and centred over its face (setTopIcons): Tab reaches them before the knob, as they read. A second
// control on the knob's ring (a ParameterRing, the multi-function knob's) goes in with addRing, after the knob in Tab's
// order. Both are the owner's; the control lays them out and makes them its children.
class HeroControl final : public juce::Component
{
public:
    HeroControl (const juce::String& title, const juce::String& hint, float diameter);

    Knob& knob() { return dial; }
    void setValueText (const juce::String& text);
    void setHint (const juce::String& text);
    void setEnds (const juce::String& low, const juce::String& high);
    // The toggles above the knob, left to right, each topIcon px square; none (the default) leaves no room above it.
    void setTopIcons (std::vector<juce::Component*> icons);
    // A control over the knob that sets its ring (ParameterRing), kept on the knob's bounds.
    void addRing (juce::Component& ring);
    juce::String valueText() const { return value; }
    juce::String hintText() const { return hint; }

    void resized() override;
    void paint (juce::Graphics& g) override;

    static constexpr int titleHeight = 18, gap = 4;
    // The toggles above the knob: their side, the space between them, and between them and the knob.
    static constexpr int topIcon = 24, topIconGap = 4, topIconsGap = 2;
    // How far the ends' words keep from the knob's centre line: endGap where they have the room, down to minEndGap when
    // a word needs more of its half of the column.
    static constexpr float endGap = 12.0f, minEndGap = 4.0f;
    // Where the knob's square starts, from the top: under its toggles, if it has any.
    int knobTop() const { return topIcons.empty() ? 0 : topIcon + topIconsGap; }
    // Keep the lane when routing temporarily disconnects a ring from its knob.
    int knobSize() const { return std::max (ringSize, dial.getIdealSize()); }
    int idealHeight() const { return naturalTitleTop() + titleHeight; }
    // Where the title's line starts, from the top.
    int titleTop() const;

private:
    int naturalTitleTop() const { return knobTop() + knobSize() + gap + endRowHeight(); }
    int endRowHeight() const { return dial.getLook() == Knob::Look::refined && lowEnd.isNotEmpty() ? 20 : 0; }
    Knob dial;
    juce::Component titleSpot;
    std::vector<juce::Component*> topIcons;
    juce::Component* ring = nullptr;
    int ringSize = 0;
    void setFocusOrders();
    juce::String title, value, hint, lowEnd, highEnd;
    float diameter;
};

} // namespace staple
