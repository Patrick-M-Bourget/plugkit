#include "Gallery.h"

#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/Overlay.h"
#include "plugkit/ui/staple/controls/SegmentedSwitch.h"
#include "plugkit/ui/staple/controls/Tween.h"

namespace gallery
{

namespace colour = staple::tokens::colour;

const char* nameOf (State state)
{
    switch (state)
    {
        case State::rest: return "rest";
        case State::hover: return "hover";
        case State::disabled: return "disabled";
    }
    return "";
}

namespace
{

// Lets JUCE's timers run for milliseconds, then until no Tween is easing (at most 3 s): as the test harness's
// settleAnimations, for rendering without a message loop.
void settle (int milliseconds)
{
    const auto pump = [] (juce::uint32 until) {
        while (juce::Time::getMillisecondCounter() < until)
        {
            juce::Timer::callPendingTimersSynchronously();
            juce::Thread::sleep (5);
        }
    };
    pump (juce::Time::getMillisecondCounter() + static_cast<juce::uint32> (milliseconds));
    const auto giveUp = juce::Time::getMillisecondCounter() + 3000u;
    while (staple::Tween::numberEasing() > 0 && juce::Time::getMillisecondCounter() < giveUp)
        pump (juce::Time::getMillisecondCounter() + 16u);
}

juce::MouseEvent pointerAt (juce::Component& target, juce::Point<float> position)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(),
             position,
             {},
             juce::MouseInputSource::defaultPressure,
             juce::MouseInputSource::defaultOrientation,
             juce::MouseInputSource::defaultRotation,
             juce::MouseInputSource::defaultTiltX,
             juce::MouseInputSource::defaultTiltY,
             &target,
             &target,
             now,
             position,
             now,
             1,
             false };
}

} // namespace

// Specimen ------------------------------------------------------------------------------------------------------------

Specimen::Specimen (const juce::String& n, const juce::String& h, const juce::String& t, int stageWidth, int stageHeight)
    : name (n), header (h), note (t)
{
    stageArea.setSize (stageWidth, stageHeight);
    addAndMakeVisible (stageArea);
    setSize (idealWidth(), idealHeight());
}

Specimen::~Specimen()
{
    // The pieces go before what they attach to (kept), and leave the stage first.
    stageArea.removeAllChildren();
    while (! pieces.empty())
        pieces.pop_back(); // Detach listeners before destroying the sliders they reference.
    kept.clear();
}

juce::Component& Specimen::place (juce::Component& piece, juce::Rectangle<int> bounds)
{
    stageArea.addAndMakeVisible (piece);
    piece.setBounds (bounds);
    if (hoverTarget == nullptr)
        hoverTarget = &piece;
    return piece;
}

void Specimen::fitStage()
{
    auto used = stageArea.getLocalBounds();
    for (auto* child : stageArea.getChildren())
        used = used.getUnion (child->getBounds().expanded (0, 4));
    stageArea.setSize (used.getRight(), used.getBottom());
}

int Specimen::noteHeight() const
{
    if (note.isEmpty())
        return 0;
    juce::AttributedString text;
    text.append (note, staple::font (staple::tokens::size::fs2), colour::text3);
    juce::TextLayout layout;
    layout.createLayout (text, static_cast<float> (idealWidth() - 2 * pad));
    return static_cast<int> (std::ceil (layout.getHeight())) + noteGap;
}

int Specimen::idealWidth() const
{
    const int text = std::max (staple::textWidth (staple::font (staple::tokens::size::fs1), header),
                               staple::textWidth (staple::font (staple::tokens::size::fs4, staple::Weight::semiBold), name));
    return std::max (stageArea.getWidth(), std::min (text + 4, 560 - 2 * pad)) + 2 * pad;
}

int Specimen::idealHeight() const { return titleHeight + stageArea.getHeight() + noteHeight() + pad; }

void Specimen::paint (juce::Graphics& g)
{
    const auto card = getLocalBounds().toFloat();
    g.setColour (colour::surface1);
    g.fillRoundedRectangle (card, staple::tokens::size::r3);
    g.setColour (colour::line1);
    g.drawRoundedRectangle (card.reduced (0.5f), staple::tokens::size::r3, 1.0f);

    auto top = getLocalBounds().reduced (pad, 0).removeFromTop (titleHeight).withTrimmedTop (10);
    g.setColour (colour::text1);
    g.setFont (staple::font (staple::tokens::size::fs4, staple::Weight::semiBold));
    g.drawText (name, top.removeFromTop (17), juce::Justification::centredLeft);
    g.setColour (colour::text4);
    g.setFont (staple::font (staple::tokens::size::fs1));
    g.drawText (header, top.removeFromTop (13), juce::Justification::centredLeft);

    if (note.isNotEmpty())
    {
        juce::AttributedString text;
        text.append (note, staple::font (staple::tokens::size::fs2), colour::text3);
        juce::TextLayout layout;
        layout.createLayout (text, static_cast<float> (idealWidth() - 2 * pad));
        layout.draw (g, juce::Rectangle<float> (static_cast<float> (pad), static_cast<float> (stageArea.getBottom() + noteGap),
                                                static_cast<float> (idealWidth() - 2 * pad), layout.getHeight()));
    }
}

