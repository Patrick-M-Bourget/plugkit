// Copied from eq1's plugin/EqDisplay.cpp (eq1 at d715e43), made generic over BandEditing and EqHost; listed in eq1#231.

#include "plugkit/ui/WheelInput.h"
#include "plugkit/ui/GlobalBypassFade.h"
#include "plugkit/ui/eq/EqDisplay.h"
#include "plugkit/ui/eq/DetectionRangeBar.h"
#include "plugkit/ui/staple/controls/DisplayRangeChip.h"

#include "plugkit/ui/display/AnalyzerLayer.h"
#include "plugkit/ui/display/DisplayFades.h"
#include "plugkit/ui/display/GridLayer.h"
#include "plugkit/ui/eq/BandClipboard.h"
#include "plugkit/ui/eq/BandMenu.h"
#include "plugkit/ui/eq/HandlesLayer.h"
#include "plugkit/ui/Accessibility.h"
#include "plugkit/ui/AssumedSampleRate.h"
#include "plugkit/ui/ShowMenu.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/LookAndFeel.h"
#include "plugkit/ui/staple/WindowBackground.h"
#include "plugkit/ui/staple/controls/Overlay.h"

#include <cmath>

namespace plugkit::ui::eq
{

namespace
{
constexpr float handleRadius = DisplayGeometry::handleRadius;
// Global Bypass for a plugin without one: never on.
const std::atomic<float> neverBypassed { 0.0f };
} // namespace

class EqDisplay::BandHandle final : public juce::Component
{
public:
    BandHandle (EqDisplay& d, int s) : display (d), slot (s)
    {
        setName ("Band " + juce::String (slot));
        setTitle (getName());
        setInterceptsMouseClicks (false, false);
        setWantsKeyboardFocus (true);
    }

    void focusGained (FocusChangeType) override
    {
        if (display.selected != std::set<int> { slot })
            display.select ({ slot });
    }
    void focusLost (FocusChangeType) override { display.endHeldNudge(); }

    // Tells a screen reader when what it reads has changed: the Band moved, by any means.
    void announce()
    {
        auto text = display.spokenBand (slot);
        if (text == spoken)
            return;
        spoken = std::move (text);
        if (auto* handler = getAccessibilityHandler())
            handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
    }

    EqDisplay& display;
    const int slot;

private:
    // Read-only: the keys and the Band panel adjust the Band.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return accessibility::handler (*this, juce::AccessibilityRole::slider, [this] { return display.spokenBand (slot); });
    }

    juce::String spoken;
};

class EqDisplay::DynamicRangeHandleElement final : public juce::Component
{
public:
    DynamicRangeHandleElement (EqDisplay& d, int s) : display (d), slot (s)
    {
        setName ("Band " + juce::String (slot) + " Dynamic Range Handle");
        setTitle (getName());
        setInterceptsMouseClicks (false, false);
        setWantsKeyboardFocus (true);
    }

    void focusGained (FocusChangeType) override
    {
        if (display.selected != std::set<int> { slot })
            display.select ({ slot });
    }
    void focusLost (FocusChangeType) override { display.endHeldNudge(); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        const int code = key.getKeyCode();
        const auto mods = key.getModifiers();
        if ((code != juce::KeyPress::upKey && code != juce::KeyPress::downKey)
            || (mods.getRawFlags() & ~juce::ModifierKeys::shiftModifier & juce::ModifierKeys::allKeyboardModifiers) != 0)
            return false;
        staple::LookAndFeel::keyUsed (*this);
        const double step = mods.isShiftDown() ? 0.5 : 1.0;
        display.stepDynamicRange (slot, code == juce::KeyPress::upKey ? step : -step);
        return true;
    }

    // Tells a screen reader when the Dynamic Range has changed, by any means.
    void announce()
    {
        auto text = value();
        if (text == spoken)
            return;
        spoken = std::move (text);
        if (auto* handler = getAccessibilityHandler())
            handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
    }

    EqDisplay& display;
    const int slot;

private:
    juce::String value() const
    {
        const auto* parameter = display.editing.parameters().find (slot, field::dynamicRange);
        return parameter != nullptr ? accessibility::spokenValue (*parameter, parameter->getValue()) : juce::String();
    }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return accessibility::handler (*this, juce::AccessibilityRole::slider, [this] { return value(); });
    }

    juce::String spoken;
};

EqDisplay::EqDisplay (EqHost& h, BandEditing& e)
    : EditorTick::Client (static_cast<juce::Component&> (*this)), host (h), editing (e), slots (e.slots()),
      shownLiveGains (static_cast<size_t> (slots)), drawnGains (static_cast<size_t> (slots)),
      hoverFades (static_cast<size_t> (slots)), globalBypassFade (h.globalBypass() != nullptr ? *h.globalBypass() : neverBypassed), card (h, e)
{
    setName ("EQ Display");
    setTitle ("EQ display");
    setWantsKeyboardFocus (true);
    for (int slot = 1; slot <= slots; ++slot)
    {
        auto& handle = handles.emplace_back (std::make_unique<BandHandle> (*this, slot));
        addChildComponent (*handle);
        auto& dynamicRangeHandle = dynamicRangeHandleElements.emplace_back (std::make_unique<DynamicRangeHandleElement> (*this, slot));
        addChildComponent (*dynamicRangeHandle);
    }
    shown = heardSettings();
    // The taps filled up while no editor read them: the first frame shows only audio from now on.
    for (auto tap : { Tap::preEq, Tap::postEq, Tap::sidechain })
        host.skipAnalysis (tap);
}

