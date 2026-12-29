// Copied from eq1's plugin/BandPanel.cpp (eq1 at d715e43), made generic over BandEditing and EqHost; listed in eq1#231.

#include "plugkit/ui/staple/controls/ParseValue.h"
#include "plugkit/ui/staple/LookAndFeel.h"
#include "plugkit/ui/eq/BandPanel.h"

#include "plugkit/ui/eq/BandMenu.h"
#include "plugkit/ui/eq/ShapeIcon.h"
#include "plugkit/ui/ShowMenu.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Painting.h"
#include "plugkit/ui/staple/controls/KnobTooltip.h"
#include "plugkit/ui/staple/controls/Overlay.h"
#include "plugkit/ui/staple/Tokens.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>
#include <vector>

namespace plugkit::ui::eq
{
using plugkit::ui::showMenu;

namespace
{
namespace tokens = staple::tokens;
namespace colour = tokens::colour;
namespace layout = tokens::bandPanel;

void updateSoloHelp (staple::IconButton& solo)
{
    const auto text = ! solo.isEnabled() ? "Turn off global bypass to solo a band."
                    : solo.getToggleState() ? "Hearing this band alone. Release to return. Escape cancels a Space hold."
                    : "Hold here or hold Space to solo. On the graph, hold a node still, then drag to sweep.";
    staple::setLiveHelp (solo, text, "Solo");
}

// The layout, in the panel's coordinates at 100 % (eq1's HANDOFF.md §4): the bell
// rises bandPanelBell above the slab, whose content starts bandPanelPaddingTop below the slab's top.
constexpr int bell = layout::bell;
constexpr int contentTop = bell + layout::paddingTop;
constexpr int labelHeight = 15, labelGap = 2;
constexpr int contentHeight = static_cast<int> (tokens::knob::gain) + labelGap + labelHeight; // the Gain column
constexpr int columnHeight = layout::edgeSelectorHeight + 8 + 22;                                 // Shape, Slope
using layout::columnGap;
using layout::knobGap;
using layout::frequencyColumn;
constexpr int gainColumn = 98, qColumn = 64;
constexpr int rowHeight = 22;
static_assert (BandPanel::height == contentTop + contentHeight + layout::paddingBottom);
static_assert (BandPanel::width
               == 2 * layout::edgeSelectorWidth + 4 * columnGap + 2 + frequencyColumn + gainColumn + qColumn + 2 * knobGap);
static_assert (BandPanel::openWidth == BandPanel::width + tokens::slideOut::width + knobGap);
// The open section sits on the bottom padding and stays inside the slab.
static_assert (BandPanel::openHeight - layout::paddingBottom - tokens::slideOut::height > bell);

// The bell's spread, as a proportion of the width, and the panel's Bypassed opacity.
using layout::bellSigma;
constexpr float bypassedAlpha = tokens::motion::bypassedAlpha;
// The wash of the Band's colour from the top centre, and the hairline along the top edge.
using layout::washTop;
using layout::washMid;
using layout::hairlineAlpha;

// Each Stereo Placement's icon, the side it leaves alone (drawn under it at 30 %) and its dot.
struct PlacementLook
{
    staple::Icon icon;
    std::optional<staple::Icon> context;
    juce::Colour dot;
};

PlacementLook lookOf (StereoPlacement placement)
{
    using staple::Icon;
    switch (placement)
    {
        case StereoPlacement::Stereo: return { Icon::placementStereo, std::nullopt, colour::placeStereo };
        case StereoPlacement::Left: return { Icon::placementLeft, Icon::placementRight, colour::placeLeft };
        case StereoPlacement::Right: return { Icon::placementRight, Icon::placementLeft, colour::placeRight };
        case StereoPlacement::Mid: return { Icon::placementMid, Icon::placementStereo, colour::placeMid };
        case StereoPlacement::Side: return { Icon::placementSide, Icon::placementStereo, colour::placeSide };
    }
    return { Icon::placementStereo, std::nullopt, colour::placeStereo };
}
} // namespace

//==============================================================================
BandPanel::SlopeButton::SlopeButton (BandPanel& p) : staple::Knob (tokens::knob::small, "Slope"), panel (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::String BandPanel::SlopeButton::text()
{
    const auto band = panel.slot != 0 ? panel.editing.band (panel.slot).eq : BandSettings {};
    return slopeText (getValue(), panel.slot != 0 && isCut (band.shape) && band.brickwall);
}

void BandPanel::SlopeButton::paint (juce::Graphics& g)
{
    if (! isEnabled())
        g.beginTransparencyLayer (tokens::motion::disabledAlpha);
    const auto bounds = getLocalBounds().toFloat();
    if (isMouseOverOrDragging() && isEnabled())
    {
        g.setColour (colour::fill1);
        g.fillRoundedRectangle (bounds, tokens::size::r2);
    }
    g.setFont (staple::font (tokens::size::fs3, staple::Weight::medium));
    g.setColour (colour::text1);
    g.drawText (text(), bounds, juce::Justification::centred, false);
    if (! isEnabled())
        g.endTransparencyLayer();
}

bool BandPanel::SlopeButton::hitTest (int, int) { return true; }

void BandPanel::SlopeButton::mouseEnter (const juce::MouseEvent&) { repaint(); }

void BandPanel::SlopeButton::mouseExit (const juce::MouseEvent& e)
{
    repaint();
    staple::Knob::mouseExit (e);
}

void BandPanel::SlopeButton::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    pressReached = true;
    if (! isEnabled() || ! e.mods.isLeftButtonDown())
        return;
    pressY = e.position.y;
    startProportion = valueToProportionOfLength (getValue());
    fine = e.mods.isShiftDown();
}

void BandPanel::SlopeButton::mouseDrag (const juce::MouseEvent& e)
{
    if (! isEnabled() || ! e.mods.isLeftButtonDown())
        return;
    if (! dragging)
    {
        if (e.getDistanceFromDragStart() <= dragThreshold)
            return;
        dragging = true;
        gesture.emplace (*this);
    }
    // Shift pressed or let go mid-drag carries on from where it is, at the new speed.
    if (e.mods.isShiftDown() != fine)
    {
        fine = e.mods.isShiftDown();
        pressY = e.position.y;
        startProportion = valueToProportionOfLength (getValue());
    }
    const float pixels = fine ? tokens::knob::fineDragPixels : tokens::knob::dragPixels;
    setValue (proportionOfLengthToValue (juce::jlimit (0.0, 1.0, startProportion + (pressY - e.position.y) / pixels)), juce::sendNotificationSync);
}

void BandPanel::SlopeButton::mouseUp (const juce::MouseEvent& e)
{
    const bool reached = std::exchange (pressReached, false);
    if (dragging)
    {
        dragging = false;
        gesture.reset();
        return;
    }
    // A double-click's second release leaves the list its first one opened. A press the open list took
    // (it is modal) closed the list, and its release leaves it closed.
    if (reached && isEnabled() && ! e.mods.isPopupMenu() && e.getNumberOfClicks() == 1 && ! e.mouseWasDraggedSinceMouseDown())
        openList();
}

bool BandPanel::SlopeButton::keyPressed (const juce::KeyPress& key)
{
    if (! isEnabled() || (key != juce::KeyPress::spaceKey && key != juce::KeyPress::returnKey))
        return staple::Knob::keyPressed (key);
    openList();
    return true;
}

juce::PopupMenu BandPanel::SlopeButton::list()
{
    auto menu = slopeMenu (panel.editing, { panel.slot });
    menu.addSeparator();
    // Its action keeps this: the guard below wraps it with a SafePointer, as it does every item's.
    menu.addItem (juce::String::fromUTF8 ("Type a value\xe2\x80\xa6"), isEnabled(), false, [this] {
        showTooltip();
        if (auto* readout = getKnobTooltip())
            readout->startEditing();
    });
    // A pick from a list left open as its Band went (removed, or automated out of use before the
    // panel's next tick) or as the panel moved to another Band would edit a Band no longer shown.
    for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
        if (auto& action = it.getItem().action)
            action = [safe = juce::Component::SafePointer<SlopeButton> (this), listed = panel.slot, pick = std::move (action)] {
                if (safe != nullptr && safe->panel.slot == listed && safe->panel.editing.band (listed).eq.inUse)
                    pick();
            };
    return menu;
}

void BandPanel::SlopeButton::openList()
{
    if (panel.slot == 0 || ! isShowing() || ! isEnabled())
        return;
    listOpen = true;
    auto choices = list();
    const auto selected = plugkit::ui::prepareChoiceMenu (choices);
    showMenu (std::move (choices), *this,
              juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()).withInitiallySelectedItem (selected),
              [safe = juce::Component::SafePointer<SlopeButton> (this)] (int) {
                  if (safe != nullptr)
                      safe->listOpen = false;
              });
}

