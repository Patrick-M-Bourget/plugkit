#include "Gallery.h"
#include <limits>
#if defined (PLUGKIT_GALLERY_EDITORS)
#include "NativeEditors.h"
#include "plugkit/ui/FooterSelector.h"
#include "plugkit/ui/staple/Help.h"
#endif

#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/Overlay.h"
#include "plugkit/ui/staple/controls/KnobTooltip.h"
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
    // Prefer the plugin's help. Only fall back to the card note over a piece, never empty space.
    if (staple::helpTextOf (piece).isEmpty() && (staple::isHelpedControl (piece) || ! staple::controlsWithoutHelp (piece, true).empty()))
        staple::setHelp (piece, note, name);
    stageArea.addAndMakeVisible (piece);
    piece.setBounds (bounds);
    if (hoverTarget == nullptr)
        hoverTarget = &piece;
    return piece;
}

void Specimen::fitWindow (int available, juce::Component& editor, juce::Component& frame, int width, int height)
{
    // One zoom for every standard editor. Preserve the size difference between tiers.
    // Wider user-resized windows still have to fit. Allow for JUCE rounding bounds outwards.
    const int reference = std::max (width, staple::tokens::layout::editorLargeWidth);
    const float scale = available >= reference ? 1.0f : static_cast<float> (available - 1) / static_cast<float> (reference);
    editor.setTransform (juce::AffineTransform::scale (scale));
    const auto scaled = [scale] (int n) { return static_cast<int> (std::ceil (static_cast<float> (n) * scale)); };
    stageArea.setSize (scaled (width), scaled (height));
    frame.setBounds (stageBounds());
    if (auto* parent = editor.getParentComponent()) parent->childBoundsChanged (&editor);
}

