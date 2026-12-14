#pragma once

// New in plugkit, for delay1's Tap Lane (plugkit#277, from delay1's study of FabFilter Timeless 3): the extra taps of a
// multi-tap delay (TapSet.h), drawn and edited on the Time-effect View's Trail between two of its main echoes.

#include "plugkit/TapSet.h"
#include "plugkit/ui/TimeEffectView.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>

namespace plugkit::ui
{

// The Tap Lane: a delay's Delay Taps (TapSet) on its Trail, in the span between two main echoes. Each tap is a thin
// bar in the suite's second colour (colour::anSc), standing at its fraction of the span (of Time) and as tall as its
// level, with a dot on top; the main echoes keep the accent.
//
// Its taps are host parameters, maxTaps of each: a tap's fraction of Time and its level, each 0 to 1 (TapSet's Tap),
// and its pan, -1 to 1; and how many taps play (Count, 0 to maxTaps). The first Count taps show; the rest are kept for
// when Count grows.
//
// On it:
// - Drag a tap: sideways for its fraction, up and down for its level, both as one gesture (one undo step); with Alt
//   held as the press lands, sideways turns its pan instead. Shift drags fine (a quarter as far).
// - Hover or drag a tap: its value pill (TimeEffectView::paintPill) names it, with its fraction, level and pan as their
//   parameters write them ("Tap 2 · 50% · -6.0 dB · C").
// - Double-click an empty spot: a tap there (Count one more, its fraction and level where the click landed, its pan
//   centred), one undo step; nothing while maxTaps play.
// - Double-click a tap: it goes (the taps after it move down one, Count one less), one undo step.
// - Right-click: the Pattern menu (Even, Ramp, Random), which sets every playing tap (or four, while none play) in one
//   undo step (applyPattern).
//
// It is a control on the view (TimeEffectView::addControl): the plugin places it over the span with setBounds, in the
// view's coordinates, and paints it from its own paintView (paintTaps), its pill from paintOverFades (paintPill), as
// it paints its handles. It takes presses only on its taps and in its span's inside, away from the main echoes at its
// two ends (edgeRoom), so their handles stay reachable. It repaints the view as it is used; the plugin repaints it as
// the parameters change otherwise (its tick, as it does for its echoes).
class TapLane final : public juce::Component
{
public:
    // One tap's parameters.
    struct TapParameters
    {
        juce::RangedAudioParameter* fraction = nullptr;
        juce::RangedAudioParameter* level = nullptr;
        juce::RangedAudioParameter* pan = nullptr;
    };

    TapLane (TimeEffectView& view, const std::array<TapParameters, maxTaps>& taps, juce::RangedAudioParameter& count);
    ~TapLane() override;

    // The taps playing now (Count), and every tap's settings as its parameters hold them.
    int count() const;
    std::array<Tap, maxTaps> taps() const;

    // Where a tap stands in the view: its bar's foot and its top (the dot), for the span the lane covers now.
    juce::Point<float> footOf (int index) const;
    juce::Point<float> topOf (int index) const;
    // The tap a press at p (in the lane) takes, if any: the nearest bar within hitWidth / 2 sideways, from its top less
    // hitRadius to its foot.
    std::optional<int> tapAt (juce::Point<float> p) const;

    // Sets every playing tap (four, while none play) to pattern, Count included, as one edit the host sees. Random
    // takes the seed, or, given none, the next of the lane's own, so each pick lays out a new pattern.
    void applyPattern (TapPattern pattern, std::optional<std::uint32_t> seed = {});
    // A tap at the fraction and level (Count one more), as one edit; false while maxTaps play.
    bool addTap (double fraction, double level);
    // Takes tap index away (the ones after it move down), as one edit.
    void removeTap (int index);
    // The Pattern menu's items, by their result ids (Even 1, Ramp 2, Random 3), and the menu itself.
    static juce::PopupMenu patternMenu();
    // Opens the Pattern menu at the pointer, applying what is picked.
    void showPatternMenu();

    // The tap lit now (hovered or dragged), if any, and the one dragged.
    std::optional<int> litTap() const { return dragged.has_value() ? dragged : hovered; }
    std::optional<int> draggedTap() const { return dragged; }

    // Draws the playing taps in the span the lane covers, the lit one brighter and wider (from paintView).
    void paintTaps (juce::Graphics& g) const;
    // Draws them again in span (in the view), alpha as faint and each scale as tall: the plugin's taps between its later
    // echoes, as their sound fades with the feedback.
    void paintTapsIn (juce::Graphics& g, juce::Rectangle<float> span, float scale, float alpha) const;
    // The lit tap's value pill and the + (from paintOverFades), and the pill's text.
    void paintPill (juce::Graphics& g) const;
    juce::String pillText (int index) const;

    // A + that follows the pointer along the lane's top while it is over an empty spot (plugkit#375, after Timeless 3's
    // floating +): a click on it adds a tap there at full level, one undo step. Off by default; never while maxTaps play.
    void setAddButton (bool shown);
    bool hasAddButton() const { return addButton; }
    // Where the + is now, in the lane's coordinates, if it shows.
    std::optional<juce::Point<float>> addButtonCentre() const;
    // Draws the + (paintPill draws it too, over the view's fades).
    void paintAddButton (juce::Graphics& g) const;
    // The band along the top the + rides in, and the + across, in px.
    static constexpr float addBand = 18.0f, addSize = 12.0f;

    bool hitTest (int x, int y) override;
    void paint (juce::Graphics&) override {}
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    // A bar's width at rest and lit, its dot's radius, how wide a press around a bar takes it, how near its top, and how
    // far in from each end of the span the lane leaves presses to the main echoes, in px; how far a drag moves pan, per
    // px; and Shift's fine factor.
    static constexpr float barWidth = 2.0f, litBarWidth = 3.0f, dotRadius = 3.5f, hitWidth = 12.0f, hitRadius = 10.0f,
                           edgeRoom = TimeEffectView::hitRadius, panPerPixel = 0.01f, fineFactor = 0.25f;

private:
    juce::Rectangle<float> span() const { return getBounds().toFloat(); }
    double valueOf (const juce::RangedAudioParameter* p, double fallback) const;
    void setHovered (std::optional<int> now);
    void endDrag();

    TimeEffectView& view;
    std::array<TapParameters, maxTaps> parameters;
    juce::RangedAudioParameter& countParameter;
    std::optional<int> hovered, dragged;
    bool draggingPan = false;
    bool addButton = false;
    // The pointer's x while it is in the + band over an empty spot.
    std::optional<float> addAt;
    void setAddAt (std::optional<float> x);
    Tap atPress;
    std::uint32_t nextSeed = 1;
};

} // namespace plugkit::ui