bool EqDisplay::updateAnalyzer (double seconds)
{
    const auto previous = analyzer;
    analyzer = host.analyzerSettings();
    const double sampleRate = host.sampleRate();

    // Peak Hold starts afresh on a spectrum it wasn't held for last frame: switched to, or turned on.
    // The spectrum forgets it too when prepared again for a new Resolution or sample rate.
    auto* toHold = analyzer.peakHold ? spectrumToGrab() : nullptr;
    if (toHold != nullptr && toHold != held)
        toHold->clearPeakHold();
    held = toHold;

    const std::pair<Tap, AnalyzerSpectrum*> taps[] = { { Tap::preEq, &preEq }, { Tap::postEq, &postEq }, { Tap::sidechain, &sidechain } };
    const bool live = isShowing() && GlobalBypassFade::signalActivity (*this) > 0;
    bool received = false;
    const bool showing[] = { live && analyzer.showPreEq, live && analyzer.showPostEq, live && analyzer.showSidechain };
    for (size_t i = 0; i < std::size (taps); ++i)
    {
        auto [tap, spectrum] = taps[i];
        if (! spectrum->isPrepared() || ! juce::exactlyEqual (spectrum->getSampleRate(), sampleRate)
            || spectrum->getResolution() != analyzer.resolution)
            spectrum->prepare (sampleRate, analyzer.resolution);
        // Always drained, so the taps hold only the newest samples when a spectrum is shown again;
        // analysed only when shown. The buffer takes a whole tap, so one read drains it.
        if (const auto capacity = static_cast<size_t> (host.analysisCapacity()); tapSamples.size() != capacity)
            tapSamples = std::vector<float> (capacity);
        const int count = host.readAnalysis (tap, tapSamples.data(), static_cast<int> (tapSamples.size()));
        spectrum->push (tapSamples.data(), count);
        // A spectrum turned on starts afresh, as when the editor opens, rather than from where it froze
        // when it was turned off.
        if (showing[i] && ! spectrumShown[i])
            spectrum->forgetShown();
        spectrumShown[i] = showing[i];
        if (showing[i])
        {
            received = received || count > 0;
            spectrum->update (seconds, analyzer.speed);
        }
    }
    analyzerQuietSeconds = received ? 0.0 : analyzerQuietSeconds + seconds;
    return previous != analyzer || showing[0] || showing[1] || showing[2];
}

const AnalyzerSpectrum& EqDisplay::spectrum (Tap tap) const
{
    return tap == Tap::preEq ? preEq : tap == Tap::postEq ? postEq : sidechain;
}

float EqDisplay::spectrumYAt (const AnalyzerSpectrum& spectrum, float x) const
{
    return display::spectrumYAt (geometry(), analyzer, spectrum, x);
}

AnalyzerSpectrum* EqDisplay::spectrumToGrab()
{
    if (GlobalBypassFade::signalActivity (*this) <= 0) return nullptr;
    return analyzer.showPostEq ? &postEq : analyzer.showPreEq ? &preEq : nullptr;
}

std::vector<DisplayBand> EqDisplay::heardSettings() const
{
    // As Gain Scale plays them: Gain and Dynamic Range scaled, on Shapes that have a Gain.
    const double gainScale = editing.parameters().gainScale();
    std::vector<DisplayBand> heard;
    for (int slot = 1; slot <= slots; ++slot)
    {
        auto band = editing.band (slot);
        if (hasGain (band.eq.shape))
        {
            band.eq.gain *= gainScale;
            band.dynamicRange *= gainScale;
        }
        heard.push_back (band);
    }
    return heard;
}

EqDisplay::~EqDisplay()
{
    watchEditor (nullptr);
    endHeldNudge();
    releaseSolo();
}

void EqDisplay::resized()
{
    placeHandles();
}

void EqDisplay::placeHandles()
{
    ++placements;
    const bool reorder = focusedSlot() == 0;
    std::vector<int> inUse;
    for (int slot = 1; slot <= slots; ++slot)
    {
        const auto& band = shown[static_cast<size_t> (slot - 1)];
        auto& handle = *handles[static_cast<size_t> (slot - 1)];
        handle.setVisible (band.eq.inUse);
        if (! band.eq.inUse)
            continue;
        inUse.push_back (slot);
        handle.announce();
        handle.setBounds (juce::Rectangle<float> (handleRadius * 2.0f, handleRadius * 2.0f).withCentre (handleOf (band)).getSmallestIntegerContainer());
    }
    std::vector<bool> handleShown (static_cast<size_t> (slots), false);
    for (const auto& dynamicRangeHandle : dynamicRangeHandles (geometry(), frame()))
    {
        handleShown[static_cast<size_t> (dynamicRangeHandle.slot - 1)] = true;
        auto& element = *dynamicRangeHandleElements[static_cast<size_t> (dynamicRangeHandle.slot - 1)];
        element.setBounds (dynamicRangeHandleArea (dynamicRangeHandle.centre).getSmallestIntegerContainer());
        element.announce();
    }
    for (int slot = 1; slot <= slots; ++slot)
        dynamicRangeHandleElements[static_cast<size_t> (slot - 1)]->setVisible (handleShown[static_cast<size_t> (slot - 1)]);
    if (! reorder)
        return;
    // By Frequency, the lower Band Slot first on a tie (std::stable_sort keeps slot order), each Dynamic
    // Range Handle after its Band.
    std::stable_sort (inUse.begin(), inUse.end(), [this] (int a, int b) {
        return shown[static_cast<size_t> (a - 1)].eq.frequency < shown[static_cast<size_t> (b - 1)].eq.frequency;
    });
    for (size_t i = 0; i < inUse.size(); ++i)
    {
        handles[static_cast<size_t> (inUse[i] - 1)]->setExplicitFocusOrder (2 * static_cast<int> (i) + 1);
        dynamicRangeHandleElements[static_cast<size_t> (inUse[i] - 1)]->setExplicitFocusOrder (2 * static_cast<int> (i) + 2);
    }
}

int EqDisplay::dynamicRangeHandleAt (juce::Point<float> position) const
{
    const auto shownHandles = dynamicRangeHandles (geometry(), frame());
    for (auto dynamicRangeHandle = shownHandles.rbegin(); dynamicRangeHandle != shownHandles.rend(); ++dynamicRangeHandle)
        if (dynamicRangeHandleArea (dynamicRangeHandle->centre).contains (position))
            return dynamicRangeHandle->slot;
    return 0;
}

void EqDisplay::stepDynamicRange (int slot, double db)
{
    if (! nudging)
    {
        host.editHistory().beginTransaction();
        nudging = true;
    }
    editing.setDynamicRange (slot, editing.band (slot).dynamicRange + db);
    shown = heardSettings();
    placeHandles();
    repaint();
}