void Specimen::resized() { stageArea.setTopLeftPosition ((getWidth() - stageArea.getWidth()) / 2, titleHeight); }

// Page ----------------------------------------------------------------------------------------------------------------

Page::Page (const PageInfo& i, GalleryProcessor& processor, State s, int width) : info (i), state (s), tick (processor)
{
    setOpaque (true);
    staple::markOverlayLayer (*this);
    processor.reset();
    PageContext context { processor, [this] (const juce::String& name, const juce::String& header, const juce::String& note, int w, int h) -> Specimen& {
                             auto& specimen = *specimens.emplace_back (std::make_unique<Specimen> (name, header, note, w, h));
                             addAndMakeVisible (specimen);
                             return specimen;
                         } };
    info.build (context);
    layOut (width);
}

Page::~Page()
{
    removeAllChildren();
    specimens.clear();
}

void Page::layOut (int width)
{
    int x = margin, y = margin + headerHeight, rowHeight = 0;
    for (auto& specimen : specimens)
    {
        specimen->fitStage();
        specimen->setSize (specimen->idealWidth(), specimen->idealHeight());
        if (x > margin && x + specimen->getWidth() > width - margin)
        {
            x = margin;
            y += rowHeight + gap;
            rowHeight = 0;
        }
        specimen->setTopLeftPosition (x, y);
        x += specimen->getWidth() + gap;
        rowHeight = std::max (rowHeight, specimen->getHeight());
    }
    setSize (width, y + rowHeight + margin);
}

void Page::applyState()
{
    for (auto& specimen : specimens)
        specimen->shown();
    for (auto& specimen : specimens)
    {
        if (specimen->fixed())
            continue;
        if (state == State::disabled)
            specimen->stage().setEnabled (false);
        else if (state == State::hover)
        {
            auto* target = specimen->getHoverTarget();
            if (target == nullptr)
                continue;
            const auto centre = target->getLocalBounds().getCentre();
            auto* under = target->getComponentAt (centre);
            if (under == nullptr)
                under = target;
            if (auto* button = dynamic_cast<juce::Button*> (under))
            {
                button->setState (juce::Button::buttonOver);
                continue;
            }
            const auto at = under->getLocalPoint (target, centre).toFloat();
            under->mouseEnter (pointerAt (*under, at));
            under->mouseMove (pointerAt (*under, at));
        }
    }
}

void Page::paint (juce::Graphics& g)
{
    g.fillAll (colour::bg0);
    auto header = getLocalBounds().reduced (margin, 0).withTrimmedTop (margin).removeFromTop (headerHeight);
    g.setColour (colour::text1);
    g.setFont (staple::font (staple::tokens::size::fs5 + 4.0f, staple::Weight::bold));
    g.drawText (info.name, header.removeFromTop (26), juce::Justification::centredLeft);
    g.setColour (colour::text3);
    g.setFont (staple::font (staple::tokens::size::fs3));
    auto line = header.removeFromTop (20);
    g.drawText (info.description, line, juce::Justification::centredLeft);
    g.setColour (colour::text4);
    g.drawText (juce::String ("State: ") + nameOf (state), line, juce::Justification::centredRight);
}

// GalleryView ---------------------------------------------------------------------------------------------------------

namespace
{

// A page's entry in the sidebar: its name, lit while shown.
class PageButton final : public juce::Button
{
public:
    explicit PageButton (const juce::String& name) : juce::Button (name) { setClickingTogglesState (false); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto area = getLocalBounds().toFloat().reduced (8.0f, 2.0f);
        if (getToggleState() || over || down)
        {
            g.setColour (getToggleState() ? colour::fill2 : colour::fill1);
            g.fillRoundedRectangle (area, staple::tokens::size::r2);
        }
        if (getToggleState())
        {
            g.setColour (colour::curveMain);
            g.fillRoundedRectangle (area.withWidth (3.0f).reduced (0.0f, 7.0f), 1.5f);
        }
        g.setColour (getToggleState() ? colour::text1 : colour::text2);
        g.setFont (staple::font (staple::tokens::size::fs4, getToggleState() ? staple::Weight::semiBold : staple::Weight::medium));
        g.drawText (getName(), area.withTrimmedLeft (14.0f), juce::Justification::centredLeft);
    }
};

} // namespace

