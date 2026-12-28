// Copied from eq1's plugin/PluginEditor.cpp (eq1 at dbb1127), in namespace plugkit::ui: its construction, UI Scale,
// keys, tick, background and layout, without eq1's EQ display, Band panel, Detection Range bar, Display Range, Output
// Meter and footer, which the plugin adds and lays out (layOutBody, open). The window's limits are the Session's, and
// Cmd-B sets the Global Bypass parameter (setTogether).

#include "EditorShell.h"
#include "GlobalBypassFade.h"
#include "staple/Help.h"
#include "staple/Painting.h"

#include "Session.h"
#include "SetTogether.h"
#include "staple/Tokens.h"
#include "staple/controls/TextChip.h"
#include "staple/WindowBackground.h"
#include "staple/controls/Overlay.h"

#include <algorithm>

namespace plugkit::ui
{

namespace layout = staple::tokens::layout;

EditorShell::EditorShell (juce::AudioProcessor& p, Session& s, Config c)
    : AudioProcessorEditor (p), EditorTick::Client (static_cast<juce::Component&> (*this)), session (s), config (std::move (c)), ticker (p),
      headerBar (s, config.wordmark, config.globalBypassId), keyboard (s.editHistory())
{
    // Start every editor with the same Graphite palette as the Gallery.
    // A preview or plugin can still override each role independently.
    using Look = staple::LookAndFeel;
    namespace colour = staple::tokens::colour;
    lookAndFeel.setRefinedSurfaces (true);
    lookAndFeel.setColour (Look::fillId, colour::graphite);
    lookAndFeel.setColour (Look::accentId, colour::text1);
    lookAndFeel.setColour (Look::inkId, colour::text1);
    lookAndFeel.setColour (juce::PopupMenu::highlightedBackgroundColourId, colour::text1.withAlpha (0.13f));
    lookAndFeel.setColour (juce::ComboBox::arrowColourId, colour::text1);
    lookAndFeel.setColour (juce::TooltipWindow::backgroundColourId, colour::graphite);
    lookAndFeel.setColour (juce::TooltipWindow::outlineColourId, colour::text1.withAlpha (0.28f));

    // Popovers and knob tooltips float in it, scaled with everything else.
    staple::markOverlayLayer (contentComponent);
    // Keep explicitly positioned readouts clear of the help strip.
    tooltips.placeWithin = [this] {
        auto area = contentComponent.getLocalBounds();
        if (help.isVisible())
            area.setBottom (help.getY());
        return area;
    };
    contentComponent.addAndMakeVisible (headerBar);
    contentComponent.addChildComponent (headerBar.presetBrowser());
    // Tab's order: the header, and the Preset browser while open, before the plugin's components.
    int order = 0;
    for (juce::Component* child : std::initializer_list<juce::Component*> { &headerBar, &headerBar.presetBrowser() })
        child->setExplicitFocusOrder (++order);
    jassert (order + 1 == firstFocusOrder);

    bypassAmount = headerBar.globalBypass().isBypassed() ? 1.0f : 0.0f;
    ticker.add (*this);
}

void EditorShell::open (juce::Component& body, juce::Component& plugins)
{
    singleBody = &body;
    content().addAndMakeVisible (body);
    body.setExplicitFocusOrder (firstFocusOrder);
    open (plugins);
}

void EditorShell::layOutBody (juce::Rectangle<int> area)
{
    jassert (singleBody != nullptr);
    if (singleBody != nullptr)
        singleBody->setBounds (area);
}

void EditorShell::open (juce::Component& plugins)
{
    footer = &plugins;
    staple::TextChip::markFooter (plugins);
    // After every component of the plugin's in Tab's order.
    int last = 0;
    for (auto* child : contentComponent.getChildren())
        last = std::max (last, child->getExplicitFocusOrder());
    footer->setExplicitFocusOrder (last + 1);
    contentComponent.addAndMakeVisible (*footer);
    // The help strip under it, last in Tab's order, open or closed as the user last left it.
    help.setExplicitFocusOrder (last + 2);
    help.setOpen (session.isHelpStripOpen());
    help.onToggle = [this] (bool open) {
        session.setHelpStripOpen (open);
        resized();
    };
    contentComponent.addAndMakeVisible (help);
    // The Preset browser, a modal over everything.
    headerBar.presetBrowser().toFront (false);

    // Once every component is in place: each one that keeps something from its look (a Slider's
    // text box, a ComboBox's label colours) takes it again from this.
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (contentComponent);
    keyboard.adopt (*this);
    addMouseListener (this, true);

    applyUiScale();
}

void EditorShell::applyUiScale()
{
    // In logical pixels.
    // The shown view's window: each view keeps its own size and limits (Session::View).
    shownView = session.view();
    const auto& [defaultSize, minimum, maximum] = session.windowFor (shownView);
    const auto stored = session.editorSize (shownView);
    const juce::Point<int> size { juce::jlimit (minimum.x, maximum.x, stored.x), juce::jlimit (minimum.y, maximum.y, stored.y) };
    const int percent = session.uiScalePercent();
    shownScalePercent = percent;
    scale = static_cast<float> (percent) / 100.0f;
    contentComponent.setTransform (juce::AffineTransform::scale (scale));
    const auto scaled = [this] (int logical) { return juce::roundToInt (static_cast<float> (logical) * scale); };
    // New limits can resize the window on the way to its size: keep that from the Session.
    applyingScale = true;
    // A view held to one size has no corner to drag.
    const bool resizable = minimum != maximum;
    setResizable (resizable, resizable);
    setResizeLimits (scaled (minimum.x), scaled (minimum.y), scaled (maximum.x), scaled (maximum.y));
    // The window's own resize corner (made again by each new set of limits) sits outside the content the help strip
    // follows, like the host's window frame.
    if (resizableCorner != nullptr)
        staple::setNeedsNoHelp (*resizableCorner);
    setSize (scaled (size.x), scaled (size.y));
    applyingScale = false;
    resized();
}

EditorShell::~EditorShell()
{
    setLookAndFeel (nullptr);
}

void EditorShell::mouseDown (const juce::MouseEvent&)
{
    lookAndFeel.showFocusRing (false);
}

bool EditorShell::keyPressed (const juce::KeyPress& key)
{
    if (key.isKeyCode (juce::KeyPress::tabKey) && ! isParentOf (getCurrentlyFocusedComponent()))
    {
        const auto all = createKeyboardFocusTraverser()->getAllComponents (this);
        if (all.empty())
            return false;
        lookAndFeel.showFocusRing (true);
        (key.getModifiers().isShiftDown() ? all.back() : all.front())->grabKeyboardFocus();
        return true;
    }
    const auto command = juce::ModifierKeys::commandModifier;
    if (key == juce::KeyPress ('b', command, 0))
    {
        toggleGlobalBypass();
        return true;
    }
    if (key == juce::KeyPress ('z', command, 0))
    {
        headerBar.undo();
        return true;
    }
    if (key == juce::KeyPress ('z', command | juce::ModifierKeys::shiftModifier, 0) || key == juce::KeyPress ('y', command, 0))
    {
        headerBar.redo();
        return true;
    }
    return false;
}

void EditorShell::toggleGlobalBypass()
{
    for (auto* parameter : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter); ranged != nullptr && ranged->getParameterID() == config.globalBypassId)
            setTogether ({ { ranged, ranged->getValue() >= 0.5f ? 0.0f : 1.0f } });
}