juce::String EqDisplay::spokenBand (int slot) const
{
    const auto settings = editing.band (slot);
    const auto& band = settings.eq;
    const auto value = [&] (const char* name, const juce::String& otherwise) {
        const auto* parameter = editing.parameters().find (slot, name);
        return parameter != nullptr ? accessibility::spokenValue (*parameter, parameter->getValue()) : otherwise;
    };
    const auto& name = editing.parameters().fixedName (slot);
    if (editing.parameters().isDetector (slot))
    {
        juce::StringArray parts { name, band.bypass ? "Off" : "On", value (field::frequency, valueText::frequency (band.frequency)) };
        if (editing.canChangeShape (slot))
        {
            parts.add (shapeNames()[static_cast<int> (band.shape)]);
            parts.add (value (field::gain, valueText::signedDb (band.gain)));
            parts.add ("Q " + value (field::q, valueText::q (band.q)));
        }
        if (isCut (band.shape)) parts.add (valueText::slope (band.slope));
        parts.add ("Press Return to edit");
        return parts.joinIntoString (", ");
    }
    if (name.isNotEmpty())
    {
        auto text = name + ", " + value (field::frequency, valueText::frequency (band.frequency));
        if (const auto& format = editing.parameters().gainMapping (slot).format)
            text += ", " + format (editing.parameters().value (slot, field::gain, 0.0));
        return text;
    }
    juce::StringArray parts { shapeNames()[static_cast<int> (band.shape)], value (field::frequency, valueText::frequency (band.frequency)) };
    if (hasGain (band.shape))
        parts.add (value (field::gain, valueText::signedDb (band.gain)));
    if (editing.parameters().isFixed (slot) && isCut (band.shape))
    {
        if (auto* mapped = editing.parameters().find (slot, field::gain))
            parts.add (mapped->getName (64) + " " + value (field::gain, {}));
    }
    else
        parts.add ("Q " + value (field::q, valueText::q (band.q)));
    if (band.bypass)
        parts.add ("Bypassed");
    if (isDynamic (settings))
        parts.add ("Dynamic Band");
    return parts.joinIntoString (", ");
}

std::unique_ptr<juce::AccessibilityHandler> EqDisplay::createAccessibilityHandler()
{
    return accessibility::handler (*this, juce::AccessibilityRole::group, nullptr);
}

int EqDisplay::focusedSlot() const
{
    for (const auto& handle : handles)
        if (handle->hasKeyboardFocus (false))
            return handle->slot;
    for (const auto& dynamicRangeHandle : dynamicRangeHandleElements)
        if (dynamicRangeHandle->hasKeyboardFocus (false))
            return dynamicRangeHandle->slot;
    return 0;
}

void EqDisplay::releaseSolo()
{
    heldSlot = 0;
    host.releaseSolo (EqHost::SoloHolder::display);
    showSolo();
}

void EqDisplay::showSolo()
{
    if (host.soloSlot() == soloedSlot)
        return;
    soloedSlot = host.soloSlot();
    repaint();
}

void EqDisplay::tick (double seconds)
{
    // A pending hold must not start when the host comes out of bypass.
    if (const auto* global = host.globalBypass(); global && global->load() >= 0.5f)
    {
        heldSlot = 0;
        if (host.soloSlot() != 0) releaseSolo();
    }
    else if (heldSlot != 0 && juce::Time::getMillisecondCounter() - heldSince >= soloHoldMilliseconds)
    {
        host.holdSolo (heldSlot, EqHost::SoloHolder::display);
        heldSlot = 0;
    }
    // A Band deleted, or taken out of use by automation, while Soloed by a held handle lets go of its
    // Solo for good.
    if (host.soloSlot() != 0 && host.soloSlot() <= slots && ! editing.band (host.soloSlot()).eq.inUse)
        releaseSolo();
    // Solo held here or on the Band panel draws its cue.
    showSolo();
    updateCard();
    // A Heard Gain changed beyond the Display Range, from anywhere, zooms it out.
    host.fitDisplayRangeToHeardGains();
    const bool fading = stepFades (seconds);
    const bool analyzing = updateAnalyzer (seconds);

    const bool messageExpired = allInUseMessageUntil != 0 && juce::Time::getMillisecondCounter() > allInUseMessageUntil;
    if (messageExpired)
        allInUseMessageUntil = 0;
    // Host Automation, the Band panel and a restored state change the parameters and the range too.
    const auto latest = heardSettings();
    const int range = host.displayRangeDb();
    // Dynamic Bands move by themselves.
    bool liveGainsMoved = false;
    for (int slot = 1; slot <= slots; ++slot)
    {
        const double live = drawnGain (slot, latest[static_cast<size_t> (slot - 1)]);
        liveGainsMoved = liveGainsMoved || ! juce::exactlyEqual (live, shownLiveGains[static_cast<size_t> (slot - 1)]);
        shownLiveGains[static_cast<size_t> (slot - 1)] = live;
    }
    // What needs the next frame soon: a spectrum, a fade or a Live Gain moving, a wait on the pointer
    // (a held handle's Solo, the Hover Card's rest and hide) or the message's end.
    // A visible trace still repaints at idle speed as the peak hold falls.
    // An enabled tap alone must not keep the whole editor running at 60 Hz.
    const bool liveSpectrum = analyzing && analyzerQuietSeconds < 1.0;
    wantsFrames = liveSpectrum || fading || liveGainsMoved || heldSlot != 0 || restingSlot != 0 || card.shownSlot() != 0 || allInUseMessageUntil != 0;

    // The handles move, and their values are read out, only when the Bands or the range shown change:
    // an Analyzer frame, a fade or a Live Gain moves only what is painted.
    if (latest != shown || range != shownRangeDb)
    {
        shown = latest;
        shownRangeDb = range;
        // A Band deleted from elsewhere is no longer selected.
        auto stillInUse = selected;
        std::erase_if (stillInUse, [this] (int slot) { return ! shown[static_cast<size_t> (slot - 1)].eq.inUse; });
        if (stillInUse != selected)
            select (stillInUse); // places the handles
        else
            placeHandles();
        repaint();
    }
    else if (analyzing || fading || liveGainsMoved || messageExpired)
    {
        repaint();
    }
}

