#pragma once

#include "plugkit/ui/staple/Tokens.h"

namespace gallery
{
// Gallery studies only. Keep the standalone editors and unassigned pages neutral.
struct ProductPalette
{
    juce::Colour fill, accent, ink;
};

inline ProductPalette productPalette (const juce::String& slug)
{
    using namespace staple::tokens::colour;
    const juce::Colour warm { 0xff28221e }, forest { 0xff162621 }, plum { 0xff291e2b };
    const auto rose = dynRange.brighter (0.4f);
    if (slug == "eq1")      return { refinedFaceMid, structureLit, text1 };
    if (slug == "comp1")    return { warm, curveMain, text1 };
    if (slug == "gate1")    return { warm, greenAccent, text1 };
    if (slug == "delay1")   return { refinedFaceMid, anSc, anSc };
    if (slug == "reverb1")  return { plum, anSc, text1 };
    if (slug == "limiter1") return { graphite, rose, text1 };
    if (slug == "noise1")   return { forest, greenAccent, anSc };
    return { graphite, text1, text1 };
}
} // namespace gallery
