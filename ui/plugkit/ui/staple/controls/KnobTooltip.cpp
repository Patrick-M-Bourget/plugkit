// Copied from eq1's plugin/staple/controls/KnobTooltip.cpp (eq1 at dbb1127), and its watchdog (TipWatchdog) and its
// typing into a ring's content (Knob::RingHandler::ringAcceptsTypedText), which eq1 takes from here; listed in eq1#231.

#include "KnobTooltip.h"

#include "../Painting.h"
#include "../Help.h"
#include "../Fonts.h"
#include "../LookAndFeel.h"
#include "../Tokens.h"
#include "Knob.h"
#include "Overlay.h"
#include "Popover.h"
#include "TypeIn.h"

namespace staple
{

namespace
{
constexpr int minimumWidth = 86;
constexpr int fieldWidth = 74, fieldHeight = 20;
} // namespace

KnobTooltip::KnobTooltip (Knob& k)
    : knob (k),
      watchdog ([this] (juce::Point<float> pointer) { knob.watchTooltip (pointer); })
{
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::IBeamCursor);
}

KnobTooltip::~KnobTooltip() = default;

bool KnobTooltip::belongsTo (const juce::Component& ancestor) const
{
    return ancestor.isParentOf (&knob);
}

void KnobTooltip::refresh()
{
    // While a value is typed, the card keeps the content the field was opened on (the ring's or the knob's), wherever
    // the pointer goes; it reads them again once the field closes (stopEditing).
    if (! isEditing())
    {
        const auto help = helpAt (knob.pointerHelpTarget());
        setHelp (*this, help.text, help.title);
        title = knob.tooltipTitle();
        value = knob.tooltipValue();
    }
    const int width = std::max (minimumWidth, static_cast<int> (readoutCardWidth (title, value)));
    const int height = readoutCard::height;

    if (auto* layer = getParentComponent())
    {
        const auto area = layer->getLocalArea (&knob, knob.faceArea()).toNearestInt();
        // Over the label, from its top; just under the face without one.
        auto* label = knob.getLabel();
        auto top = label != nullptr && label->isShowing() ? std::optional<int> (layer->getLocalArea (label, label->getLocalBounds()).getY())
                                                                : std::nullopt;
        // Keep the controls below a popover's top row usable while its value is shown.
        if (auto* panel = knob.findParentComponentOfClass<Popover>())
        {
            const int panelTop = layer->getLocalArea (panel, panel->getCardBounds()).getY();
            const int above = panelTop - height - 6;
            if (above >= 0 && area.getY() - panelTop < area.getHeight())
                top = above;
        }
        setBounds (placeCardBy (area, { width, height }, layer->getLocalBounds(), top));
    }
    repaint();
}

void KnobTooltip::appear()
{
    toFront (false);
    juce::Desktop::getInstance().getAnimator().fadeIn (this, tokens::motion::dur1Ms);
    setVisible (true);
    watchdog.start();
}

void KnobTooltip::disappear()
{
    watchdog.stop();
    restoreFocus = nullptr;
    if (knob.keyFeedback != Knob::KeyFeedback::none)
    {
        knob.keyFeedback = Knob::KeyFeedback::none;
        knob.litChanged();
    }
    if (isEditing())
        stopEditing (false);
    juce::Desktop::getInstance().getAnimator().cancelAnimation (this, false);
    setVisible (false);
}

void KnobTooltip::paint (juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    const auto& caption = rejectedText.isEmpty() ? title : correction;
    if (knob.getLook() != Knob::Look::refined)
    {
        drawReadoutCard (g, box, caption, isEditing() ? juce::String() : value);
        return;
    }
    namespace colour = tokens::colour;
    const auto accent = staple::LookAndFeel::accent (knob, knob.getArcColour());
    g.setColour (staple::LookAndFeel::surface (knob, colour::refinedFaceMid));
    g.fillRoundedRectangle (box, tokens::size::r2);
    g.setColour (accent.withAlpha (0.28f));
    g.drawRoundedRectangle (box.reduced (0.5f), tokens::size::r2, 1.0f);
    auto text = box.withTrimmedTop (readoutCard::paddingTop).reduced (readoutCard::paddingSide, 0);
    g.setFont (font (tokens::size::fs1, Weight::medium));
    g.setColour (colour::text2);
    g.drawText (caption, text.removeFromTop (readoutCard::titleLine), juce::Justification::centred, false);
    if (! isEditing())
    {
        g.setFont (font (tokens::size::fs3));
        g.setColour (staple::LookAndFeel::ink (knob, colour::text1));
        g.drawText (value, text.removeFromTop (readoutCard::valueLine), juce::Justification::centred, false);
    }
}

void KnobTooltip::resized()
{
    if (editor != nullptr)
        editor->setBounds (juce::Rectangle<int> (fieldWidth, fieldHeight)
                               .withCentre ({ getWidth() / 2, readoutCard::paddingTop + readoutCard::titleLine + 1 + readoutCard::valueLine / 2 }));
}