bool EqDisplay::stepFades (double seconds)
{
    const auto elapsed = static_cast<float> (seconds * 1000.0); // ms
    const auto toward = [elapsed] (float& fade, bool on, int milliseconds) {
        const float target = on ? 1.0f : 0.0f;
        const float moved = juce::jlimit (fade - elapsed / static_cast<float> (milliseconds), fade + elapsed / static_cast<float> (milliseconds), target);
        const bool changed = ! juce::exactlyEqual (moved, fade);
        fade = moved;
        return changed;
    };
    namespace motion = staple::tokens::motion;
    // An editor opened under Global Bypass shows it at once (GlobalBypassFade's constructor).
    bool moved = globalBypassFade.step (seconds);
    for (int slot = 1; slot <= slots; ++slot)
        moved = toward (hoverFades[static_cast<size_t> (slot - 1)], slot == hoveredSlot, motion::hoverFadeMs) || moved;
    // The ghost fades in as it appears, and goes at once.
    if (ghost())
        moved = toward (ghostFade, true, staple::tokens::ghostBell::fadeInMs) || moved;
    else if (std::exchange (ghostFade, 0.0f) > 0.0f)
        moved = true;
    return moved;
}

std::optional<Ghost> EqDisplay::ghost() const
{
    // A menu is modal while it shows.
    if (isPressed() || juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0 || card.shownSlot() != 0)
        return std::nullopt;
    int inUse = 0;
    for (const auto& band : shown)
        inUse += band.eq.inUse ? 1 : 0;
    if (inUse == slots)
        return std::nullopt;
    if (pointer)
    {
        if (slotAt (*pointer) != 0 || dynamicRangeHandleAt (*pointer) != 0 || areaUnderPointer() != 0)
            return std::nullopt;
        return ghostBell (geometry(), *pointer);
    }
    if (inUse == 0)
        return restingGhost (geometry());
    return std::nullopt;
}

void EqDisplay::CardWatch::mouseDown (const juce::MouseEvent& event)
{
    if (event.eventComponent != &display)
        display.pressedInEditor (event.eventComponent);
}

bool EqDisplay::CardWatch::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    if (key != juce::KeyPress::escapeKey || ! display.card.shownSlot()) return false;
    if (display.pendingDetector) return display.keyPressed (key);
    const int slot = display.card.shownSlot();
    const auto* strip = display.card.shapeStrip();
    const bool restore = display.card.hasKeyboardFocus (true) || (strip && strip->hasKeyboardFocus (true));
    display.hideCard();
    auto& node = *display.handles[static_cast<size_t> (slot - 1)];
    if (restore && node.isShowing() && node.isEnabled()) node.grabKeyboardFocus();
    return true;
}

void EqDisplay::watchEditor (juce::Component* root)
{
    if (watching.getComponent() == root) return;
    if (watching)
    {
        watching->removeMouseListener (&watch);
        watching->removeKeyListener (&watch);
    }
    watching = root;
    if (watching)
    {
        watching->addMouseListener (&watch, true);
        watching->addKeyListener (&watch);
    }
}

void EqDisplay::visibilityChanged()
{
    if (! isVisible())
    {
        pendingDetector = overlapCandidate = 0;
        pointer.reset();
        hoveredSlot = 0;
        hideCard();
    }
}

void EqDisplay::parentHierarchyChanged()
{
    if (watching || restingSlot) hideCard();
    auto& layer = staple::overlayLayerFor (*this);
    if (&layer != this && card.getParentComponent() != &layer)
        layer.addChildComponent (card);
}

void EqDisplay::showCard (int slot)
{
    // Where the Band is now, whatever moved it.
    const auto band = heardSettings()[static_cast<size_t> (slot - 1)];
    auto* layer = card.getParentComponent();
    if (layer == nullptr)
        return;
    watchEditor (getTopLevelComponent());
    card.show (slot, layer->getLocalPoint (this, handleOf (band)), layer->getLocalArea (this, getLocalBounds()));
}

bool EqDisplay::isPressed() const { return dragging || marquee || rangeDragSlot != 0 || pressedOnEmpty || grabFrequency; }

void EqDisplay::pressedInEditor (const juce::Component* pressed)
{
    if (card.shownSlot() != 0 && ! card.contains (pressed))
        hideCard();
}

void EqDisplay::hideCard()
{
    watchEditor (nullptr);
    if (card.shownSlot()) card.hide();
    restingSlot = 0;
    cardLeftSince.reset();
}

// Keep the gap traversable even when moving slowly toward the card's far edge.
// Interpolate from the node hit area to the card edge in overlay coordinates.
bool EqDisplay::onCardPath (int slot) const
{
    if (! pointer || ! card.getParentComponent()) return false;
    const auto& layer = *card.getParentComponent();
    const auto point = layer.getLocalPoint (this, *pointer);
    const auto node = layer.getLocalPoint (this, handleOf (shown[static_cast<size_t> (slot - 1)]));
    const auto box = card.body().toFloat();
    const float edge = box.getBottom() <= node.y ? box.getBottom() : box.getY();
    if (std::abs (edge - node.y) < 1.0f) return false;
    const auto t = (point.y - node.y) / (edge - node.y);
    if (t < 0 || t > 1) return false;
    const auto radius = staple::tokens::handle::hitRadius;
    return point.x >= juce::jmap (t, node.x - radius, box.getX())
        && point.x <= juce::jmap (t, node.x + radius, box.getRight());
}

void EqDisplay::updateCard()
{
    const auto now = juce::Time::getMillisecondCounter();
    if (const int slot = card.shownSlot(); slot != 0)
    {
        // Deleted, or taken out of use from anywhere: gone at once. Otherwise it follows its Band.
        if (! editing.band (slot).eq.inUse)
        {
            hideCard();
            return;
        }
        showCard (slot);
        if (dragging || card.isHeld() || card.isPointerOver() || (pointer && slotAt (*pointer) == slot) || onCardPath (slot))
            cardLeftSince.reset();
        else if (! cardLeftSince)
            cardLeftSince = now;
        else if (now - *cardLeftSince >= static_cast<juce::uint32> (staple::tokens::motion::hoverFadeMs))
            hideCard();
        return;
    }
    if (watching) watchEditor (nullptr);
    if (restingSlot != 0 && ! isPressed() && now - restingSince >= static_cast<juce::uint32> (staple::tokens::bandHoverCard::restMs))
        showCard (std::exchange (restingSlot, 0));
}

