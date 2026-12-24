// Copied from eq1's plugin/staple/controls/TextChip.cpp (eq1 at dbb1127); listed in eq1#231.

#include "TextChip.h"
#include "../LookAndFeel.h"

#include "../Accessibility.h"
#include "../Light.h"

#include <algorithm>
#include <cmath>

namespace staple
{

namespace
{
namespace colour = tokens::colour;

const juce::Identifier footerProperty { "stapleFooter" };

constexpr float filledPadding = 8.0f, plainPadding = 6.0f;
} // namespace

TextChip::TextChip (const juce::String& text, Look l, float size, Weight w)
    : juce::Button (text), look (l), fontSize (size), weight (w), paddingLeft (look == Look::filled ? filledPadding : plainPadding),
      paddingRight (paddingLeft)
{
    setHasFocusOutline (true);
    setMouseClickGrabsKeyboardFocus (false);
}

void TextChip::markFooter (juce::Component& footer) { footer.getProperties().set (footerProperty, true); }

void TextChip::setChevron (bool shown)
{
    chevron = shown ? std::optional<Chevron> (Chevron {}) : std::nullopt;
    repaint();
}

void TextChip::setChevron (Chevron newLook)
{
    chevron = newLook;
    repaint();
}

void TextChip::setInlineLabel (juce::String label, int column)
{
    inlineLabel = std::move (label);
    labelSpace = std::max (column, textWidth (font (fontSize), inlineLabel));
    repaint();
}

void TextChip::setPadding (float left, float right)
{
    paddingLeft = left;
    paddingRight = right;
    repaint();
}

void TextChip::setTextJustification (juce::Justification j)
{
    justification = j;
    repaint();
}

void TextChip::setInk (std::optional<juce::Colour> colour)
{
    fixedInk = colour;
    repaint();
}

juce::Font TextChip::textFont() const { return font (fontSize, weight); }

int TextChip::getIdealWidth() const { return idealWidthFor (getButtonText()); }

int TextChip::widestIdealWidth (const juce::StringArray& texts) const
{
    int widest = 0;
    for (const auto& text : texts)
        widest = std::max (widest, idealWidthFor (text));
    return widest;
}

int TextChip::idealWidthFor (const juce::String& text) const
{
    float width = juce::GlyphArrangement::getStringWidth (textFont(), text) + labelExtent() + paddingLeft + paddingRight;
    if (chevron)
        width += innerGap (chevron->gap) + chevron->size;
    return static_cast<int> (std::ceil (width));
}

void paintSelectorSurface (juce::Graphics& g, const juce::Component& component, juce::Rectangle<float> bounds, bool hovered, bool active)
{
    if (! component.isEnabled() || (! hovered && ! active)) return;
    const auto accent = staple::LookAndFeel::accent (component, colour::text1);
    g.setColour (active ? accent.withAlpha (0.09f) : colour::fill1);
    g.fillRoundedRectangle (bounds.reduced (0.0f, 1.0f), tokens::size::r2);
}

void TextChip::setMenuOpen (bool open)
{
    menuOpen = open;
    repaint();
}

void TextChip::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const float alpha = enabledAlpha (*this);
    const auto bounds = getLocalBounds().toFloat();
    const bool expanded = isExpanded();
    if (chevron)
    {
        // Expanded footer trays draw their own continuous fill behind the readout.
        if (! chevron->expanded) paintSelectorSurface (g, *this, bounds, highlighted, down || menuOpen);
    }
    else if (look == Look::filled)
    {
        const auto refined = staple::LookAndFeel::usesRefinedSurfaces (*this);
        g.setColour (lit (refined ? staple::LookAndFeel::surface (*this, colour::refinedFaceMid) : colour::fill1, highlighted, down).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (bounds, tokens::size::r2);
        if (refined)
        {
            g.setColour (staple::LookAndFeel::accent (*this, colour::structureLit).withAlpha (0.42f * alpha));
            g.drawRoundedRectangle (bounds.reduced (0.5f), tokens::size::r2, 1.0f);
        }
    }
    else if (highlighted || down)
    {
        g.setColour (colour::fill1.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (bounds, tokens::size::r2);
    }

    const auto ink = fixedInk.value_or (inlineLabel.isNotEmpty() || look == Look::filled || highlighted || down || expanded || getToggleState() ? colour::text1 : colour::text2)
                         .withMultipliedAlpha (alpha);
    auto area = bounds.withTrimmedLeft (paddingLeft).withTrimmedRight (paddingRight);
    if (labelSpace > 0)
    {
        g.setFont (font (fontSize));
        g.setColour (colour::text2.withMultipliedAlpha (alpha));
        g.drawText (inlineLabel, area.removeFromLeft (labelExtent()), juce::Justification::centredLeft, false);
    }
    const auto value = shownText();
    if (chevron)
    {
        const auto content = std::ceil (juce::GlyphArrangement::getStringWidth (textFont(), value)) + innerGap (chevron->gap) + chevron->size;
        area.setWidth (std::min (area.getWidth(), content));
        const auto arrow = (expanded || down) && isEnabled() ? staple::LookAndFeel::accent (*this, ink).withMultipliedAlpha (alpha) : ink;
        drawIcon (g, chevron->icon, area.removeFromRight (chevron->size).withSizeKeepingCentre (chevron->size, chevron->size),
                  arrow.withMultipliedAlpha ((expanded || highlighted || down) && isEnabled() ? 0.95f : chevron->alpha));
        area.removeFromRight (innerGap (chevron->gap));
    }
    g.setFont (textFont());
    g.setColour (ink);
    g.drawText (value, area,
                justification.value_or (chevron ? juce::Justification::centredLeft : juce::Justification::centred), true);
}

std::unique_ptr<juce::AccessibilityHandler> TextChip::createAccessibilityHandler()
{
    if (chevron)
        return accessibility::handler (*this, juce::AccessibilityRole::button,
                                       [this] { return textIsValue ? getButtonText() : juce::String(); },
                                       [this] { triggerClick(); }, [this] { return isExpanded(); });
    if (! textIsValue)
        return juce::Button::createAccessibilityHandler();
    return accessibility::handler (*this, juce::AccessibilityRole::button, [this] { return getButtonText(); }, [this] { triggerClick(); });
}

} // namespace staple