// JUCE closes a menu on no change of its target, so the list is closed here. A menu is modal: while
// the list is open, it is the only menu open.
void BandPanel::SlopeButton::closeList()
{
    if (std::exchange (listOpen, false))
        juce::PopupMenu::dismissAllActiveMenus();
}

void BandPanel::SlopeButton::valueChanged()
{
    staple::Knob::valueChanged();
    repaint();
}

void BandPanel::SlopeButton::startedDragging()
{
    const auto band = panel.slot != 0 ? panel.editing.band (panel.slot).eq : BandSettings {};
    if (panel.slot == 0 || ! isCut (band.shape) || ! band.brickwall)
        return;
    brickwall = panel.editing.parameters().find (panel.slot, field::brickwall);
    if (brickwall == nullptr)
        return;
    brickwall->beginChangeGesture();
    brickwall->setValueNotifyingHost (0.0f);
}

void BandPanel::SlopeButton::stoppedDragging()
{
    if (brickwall != nullptr)
        brickwall->endChangeGesture();
    brickwall = nullptr;
}

//==============================================================================
BandPanel::BandPanel (EqHost& h, BandEditing& e)
    : EditorTick::Client (static_cast<juce::Component&> (*this)), host (h), editing (e), ring (h, e, gain)
{
    slope = std::make_unique<SlopeButton> (*this);

    bypass.setClickingTogglesState (true);
    bypass.setOffLook (true);
    bypass.setRestColour (colour::text2);
    bypass.setIconSize (14.0f);
    // Solo lasts while the button is held, by the mouse or by Space. The button lights while its Band
    // is Soloed, by it or by a held handle (tick).
    solo.setClickingTogglesState (false);
    solo.setToggleable (true);
    solo.setSpaceHoldEnabled (true);
    solo.setIconSize (13.0f);
    solo.onStateChange = [this] {
        if (solo.isDown() && solo.isEnabled() && slot != 0)
        {
            host.holdSolo (slot, EqHost::SoloHolder::panel);
            solo.setToggleState (true, juce::dontSendNotification);
            updateSoloHelp (solo);
        }
        else if (! solo.isDown())
        {
            releaseSolo();
        }
    };
    for (auto* chevron : { &previous, &next })
        chevron->setIconSize (11.0f);
    previous.setTitle ("Previous Band");
    next.setTitle ("Next Band");
    previous.onClick = [this] { step (-1); };
    next.onClick = [this] { step (1); };
    deleteButton.setIconSize (12.0f);
    deleteButton.onClick = [this] {
        if (slot == 0)
            return;
        releaseSolo();
        editing.deleteBand (slot);
    };
    for (auto* button : { &bypass, &solo, &previous, &next, &deleteButton })
        addAndMakeVisible (*button);

    for (int i = 0; i < shapeNames().size(); ++i)
        shape.addItem (shapeNames()[i], i + 1, shapeIcon (static_cast<Shape> (i)));
    for (int i = 0; i < placementNames().size(); ++i)
    {
        const auto look = lookOf (static_cast<StereoPlacement> (i));
        placement.addItem (placementNames()[i], i + 1, look.icon, look.dot, look.context);
    }
    addAndMakeVisible (shape);
    addAndMakeVisible (placement);
    addAndMakeVisible (*slope);

    gain.setBipolar (true);
    gain.setDecibelFace();
    staple::useUnitEntry (frequency, "Hz");
    staple::useUnitEntry (gain, "dB");
    staple::useUnitEntry (q, {});
    setBandGlyph (frequency, BandGlyph::frequency);
    setBandGlyph (q, BandGlyph::q);
    const std::tuple<staple::Knob*, juce::Label*, const char*> knobLabels[] = { { &frequency, &frequencyLabel, "Frequency" },
                                                                                 { &gain, &gainLabel, "Gain" },
                                                                                 { &q, &qLabel, "Q" } };
    for (auto [knob, label, text] : knobLabels)
    {
        knob->setLook (staple::Knob::Look::refined);
        knob->setLabel (label); // its Knob Readout covers it
        namespace refined = tokens::knob::refined;
        label->setText (juce::String (text).toUpperCase(), juce::dontSendNotification);
        label->setFont (staple::font (refined::labelSize, staple::Weight::bold).withExtraKerningFactor (refined::labelTracking));
        label->setColour (juce::Label::textColourId, colour::refinedLabel);
        label->setJustificationType (juce::Justification::centredTop);
        label->setBorderSize ({});
        // The knob is titled with its parameter's name, so a screen reader doesn't stop at the label too.
        label->setAccessible (false);
        label->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (*label);
    }
    for (auto* knob : { &frequency, &gain, &q })
        addAndMakeVisible (*knob);

    addAndMakeVisible (ring);

    // The dynamics icons above Gain, and the section they open.
    dynamicsBypass.setClickingTogglesState (true);
    dynamicsBypass.setOffLook (true);
    dynamicsBypass.setRestColour (colour::text2);
    dynamicsBypass.setIconSize (12.0f);
    dynamicsOpen.setIconSize (11.0f);
    dynamicsOpen.onClick = [this] {
        sectionWanted = ! sectionWanted;
        showDynamics (true);
    };
    int iconOrder = 0;
    for (auto* button : { &dynamicsBypass, &dynamicsOpen })
    {
        button->setExplicitFocusOrder (++iconOrder);
        dynamicsIcons.addAndMakeVisible (*button);
    }
    dynamicsIcons.setInterceptsMouseClicks (false, true);
    addChildComponent (dynamicsIcons);

    // What each control does, for the help strip under the footer (plugkit's HelpStrip), named as on screen rather
    // than by its accessible title ("Band 4 Gain").
    staple::setHelp (bypass, "Switch the whole band off or on. Its EQ and dynamics settings are retained.", "Bypass");
    updateSoloHelp (solo);
    staple::setHelp (previous, "Shows the next Band down in Frequency", "Previous Band");
    staple::setHelp (next, "Shows the next Band up in Frequency", "Next Band");
    staple::setHelp (deleteButton, "Delete this band, including its dynamic correction.", "Delete");
    staple::setHelp (shape, "The kind of filter the Band applies", "Shape");
    staple::setHelp (*slope, "How steeply the curve rolls off beyond Frequency", "Slope");
    staple::setHelp (frequency, "The Band's centre or corner frequency", "Frequency");
    staple::setHelp (gain, "How much the Band boosts or cuts", "Gain");
    staple::setHelp (ring, "Drag the ring to set the maximum change from Gain. The moving arc shows the current change.", "Dynamic Range");
    staple::setHelp (q, "How sharply the curve bends around Frequency", "Q");
    staple::setHelp (placement, "Which part of the stereo signal the Band processes", "Stereo Placement");
    staple::setHelp (dynamicsBypass, "Bypass only the dynamic correction. Static EQ stays active and the detector settings are kept.", "Dynamics Bypass");
    staple::setHelp (dynamicsOpen, "Show or hide the detector and timing controls. Use the band menu to clear dynamics.", "Dynamics");

    // Tab's order: the top row, the left column, the knobs with the dynamics icons over Gain, its ring
    // and the dynamics section after it, then the right column, each as laid out.
    int order = 0;
    for (juce::Component* control : std::initializer_list<juce::Component*> { &bypass, &solo, &previous, &next, &deleteButton, &shape,
                                                                                slope.get(), &frequency, &dynamicsIcons, &gain, &ring })
        control->setExplicitFocusOrder (++order);
    // The section, when a plugin hands one in, takes the next place (setDynamicsSection).
    order += 1;
    for (juce::Component* control : std::initializer_list<juce::Component*> { &q, &placement })
        control->setExplicitFocusOrder (++order);

    // Each control paints its own disabled state. Fade only the panel's dividers and number.
    fade.apply = [this] (float) { repaint(); };

    iconFade.apply = [this] (float alpha) { dynamicsIcons.setAlpha (alpha); };

    slide.apply = [this] (float) {
        placeAtSize();
        if (section != nullptr && slide.value() <= 0.0f && slide.target() <= 0.0f)
            section->setVisible (false);
    };

    show (0);
}