void EqDisplay::mouseMove (const juce::MouseEvent& e)
{
    wake(); // the hover and ghost fades, and the rest, start on the next frame
    // The pointer resting on a handle shows its card; moving on or off starts the rest afresh.
    if (const int handle = slotAt (e.position); handle != restingSlot)
    {
        restingSlot = handle;
        restingSince = juce::Time::getMillisecondCounter();
    }
    pointer = e.position;
    // While a card is up, another handle's replaces it at once.
    if (card.shownSlot() != 0 && ! card.isHeld() && restingSlot != 0 && restingSlot != card.shownSlot())
        showCard (std::exchange (restingSlot, 0));
    if (ghost() || ghostFade > 0.0f)
        repaint();
    // A handle, or else a Band's filled curve.
    hoveredSlot = slotAt (e.position);
    if (hoveredSlot == 0)
        hoveredSlot = bandAreaAt (e.position);
    showHelpAt (e.position);
}

void EqDisplay::showHelpAt (juce::Point<float> position)
{
    // The help strip reads it after this component has heard of the move: a handle's help, or the display's own
    // (none without setDisplayHelp, so the strip asks for a pointer on a control).
    if (const int handle = slotAt (position); handle != 0 && editing.parameters().allFixed() && displayHelp.isNotEmpty())
        staple::setHelp (*this, displayHelp, displayHelpTitle);
    else if (handle != 0 && editing.parameters().fixedName (handle).isNotEmpty())
        staple::setHelp (*this, "Drag sideways to change frequency. Double-click the value on the card to type.", editing.parameters().fixedName (handle));
    else if (handle != 0)
        staple::setHelp (*this, "Drag to set Frequency and Gain, scroll for Q, right-click for more", "Band " + juce::String (handle));
    else if (dynamicRangeHandleAt (position) != 0)
        staple::setHelp (*this, "Drag to set how far Gain moves with the signal; double-click to clear it", "Dynamic Range");
    else
        staple::setHelp (*this, displayHelp, displayHelpTitle);
}

void EqDisplay::setDisplayHelp (const juce::String& text, const juce::String& title)
{
    displayHelp = text;
    displayHelpTitle = title;
    staple::setHelp (*this, displayHelp, displayHelpTitle);
}

void EqDisplay::mouseExit (const juce::MouseEvent&)
{
    wake();
    staple::setHelp (*this, displayHelp, displayHelpTitle);
    hoveredSlot = 0;
    restingSlot = 0;
    pointer.reset();
    repaint();
}

DisplayGeometry EqDisplay::geometry() const
{
    return { .width = getWidth(), .height = getHeight(), .rangeDb = host.displayRangeDb() };
}

float EqDisplay::xOf (double frequency) const { return geometry().xOf (frequency); }
double EqDisplay::frequencyAt (float x) const { return geometry().frequencyAt (x); }
float EqDisplay::yOf (double db) const { return geometry().yOf (db); }
double EqDisplay::dbAt (float y) const { return geometry().dbAt (y); }
juce::Point<float> EqDisplay::handleOf (const DisplayBand& band) const { return eq::handleOf (geometry(), band.eq, band.mappedHeight); }

double EqDisplay::drawnGain (int slot, const DisplayBand& band) const
{
    if (! isDynamic (band) || ! band.eq.inUse || band.dynamicsBypass) return band.eq.gain;
    return std::lerp (band.eq.gain, host.liveGainDb (slot), static_cast<double> (GlobalBypassFade::signalActivity (*this)));
}

int EqDisplay::slotAt (juce::Point<float> position) const
{
    // A selected handle wins where handles overlap, as it is drawn on top, then the highest slot. Each
    // reaches as far as it is drawn, and at least 9 px.
    namespace handle = staple::tokens::handle;
    for (const bool onTop : { true, false })
        for (int slot = slots; slot >= 1; --slot)
        {
            const auto& band = shown[static_cast<size_t> (slot - 1)];
            const bool isSelected = selected.contains (slot);
            const float reach = std::max (handle::hitRadius, (isSelected ? handle::selectedDiameter : handle::diameter) / 2.0f);
            if (band.eq.inUse && isSelected == onTop && handleOf (band).getDistanceFrom (position) <= reach)
                return slot;
        }
    return 0;
}

void EqDisplay::select (std::set<int> picked)
{
    selected = std::move (picked);
    // The Band panel rebuilds itself and lets go of its Solo when told, so it hears only of a change
    // of the Band it shows, not of every mouse move of a marquee.
    const int last = selected.empty() ? 0 : *selected.rbegin();
    if (std::exchange (panelSlot, last) != last && onSelectionChanged)
        onSelectionChanged (last);
    // The selected Band shows its Dynamic Range Handle.
    placeHandles();
    repaint();
}

EqFrame EqDisplay::frame() const
{
    for (int slot = 1; slot <= slots; ++slot)
        drawnGains[static_cast<size_t> (slot - 1)] = drawnGain (slot, shown[static_cast<size_t> (slot - 1)]);
    return { .bands = shown,
             .drawnGains = drawnGains,
             .selected = selected,
             .soloedSlot = soloedSlot,
             .dragging = dragging, .dragCard = cardDuringDrag && selected.size() == 1,
             .marquee = marquee,
             .allInUseMessage = allInUseMessageUntil != 0,
             // Before the host has prepared the plugin, the curves are drawn as at assumedSampleRate.
             .sampleRate = host.sampleRate(),
             .mono = ! host.isStereoPlacementAvailable(),
             .hover = hoverFades,
             .globalBypass = globalBypassFade.value(), .responseDb = responseDb, .passes = passes, .parameters = &editing.parameters() };
}

int EqDisplay::bandAreaAt (juce::Point<float> position) const
{
    return eq::bandAreaAt (geometry(), frame(), position);
}

int EqDisplay::areaUnderPointer() const
{
    jassert (pointer);
    // Brought up to date first, so its generation stands for the curves as they are now.
    curves.update (geometry(), frame());
    if (! pointerArea || pointerArea->pointer != *pointer || pointerArea->generation != curves.generation())
        pointerArea = PointerArea { *pointer, curves.generation(), bandAreaAt (*pointer) };
    return pointerArea->slot;
}

void EqDisplay::paintAnalyzer (juce::Graphics& g, const DisplayGeometry& shape, const display::AnalyzerFrame& spectra)
{
    display::paintAnalyzer (g, shape, spectra, &analyzerFill, display::DisplayFades::originInWindow (*this));
}