void Specimen::fitControls (juce::Component& child, int width, std::function<int()> height)
{
    auto& frame = make<juce::Component>();
    place (frame, stageBounds());
    frame.addAndMakeVisible (child);
    if (hoverTarget == &frame) setHoverTarget (child);
    onFit = [this, &frame, &child, width, height = std::move (height)] (int available) {
        child.setSize (width, height());
        fitWindow (available, child, frame, width, child.getHeight());
    };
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

Page::Page (const PageInfo& i, GalleryProcessor& fallback, State s, int width, LiveSessions* sessions)
    : info (i), state (s), layoutWidth (width),
#if defined (PLUGKIT_GALLERY_EDITORS)
      live (info.plugin ? makeLiveStudies (info.slug, sessions) : nullptr),
      processor (live ? *live->studies : fallback),
#else
      processor (fallback),
#endif
      tick (processor)
{
    setOpaque (true);
    staple::markOverlayLayer (*this);
    processor.reset();
    if (&processor == &fallback && (info.slug == "delay1" || info.slug == "reverb1"))
        processor.set ("mix", 60);
    PageContext context { processor, state, [this] (const juce::String& name, const juce::String& header, const juce::String& note, int w, int h) -> Specimen& {
                             auto& specimen = *specimens.emplace_back (std::make_unique<Specimen> (name, header, note, w, h));
                             addAndMakeVisible (specimen);
                             return specimen;
                         } };
#if defined (PLUGKIT_GALLERY_EDITORS)
    if (info.slug == "footer") addNativeFooters (context, sessions, [this] { layOut (layoutWidth); });
    if (live) addNativeEditor (context, *live, [this] { layOut (layoutWidth); });
    if (live)
    {
        std::unique_ptr<plugkit::ui::FooterSelector> feed;
        if (live->routeSidechain)
        {
            feed = std::make_unique<plugkit::ui::FooterSelector> ("Sidechain", processor.sidechain.choices,
                [this] { return processor.sidechain.getIndex(); }, live->routeSidechain);
            staple::setHelp (feed->chip(), "Choose an offbeat pulse, a silent send or a disconnected bus. Select External in the plugin to see the key response.", "Gallery sidechain");
        }
        else if (info.slug == "noise1")
        {
            feed = std::make_unique<plugkit::ui::FooterSelector> ("Source", juce::StringArray { "Example", "Silence" },
                [this] { return processor.silentNoiseInput ? 1 : 0; }, [this] (int index) { processor.silentNoiseInput = index == 1; });
            staple::setHelp (feed->chip(), "Example supplies noise alone during Learn. Choose Silence before Learn to try a failed capture.", "Gallery source");
        }
        if (feed)
        {
            feed->setSize (feed->getIdealWidth(), 26);
            addAndMakeVisible (*feed);
            signalSelector = std::move (feed);
        }
    }
#else
    juce::ignoreUnused (sessions);
    if (info.slug == "footer")
        context.add ("Production footers unavailable", "Build the Gallery with the product checkouts to compare all seven plugins.", {}, 525, 1);
#endif
    // Linked component studies model stereo. In mono the production
    // editor is authoritative, including mono-to-stereo effects.
#if defined (PLUGKIT_GALLERY_EDITORS)
    if (! live || live->instance.processor->getMainBusNumInputChannels() != 1)
#endif
        info.build (context);
    layOut (width);
}

Page::~Page()
{
    removeAllChildren();
    // Linked studies own callbacks into the first (production) editor. Detach them first.
    while (! specimens.empty()) specimens.pop_back();
}

void Page::setActualSize (bool actual)
{
    if (actualSize == actual) return;
    actualSize = actual;
    layOut (layoutWidth);
}

void Page::layOut (int width)
{
    // The viewport width controls wrapping even when a native-size editor
    // widens the page. A plugin resize must not reuse that wider content width.
    layoutWidth = width;
#if defined (PLUGKIT_GALLERY_EDITORS)
    if (signalSelector) signalSelector->setTopRightPosition (width - margin, margin);
#endif
    int contentWidth = width;
    const int available = actualSize ? std::numeric_limits<int>::max() : width - 2 * (margin + Specimen::pad);
    int x = margin, y = margin + headerHeight, rowHeight = 0;
    for (auto& specimen : specimens)
    {
        if (specimen->onFit) specimen->onFit (available);
        specimen->fitStage();
        specimen->setSize (specimen->idealWidth(), specimen->idealHeight());
        if (x > margin && x + specimen->getWidth() > width - margin)
        {
            x = margin;
            y += rowHeight + gap;
            rowHeight = 0;
        }
        specimen->setTopLeftPosition (x, y);
        if (actualSize) contentWidth = std::max (contentWidth, specimen->getRight() + margin);
        x += specimen->getWidth() + gap;
        rowHeight = std::max (rowHeight, specimen->getHeight());
    }
    setSize (contentWidth, y + rowHeight + margin);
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
            const auto centre = target->getLocalBounds().getCentre() + specimen->getHoverOffset();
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
    g.setFont (staple::font (staple::tokens::size::galleryTitle, staple::Weight::bold));
    g.drawText (info.name, header.removeFromTop (26), juce::Justification::centredLeft);
    g.setColour (colour::text3);
    g.setFont (staple::font (staple::tokens::size::fs3));
    auto line = header.removeFromTop (20);
    auto description = info.description;
#if defined (PLUGKIT_GALLERY_EDITORS)
    if (live && live->instance.processor->getMainBusNumInputChannels() == 1)
        description = live->instance.processor->getMainBusNumOutputChannels() == 1
                          ? "Single-channel processing. Stereo settings are preserved."
                          : "A mono source feeds both sides of the stereo reverb.";
#endif
    g.drawText (description, line.withTrimmedRight (100), juce::Justification::centredLeft);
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
            g.setColour (staple::LookAndFeel::accent (*this, colour::curveMain));
            g.fillRoundedRectangle (area.withWidth (3.0f).reduced (0.0f, 7.0f), 1.5f);
        }
        g.setColour (getToggleState() ? colour::text1 : colour::text2);
        g.setFont (staple::font (staple::tokens::size::fs4, getToggleState() ? staple::Weight::semiBold : staple::Weight::medium));
        g.drawText (getName(), area.withTrimmedLeft (14.0f), juce::Justification::centredLeft);
    }
};

} // namespace

