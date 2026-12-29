#include "DynamicsSection.h"

#include "plugkit/ui/PresetSettings.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Light.h"
#include "plugkit/ui/staple/Painting.h"
#include "plugkit/ui/staple/Tokens.h"

#include <utility>

namespace plugkit::ui::eq
{
namespace
{
namespace tokens = staple::tokens;
namespace colour = tokens::colour;
} // namespace

//==============================================================================
class DynamicsSection::DetectionRangeButton final : public juce::Button
{
public:
    DetectionRangeButton() : juce::Button ("Detection Range")
    {
        setHasFocusOutline (true);
        setMouseClickGrabsKeyboardFocus (false);
    }

    void setFree (bool isFree)
    {
        if (std::exchange (free, isFree) != isFree)
        {
            repaint();
            if (auto* handler = getAccessibilityHandler())
                handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
        }
    }
    bool isFree() const { return free; }
    juce::String text() const { return free ? "Free" : "Band"; }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour (staple::lit (colour::fill1, highlighted, down));
        g.fillRoundedRectangle (bounds, tokens::size::r2);
        const auto font = staple::font (tokens::size::fs2, staple::Weight::medium);
        constexpr float iconWidth = 14.0f, iconHeight = 12.0f, gap = 6.0f;
        const float textWidth = juce::GlyphArrangement::getStringWidth (font, text());
        auto content = bounds.withSizeKeepingCentre (iconWidth + gap + textWidth, bounds.getHeight());
        staple::drawIcon (g, free ? staple::Icon::detectionRangeFree : staple::Icon::detectionRangeBand,
                          content.removeFromLeft (iconWidth).withSizeKeepingCentre (iconWidth, iconHeight), colour::text1);
        content.removeFromLeft (gap);
        g.setColour (colour::text1);
        g.setFont (font);
        g.drawText (text(), content, juce::Justification::centredLeft, false);
    }

private:
    // A button read with its value: "Band" or "Free".
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        struct Value final : juce::AccessibilityTextValueInterface
        {
            explicit Value (DetectionRangeButton& b) : button (b) {}
            bool isReadOnly() const override { return true; }
            juce::String getCurrentValueAsString() const override { return button.text(); }
            void setValueAsString (const juce::String&) override {}
            DetectionRangeButton& button;
        };
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::button,
                                                             juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press,
                                                                                                     [this] { triggerClick(); }),
                                                             juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
    }

    bool free = false;
};

//==============================================================================
DynamicsSection::DynamicsSection (BandParameters& p, EditHistory& edits, Detector callbacks)
    : bands (p), history (edits), detector (std::move (callbacks)), panel (-60.0, 0.0, "Attack", "ATK", "Release", "REL"),
      detectionRange (std::make_unique<DetectionRangeButton>())
{
    auto& threshold = panel.threshold();
    threshold.setAuto ("Auto", "A");
    // A newly metered Band starts from nothing rather than from the last one's falling level.
    threshold.readLevel = [this] {
        return slot != 0 && detector.level ? detector.level (slot) : -100.0;
    };

    detectionSource.setToggleable (true);
    detectionSource.setLitColour (colour::text1);
    detectionSource.setIconSize (14.0f);
    detectionSource.onClick = [this] {
        if (detectionSourceAttachment != nullptr)
            detectionSourceAttachment->setValueAsCompleteGesture (detectionSource.getToggleState() ? 0.0f : 1.0f);
        showChoices(); // the attachment doesn't call back for its own change
    };
    // Detection Audition lasts while the button is held, by the mouse or by Space; it lights while it lasts.
    audition.setToggleable (true);
    audition.setSpaceHoldEnabled (true);
    audition.setIconSize (13.0f);
    audition.onStateChange = [this] {
        if (audition.isDown() && audition.isEnabled() && ! listening && slot != 0 && detector.audition)
        {
            listening = true;
            detector.audition (slot);
            audition.setToggleState (true, juce::dontSendNotification);
            updateAuditionHelp();
        }
        else if (! audition.isDown())
            releaseAudition();
    };
    detectionRange->onClick = [this] {
        if (detectionRangeAttachment != nullptr)
            detectionRangeAttachment->setValueAsCompleteGesture (detectionRange->isFree() ? 0.0f : 1.0f);
        showChoices();
    };
    // What each control does, for the help strip under the footer.
    staple::setHelp (threshold, "The level above which Gain starts to move; its top step is Auto", "Threshold");
    refreshRouting();
    staple::setHelp (*detectionRange, "Listens around the Band itself, or Free, in a range you set on the display", "Detection Range");
    panel.firstKnob().setGlyph (staple::Icon::attack);
    panel.secondKnob().setGlyph (staple::Icon::release);
    staple::setHelp (panel.firstKnob(), "How fast Gain moves once the signal passes Threshold", "Attack");
    staple::setHelp (panel.secondKnob(), "How fast Gain returns once the signal falls back", "Release");
    panel.setIcons (&detectionSource, &audition);
    panel.setMiddle (detectionRange.get());
    addAndMakeVisible (panel);
    setSize (panel.getWidth(), panel.getHeight());
}

DynamicsSection::~DynamicsSection()
{
    releaseAudition();
}

void DynamicsSection::releaseAudition()
{
    if (audition.isDown())
    {
        audition.setState (juce::Button::buttonNormal); // state callback completes the release
        return;
    }
    audition.setToggleState (false, juce::dontSendNotification);
    if (std::exchange (listening, false))
    {
        detector.audition (0);
        updateAuditionHelp();
    }
}