GalleryView::GalleryView (GalleryProcessor& p) : processor (p)
{
    lookAndFeel.setRefinedSurfaces (true);
    lookAndFeel.setColour (staple::LookAndFeel::accentId, colour::structureLit);
    setLookAndFeel (&lookAndFeel);
    setOpaque (true);
    for (int i = 0; i < static_cast<int> (pages().size()); ++i)
    {
        auto& button = *pageButtons.emplace_back (std::make_unique<PageButton> (pages()[static_cast<size_t> (i)].name));
        button.onClick = [this, i] { show (i, state); };
        addAndMakeVisible (button);
    }
    auto states = std::make_unique<staple::SegmentedSwitch> ("State", juce::StringArray { "Rest", "Hover", "Disabled" },
                                                             [this] (int picked) { show (current, static_cast<State> (picked)); });
    states->setRefined (true);
    stateSwitch = std::move (states);
    addAndMakeVisible (*stateSwitch);
    fillChoice.setName ("Surface fill");
    inkChoice.setName ("Knob icons and values");
    fillChoice.addItemList ({ "Navy", "Graphite", "Warm charcoal", "Forest", "Plum" }, 1);
    inkChoice.addItemList ({ "Amber", "Ivory", "Mint", "Rose", "Follow accent" }, 1);
    fillChoice.setSelectedId (1, juce::dontSendNotification);
    inkChoice.setSelectedId (1, juce::dontSendNotification);
    addAndMakeVisible (fillChoice);
    addAndMakeVisible (inkChoice);
    fillChoice.onChange = [this] {
        const juce::Colour fills[] { {}, juce::Colour (0xff202124), juce::Colour (0xff28221e),
                                    juce::Colour (0xff162621), juce::Colour (0xff291e2b) };
        const int i = fillChoice.getSelectedItemIndex();
        if (i >= 0)
            lookAndFeel.setColour (staple::LookAndFeel::fillId, fills[i]);
        repaint();
    };
    inkChoice.onChange = [this] {
        const juce::Colour inks[] { colour::curveMain, colour::text1, colour::anSc, colour::dynRange.brighter (0.45f),
                                   lookAndFeel.findColour (staple::LookAndFeel::accentId).interpolatedWith (colour::text1, 0.16f) };
        const int i = inkChoice.getSelectedItemIndex();
        if (i >= 0)
            lookAndFeel.setColour (staple::LookAndFeel::inkId, inks[i]);
        repaint();
    };
    auto choices = std::make_unique<staple::SegmentedSwitch> ("Accent", juce::StringArray { "Blue", "Amber", "Mint", "Rose" },
        [this] (int index) {
            const juce::Colour colours[] { colour::structureLit, colour::curveMain, colour::anSc, colour::dynRange.brighter (0.3f) };
            lookAndFeel.setColour (staple::LookAndFeel::accentId, colours[index]);
            if (inkChoice.getSelectedId() == 5)
                inkChoice.onChange();
            repaint();
        });
    choices->setRefined (true);
    accents = std::move (choices);
    addAndMakeVisible (*accents);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
    setSize (1280, 860);
    show (0, State::rest);
}

GalleryView::~GalleryView()
{
    viewport.setViewedComponent (nullptr, false);
    page.reset();
    setLookAndFeel (nullptr);
}

void GalleryView::show (int pageIndex, State newState)
{
    current = pageIndex;
    state = newState;
    for (size_t i = 0; i < pageButtons.size(); ++i)
        pageButtons[i]->setToggleState (static_cast<int> (i) == current, juce::dontSendNotification);
    static_cast<staple::SegmentedSwitch&> (*stateSwitch).setChosen (static_cast<int> (state));
    viewport.setViewedComponent (nullptr, false);
    page.reset(); // Disconnect the outgoing page before the next Page resets the processor.
    page = std::make_unique<Page> (pages()[static_cast<size_t> (current)], processor, state,
                                   std::max (720, viewport.getWidth() - viewport.getScrollBarThickness()));
    viewport.setViewedComponent (page.get(), false);
    page->applyState();
}