GalleryView::GalleryView (GalleryProcessor& p, juce::PropertySet* preferences) : processor (p)
{
    lookAndFeel.setRefinedSurfaces (true);

    setLookAndFeel (&lookAndFeel);
    setOpaque (true);
    for (int i = 0; i < static_cast<int> (pages().size()); ++i)
    {
        auto& button = *pageButtons.emplace_back (std::make_unique<PageButton> (pages()[static_cast<size_t> (i)].name));
        const auto& info = pages()[static_cast<size_t> (i)];
        staple::setHelp (button, info.description + " Press F1 for the manual.", info.name);
        button.onClick = [this, i] { show (i, state); };
        addAndMakeVisible (button);
    }
    auto states = std::make_unique<staple::SegmentedSwitch> ("State", juce::StringArray { "Rest", "Hover", "Disabled" },
                                                             [this] (int picked) { show (current, static_cast<State> (picked)); });
    states->setRefined (true);
    states->setNavigation (false);
    stateSwitch = std::move (states);
    addAndMakeVisible (*stateSwitch);
    actualSize = preferences != nullptr && preferences->getBoolValue ("actualSize");
    auto sizes = std::make_unique<staple::SegmentedSwitch> ("Preview size", juce::StringArray { "Fit", "100%" },
        [this, preferences] (int picked) {
            actualSize = picked == 1;
            if (preferences != nullptr) preferences->setValue ("actualSize", actualSize);
            if (page != nullptr) page->setActualSize (actualSize);
        });
    sizes->setRefined (true);
    sizes->setNavigation (false);
    sizes->setChosen (actualSize ? 1 : 0);
    sizes->segment (1).setTitle ("100% actual size");
    staple::setHelp (*sizes, "Fit all standard editors at one scale or show them at actual size. Plugin UI Scale stays unchanged.", "Preview size");
    sizeSwitch = std::move (sizes);
    addAndMakeVisible (*sizeSwitch);
#if defined (PLUGKIT_GALLERY_EDITORS)
    sessions = std::make_unique<LiveSessions>();
    sessions->paletteFor = [this] (const juce::String& slug) -> std::optional<PaletteChoices> {
        if (perPlugin)
            for (size_t i = 0; i < pages().size(); ++i)
                if (pages()[i].slug == slug) return experiments[i];
        return {};
    };
    auto format = std::make_unique<staple::SegmentedSwitch> ("Input format", juce::StringArray { "Stereo", "Mono" },
        [this] (int picked) {
            if (sessions->monoInput == (picked == 1)) return;
            sessions->monoInput = picked == 1;
            show (current, state);
            viewport.setViewPosition (0, 0);
        });
    format->setRefined (true);
    format->setNavigation (false);
    staple::setHelp (*format, "Change the generated input for the production editor. Stereo includes the component studies.", "Input format");
    inputFormat = std::move (format);
    addChildComponent (*inputFormat);
#endif
    fillChoice.setName ("Surface fill");
    accents.setName ("Accent");
    inkChoice.setName ("Knob icons and values");
    fillChoice.addItemList ({ "Graphite", "Navy", "Warm charcoal", "Forest", "Plum" }, 1);
    const juce::StringArray colours { "Match fill", "Ivory", "Blue", "Amber", "Green", "Rose", "Mint", "Lilac", "Ice" };
    accents.addItemList (colours, matchFill);
    inkChoice.addItemList (colours, matchFill);
    inkChoice.addItem ("Follow accent", followAccent);
    fillChoice.addSeparator();
    fillChoice.addItem ("Plugin palette", pluginPalette);
    fillChoice.addItem ("Reset this plugin", resetPlugin);
    fillChoice.addItem ("Shared palette", sharedPalette);
    for (const auto& info : pages()) experiments.push_back (suggestedChoices (info.slug));
    for (auto* choice : { &fillChoice, &accents, &inkChoice })
    {
        choice->onChange = [this] {
            switch (fillChoice.getSelectedId())
            {
                case pluginPalette: perPlugin = true; break;
                case sharedPalette: perPlugin = false; break;
                case resetPlugin: currentChoices() = suggestedChoices (pages()[static_cast<size_t> (current)].slug); break;
                default: currentChoices() = { fillChoice.getSelectedId(), accents.getSelectedId(), inkChoice.getSelectedId() }; break;
            }
            refreshPalette();
        };
        addAndMakeVisible (*choice);
    }
    refreshPalette();
    staple::setHelp (*stateSwitch, "Preview controls at rest, hovered or disabled.", "State");
    staple::setHelp (fillChoice, "Plugin palette keeps edits for each plugin until you close the Gallery. Shared palette restores your global choices.", "Surface fill");
    staple::setHelp (inkChoice, "Choose the colour of knob icons and values.", "Knob ink");
    staple::setHelp (accents, "Choose the colour of highlights, handles and rings.", "Accent");
    viewport.setScrollBarsShown (true, true);
    addAndMakeVisible (viewport);
    setSize (1280, 860);
    show (0, State::rest);
}

void GalleryView::usePluginPalettes()
{
    perPlugin = true;
    refreshPalette();
}