float GlobalBypassFade::signalActivity (const juce::Component& child)
{
    return EditorShell::signalActivity (child);
}

float EditorShell::signalActivity (const juce::Component& child)
{
    if (const auto* shell = child.findParentComponentOfClass<EditorShell>())
        return 1.0f - shell->bypassAmount;
    return 1.0f;
}

void EditorShell::paintOverChildren (juce::Graphics& g)
{
    if (bypassAmount <= 0 || headerBar.presetBrowser().isVisible()) return;
    // A paint pass cannot intercept input. Keep header and help at full contrast.
    g.addTransform (juce::AffineTransform::scale (scale));
    const int top = headerBar.getBottom();
    const int bottom = help.isVisible() ? help.getY() : contentComponent.getHeight();
    const auto surface = staple::LookAndFeel::surface (contentComponent, staple::tokens::colour::bg0);
    const auto shade = surface.darker (0.85f).withAlpha (0.35f * bypassAmount);
    juce::ColourGradient wash (shade.withAlpha (0.0f), 0, static_cast<float> (top),
                                shade.withAlpha (0.0f), 0, static_cast<float> (bottom), false);
    wash.addColour (0.04, shade);
    wash.addColour (0.92, shade);
    g.setGradientFill (wash);
    g.fillRect (0, top, contentComponent.getWidth(), bottom - top);
}