void EqDisplay::paint (juce::Graphics& g)
{
    const auto shape = geometry();
    const auto frame = this->frame();
    // The grid stays drawn as lines: a few dozen rectangles, which cost less than drawing an image of
    // the display's size over it (eq1's performance notes, "Paint time").
    display::paintGrid (g, shape);
    plugkit::ui::GlobalBypassFade::paintSignal (*this, g, [&] {
        paintAnalyzer (g, shape, { .settings = analyzer, .preEq = preEq, .postEq = postEq, .sidechain = sidechain, .held = held });
    });
    if (paintUnder)
        paintUnder (g, shape);
    curves.update (shape, frame);
    curves.paint (g, frame, staple::LookAndFeel::accent (*this, staple::tokens::colour::curveMain));
    if (paintOver)
        paintOver (g, shape);
    const auto shownGhost = ghostFade > 0.0f ? ghost() : std::nullopt;
    if (shownGhost)
        paintGhostCurve (g, shape, *shownGhost, frame.sampleRate, ghostFade);
    // The handles, the labels and the ghost's line, glow and readout go over the edge fades, unfaded.
    edgeFades.paint (g, *this);
    // Where the display starts in the window, whose top left is on a whole device pixel: the cached
    // layers draw from their images only where this is one too.
    const auto origin = getPosition().toFloat();
    gridLabelImages.paint (g, origin, shownGhost ? fadedForGhost (display::gridLabels (shape), shape, *shownGhost) : display::gridLabels (shape));
    analyzerLabelImages.paint (g, origin, display::analyzerScaleLabels (shape, analyzer));
    if (shownGhost)
        paintGhostMarker (g, shape, *shownGhost, ghostFade);
    paintHandles (g, shape, frame, handleShadows, origin, this);
}

void EqDisplay::mouseDown (const juce::MouseEvent& e)
{
    wake(); // a held handle's Solo waits from here
    const bool keepCard = cardDuringDrag && e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu()
                       && ! e.mods.isShiftDown() && ! e.mods.isCommandDown() && card.shownSlot() != 0
                       && slotAt (e.position) == card.shownSlot() && selected.size() <= 1;
    if (! keepCard) hideCard();
    // Right-click, or Ctrl-click on macOS: never a Solo, a drag or a marquee.
    if (e.mods.isPopupMenu())
    {
        if (! dragging && ! marquee)
            showMenu (e);
        return;
    }
    if (! e.mods.isLeftButtonDown())
        return;
    grabKeyboardFocus();
    dragStart = e.position;
    const bool adding = e.mods.isShiftDown() || e.mods.isCommandDown();
    const int slot = slotAt (e.position);
    if (const int handleSlot = slot == 0 ? dynamicRangeHandleAt (e.position) : 0; handleSlot != 0)
    {
        // A Dynamic Range Handle: never a Band drag, a marquee or a Solo.
        if (selected != std::set<int> { handleSlot })
            select ({ handleSlot });
        const auto& band = shown[static_cast<size_t> (handleSlot - 1)];
        rangeDragSlot = handleSlot;
        rangeDragStartEnd = band.eq.gain + band.dynamicRange;
        editing.beginDynamicRangeDrag (handleSlot);
        return;
    }
    if (slot == 0 && ! adding && ! editing.parameters().allFixed())
    {
        // Spectrum Grab: pressing on the spectrum, near its drawn line, grabs the peak there once the
        // mouse moves.
        if (const auto* spectrum = spectrumToGrab(); spectrum != nullptr && std::abs (spectrumYAt (*spectrum, e.position.x) - e.position.y) <= 12.0f)
        {
            grabFrequency = spectrum->peakNear (frequencyAt (e.position.x));
            return;
        }
    }
    if (slot == 0)
    {
        pressedOnEmpty = true;
        pressAdding = adding;
        return;
    }

    if (! adding && editing.parameters().isDetector (slot) && selected == std::set<int> { slot })
    {
        // Preserve the drag target. Only a second stationary click cycles stacked nodes.
        for (int offset = 1; offset < slots; ++offset)
        {
            const int next = (slot - 1 + offset) % slots + 1;
            if (editing.parameters().isDetector (next)
                && handleOf (shown[static_cast<size_t> (next - 1)]).getDistanceFrom (e.position) <= staple::tokens::handle::hitRadius)
            {
                overlapCandidate = next;
                break;
            }
        }
    }
    if (adding)
    {
        // Shift or Cmd toggles the Band; one added can be dragged with the rest at once.
        auto toggled = selected;
        if (! toggled.erase (slot))
            toggled.insert (slot);
        select (toggled);
        if (! selected.contains (slot))
            return;
    }
    else if (! selected.contains (slot) || (editing.parameters().isDetector (slot) && editing.band (slot).eq.bypass))
    {
        select ({ slot });
    }
    const auto* global = host.globalBypass();
    if (! adding && host.hasSolo() && (! global || global->load() < 0.5f))
    {
        heldSlot = slot;
        heldSince = juce::Time::getMillisecondCounter();
    }
    if (editing.band (slot).eq.bypass)
    {
        if (editing.parameters().isDetector (slot) && selected.size() == 1 && ! adding)
            pendingDetector = slot;
        return;
    }
    editing.beginDrag (std::vector<int> (selected.begin(), selected.end()));
    dragging = true;
}

void EqDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (rangeDragSlot != 0)
    {
        // The range's end follows the mouse from where it was.
        editing.dragDynamicRangeTo (rangeDragStartEnd + dbAt (e.position.y) - dbAt (dragStart.y));
        shown = heardSettings();
        placeHandles();
        repaint();
        return;
    }
    // Moving before the hold Solos makes it a drag; once Soloed, the Band can be dragged while heard.
    if (heldSlot != 0 && e.getDistanceFromDragStart() > dragThreshold)
        heldSlot = 0;
    if (e.getDistanceFromDragStart() > dragThreshold)
    {
        overlapCandidate = 0;
        if (pendingDetector)
        {
            editing.beginDrag ({ std::exchange (pendingDetector, 0) });
            dragging = true;
        }
    }
    if (grabFrequency && e.getDistanceFromDragStart() > dragThreshold)
    {
        if (const auto grabbed = editing.grab (*grabFrequency))
        {
            select ({ *grabbed });
            dragging = grabbing = true;
        }
        else
        {
            allInUseMessageUntil = juce::Time::getMillisecondCounter() + 2500;
        }
        grabFrequency.reset();
    }
    if (pressedOnEmpty && ! marquee && e.getDistanceFromDragStart() > dragThreshold)
    {
        selectedBeforeMarquee = pressAdding ? selected : std::set<int> {};
        marquee = juce::Rectangle<float> (dragStart, dragStart);
    }
    if (marquee)
    {
        marquee = juce::Rectangle<float> (dragStart, e.position);
        auto inside = selectedBeforeMarquee;
        for (int slot = 1; slot <= slots; ++slot)
        {
            const auto& band = shown[static_cast<size_t> (slot - 1)];
            if (band.eq.inUse && marquee->contains (handleOf (band)))
                inside.insert (slot);
        }
        select (inside);
        return;
    }
    if (! dragging || overlapCandidate != 0)
        return;
    // A grabbed Band stays on its peak: the drag sets its Gain.
    const double frequencyRatio = grabbing ? 1.0 : frequencyAt (e.position.x) / frequencyAt (dragStart.x);
    editing.dragBy (frequencyRatio, dbAt (e.position.y) - dbAt (dragStart.y));
    shown = heardSettings();
    if (cardDuringDrag && selected.size() == 1)
    {
        pointer = e.position;
        showCard (*selected.begin());
    }
    repaint();
}

void EqDisplay::mouseUp (const juce::MouseEvent&)
{
    if (std::exchange (rangeDragSlot, 0) != 0)
        editing.endDynamicRangeDrag();
    if (std::exchange (pressedOnEmpty, false) && ! marquee)
    {
        // A click: inside a Band's filled curve selects it (Shift or Cmd toggles it), on empty space
        // clears the selection.
        const int slot = bandAreaAt (dragStart);
        auto toggled = pressAdding ? selected : std::set<int> {};
        if (slot != 0 && ! toggled.erase (slot))
            toggled.insert (slot);
        select (toggled);
    }
    if (dragging)
    {
        // The drag's Gain offset follows the mouse under the range it began with, so the range zooms
        // only now.
        editing.endDrag();
        host.fitDisplayRangeToHeardGains();
        // The drag drew the Bands where they went (shown) without moving their focus elements: they follow now,
        // where eq1 left them until the Bands next changed.
        placeHandles();
    }
    pendingDetector = 0;
    if (overlapCandidate)
    {
        select ({ std::exchange (overlapCandidate, 0) });
        showCard (*selected.begin());
    }
    dragging = grabbing = false;
    releaseSolo();
    grabFrequency.reset();
    marquee.reset();
    repaint();
}

void EqDisplay::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || slotAt (e.position) != 0)
        return;
    if (const int handleSlot = dynamicRangeHandleAt (e.position); handleSlot != 0)
    {
        editing.setDynamicRange (handleSlot, 0.0);
        shown = heardSettings();
        placeHandles();
        repaint();
        return;
    }
    if (editing.parameters().allFixed()) return;
    if (const auto slot = editing.add (frequencyAt (e.position.x), dbAt (e.position.y)))
    {
        shown = heardSettings();
        select ({ *slot });
        return;
    }
    allInUseMessageUntil = juce::Time::getMillisecondCounter() + 2500;
    repaint();
}

void EqDisplay::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! isEnabled() || dragging || rangeDragSlot != 0 || ! wheelTargetsValue (e, wheel))
        return juce::Component::mouseWheelMove (e, wheel);
    // The Band under the mouse, or else the selected ones.
    std::set<int> targets;
    if (const int slot = slotAt (e.position); slot != 0)
        targets = { slot };
    else
    {
        if (selected.size() == 1 && editing.parameters().isDetector (*selected.begin()) && editing.band (*selected.begin()).eq.bypass)
            return;
        targets = selected;
    }
    const double factor = std::pow (2.0, static_cast<double> (wheel.deltaY) * (wheel.isReversed ? -1.0 : 1.0));
    editing.scaleQ ({ targets.begin(), targets.end() }, factor);
    shown = heardSettings();
    repaint();
}