BandPanel::~BandPanel()
{
    releaseMonitoring();
    host.setMeteredBand (0);
}

void BandPanel::releaseMonitoring()
{
    releaseSolo();
    if (section != nullptr)
        section->releaseAudition();
}

void BandPanel::setDynamicsSection (std::unique_ptr<BandDynamicsSection> newSection)
{
    if (section != nullptr)
    {
        section->releaseAudition();
        removeChildComponent (section.get());
    }
    section = std::move (newSection);
    if (section != nullptr)
    {
        addChildComponent (*section);
        section->setExplicitFocusOrder (ring.getExplicitFocusOrder() + 1);
    }
    show (slot);
}

void BandPanel::releaseSolo()
{
    if (solo.isDown())
    {
        solo.setState (juce::Button::buttonNormal); // state callback completes the release
        return;
    }
    solo.setToggleState (false, juce::dontSendNotification);
    host.releaseSolo (EqHost::SoloHolder::panel);
    updateSoloHelp (solo);
}

juce::Colour BandPanel::bandColour() const
{
    return tokens::band[static_cast<size_t> (std::max (1, slot) - 1)];
}

void BandPanel::show (int newSlot)
{
    releaseSolo();
    if (newSlot != slot)
        slope->closeList();
    // Close gestures on their original parameters before rebinding the same controls.
    frequency.cancelUserEdit();
    gain.cancelUserEdit();
    q.cancelUserEdit();
    slope->cancelUserEdit();
    slot = newSlot;
    // Attachments are rebuilt for the new slot; the old ones go first so they let go of the controls.
    shapeAttachment.reset();
    placementAttachment.reset();
    frequencyAttachment.reset();
    gainAttachment.reset();
    qAttachment.reset();
    slopeAttachment.reset();
    bypassAttachment.reset();
    dynamicsBypassAttachment.reset();
    ring.show (0);
    if (section != nullptr)
        section->show (0);

    setVisible (slot != 0);
    if (slot == 0)
    {
        host.setMeteredBand (0);
        return;
    }

    attach (shapeAttachment, field::shape, shape);
    attach (placementAttachment, field::placement, placement);
    attach (frequencyAttachment, field::frequency, frequency);
    attach (gainAttachment, field::gain, gain);
    attach (qAttachment, field::q, q);
    attach (slopeAttachment, field::slope, *slope);
    attach (bypassAttachment, field::bypass, bypass);
    attach (dynamicsBypassAttachment, field::dynamicsBypass, dynamicsBypass);
    ring.show (slot);
    if (section != nullptr)
        section->show (slot);

    updateTheme();
    describe();
    // A Band shown afresh shows its Bypassed state and its dynamics at once.
    const bool bypassed = editing.band (slot).eq.bypass;
    fade.jump (bypassed ? bypassedAlpha : 1.0f);
    updateAvailability();
    showDynamics (false);
    resized();
    repaint();
}

