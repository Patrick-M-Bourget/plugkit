#pragma once

#include "plugkit/ui/staple/Tokens.h"

namespace gallery
{
// Menu ids, never host parameters. Gallery experiments live only for this window.
enum Surface { graphiteFill = 1, navy, warm, forest, plum, pluginPalette, sharedPalette, resetPlugin };
enum Ink { matchFill = 1, ivory, blue, amber, green, rose, mint, lilac, ice, followAccent };

struct PaletteChoices
{
    int fill = graphiteFill, accent = matchFill, ink = matchFill;
};

inline PaletteChoices suggestedChoices (const juce::String& slug)
{
    if (slug == "eq1")      return { graphiteFill, ivory, ivory }; // The band wash comes from its node.
    if (slug == "comp1")    return { warm, amber, ivory };
    if (slug == "gate1")    return { warm, green, ivory };
    if (slug == "delay1")   return { navy, mint, mint };
    if (slug == "reverb1")  return { plum, lilac, ivory };
    if (slug == "limiter1") return { graphiteFill, ice, ivory };
    if (slug == "noise1")   return { forest, mint, ivory };
    return {};
}

struct ProductPalette
{
    juce::Colour fill, accent, ink;
};

inline ProductPalette resolvePalette (PaletteChoices choices)
{
    using namespace staple::tokens::colour;
    const juce::Colour fills[] { graphite, refinedFaceMid, juce::Colour (0xff28221e),
                                juce::Colour (0xff162621), juce::Colour (0xff291e2b) };
    const juce::Colour colours[] { text1, structureLit, curveMain, greenAccent, dynRange.brighter (0.4f),
                                  anSc, juce::Colour (0xffc6adf5), juce::Colour (0xff94cbfa) };
    const auto index = juce::jlimit<int> (graphiteFill, plum, choices.fill) - graphiteFill;
    const auto colourFor = [&] (int id) { return colours[id >= ivory && id <= ice ? id - ivory : index]; };
    const auto accent = colourFor (choices.accent);
    return { fills[index], accent, choices.ink == followAccent ? accent : colourFor (choices.ink) };
}

inline ProductPalette productPalette (const juce::String& slug) { return resolvePalette (suggestedChoices (slug)); }
} // namespace gallery
