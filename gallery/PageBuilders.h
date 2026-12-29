#pragma once

// Category builders and the small helpers shared by more than one category.
#include "Gallery.h"
#include "plugkit/ui/staple/controls/Knob.h"

namespace gallery::catalogue
{
void tokensPage (PageContext&);
void iconsPage (PageContext&);
void switchesPage (PageContext&);
void knobsPage (PageContext&);
void wheelExamples (PageContext&);
void tooltipsPage (PageContext&);
void metersPage (PageContext&);
void footerPage (PageContext&);
void limiterPage (PageContext&);
void eqPage (PageContext&);
void noisePage (PageContext&);
void delayPage (PageContext&);
void reverbPage (PageContext&);
void gatePage (PageContext&);
void compPage (PageContext&);

namespace t = staple::tokens;
namespace colour = staple::tokens::colour;
namespace refined = staple::tokens::knob::refined;
using Attachment = juce::SliderParameterAttachment;

inline const juce::String controls = "ui/plugkit/ui/staple/controls/";

inline juce::String percent (double v) { return juce::String (juce::roundToInt (v)) + "%"; }

inline void refine (staple::Knob& knob, staple::Icon icon)
{
    knob.setLook (staple::Knob::Look::refined);
    knob.setGlyph (icon);
    knob.setArcColour (colour::curveMain);
}

// A component that paints with a function: swatches, type samples, a painter (LoopFilterResponse).
class Painted final : public juce::Component
{
public:
    explicit Painted (std::function<void (juce::Graphics&, juce::Rectangle<int>)> p) : painter (std::move (p)) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override { painter (g, getLocalBounds()); }

private:
    std::function<void (juce::Graphics&, juce::Rectangle<int>)> painter;
};

template <typename T>
T* descendant (juce::Component& root, const juce::String& title = {})
{
    if (auto* result = dynamic_cast<T*> (&root); result && (title.isEmpty() || root.getTitle() == title))
        return result;
    for (auto* child : root.getChildren())
        if (auto* found = descendant<T> (*child, title)) return found;
    return nullptr;
}
} // namespace gallery::catalogue
