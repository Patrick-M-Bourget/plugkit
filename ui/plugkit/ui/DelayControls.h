#pragma once

#include "staple/controls/ControlSlab.h"
#include "staple/controls/HeroRow.h"
#include "staple/controls/LabelledKnob.h"
#include "staple/controls/ParameterRing.h"
#include "staple/controls/SegmentedSwitch.h"

#include <algorithm>
#include <array>

namespace plugkit::ui::delay
{
// Pure layout for the existing controls in Delay1 and in the standalone study.
// Every component except Sync shares the slab's parent. Sync lives inside Time.
inline void layOut (juce::Rectangle<int> area, staple::ControlSlab& slab, staple::HeroRow& heroRow,
                    const std::array<staple::LabelledKnob*, 7>& dials, staple::ParameterRing& lowCutRing,
                    juce::Component& sync, staple::SegmentedSwitch& channels, juce::Component& pitchMirror, juce::Component& pitchLoop)
{
    using staple::ControlSlab;
    using staple::HeroControl;
    using staple::LabelledKnob;
    namespace layout = staple::tokens::layout;
    constexpr int helperHeight = 22;
    auto [feelKnob, toneKnob, resonanceKnob, driveKnob, wowKnob, diffuseKnob, pitchKnob] = dials;
    const int heroHeight = heroRow.idealHeight();
    const int heroes = heroRow.idealWidth();
    const auto slabBounds = ControlSlab::floatingBounds (area, heroes + 7 * layout::controlColumn + 2 * layout::groupGap, heroHeight);
    slab.setBounds (slabBounds);
    // At minimum width with Duck & Gate open, spend the outer padding
    // before narrowing the controls. Tone needs the full Low Cut hit area.
    auto row = ControlSlab::contentArea (slabBounds);
    const int toneWidth = toneKnob->knob().getIdealSize();
    const int fixed = heroes + layout::controlColumn;
    const int minimum = fixed + toneWidth + 5 * feelKnob->knob().getIdealSize() + 16;
    const int room = juce::jlimit (0, ControlSlab::paddingSide - 8, (minimum - row.getWidth() + 1) / 2);
    row = row.expanded (room, 0);
    const int available = row.getWidth() - fixed;
    const int gap = juce::jlimit (8, layout::groupGap, (available - 6 * layout::controlColumn) / 2);
    const int remaining = available - 2 * gap;
    const int tone = std::max (toneWidth, remaining / 6);
    const int small = (remaining - tone) / 5;
    const int faceY = row.getY() + heroRow.faceCentreY();
    const int labelY = row.getBottom() - HeroControl::titleHeight;
    const auto place = [&] (LabelledKnob& k, int width) { k.alignInColumn (row.removeFromLeft (width), faceY, labelY); };
    place (*feelKnob, small);
    heroRow.setBounds (row.removeFromLeft (heroes));
    auto& time = *sync.getParentComponent();
    const auto timeArea = heroRow.getLocalArea (&time, time.getLocalBounds()) + heroRow.getPosition();
    const int helperY = timeArea.getY() + (HeroControl::topIcon - helperHeight) / 2;
    channels.setBounds (timeArea.getCentreX() - channels.idealWidth() / 2, helperY - 9, channels.idealWidth(), helperHeight);

    std::vector<juce::Rectangle<int>> lines;
    const auto divide = [&] {
        auto slot = row.removeFromLeft (gap).reduced (0, 8);
        lines.push_back (slot.withSizeKeepingCentre (1, slot.getHeight()) - slabBounds.getPosition());
    };
    divide();
    place (*toneKnob, tone);
    lowCutRing.setBounds (toneKnob->knob().getBounds() + toneKnob->getPosition());
    place (*resonanceKnob, layout::controlColumn);
    place (*driveKnob, small);
    divide();
    place (*wowKnob, small);
    place (*diffuseKnob, small);
    place (*pitchKnob, row.getWidth());
    const int centre = pitchKnob->getBounds().getCentreX();
    pitchMirror.setBounds (centre - helperHeight - 1, helperY, helperHeight, helperHeight);
    pitchLoop.setBounds (pitchMirror.getBounds().translated (helperHeight + 2, 0));
    slab.setDividers (std::move (lines));
}
} // namespace plugkit::ui::delay