template <typename Attachment, typename Control>
void BandPanel::attach (std::unique_ptr<Attachment>& attachment, const char* name, Control& control)
{
    if (auto* parameter = editing.parameters().find (slot, name))
        attachment = std::make_unique<Attachment> (editing.parameters().state(), parameter->getParameterID(), control);
}

void BandPanel::describe()
{
    const auto band = "Band " + juce::String (slot) + " ";
    // Each control titled with its parameter's name, or as eq1 names it ("Band 1 Gain") where the Band has none.
    const std::pair<KeyboardSlider*, const char*> sliders[] = { { &frequency, field::frequency },
                                                                { &gain, field::gain },
                                                                { &q, field::q },
                                                                { slope.get(), field::slope } };
    const std::pair<KeyboardSlider*, const char*> sliderNames[] = { { &frequency, "Frequency" }, { &gain, "Gain" }, { &q, "Q" }, { slope.get(), "Slope" } };
    for (size_t i = 0; i < std::size (sliders); ++i)
    {
        const auto& [slider, name] = sliders[i];
        if (auto* parameter = editing.parameters().find (slot, name))
            slider->describe (*parameter);
        else
            slider->setTitle (band + sliderNames[i].second);
    }
    // Read as it shows: Brickwall on a Brickwall Cut.
    slope->spokenValue = [this, spoken = slope->spokenValue] (double value) {
        const auto text = slope->text();
        return text == "Brickwall" || spoken == nullptr ? text : spoken (value);
    };
    const std::tuple<juce::Component*, const char*, const char*> others[] = { { &shape, field::shape, "Shape" },
                                                                               { &placement, field::placement, "Stereo Placement" },
                                                                               { &bypass, field::bypass, "Bypass" },
                                                                               { &dynamicsBypass, field::dynamicsBypass, "Dynamics Bypass" } };
    for (const auto& [control, name, shown] : others)
    {
        auto* parameter = editing.parameters().find (slot, name);
        control->setTitle (parameter != nullptr ? parameter->getName (100) : band + shown);
    }
    solo.setTitle (band + "Solo");
    deleteButton.setTitle (band + "Delete");
}

