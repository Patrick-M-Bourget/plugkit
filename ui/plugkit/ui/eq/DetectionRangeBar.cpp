#include "DetectionRangeBar.h"

#include "plugkit/ui/staple/Tokens.h"

namespace plugkit::ui::eq
{

namespace
{
namespace tokens = staple::tokens;
} // namespace

DetectionRangeBar::DetectionRangeBar (BandParameters& p, plugkit::ui::eq::BandPanel& b)
    : RangeBar ("Detection Low", "Detection High", "Detection Range"), EditorTick::Client (static_cast<juce::Component&> (*this)),
      bands (p), panel (b)
{
    setVisible (false);
    panel.addComponentListener (this);
}

DetectionRangeBar::~DetectionRangeBar()
{
    panel.removeComponentListener (this);
}

void DetectionRangeBar::setDisplayBounds (juce::Rectangle<int> d)
{
    display = d;
    update();
}

void DetectionRangeBar::componentMovedOrResized (juce::Component&, bool, bool) { update(); }

void DetectionRangeBar::componentVisibilityChanged (juce::Component&) { update(); }

void DetectionRangeBar::update()
{
    const int shown = panel.isVisible() ? panel.shownSlot() : 0;
    if (shown != slot)
    {
        slot = shown;
        lowAttachment.reset();
        highAttachment.reset();
        if (slot != 0)
        {
            auto* low = bands.find (slot, "detection_low");
            auto* high = bands.find (slot, "detection_high");
            if (low && high)
            {
                lowAttachment = std::make_unique<SliderAttachment> (*low, lowHandle());
                highAttachment = std::make_unique<SliderAttachment> (*high, highHandle());
                lowHandle().describe (*low);
                highHandle().describe (*high);
                setRangeTitle ("Band " + juce::String (slot) + " Detection Range");
                setRangeColour (tokens::band[static_cast<size_t> (slot - 1) % std::size (tokens::band)]);
            }
        }
    }
    bool free = false;
    if (lowAttachment && highAttachment)
    {
        const auto band = bands.read (slot);
        free = isDynamic (band) && ! band.eq.bypass && ! band.dynamicsBypass && bands.value (slot, "detection_range", 0) > 0.5;
    }
    constexpr int gapAbovePanel = 30;
    const auto bounds = boundsAbove (display, panel.slabBounds().getY() - gapAbovePanel);
    if (bounds != getBounds())
        setBounds (bounds);
    if (free != isVisible())
        setVisible (free);
}

} // namespace plugkit::ui::eq
