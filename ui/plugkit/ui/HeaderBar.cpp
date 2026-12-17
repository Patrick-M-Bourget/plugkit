// Copied from eq1's plugin/HeaderBar.cpp (eq1 at dbb1127), in namespace plugkit::ui: HeaderBar's wordmark, its layout
// and its placing of the Preset group (PresetBar) and the right group, taking the Session and the plugin's wordmark.
// The right group's buttons, their layout and their following of the side and the undo history are CompareGroup's
// (CompareGroup.cpp), so this has no tick of its own.

#include "HeaderBar.h"

#include "Session.h"
#include "staple/Fonts.h"

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

constexpr int sidePadding = 6, groupGap = 16;

juce::Font wordmarkFont() { return staple::font (size::fs5, staple::Weight::semiBold).withExtraKerningFactor (-0.01f); }
} // namespace

HeaderBar::HeaderBar (Session& session, juce::String wordmark, const juce::String& bypassId)
    : name (std::move (wordmark)), presetBar (session), compareGroup (session),
      bypass (session.parameterState(), bypassId)
{
    presetBar.onEdit = [this] { compareGroup.showUndoState(); };
    presetBar.onIdealWidthChange = [this] { resized(); };
    addAndMakeVisible (presetBar);
    addAndMakeVisible (compareGroup);
    addAndMakeVisible (bypass);
    bypass.onChange = [this] (bool) { resized(); };
    // Left to right.
    int order = 0;
    for (juce::Component* child : std::initializer_list<juce::Component*> { &presetBar, &compareGroup, &bypass })
        child->setExplicitFocusOrder (++order);
}

void HeaderBar::paint (juce::Graphics& g)
{
    g.setFont (wordmarkFont());
    g.setColour (colour::text1);
    g.drawText (name, wordmarkBounds, juce::Justification::centredLeft, false);
}

void HeaderBar::resized()
{
    auto row = getLocalBounds().reduced (sidePadding, 0);
    // The Preset group as wide as it wants, short of crowding the side groups.
    const int available = row.getWidth() - 2 * groupGap;
    const int nameWidth = staple::textWidth (wordmarkFont(), name) + 1;
    // Keep power fixed. Omit the label if it would crowd the preset controls.
    constexpr int powerGap = 6;
    const int compareWidth = compareGroup.getIdealWidth();
    const int spare = available - nameWidth - presetBar.getSmallestWidth() - compareWidth - powerGap;
    const int powerWidth = spare >= bypass.getIdealWidth() ? bypass.getIdealWidth() : HeaderBypass::buttonSize;
    const int rightGroupWidth = compareWidth + powerGap + powerWidth;
    // Narrow editors can borrow the space after the wordmark. Keep Undo and Redo full size.
    const int centred = available - 2 * rightGroupWidth;
    const int room = juce::jmax (0, available - nameWidth - rightGroupWidth);
    const int centreWidth = juce::jmin (room, presetBar.getIdealWidth(), juce::jmax (centred, presetBar.getSmallestWidth()));
    const int side = juce::jmax (0, juce::jmin ((available - centreWidth) / 2, available - centreWidth - rightGroupWidth));
    auto left = row.removeFromLeft (side);
    wordmarkBounds = left.withWidth (juce::jmin (left.getWidth(), nameWidth));
    row.removeFromLeft (groupGap);
    presetBar.setBounds (row.removeFromLeft (centreWidth));
    row.removeFromLeft (groupGap);
    // CompareGroup lays its buttons out from its right edge.
    bypass.setBounds (row.removeFromRight (powerWidth));
    row.removeFromRight (powerGap);
    compareGroup.setBounds (row);
}

} // namespace plugkit::ui