void EqDisplay::showMenu (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    plugkit::ui::showMenu (rightClickAt (e.position), *this, juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

juce::PopupMenu EqDisplay::rightClickAt (juce::Point<float> position)
{
    return menuForSlot (slotAt (position));
}

juce::PopupMenu EqDisplay::menuForSlot (int slot)
{
    if (slot != 0 && ! selected.contains (slot))
        select ({ slot });
    const juce::Component::SafePointer<EqDisplay> display (this);
    const BandMenu menu { editing,
                          slot == 0 ? std::vector<int> {} : std::vector<int> (selected.begin(), selected.end()),
                          host.isStereoPlacementAvailable(),
                          [display] {
                              if (display != nullptr)
                                  display->deleteSelection();
                          },
                          [display] {
                              if (display != nullptr)
                                  display->selectAll();
                          },
                          [display] (std::vector<int> picked) {
                              if (display != nullptr)
                                  display->select ({ picked.begin(), picked.end() });
                          },
                          juce::SystemClipboard::getTextFromClipboard(),
                          [] (const juce::String& text) { juce::SystemClipboard::copyTextToClipboard (text); },
                          host.clipboardFormat() };
    return menu.build();
}

void EqDisplay::selectAll()
{
    std::set<int> inUse;
    for (int slot = 1; slot <= slots; ++slot)
        if (editing.band (slot).eq.inUse)
            inUse.insert (slot);
    select (inUse);
}

void EqDisplay::copySelection()
{
    juce::SystemClipboard::copyTextToClipboard (copiedText (host.clipboardFormat(), editing, { selected.begin(), selected.end() }));
}

bool EqDisplay::paste()
{
    const auto bands = clipboardBands (host.clipboardFormat(), juce::SystemClipboard::getTextFromClipboard());
    if (bands.empty())
        return false;
    // With no free Band Slot nothing is pasted, but the key is still the display's, not the host's.
    const auto pasted = editing.paste (bands);
    if (! pasted.empty())
    {
        select ({ pasted.begin(), pasted.end() });
        shown = heardSettings();
    }
    return true;
}

void EqDisplay::deleteSelection()
{
    editing.deleteBands ({ selected.begin(), selected.end() });
    select ({});
    shown = heardSettings();
    placeHandles();
}

void EqDisplay::nudgeSelection (double semitones, double heardDb)
{
    if (! nudging)
    {
        host.editHistory().beginTransaction();
        nudging = true;
    }
    editing.nudge ({ selected.begin(), selected.end() }, semitones, heardDb);
    shown = heardSettings();
    placeHandles();
    repaint();
}

void EqDisplay::endHeldNudge()
{
    if (! std::exchange (nudging, false))
        return;
    host.editHistory().endTransaction();
    // As after a drag, a Gain moved beyond the Display Range zooms it out.
    host.fitDisplayRangeToHeardGains();
}

bool EqDisplay::keyStateChanged (bool isKeyDown)
{
    if (! isKeyDown)
        endHeldNudge();
    return false;
}

void EqDisplay::focusLost (FocusChangeType)
{
    pendingDetector = overlapCandidate = 0;
    releaseSolo();
    endHeldNudge();
}

bool EqDisplay::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && (pendingDetector || card.shownSlot()))
    {
        // An uncommitted press must not wake a detector or cycle to its neighbour on release.
        if (pendingDetector)
        {
            pendingDetector = overlapCandidate = 0;
            releaseSolo();
        }
        hideCard();
        return true;
    }
    // A dynamic range handle shares the band's slot, but owns its own keys.
    if (const int slot = focusedSlot(); slot != 0 && handles[static_cast<size_t> (slot - 1)]->hasKeyboardFocus (false))
    {
        if (key == juce::KeyPress::returnKey || key == juce::KeyPress::F2Key)
        {
            endHeldNudge();
            wake(); // Follow automation and dismiss the card after focus leaves an idle graph.
            showCard (slot);
            card.focusValues();
            return true;
        }
        if (key == juce::KeyPress::spaceKey && editing.parameters().isDetector (slot))
        {
            endHeldNudge();
            editing.setBypass ({ slot }, ! editing.band (slot).eq.bypass);
            return true;
        }
    }
    // Use the focused slot directly. Overlapping nodes cannot be resolved by pixel position.
    if (key == juce::KeyPress (juce::KeyPress::F10Key, juce::ModifierKeys::shiftModifier, 0))
    {
        if (const int slot = focusedSlot(); slot != 0)
        {
            endHeldNudge();
            plugkit::ui::showMenu (menuForSlot (slot), *this,
                                   juce::PopupMenu::Options().withTargetComponent (juce::Component::getCurrentlyFocusedComponent()));
            return true;
        }
    }
    if (editing.parameters().detectorOnly() && (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)) return false;
    if ((key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) && ! selected.empty())
    {
        // A Band with focus hands it to the next Band in Tab's order that is left, else the one before,
        // else the display.
        const int focused = focusedSlot();
        BandHandle* next = nullptr;
        if (focused != 0)
        {
            std::vector<BandHandle*> order;
            for (auto& handle : handles)
                if (handle->isVisible() && (handle->slot == focused || ! selected.contains (handle->slot)))
                    order.push_back (handle.get());
            std::stable_sort (order.begin(), order.end(), [] (auto* a, auto* b) { return a->getExplicitFocusOrder() < b->getExplicitFocusOrder(); });
            const auto at = std::find_if (order.begin(), order.end(), [focused] (auto* h) { return h->slot == focused; });
            if (std::next (at) != order.end())
                next = *std::next (at);
            else if (at != order.begin())
                next = *std::prev (at);
        }
        deleteSelection();
        if (next != nullptr)
            next->grabKeyboardFocus();
        else if (focused != 0)
            grabKeyboardFocus();
        return true;
    }
    const auto mods = key.getModifiers();
    const int code = key.getKeyCode();
    const bool horizontal = code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey;
    const bool vertical = code == juce::KeyPress::upKey || code == juce::KeyPress::downKey;
    if ((horizontal || vertical) && ! selected.empty()
        && (mods.getRawFlags() & ~juce::ModifierKeys::shiftModifier & juce::ModifierKeys::allKeyboardModifiers) == 0)
    {
        staple::LookAndFeel::keyUsed (*this);
        const double sign = code == juce::KeyPress::rightKey || code == juce::KeyPress::upKey ? 1.0 : -1.0;
        const bool fine = mods.isShiftDown();
        if (horizontal)
            nudgeSelection (sign * (fine ? 0.1 : 1.0), 0.0);
        else
            nudgeSelection (0.0, sign * (fine ? 0.05 : 0.5));
        return true;
    }
    if (key == juce::KeyPress ('a', juce::ModifierKeys::commandModifier, 0))
    {
        selectAll();
        return true;
    }
    if (editing.parameters().detectorOnly()) return false;
    const bool cut = key == juce::KeyPress ('x', juce::ModifierKeys::commandModifier, 0);
    if ((cut || key == juce::KeyPress ('c', juce::ModifierKeys::commandModifier, 0)) && ! selected.empty())
    {
        copySelection();
        if (cut)
            deleteSelection();
        return true;
    }
    if (key == juce::KeyPress ('v', juce::ModifierKeys::commandModifier, 0))
        return paste();
    return false;
}

void connectBandControls (EqDisplay& display, BandPanel& panel, DetectionRangeBar& detection, staple::DisplayRangeChip& zoom)
{
    display.onSelectionChanged = [target = juce::Component::SafePointer<BandPanel> (&panel)] (int slot) {
        if (target != nullptr) target->show (slot);
    };
    panel.onSelectBand = [target = juce::Component::SafePointer<EqDisplay> (&display)] (int slot) {
        if (target != nullptr) target->selectBand (slot);
    };
    display.setDisplayHelp ("Double-click to add a Band, drag across Bands to pick several, right-click for more", "EQ Display");
    staple::setHelp (zoom, "How many dB above and below 0 the display shows. The sound doesn't change.", "Display Range");
    staple::setHelp (detection, "Drag the ends to choose which frequencies the Band's detector listens to.", "Detection Range");
}

void layOutBandControls (const EqDisplay& display, BandPanel& panel, DetectionRangeBar& detection, staple::DisplayRangeChip& zoom)
{
    constexpr int right = 6, top = 8, height = 24, panelClearance = 36;
    const auto area = display.getBounds();
    const int width = zoom.getIdealWidth();
    zoom.setBounds (area.getRight() - right - width, area.getY() + top, width, height);
    panel.setAnchor ({ area.getCentreX(), area.getBottom() - panelClearance });
    detection.setDisplayBounds (area);
}

} // namespace plugkit::ui::eq
