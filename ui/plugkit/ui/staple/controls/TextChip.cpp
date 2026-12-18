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

bool inFooter (const juce::Component& chip)
{
    for (auto* parent = chip.getParentComponent(); parent != nullptr; parent = parent->getParentComponent())
        if (parent->getProperties().contains (footerProperty))
            return true;
    return false;
}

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
    float width = juce::GlyphArrangement::getStringWidth (textFont(), text) + paddingLeft + paddingRight;
    if (chevron)
        width += chevron->gap + chevron->size;
    return static_cast<int> (std::ceil (width));
}

void TextChip::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const float alpha = enabledAlpha (*this);
    const auto bounds = getLocalBounds().toFloat();
    // The upward selectors in the footer share its surface, like Output.
    // Keep their existing padding, value ink and menu affordance.
    const bool footerChoice = chevron && chevron->icon == Icon::chevronUp && inFooter (*this);
    if (look == Look::filled && ! footerChoice)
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

    const auto ink = fixedInk.value_or (look == Look::filled || highlighted || down || getToggleState() ? colour::text1 : colour::text2)
                         .withMultipliedAlpha (alpha);
    auto area = bounds.withTrimmedLeft (paddingLeft).withTrimmedRight (paddingRight);
    if (chevron)
    {
        const bool expanded = chevron->icon == Icon::dropdown && inFooter (*this);
        const auto arrow = expanded ? staple::LookAndFeel::accent (*this, ink).withMultipliedAlpha (alpha) : ink;
        drawIcon (g, chevron->icon, area.removeFromRight (chevron->size).withSizeKeepingCentre (chevron->size, chevron->size),
                  arrow.withMultipliedAlpha (expanded ? 0.9f : chevron->alpha));
        area.removeFromRight (chevron->gap);
    }
    g.setFont (textFont());
    g.setColour (ink);
    g.drawText (shownText(), area,
                justification.value_or (chevron ? juce::Justification::centredLeft : juce::Justification::centred), true);
}

std::unique_ptr<juce::AccessibilityHandler> TextChip::createAccessibilityHandler()
{
    if (! textIsValue)
        return juce::Button::createAccessibilityHandler();
    return accessibility::handler (*this, juce::AccessibilityRole::button, [this] { return getButtonText(); }, [this] { triggerClick(); });
}

} // namespace staple