void EditorShell::tick (double seconds)
{
    if (lookAndFeel.takeKeyboardHelpRequest())
        if (auto* focused = getCurrentlyFocusedComponent(); staple::overlayLayerFor (help).isParentOf (focused))
            help.showHelpOf (focused);

    const auto next = GlobalBypassFade::after (bypassAmount, headerBar.globalBypass().isBypassed(), seconds);
    if (! juce::exactlyEqual (next, bypassAmount))
    {
        bypassAmount = next;
        repaint();
    }
    if (session.uiScalePercent() != shownScalePercent || session.view() != shownView || session.editorSize (shownView) != shownSize)
        applyUiScale();
}

void EditorShell::paintFooterBackground (juce::Graphics& g, const juce::Component& theme, juce::Rectangle<int> bounds)
{
    if (bounds.isEmpty()) return;
    // EQ1's window and band panel use this same light falloff. Leave the
    // perimeter transparent so the real window remains visible on every side.
    const auto area = bounds.toFloat();
    const auto tint = staple::LookAndFeel::surface (theme, staple::tokens::colour::refinedFaceTop);
    staple::fillSquashedRadial (g, area, area.getCentre(), area.getWidth() * 0.5f,
                                area.getHeight() / area.getWidth(), tint.withAlpha (0.26f));
}

void EditorShell::paintPanelBackground (juce::Graphics& g, const juce::Component& panel)
{
    const juce::Graphics::ScopedSaveState state (g);
    g.setOrigin (panel.getLocalPoint (&contentComponent, juce::Point<int> {}));
    const auto window = contentComponent.getLocalBounds().toFloat();
    background.draw (g, {}, window, 0, juce::Image::RGB, [&] (juce::Graphics& into) { staple::paintWindowBackground (into, window); });
}

void EditorShell::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::scale (scale));
    paintPanelBackground (g, contentComponent);
    // The footer can move when the help strip changes, independently of the cached window.
    if (footer != nullptr && footer->isVisible())
        paintFooterBackground (g, *footer, footer->getBounds().withBottom (help.isVisible() ? help.getBottom() : footer->getBottom()));
}

void EditorShell::resized()
{
    const juce::Point<int> logical { juce::roundToInt (static_cast<float> (getWidth()) / scale), juce::roundToInt (static_cast<float> (getHeight()) / scale) };
    if (! applyingScale)
    {
        session.setEditorSize (logical, shownView);
        shownSize = session.editorSize (shownView);
    }
    contentComponent.setBounds (0, 0, logical.x, logical.y);

    // Padded all round, with a gap between the rows.
    auto area = contentComponent.getLocalBounds().reduced (layout::outerPadding);
    headerBar.setBounds (area.removeFromTop (layout::headerHeight));
    area.removeFromTop (layout::gap);
    // The Preset browser, a modal over everything.
    headerBar.presetBrowser().setBounds (contentComponent.getLocalBounds());
    if (footer == nullptr)
        return;
    help.setBounds (area.removeFromBottom (help.idealHeight()));
    area.removeFromBottom (helpGap);
    footer->setBounds (area.removeFromBottom (layout::footerHeight));
    area.removeFromBottom (layout::gap);
    layOutBody (area);
}

} // namespace plugkit::ui