BandPanel::Followed BandPanel::followed() const
{
    const auto band = editing.band (slot);
    return { .inUse = band.eq.inUse,
             .bypass = band.eq.bypass,
             .dynamicsBypass = band.dynamicsBypass,
             .dynamic = isDynamic (band),
             .brickwallCut = isCut (band.eq.shape) && band.eq.brickwall,
             .stereo = host.isStereoPlacementAvailable(),
             .side = band.eq.placement == StereoPlacement::Side,
             .shape = band.eq.shape,
             .fixed = editing.parameters().isFixed (slot) };
}

void BandPanel::updateAvailability()
{
    if (slot == 0)
        return;
    const auto band = editing.band (slot).eq;
    shownBand = followed();
    if (! band.inUse)
    {
        show (0);
        return;
    }
    // Shown whatever the Shape, so nothing moves: dimmed and out of Tab's way where unavailable.
    const auto offer = [] (std::initializer_list<juce::Component*> controls, bool available) {
        for (auto* c : controls)
            c->setEnabled (available);
    };
    // A control the Band set has no parameter for (a fixed Band's) is unavailable too.
    const bool enabled = ! band.bypass;
    if (! enabled) slope->closeList();
    const bool dynamics = enabled && ! (shownBand.dynamic && shownBand.dynamicsBypass);
    offer ({ &gain, &gainLabel }, enabled && hasGain (band.shape) && has (field::gain));
    offer ({ slope.get() }, enabled && hasSlope (band.shape) && has (field::slope));
    // Flat Tilt's design ignores Q.
    offer ({ &q, &qLabel }, enabled && band.shape != Shape::FlatTilt && has (field::q));
    offer ({ &placement }, enabled && shownBand.stereo && has (field::placement) && ! shownBand.fixed);
    const auto* placementHelp = shownBand.stereo ? "Which part of the stereo signal the Band processes"
                              : shownBand.side ? "Side has no effect on a mono track. Switch the track to stereo to hear this band."
                                               : "This band processes the mono signal. Its placement is saved for stereo.";
    staple::setHelp (placement, placementHelp, "Stereo Placement");
    offer ({ &shape }, enabled && editing.canChangeShape (slot));
    offer ({ &frequency, &frequencyLabel }, enabled && has (field::frequency));
    offer ({ &bypass }, has (field::bypass));
    offer ({ &deleteButton }, editing.canDelete (slot));
    const auto* global = host.globalBypass();
    offer ({ &solo }, host.hasSolo() && (! global || global->load() < 0.5f));
    // The ring goes with Gain: Cut, Notch, Band Pass and All Pass keep their dynamics settings but
    // don't offer them.
    offer ({ &dynamicsOpen }, dynamics);
    offer ({ &dynamicsBypass }, enabled && has (field::dynamicsBypass));
    ring.setEnabled (dynamics);
    ring.setAvailable (hasGain (band.shape) && ring.hasParameter());
    showDynamics (true);
    host.setMeteredBand (hasDynamics (band.shape) ? slot : 0);
    fade.towards (band.bypass ? bypassedAlpha : 1.0f);
    slope->repaint();
}