PaletteChoices& GalleryView::currentChoices()
{
    const auto index = static_cast<size_t> (current);
    return perPlugin && pages()[index].plugin ? experiments[index] : sharedChoices;
}

void applyGalleryPalette (juce::LookAndFeel& look, PaletteChoices choices)
{
    const auto [surface, accent, ink] = resolvePalette (choices);
    using Look = staple::LookAndFeel;
    look.setColour (Look::fillId, surface);
    look.setColour (Look::accentId, accent);
    look.setColour (Look::inkId, ink);
    look.setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.13f));
    look.setColour (juce::ComboBox::arrowColourId, accent);
    look.setColour (juce::TooltipWindow::backgroundColourId, surface);
    look.setColour (juce::TooltipWindow::outlineColourId, accent.withAlpha (0.28f));
}

void GalleryView::refreshPalette()
{
    const auto choices = currentChoices();
    fillChoice.setSelectedId (choices.fill, juce::dontSendNotification);
    accents.setSelectedId (choices.accent, juce::dontSendNotification);
    inkChoice.setSelectedId (choices.ink, juce::dontSendNotification);
    fillChoice.setItemEnabled (pluginPalette, ! perPlugin);
    fillChoice.setItemEnabled (sharedPalette, perPlugin);
    fillChoice.setItemEnabled (resetPlugin, perPlugin && pages()[static_cast<size_t> (current)].plugin);
    applyGalleryPalette (lookAndFeel, choices);
    if (page != nullptr) page->sendLookAndFeelChange();
    repaint();
}

GalleryView::~GalleryView()
{
    viewport.setViewedComponent (nullptr, false);
    page.reset();
    setLookAndFeel (nullptr);
}

void GalleryView::show (int pageIndex, State newState)
{
    const auto position = pageIndex == current ? viewport.getViewPosition() : juce::Point<int>();
    current = pageIndex;
    state = newState;
    for (size_t i = 0; i < pageButtons.size(); ++i)
        pageButtons[i]->setToggleState (static_cast<int> (i) == current, juce::dontSendNotification);
    static_cast<staple::SegmentedSwitch&> (*stateSwitch).setChosen (static_cast<int> (state));
    viewport.setViewedComponent (nullptr, false);
    page.reset(); // Disconnect the outgoing page before the next Page resets the processor.
    if (perPlugin) refreshPalette();
    LiveSessions* live = nullptr;
#if defined (PLUGKIT_GALLERY_EDITORS)
    const auto& info = pages()[static_cast<size_t> (current)];
    inputFormat->setVisible (info.slug == "footer" || (info.plugin && findProduct (info.slug) != nullptr));
    resized();
    repaint();
    live = sessions.get();
#endif
    page = std::make_unique<Page> (pages()[static_cast<size_t> (current)], processor, state,
                                   std::max (720, viewport.getWidth() - viewport.getScrollBarThickness()), live);
    page->setActualSize (actualSize);
    viewport.setViewedComponent (page.get(), false);
    page->sendLookAndFeelChange();
    page->applyState();
    viewport.setViewPosition (position);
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
    for (size_t i = 0; i < pageButtons.size(); ++i)
        if (i == 0 || pages()[i].plugin != pages()[i - 1].plugin)
            g.drawText (pages()[i].plugin ? "PLUGIN COMPOSITES" : "SHARED COMPONENTS", 20, pageButtons[i]->getY() - 21, 170, 20, juce::Justification::centredLeft);
    const bool labelled = stateSwitch->getX() > top.getX() + 20;
    if (labelled) g.drawText ("State", top.reduced (20, 0), juce::Justification::centredLeft);
    g.drawText (perPlugin && pages()[static_cast<size_t> (current)].plugin ? "Surface fill · Plugin" : "Surface fill", 20, fillChoice.getY() - 23, 165, 20, juce::Justification::centredLeft);
    g.drawText ("Knob icons & values", 20, inkChoice.getY() - 23, 165, 20, juce::Justification::centredLeft);
    if (labelled) g.drawText ("Size", sizeSwitch->getX() - 42, 0, 34, topBarHeight, juce::Justification::centredRight);
    g.drawText ("Accent", accents.getX() - 60, 0, 52, topBarHeight, juce::Justification::centredRight);
}