void DynamicsSection::setBandColour (juce::Colour colour)
{
    audition.setLitColour (colour);
    panel.setAccentColour (colour);
}

void DynamicsSection::show (int newSlot)
{
    releaseAudition();
    slot = newSlot;
    bypassAttachment.reset();
    dynamicsBypassAttachment.reset();
    globalBypassAttachment.reset();
    attackAttachment.reset();
    releaseAttachment.reset();
    thresholdAttachment.reset();
    detectionSourceAttachment.reset();
    detectionRangeAttachment.reset();
    panel.threshold().resetLevel();
    setEnabled (false);
    if (slot == 0)
        return;

    auto* attack = bands.find (slot, "attack");
    auto* release = bands.find (slot, "release");
    auto* threshold = bands.find (slot, "threshold");
    auto* source = bands.find (slot, "detection_source");
    auto* range = bands.find (slot, "detection_range");
    if (! attack || ! release || ! threshold || ! source || ! range || ! bands.find (slot, "threshold_auto"))
        return; // Fixed bands may have no detector.
    setEnabled (true);
    if (auto* bypass = bands.find (slot, field::bypass))
        bypassAttachment = std::make_unique<juce::ParameterAttachment> (*bypass, [this] (float) { updateAudition(); });
    if (auto* bypass = bands.find (slot, field::dynamicsBypass))
        dynamicsBypassAttachment = std::make_unique<juce::ParameterAttachment> (*bypass, [this] (float) { updateAudition(); });
    if (auto* bypass = bands.state().getParameter (globalBypassId))
        globalBypassAttachment = std::make_unique<juce::ParameterAttachment> (*bypass, [this] (float) { updateAudition(); });
    updateAudition();
    attackAttachment = std::make_unique<SliderAttachment> (*attack, panel.firstKnob());
    releaseAttachment = std::make_unique<SliderAttachment> (*release, panel.secondKnob());
    thresholdAttachment = std::make_unique<staple::ThresholdAttachment> (panel.threshold(), *threshold,
                                                                        bands.find (slot, "threshold_auto"), &history);
    detectionSourceAttachment = std::make_unique<juce::ParameterAttachment> (*source, [this] (float) { showChoices(); });
    detectionRangeAttachment = std::make_unique<juce::ParameterAttachment> (*range, [this] (float) { showChoices(); });
    panel.firstKnob().describe (*attack);
    panel.secondKnob().describe (*release);
    panel.threshold().setTitle (threshold->getName (100));
    detectionSource.setTitle (source->getName (100));
    detectionRange->setTitle (range->getName (100));
    audition.setTitle ("Band " + juce::String (slot) + " Detection Audition");
    showChoices();
}

void DynamicsSection::updateAudition()
{
    const auto band = bands.read (slot);
    setEnabled (! band.eq.bypass && ! band.dynamicsBypass);
    detectionRange->setAlpha (isEnabled() ? 1.0f : staple::tokens::motion::disabledAlpha);
    // Global Bypass interrupts monitoring, but the dynamics settings remain editable.
    auto* global = bands.state().getParameter (globalBypassId);
    const bool available = detector.audition && isEnabled() && route != Route::unavailable
                           && (! global || global->getValue() < 0.5f);
    if (! available)
        releaseAudition();
    audition.setEnabled (available);
    updateAuditionHelp();
}

void DynamicsSection::showChoices()
{
    if (slot == 0)
        return;
    detectionSource.setToggleState (bands.value (slot, "detection_source", 0) > 0.5, juce::dontSendNotification);
    refreshRouting();
    detectionRange->setFree (bands.value (slot, "detection_range", 0) > 0.5);
}

void DynamicsSection::refreshRouting()
{
    const auto next = ! detectionSource.getToggleState() ? Route::internal
                    : detector.hasSidechainBus && ! detector.hasSidechainBus() ? Route::unavailable : Route::external;
    if (route == next) return;
    route = next;
    // A host can remove the bus without editing the band's source. End the
    // hold, but leave Source available and keep a connected quiet bus usable.
    if (detectionSourceAttachment != nullptr) updateAudition();
    const juce::String source = route == Route::unavailable ? "External has no sidechain bus. Enable it in the host or choose Internal."
                              : route == Route::external ? "External uses the sidechain. Click to use the main input."
                                                         : "Internal uses the main input. Click to use the external sidechain.";
    staple::setLiveHelp (detectionSource, source, "Detection Source");
    if (! detectionSourceAttachment) updateAuditionHelp();
}

void DynamicsSection::updateAuditionHelp()
{
    const juce::String source = route == Route::external ? "External" : "Internal";
    const juce::String text = route == Route::unavailable ? "No sidechain bus. Enable it in the host or switch Detection Source to Internal."
                            : ! isEnabled() ? "Enable this band and its dynamics to hear the detector."
                            : ! audition.isEnabled() ? "Turn off global bypass to hear the detector."
                            : listening ? source + " detector only. Release to return. Escape cancels a Space hold."
                            : "Hold here or hold Space to hear the " + source + " detector. Release to return.";
    staple::setLiveHelp (audition, text, "Detection Audition");
}

void DynamicsSection::resized()
{
    // The panel keeps its full size; while the section slides open or closed its own bounds clip it.
    panel.setTopLeftPosition (0, 0);
}

} // namespace plugkit::ui::eq
