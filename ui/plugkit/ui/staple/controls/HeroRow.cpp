// New in plugkit: limiter1's Body (limiter1 at 45261a8) and comp1's Compressor section (comp1 at 987322a) laid out
// their large knobs and slide-out panels this way by hand.
#include "HeroRow.h"

#include "../Fonts.h"
#include "../Help.h"
#include "../Tokens.h"

namespace staple
{

namespace colour = tokens::colour;

HeroRow::HeroRow() : plugkit::ui::EditorTick::Client (static_cast<juce::Component&> (*this))
{
    setName ("Hero Row");
    // The row only places its controls; a click between them reaches what is under it (the slab, the display).
    setInterceptsMouseClicks (false, true);
}

HeroRow::~HeroRow()
{
    for (auto& entry : entries)
        if (entry.slide != nullptr)
            entry.slide->apply = nullptr;
}

void HeroRow::add (HeroControl& hero, SlideOutPanel* panel, const juce::String& openerName, const juce::String& help)
{
    entries.push_back ({ &hero, panel, nullptr, nullptr });
    auto& entry = entries.back();
    addAndMakeVisible (hero);
    if (panel != nullptr)
    {
        addChildComponent (*panel);
        const auto name = openerName.isNotEmpty() ? openerName : hero.getTitle() + " Panel";
        entry.chevron = std::make_unique<IconButton> (name, Icon::dynamicsOpen);
        // Titled, so a screen reader reads its name and not JUCE's fallback to the button's text.
        entry.chevron->setTitle (name);
        entry.chevron->setIconSize (14.0f);
        entry.chevron->setRestColour (colour::text3);
        if (help.isNotEmpty())
            setHelp (*entry.chevron, help);
        addAndMakeVisible (*entry.chevron);
        entry.slide = std::make_unique<Tween> (tokens::motion::dur3Ms, 0.0f);

        auto* heroPtr = &hero;
        entry.slide->apply = [this, heroPtr] (float) {
            auto* e = find (*heroPtr);
            e->panel->setVisible (e->slide->value() > 0.0f || e->slide->target() > 0.0f);
            e->chevron->setIconRotation (e->slide->value() * juce::MathConstants<float>::pi);
            resized();
            if (onWidthChange != nullptr)
                onWidthChange();
        };
        entry.chevron->onClick = [this, heroPtr] { showPanel (*heroPtr, ! isPanelOpen (*heroPtr), true); };
    }
    // Tab walks the row as it reads: each hero, then its », then its panel's controls, in the order they were added. A
    // panel sits above its hero's title, so JUCE's top-to-bottom order would visit the panel first.
    hero.setExplicitFocusOrder (++focusOrder);
    if (entry.chevron != nullptr)
    {
        entry.chevron->setExplicitFocusOrder (++focusOrder);
        panel->setExplicitFocusOrder (++focusOrder);
    }
    resized();
}

HeroRow::Entry* HeroRow::find (const HeroControl& hero)
{
    for (auto& entry : entries)
        if (entry.hero == &hero)
            return &entry;
    return nullptr;
}

const HeroRow::Entry* HeroRow::find (const HeroControl& hero) const
{
    for (const auto& entry : entries)
        if (entry.hero == &hero)
            return &entry;
    return nullptr;
}

IconButton* HeroRow::opener (const HeroControl& hero)
{
    auto* entry = find (hero);
    return entry != nullptr ? entry->chevron.get() : nullptr;
}

bool HeroRow::isPanelOpen (const HeroControl& hero) const
{
    const auto* entry = find (hero);
    return entry != nullptr && entry->slide != nullptr && entry->slide->target() > 0.0f;
}

void HeroRow::showPanel (const HeroControl& hero, bool open, bool animate)
{
    auto* entry = find (hero);
    if (entry == nullptr || entry->slide == nullptr)
        return;
    const bool changes = isPanelOpen (hero) != open;
    entry->chevron->setToggleState (open, juce::dontSendNotification);
    // A jump calls apply itself, as each frame of an easing does.
    if (animate)
        entry->slide->towards (open ? 1.0f : 0.0f);
    else
        entry->slide->jump (open ? 1.0f : 0.0f);
    showOpener (*entry);
    if (changes && onPanelShown != nullptr)
        onPanelShown (*entry->hero, open);
}

void HeroRow::setSectionOn (const HeroControl& hero, std::function<bool()> isOn, juce::Colour colour)
{
    auto* entry = find (hero);
    if (entry == nullptr || entry->chevron == nullptr)
        return;
    entry->isOn = std::move (isOn);
    entry->onColour = colour;
    showOpener (*entry);
}

bool HeroRow::isSectionLit (const HeroControl& hero) const
{
    const auto* entry = find (hero);
    return entry != nullptr && entry->lit;
}

void HeroRow::tick (double)
{
    for (auto& entry : entries)
        if (entry.chevron != nullptr && entry.isOn != nullptr && entry.isOn() != entry.lit)
            showOpener (entry);
}

void HeroRow::showOpener (Entry& entry)
{
    auto& chevron = *entry.chevron;
    const bool open = entry.slide->target() > 0.0f;
    entry.lit = entry.isOn != nullptr && entry.isOn();
    // Open, the » is lit (its toggle state); closed, it rests. A section that is on colours both.
    chevron.setLitColour (entry.lit ? entry.onColour : colour::text1);
    chevron.setRestColour (entry.lit ? entry.onColour : open ? colour::text1 : colour::text3);
    chevron.setDescription (entry.lit ? "On" : "");
    chevron.repaint();
}

namespace
{
bool includesWheel (const auto& heroes)
{
    return std::any_of (heroes.begin(), heroes.end(), [] (const auto& entry) {
        return entry.hero->knob().getDiameter() >= tokens::knob::refined::wheelCompact;
    });
}

int columnWidth (const HeroControl& hero, bool hasWheel)
{
    return hasWheel ? std::max (mainPanel::heroColumn, hero.knobSize()) : mainPanel::heroColumn;
}
} // namespace

int HeroRow::idealWidth() const
{
    // Reserve the standard column for ordinary heroes. A wheel-sized face
    // needs its full footprint, including glow and any ring, before its drawer.
    const bool hasWheel = includesWheel (entries);
    int extra = 0;
    for (const auto& entry : entries)
        extra += columnWidth (*entry.hero, hasWheel) - mainPanel::heroColumn;
    float open = 0.0f;
    for (const auto& entry : entries)
        if (entry.slide != nullptr && entry.panel != nullptr)
            open += entry.slide->value() * static_cast<float> (openPanelWidth (*entry.panel));
    return extra + mainPanel::heroesWidth (static_cast<int> (entries.size()), juce::roundToInt (open));
}

int HeroRow::idealHeight() const
{
    const int centre = faceCentreY();
    int below = 0;
    for (const auto& entry : entries)
    {
        const auto& hero = *entry.hero;
        below = std::max (below, hero.idealHeight() - hero.knobTop() - entry.hero->knobSize() / 2);
    }
    return centre + below;
}

int HeroRow::faceCentreY() const
{
    // Rings change a knob's footprint. Align the faces, leaving room for any icons and panel.
    int centre = 0;
    for (const auto& entry : entries)
    {
        centre = std::max (centre, entry.hero->knobTop() + entry.hero->knobSize() / 2);
        if (entry.panel != nullptr && entry.hero->knob().getLook() == Knob::Look::refined)
            centre = std::max (centre, entry.panel->idealHeight() / 2);
    }
    return centre;
}

void HeroRow::resized()
{
    // With a large centre wheel, spread the neighbouring controls into the
    // available space. The wheel stays clear of the drawer at every width.
    const int gaps = static_cast<int> (entries.size()) - 1;
    const bool hasWheel = includesWheel (entries);
    const int width = idealWidth();
    const int extraGap = hasWheel && gaps > 0 ? std::clamp ((getWidth() - width) / gaps, 0, mainPanel::wheelExtraGap) : 0;
    int x = getWidth() / 2 - (width + extraGap * gaps) / 2;
    const int centre = faceCentreY(), height = idealHeight();
    for (auto& entry : entries)
    {
        auto& hero = *entry.hero;
        const bool besideWheel = hasWheel && hero.knob().getDiameter() < tokens::knob::refined::wheelCompact;
        const int axis = besideWheel ? height - HeroControl::titleHeight - mainPanel::wheelSideCentreToLabel : centre;
        const int y = std::clamp (axis - hero.knobTop() - hero.knobSize() / 2, 0, height - hero.idealHeight());
        const int column = columnWidth (hero, hasWheel);
        hero.setBounds (x, y, column, height - y);
        x += column;
        if (entry.panel != nullptr)
        {
            // The panel opens right of its knob, centred on the knob's face, and takes its room as it slides.
            const int room = juce::roundToInt (entry.slide->value() * static_cast<float> (openPanelWidth (*entry.panel)));
            const int panelHeight = entry.panel->idealHeight();
            const int faceY = hero.getY() + hero.knob().getBounds().getCentreY();
            entry.panel->setBounds (x + panelGap, faceY - panelHeight / 2, std::max (0, room - 2 * panelGap), panelHeight);
            x += room;
            // The » just right of the hero's title, as eq1's sits right of its Gain's.
            const int side = tokens::slideOut::icon;
            const int titleWidth = textWidth (readoutValueFont(), hero.getTitle());
            const int titleLine = height - HeroControl::titleHeight / 2;
            entry.chevron->setBounds (hero.getBounds().getCentreX() + titleWidth / 2 + 4, titleLine - side / 2, side, side);
        }
        x += mainPanel::heroGap + extraGap;
    }
}

} // namespace staple