void GalleryView::resized()
{
    auto area = getLocalBounds();
    auto side = area.removeFromLeft (sidebarWidth).withTrimmedTop (topBarHeight + 8);
    const int row = std::min (34, (side.getHeight() - 186) / static_cast<int> (pageButtons.size()));
    for (size_t i = 0; i < pageButtons.size(); ++i)
    {
        if (i == 0 || pages()[i].plugin != pages()[i - 1].plugin)
            side.removeFromTop (22);
        pageButtons[i]->setBounds (side.removeFromTop (row));
    }
    fillChoice.setBounds (18, side.getY() + 36, sidebarWidth - 36, 30);
    inkChoice.setBounds (18, side.getY() + 102, sidebarWidth - 36, 30);
    auto top = area.removeFromTop (topBarHeight);
    auto& states = static_cast<staple::SegmentedSwitch&> (*stateSwitch);
    auto& sizes = static_cast<staple::SegmentedSwitch&> (*sizeSwitch);
    int required = 72 + states.idealWidth() + 60 + sizes.idealWidth() + 72 + 120 + 20;
#if defined (PLUGKIT_GALLERY_EDITORS)
    if (inputFormat->isVisible())
        required += 16 + static_cast<staple::SegmentedSwitch&> (*inputFormat).idealWidth();
#endif
    const bool labelled = top.getWidth() >= required;
    stateSwitch->setBounds (top.getX() + (labelled ? 72 : 20), (topBarHeight - 26) / 2, states.idealWidth(), 26);
    sizeSwitch->setBounds (stateSwitch->getRight() + (labelled ? 60 : 16), (topBarHeight - 26) / 2, sizes.idealWidth(), 26);
    int controlsRight = sizeSwitch->getRight();
#if defined (PLUGKIT_GALLERY_EDITORS)
    if (inputFormat->isVisible())
    {
        auto& format = static_cast<staple::SegmentedSwitch&> (*inputFormat);
        format.setBounds (controlsRight + 16, (topBarHeight - 26) / 2, format.idealWidth(), 26);
        controlsRight = format.getRight();
    }
#endif
    const int accentWidth = juce::jlimit (1, 166, top.getRight() - 20 - controlsRight - 72);
    accents.setBounds (top.reduced (20, 0).removeFromRight (accentWidth).withSizeKeepingCentre (accentWidth, 28));
    viewport.setBounds (area);
    const int width = std::max (720, viewport.getWidth() - viewport.getScrollBarThickness());
    if (page != nullptr)
        page->layOut (width);
}

// Rendering -----------------------------------------------------------------------------------------------------------

int renderAll (GalleryProcessor& processor, const juce::File& folder, float scale, const juce::String& onlySlug, bool restOnly)
{
    folder.createDirectory();
    staple::LookAndFeel lookAndFeel;
    juce::Component root;
    lookAndFeel.setRefinedSurfaces (true);
    lookAndFeel.setColour (staple::LookAndFeel::fillId, colour::graphite);
    lookAndFeel.setColour (staple::LookAndFeel::accentId, colour::text1);
    lookAndFeel.setColour (staple::LookAndFeel::inkId, colour::text1);
    lookAndFeel.setColour (juce::TooltipWindow::backgroundColourId, colour::graphite);
    lookAndFeel.setColour (juce::TooltipWindow::outlineColourId, colour::text1.withAlpha (0.28f));
    root.setLookAndFeel (&lookAndFeel);
    root.addToDesktop (0);
    root.setVisible (true);
    int written = 0;
    for (const auto& info : pages())
    {
        if (onlySlug.isNotEmpty() && info.slug != pageSlug (onlySlug))
            continue;
        for (const auto state : { State::rest, State::hover, State::disabled })
        {
            if (restOnly && state != State::rest)
                continue;
            Page page (info, processor, state, 1080);
            root.setSize (page.getWidth(), page.getHeight());
            root.addAndMakeVisible (page);
            page.sendLookAndFeelChange();
            settle (150);
            page.applyState();
            settle (350);
            // Other windows can cover a headless render, so the pointer watchdog may
            // have dismissed the real card. Replay the hover in the capture turn and
            // finish its fade without overriding the desktop pointer or painting a copy.
            if (state == State::hover && info.slug == "tooltips")
            {
                page.applyState();
                for (auto* child : page.getChildren())
                    if (auto* tip = dynamic_cast<staple::KnobTooltip*> (child); tip && tip->isVisible())
                        juce::Desktop::getInstance().getAnimator().cancelAnimation (tip, true);
            }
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
