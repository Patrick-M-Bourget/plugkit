// New in plugkit: a display's tray (DisplayTray.h).

#include "DisplayTray.h"

#include "../Fonts.h"
#include "../LookAndFeel.h"
#include "../Help.h"
#include "../Painting.h"
#include "../Tokens.h"

namespace staple
{

namespace colour = tokens::colour;

// The « and » tabs: the chevrons in text2, brighter on hover, on a menu-coloured pill for the closed tab.
class DisplayTray::Tab final : public juce::Button
{
public:
    Tab (const juce::String& name, const juce::String& chevron, bool pill) : juce::Button (name), text (chevron), onPill (pill)
    {
        setTitle (name);
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto area = getLocalBounds().toFloat();
        if (onPill)
        {
            g.setColour (LookAndFeel::surface (*this, colour::menu).withAlpha (0.9f));
            g.fillRoundedRectangle (area, area.getHeight() / 2.0f);
        }
        g.setColour (highlighted || down || hasKeyboardFocus (false) ? LookAndFeel::accent (*this, colour::text1) : colour::text2);
        g.setFont (font (tokens::size::fs4, Weight::semiBold));
        g.drawText (text, getLocalBounds().translated (0, -1), juce::Justification::centred, false);
    }

private:
    juce::String text;
    bool onPill;
};

DisplayTray::DisplayTray (const juce::String& name)
    : tab (std::make_unique<Tab> ("Open " + name, juce::String::fromUTF8 ("\xc2\xab"), true)),
      closer (std::make_unique<Tab> ("Close " + name, juce::String::fromUTF8 ("\xc2\xbb"), false)),
      slide (tokens::motion::dur3Ms, 0.0f)
{
    setTitle (name);
    setInterceptsMouseClicks (true, true);
    addAndMakeVisible (*tab);
    addChildComponent (*closer);
    setHelp (*tab, "Opens " + name);
    setHelp (*closer, "Closes " + name);
    tab->onClick = [this] {
        setOpen (true, true);
        if (onToggled != nullptr)
            onToggled (true);
    };
    closer->onClick = [this] {
        setOpen (false, true);
        if (onToggled != nullptr)
            onToggled (false);
    };
    slide.apply = [this] (float) { layOut(); };
}

DisplayTray::~DisplayTray() { slide.apply = nullptr; }

juce::Button& DisplayTray::openTab() { return *tab; }
juce::Button& DisplayTray::closeTab() { return *closer; }

void DisplayTray::setContent (juce::Component* newContent, juce::Point<int> size)
{
    if (held != nullptr && held->getParentComponent() == this)
        removeChildComponent (held);
    held = newContent;
    contentSize = size;
    if (held != nullptr)
        addChildComponent (*held);
    layOut();
}

void DisplayTray::setOpen (bool open, bool animate)
{
    if (animate && isShowing())
        slide.towards (open ? 1.0f : 0.0f);
    else
        slide.jump (open ? 1.0f : 0.0f);
    layOut();
}

juce::Point<int> DisplayTray::cardSize (juce::Point<int> size) { return { size.x + paddingX + paddingRight, size.y + paddingTop + paddingBottom }; }

juce::Rectangle<int> DisplayTray::cardArea() const
{
    const auto card = cardSize (contentSize);
    const int width = std::min (card.x, getWidth() - 2 * margin), height = std::min (card.y, getHeight() - 2 * margin);
    return { margin, getHeight() - margin - height, std::max (0, width), std::max (0, height) };
}

juce::Rectangle<int> DisplayTray::shownCardArea() const
{
    const auto card = cardArea();
    // It slides in from the left: the part out so far, its right edge leading.
    const int out = juce::roundToInt (static_cast<float> (card.getWidth()) * juce::jlimit (0.0f, 1.0f, slide.value()));
    return card.withWidth (out);
}

juce::Rectangle<int> DisplayTray::tabArea() const { return { margin, getHeight() - margin - tabHeight, tabWidth, tabHeight }; }

bool DisplayTray::hitTest (int x, int y)
{
    const juce::Point<int> p { x, y };
    return (tab->isVisible() && tabArea().contains (p)) || (slide.value() > 0.0f && shownCardArea().contains (p));
}

void DisplayTray::resized() { layOut(); }

void DisplayTray::layOut()
{
    const float out = juce::jlimit (0.0f, 1.0f, slide.value());
    const bool showingCard = out > 0.0f || slide.target() > 0.0f;
    tab->setBounds (tabArea());
    tab->setVisible (! showingCard);
    const auto card = cardArea(), shown = shownCardArea();
    // The content stays at its full width and slides with the card's leading edge; the tray clips it to the card.
    const int shift = shown.getWidth() - card.getWidth();
    if (held != nullptr)
    {
        held->setBounds (juce::Rectangle<int> (contentSize.x, contentSize.y).withPosition (card.getX() + paddingX + shift, card.getY() + paddingTop));
        held->setVisible (showingCard);
        held->setAlpha (out);
    }
    closer->setBounds (card.getRight() - closerSize - 4 + shift, card.getY() + 4, closerSize, closerSize);
    closer->setVisible (showingCard);
    closer->setAlpha (out);
    repaint();
}

void DisplayTray::paint (juce::Graphics& g)
{
    const float out = juce::jlimit (0.0f, 1.0f, slide.value());
    if (out <= 0.0f)
        return;
    const auto shown = shownCardArea().toFloat();
    // eq1's floating shape: a raised card with a soft shadow under it and no outline, fading in as it slides out.
    juce::Graphics::ScopedSaveState state (g);
    g.beginTransparencyLayer (out);
    drawSoftShadow (g, shown, tokens::size::r3, tokens::shadow::shadow1);
    g.setColour (LookAndFeel::surface (*this, colour::menu).withAlpha (0.94f));
    g.fillRoundedRectangle (shown, tokens::size::r3);
    g.setColour (LookAndFeel::surface (*this, colour::surface1));
    g.fillRoundedRectangle (shown, tokens::size::r3);
    g.endTransparencyLayer();
}

} // namespace staple