void BandPanel::step (int direction)
{
    std::vector<std::pair<double, int>> inUse;
    for (int s = 1; s <= editing.slots(); ++s)
        if (const auto band = editing.band (s).eq; band.inUse)
            inUse.push_back ({ band.frequency, s });
    if (inUse.empty())
        return;
    // By Frequency, the lower Band Slot first on a tie, as Tab reaches them on the display.
    std::stable_sort (inUse.begin(), inUse.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
    const auto here = std::find_if (inUse.begin(), inUse.end(), [this] (const auto& b) { return b.second == slot; });
    const auto count = static_cast<int> (inUse.size());
    const int index = here == inUse.end() ? 0 : (static_cast<int> (here - inUse.begin()) + direction + count) % count;
    const int target = inUse[static_cast<size_t> (index)].second;
    if (onSelectBand != nullptr)
        onSelectBand (target);
    else
        show (target);
}

void BandPanel::showDynamics (bool animate)
{
    if (slot == 0)
        return;
    const bool dynamic = isDynamic (editing.band (slot));
    dynamicsIcons.setVisible (dynamic);
    if (animate && dynamic)
        iconFade.towards (1.0f);
    else
        iconFade.jump (dynamic ? 1.0f : 0.0f);

    const bool open = sectionWanted && dynamic && section != nullptr;
    // A section that isn't there has no detection signal to audition.
    if (! open && section != nullptr)
        section->releaseAudition();
    dynamicsOpen.setVisible (section != nullptr);
    const auto band = "Band " + juce::String (slot) + " dynamics";
    dynamicsOpen.setTitle ((sectionWanted ? "Hide " : "Show ") + band);
    dynamicsOpen.setIconRotation (sectionWanted ? juce::MathConstants<float>::pi : 0.0f);
    dynamicsOpen.setRestColour (sectionWanted ? colour::text1 : colour::text3);
    if (open)
        section->setVisible (true);
    if (animate)
        slide.towards (open ? 1.0f : 0.0f);
    else
        slide.jump (open ? 1.0f : 0.0f);
}

bool BandPanel::isDynamicsOpen() const { return slide.target() > 0.0f; }

juce::Rectangle<int> BandPanel::slabBounds() const { return getBounds().withTrimmedTop (bell); }

void BandPanel::setAnchor (juce::Point<int> bottomCentre)
{
    anchor = bottomCentre;
    placeAtSize();
}

void BandPanel::placeAtSize()
{
    const int w = width + juce::roundToInt (slide.value() * static_cast<float> (openWidth - width));
    const int h = height + juce::roundToInt (slide.value() * static_cast<float> (openHeight - height));
    if (anchor.has_value())
        setBounds (anchor->x - w / 2, anchor->y - h, w, h);
    else
        setSize (w, h);
}

void BandPanel::tick (double)
{
    if (slot != 0 && followed() != shownBand)
        updateAvailability();
    if (slot != 0 && section && section->isVisible())
        section->refreshRouting();
    const bool wasEnabled = solo.isEnabled();
    if (const auto* global = host.globalBypass())
        solo.setEnabled (host.hasSolo() && global->load() < 0.5f);
    // The Solo button lights while its Band is Soloed, whatever holds the Solo: the button itself or a
    // held handle on the display.
    const bool soloed = slot != 0 && host.soloSlot() == slot;
    if (solo.getToggleState() != soloed || wasEnabled != solo.isEnabled())
    {
        solo.setToggleState (soloed, juce::dontSendNotification);
        updateSoloHelp (solo);
    }
}

//==============================================================================
bool BandPanel::hitTest (int x, int y)
{
    const auto p = juce::Point<int> (x, y);
    return slab.contains (p.toFloat()) || (dynamicsIcons.isVisible() && dynamicsIcons.getBounds().contains (p))
           || (section != nullptr && section->isVisible() && section->getBounds().contains (p));
}

void BandPanel::resized()
{
    const auto w = static_cast<float> (getWidth());
    const float slabTop = bell, r = tokens::size::r3, sigma = bellSigma * w;
    const auto bellAt = [&] (float x) { return slabTop - static_cast<float> (bell) * std::exp (-(x - w / 2.0f) * (x - w / 2.0f) / (2.0f * sigma * sigma)); };
    // The top edge, from the left corner's end to the right one's start, along the bell.
    slab.clear();
    slab.startNewSubPath (0.0f, slabTop + r);
    slab.quadraticTo (0.0f, slabTop, r, slabTop);
    for (float x = r; x <= w - r; x += 2.0f)
        slab.lineTo (x, bellAt (x));
    slab.lineTo (w - r, slabTop);
    slab.quadraticTo (w, slabTop, w, slabTop + r);
    slab.lineTo (w, static_cast<float> (getHeight()) - r);
    slab.quadraticTo (w, static_cast<float> (getHeight()), w - r, static_cast<float> (getHeight()));
    slab.lineTo (r, static_cast<float> (getHeight()));
    slab.quadraticTo (0.0f, static_cast<float> (getHeight()), 0.0f, static_cast<float> (getHeight()) - r);
    slab.closeSubPath();

    // The top row.
    const int button = layout::iconButton;
    bypass.setBounds (8, bell + 6, button, button);
    solo.setBounds (36, bell + 6, button, button);
    deleteButton.setBounds (getWidth() - 8 - button, bell + 6, button, button);
    const auto numberFont = staple::font (tokens::size::fs4, staple::Weight::semiBold);
    const int numberWidth = std::max (16, staple::textWidth (numberFont, juce::String (slot)));
    auto selector = juce::Rectangle<int> (getWidth() - 34 - (2 * rowHeight + numberWidth), bell + 7, 2 * rowHeight + numberWidth, rowHeight);
    previous.setBounds (selector.removeFromLeft (rowHeight));
    next.setBounds (selector.removeFromRight (rowHeight));
    numberArea = selector;

    // The content between the slab's padding: taller while the dynamics section opens. The columns are
    // centred down it, and the knobs stay on its bottom, where they are while it is closed.
    const int contentNow = getHeight() - contentTop - layout::paddingBottom;
    const int knobsTop = contentTop + contentNow - contentHeight;
    const int columnTop = contentTop + (contentNow - columnHeight) / 2;
    shape.setBounds (0, columnTop, layout::edgeSelectorWidth, layout::edgeSelectorHeight);
    slope->setBounds (layout::edgeSelectorWidth - layout::slopeButtonWidth, columnTop + layout::edgeSelectorHeight + 8, layout::slopeButtonWidth, rowHeight);
    placement.setBounds (getWidth() - layout::edgeSelectorWidth, columnTop, layout::edgeSelectorWidth, layout::edgeSelectorHeight);
    dividers[0] = layout::edgeSelectorWidth + columnGap;
    dividers[1] = getWidth() - layout::edgeSelectorWidth - columnGap - 1;

    // The knobs, centred on Gain's centre, with their labels on one baseline under them.
    int x = dividers[0] + 1 + columnGap;
    const int labelTop = knobsTop + contentHeight - labelHeight;
    const float centreY = static_cast<float> (knobsTop) + tokens::knob::gain / 2.0f;
    const std::tuple<staple::Knob*, juce::Label*, int> columns[] = { { &frequency, &frequencyLabel, frequencyColumn },
                                                                      { &gain, &gainLabel, gainColumn },
                                                                      { &q, &qLabel, qColumn } };
    for (auto [knob, label, columnWidth] : columns)
    {
        const int side = knob->getIdealSize();
        const auto centre = juce::Point<float> (static_cast<float> (x) + static_cast<float> (columnWidth) / 2.0f, centreY);
        knob->setBounds (juce::Rectangle<float> (static_cast<float> (side), static_cast<float> (side)).withCentre (centre).toNearestInt());
        label->setBounds (x, labelTop, columnWidth, labelHeight);
        if (knob == &gain)
        {
            ring.setBounds (knob->getBounds());
            // The dynamics icons in a row above Gain, inside the bell.
            constexpr int icon = layout::dynamicsIcon, iconGap = layout::dynamicsIconGap;
            const int rowWidth = section != nullptr ? 2 * icon + iconGap : icon;
            dynamicsIcons.setBounds (x + (columnWidth - rowWidth) / 2, knobsTop - layout::dynamicsIconsAbove, rowWidth, icon);
            int iconX = 0;
            for (auto* iconButton : { &dynamicsBypass, &dynamicsOpen })
            {
                iconButton->setBounds (iconX, 0, icon, icon);
                iconX += icon + iconGap;
            }
            // The dynamics section after it, as wide as the panel has opened, on the bottom padding; Q and
            // what follows move right by as much.
            const int opened = getWidth() - width;
            const int sectionTop = getHeight() - layout::paddingBottom - tokens::slideOut::height;
            if (section != nullptr)
                section->setBounds (x + columnWidth + knobGap, sectionTop, std::max (0, opened - knobGap), tokens::slideOut::height);
            x += opened;
        }
        x += columnWidth + knobGap;
    }
}

void BandPanel::lookAndFeelChanged()
{
    if (slot != 0)
        updateTheme();
}

void BandPanel::updateTheme()
{
    const auto band = staple::LookAndFeel::accent (*this, bandColour());
    shape.setEdgeColour (band);
    shape.setIconColour (band);
    placement.setEdgeColour (band);
    solo.setLitColour (band);
    for (auto* knob : { &frequency, &gain, &q })
    {
        knob->setArcColour (band);
        knob->setRimColour (band);
    }
    if (section != nullptr)
        section->setBandColour (band);
}

void BandPanel::paint (juce::Graphics& g)
{
    if (slot == 0)
        return;
    // Keep the panel wash and crest tied to the selected node even when the controls use a custom accent.
    const auto band = bandColour();
    const auto bounds = getLocalBounds().toFloat();

    // The slab: raised, with a wash of the Band's colour from the top centre (55 % of the width across,
    // 120 % of the height down).
    g.setColour (colour::raised.withAlpha (1.0f));
    g.fillPath (slab);
    {
        const juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (slab);
        const juce::Point<float> top { bounds.getCentreX(), 0.0f };
        const float rx = 0.55f * bounds.getWidth(), ry = 1.2f * bounds.getHeight();
        staple::fillSquashedRadial (g, { top.x - rx, 0.0f, 2.0f * rx, ry }, top, rx, ry / rx, band.withAlpha (washTop),
                                    std::pair { 0.55, band.withAlpha (washMid) });
    }
    // The hairline along the top edge, 0 at both ends and 45 % at the centre.
    {
        juce::Path edge;
        const float w = bounds.getWidth(), sigma = bellSigma * w;
        for (float x = 0.0f; x <= w; x += 2.0f)
        {
            const float y = static_cast<float> (bell) - static_cast<float> (bell) * std::exp (-(x - w / 2.0f) * (x - w / 2.0f) / (2.0f * sigma * sigma)) + 0.5f;
            if (x == 0.0f)
                edge.startNewSubPath (x, y);
            else
                edge.lineTo (x, y);
        }
        juce::ColourGradient line (band.withAlpha (0.0f), 0.0f, 0.0f, band.withAlpha (0.0f), w, 0.0f, false);
        line.addColour (0.5, band.withAlpha (hairlineAlpha));
        g.setGradientFill (line);
        g.strokePath (edge, juce::PathStrokeType (1.0f));
    }

    // What fades with the Bypassed Band: the dividers and the Band's number.
    const float alpha = fade.value();
    g.setColour (colour::fill2.withMultipliedAlpha (alpha));
    for (int x : dividers)
        g.fillRect (x, contentTop, 1, getHeight() - contentTop - layout::paddingBottom);
    g.setFont (staple::font (tokens::size::fs4, staple::Weight::semiBold));
    g.setColour (bandColour().withMultipliedAlpha (alpha));
    g.drawText (juce::String (slot), numberArea, juce::Justification::centred, false);
}

} // namespace plugkit::ui::eq