void KnobTooltip::mouseDoubleClick (const juce::MouseEvent&)
{
    if (knob.isEnabled())
        startEditing();
}

void KnobTooltip::mouseExit (const juce::MouseEvent& e)
{
    if (! isEditing() && ! knob.isMouseButtonDown())
        knob.hideTooltipUnlessHovered (e.getScreenPosition());
}

void KnobTooltip::startEditing (juce::Component* keyboardOrigin)
{
    if (isEditing())
        return;
    // Into the ring while this shows the ring's content, if the ring takes typing, else nothing; into the knob
    // otherwise. Which of them is kept until the field closes, wherever the pointer goes meanwhile.
    auto* ring = knob.isTooltipOnRing() ? knob.ring : nullptr;
    if (ring == nullptr && ! knob.canEditFace()) return;
    if (ring != nullptr && ! ring->ringAcceptsTypedText())
        return;
    typingIntoRing = ring != nullptr;
    // The value as typed: without its unit.
    restoreFocus = keyboardOrigin;
    initialText = typingIntoRing ? ring->ringTextToType() : knob.textToType (value);
    editor = makeTypeInField (title + " value", initialText, [this] { stopEditing (true); }, [this] { stopEditing (false); });
    if (knob.getLook() == Knob::Look::refined)
    {
        editor->setColour (juce::TextEditor::backgroundColourId, tokens::colour::bg0);
        editor->setColour (juce::TextEditor::outlineColourId, tokens::colour::line2);
        editor->setColour (juce::TextEditor::focusedOutlineColourId, staple::LookAndFeel::accent (knob, knob.getArcColour()));
        const auto ink = staple::LookAndFeel::ink (knob, tokens::colour::text1);
        editor->setColour (juce::TextEditor::textColourId, ink);
        editor->setColour (juce::TextEditor::highlightColourId, staple::LookAndFeel::accent (knob, knob.getArcColour()).withAlpha (0.24f));
        editor->setColour (juce::TextEditor::highlightedTextColourId, ink);
        editor->applyColourToAllText (ink);
    }
    editor->onTextChange = [safe = juce::Component::SafePointer<KnobTooltip> (this)] {
        if (! safe || ! safe->editor || safe->rejectedText.isEmpty() || safe->editor->getText() == safe->rejectedText)
            return;
        safe->rejectedText.clear();
        safe->editor->setTitle (safe->title + " value");
        safe->repaint();
    };
    addAndMakeVisible (*editor);
    resized();
    repaint();
    focusTypeInField (*editor);
}

void KnobTooltip::stopEditing (bool commit)
{
    if (editor == nullptr)
        return;
    // Check the original target before closing the field. A parser may reject
    // a unit or pan direction. Keep the value editable without opening an undo step.
    commit = commit && (typingIntoRing || knob.canEditFace());
    if (commit)
    {
        const auto typed = editor->getText();
        const auto* target = typingIntoRing ? dynamic_cast<plugkit::ui::KeyboardSlider*> (knob.ring) : &knob;
        if (typed != initialText && typed.trim().isNotEmpty() && target && target->isEnabled()
            && target->parseTypedValue && ! target->parseTypedValue (typed))
        {
            rejectedText = typed;
            correction = target->typedValueHint ? target->typedValueHint() : juce::String ("Check value");
            editor->setTitle (title + " value. " + correction);
            editor->selectAll();
            repaint();
            return;
        }
    }
    rejectedText.clear();
    // Enter and Escape return to the control. Clicking elsewhere or tabbing
    // away cancels without taking focus back from the destination.
    auto origin = restoreFocus;
    restoreFocus = nullptr;
    const bool returnToControl = editor->hasKeyboardFocus (true);
    const auto text = closeTypeInField (editor);
    // A displayed value can be rounded. Accepting it unchanged must not
    // quantise the stored parameter or overwrite a host update.
    commit = commit && text != initialText;
    if (commit && typingIntoRing)
    {
        if (knob.ring != nullptr)
            knob.ring->ringCommitTypedText (text);
    }
    else if (commit)
    {
        knob.commitTypedText (text);
    }
    // Confirm a keyboard edit like an arrow step. A pointer edit goes
    // straight back to the face or ring currently under the pointer.
    const bool confirmRing = commit && typingIntoRing && knob.keyFeedback == Knob::KeyFeedback::ring
                             && knob.ring && knob.ring->isInteractive() && knob.showKeyFeedback (Knob::KeyFeedback::ring);
    if (! confirmRing)
    {
        knob.endKeyFeedback();
        refresh();
    }
    if (returnToControl && origin && origin->isShowing() && origin->isEnabled())
        origin->grabKeyboardFocus();
    if (confirmRing) return;
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<KnobTooltip> (this)] {
        if (safe != nullptr && ! safe->isEditing() && ! safe->isMouseOver (true))
            safe->knob.hideTooltipUnlessHovered (TipWatchdog::pointer().roundToInt());
    });
}

} // namespace staple