void GalleryView::paint (juce::Graphics& g)
{
    g.fillAll (colour::bg0);
    auto side = getLocalBounds().removeFromLeft (sidebarWidth);
    g.setColour (colour::surface1);
    g.fillRect (side);
    g.setColour (colour::line1);
    g.drawVerticalLine (sidebarWidth - 1, 0.0f, static_cast<float> (getHeight()));
    g.setColour (colour::text1);
    g.setFont (staple::font (staple::tokens::size::fs5, staple::Weight::bold));
    g.drawText ("plugkit", side.reduced (22, 0).removeFromTop (topBarHeight).withTrimmedTop (8).removeFromTop (22), juce::Justification::centredLeft);
    g.setColour (colour::text3);
    g.setFont (staple::font (staple::tokens::size::fs2));
    g.drawText ("Component gallery", side.reduced (22, 0).withTrimmedTop (30).removeFromTop (16), juce::Justification::centredLeft);
    auto top = getLocalBounds().withTrimmedLeft (sidebarWidth).removeFromTop (topBarHeight);
    g.setColour (colour::line1);
    g.drawHorizontalLine (topBarHeight - 1, static_cast<float> (sidebarWidth), static_cast<float> (getWidth()));
    g.setColour (colour::text3);
    g.setFont (staple::font (staple::tokens::size::fs2, staple::Weight::medium));
    g.drawText ("State", top.reduced (20, 0), juce::Justification::centredLeft);
    g.drawText ("Surface fill", 20, fillChoice.getY() - 23, 165, 20, juce::Justification::centredLeft);
    g.drawText ("Knob icons & values", 20, inkChoice.getY() - 23, 165, 20, juce::Justification::centredLeft);
    g.drawText ("Accent", accents->getX() - 60, 0, 52, topBarHeight, juce::Justification::centredRight);
}

void GalleryView::resized()
{
    auto area = getLocalBounds();
    auto side = area.removeFromLeft (sidebarWidth).withTrimmedTop (topBarHeight + 8);
    for (auto& button : pageButtons)
        button->setBounds (side.removeFromTop (34));
    fillChoice.setBounds (18, side.getY() + 36, sidebarWidth - 36, 30);
    inkChoice.setBounds (18, side.getY() + 102, sidebarWidth - 36, 30);
    auto top = area.removeFromTop (topBarHeight);
    auto& states = static_cast<staple::SegmentedSwitch&> (*stateSwitch);
    stateSwitch->setBounds (top.reduced (20, 0).withTrimmedLeft (52).removeFromLeft (states.idealWidth()).withSizeKeepingCentre (states.idealWidth(), 26));
    auto& picker = static_cast<staple::SegmentedSwitch&> (*accents);
    picker.setBounds (top.reduced (20, 0).removeFromRight (picker.idealWidth()).withSizeKeepingCentre (picker.idealWidth(), 26));
    viewport.setBounds (area);
    if (page != nullptr && page->getWidth() != std::max (720, viewport.getWidth() - viewport.getScrollBarThickness()))
        show (current, state);
}

// Rendering -----------------------------------------------------------------------------------------------------------

int renderAll (GalleryProcessor& processor, const juce::File& folder, float scale, const juce::String& onlySlug, bool restOnly)
{
    folder.createDirectory();
    staple::LookAndFeel lookAndFeel;
    juce::Component root;
    lookAndFeel.setRefinedSurfaces (true);
    lookAndFeel.setColour (staple::LookAndFeel::accentId, colour::structureLit);
    root.setLookAndFeel (&lookAndFeel);
    root.addToDesktop (0);
    root.setVisible (true);
    int written = 0;
    for (const auto& info : pages())
    {
        if (onlySlug.isNotEmpty() && info.slug != onlySlug)
            continue;
        for (const auto state : { State::rest, State::hover, State::disabled })
        {
            if (restOnly && state != State::rest)
                continue;
            Page page (info, processor, state, 1080);
            root.setSize (page.getWidth(), page.getHeight());
            root.addAndMakeVisible (page);
            settle (150);
            page.applyState();
            settle (350);
            const auto image = page.createComponentSnapshot (page.getLocalBounds(), true, scale);
            const auto name = info.slug + (state == State::rest ? juce::String() : juce::String ("-") + nameOf (state));
            const auto file = folder.getChildFile (name + ".png");
            file.deleteFile();
            juce::FileOutputStream stream (file);
            if (stream.openedOk() && juce::PNGImageFormat().writeImageToStream (image, stream))
                ++written;
            root.removeChildComponent (&page);
        }
    }
    root.setLookAndFeel (nullptr);
    return written;
}

} // namespace gallery
