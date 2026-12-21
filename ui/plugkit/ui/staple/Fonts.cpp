// Copied from eq1's plugin/staple/Fonts.cpp (eq1 at dbb1127); listed in eq1#231.

#include "Fonts.h"

#include "StapleFonts.h"
#include "Tokens.h"

#include <cmath>

namespace staple
{

Typefaces::Typefaces()
    : weights { juce::Typeface::createSystemTypefaceFor (StapleFonts::manroperegular_ttf, StapleFonts::manroperegular_ttfSize),
                juce::Typeface::createSystemTypefaceFor (StapleFonts::manropemedium_ttf, StapleFonts::manropemedium_ttfSize),
                juce::Typeface::createSystemTypefaceFor (StapleFonts::manropesemibold_ttf, StapleFonts::manropesemibold_ttfSize),
                juce::Typeface::createSystemTypefaceFor (StapleFonts::manropebold_ttf, StapleFonts::manropebold_ttfSize) }
{
}

juce::Typeface::Ptr typeface (Weight weight)
{
    const juce::SharedResourcePointer<Typefaces> typefaces;
    return typefaces->weights[static_cast<size_t> (weight)];
}

juce::Font font (float size, Weight weight)
{
    const juce::SharedResourcePointer<Typefaces> typefaces;
    const std::scoped_lock held (typefaces->fontsLock);
    const auto key = std::pair { weight, size };
    if (const auto made = typefaces->fonts.find (key); made != typefaces->fonts.end())
        return made->second;
    const juce::Font made = juce::FontOptions {}.withTypeface (typefaces->weights[static_cast<size_t> (weight)]).withPointHeight (size).withFeatureEnabled ("tnum");
    return typefaces->fonts.emplace (key, made).first->second;
}

juce::Font sectionTitleFont() { return font (tokens::size::fs3, Weight::bold).withExtraKerningFactor (tokens::size::capsTracking); }

juce::Font labelFont() { return font (tokens::size::fs2, Weight::medium); }

juce::Font capsLabelFont() { return labelFont().withExtraKerningFactor (tokens::size::capsTracking); }

juce::Font readoutLabelFont() { return font (tokens::size::fs2); }
juce::Font readoutValueFont() { return font (tokens::size::fs4); }
juce::Font readoutHeroValueFont() { return font (tokens::size::fs5); }
juce::Font captionFont() { return font (tokens::size::fs2, Weight::bold).withExtraKerningFactor (tokens::size::capsTracking); }

juce::Font wheelValueFont (float diameter)
{
    return font (diameter * tokens::knob::refined::wheelValue, Weight::semiBold);
}

juce::Font numericFaceFont (float diameter, float availableWidth)
{
    if (diameter >= tokens::knob::refined::wheelCompact)
        return wheelValueFont (diameter);
    return font (availableWidth < 40.0f ? tokens::size::fs4 : tokens::size::dialValue, Weight::semiBold);
}

int textWidth (const juce::Font& font, const juce::String& text)
{
    return static_cast<int> (std::ceil (juce::GlyphArrangement::getStringWidth (font, text)));
}

} // namespace staple
