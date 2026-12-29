// New in plugkit (plugkit#374): a knob's name with a left and a right value beside it.

#include "SplitReadout.h"

#include "../Fonts.h"
#include "../Help.h"
#include "../Tokens.h"
#include "LabelledKnob.h"
#include "TypeIn.h"

namespace staple
{

SplitReadout::SplitReadout (const juce::String& n) : name (n)
{
    setName (n);
    setTitle (n);
    setPointedAt (*this);
    setHelp (*this, "The left and right values; double-click either one to type it", n);
}

SplitReadout::~SplitReadout()
{
    closeTypeInField (field);
}

void SplitReadout::setSide (bool leftSide, juce::RangedAudioParameter* parameter, Reading reading, Parsing parsing)
{
    auto& side = sideOf (leftSide);
    side.attachment.reset();
    side.parameter = parameter;
    side.reading = std::move (reading);
    side.parsing = std::move (parsing);
    if (parameter != nullptr)
    {
        side.attachment = std::make_unique<juce::ParameterAttachment> (*parameter, [this] (float) { repaint(); });
        side.attachment->sendInitialUpdate();
    }
    repaint();
}

juce::String SplitReadout::sideText (bool leftSide) const
{
    const auto& side = sideOf (leftSide);
    if (side.parameter == nullptr)
        return {};
    if (side.reading != nullptr)
        return side.reading (side.parameter->convertFrom0to1 (side.parameter->getValue()));
    return side.parameter->getCurrentValueAsText();
}

float SplitReadout::nameWidth() const
{
    return juce::GlyphArrangement::getStringWidth (readoutLabelFont(), name) + 4.0f;
}

juce::Rectangle<float> SplitReadout::chipBounds (bool leftSide) const
{
    if (sideOf (leftSide).parameter == nullptr)
        return {};
    const float centreX = static_cast<float> (getWidth()) / 2.0f;
    const float half = nameWidth() / 2.0f + chipGap;
    const float x = leftSide ? centreX - half - chipWidth : centreX + half;
    return { x, 0.0f, chipWidth, chipHeight };
}

void SplitReadout::paint (juce::Graphics& g)
{
    paintKnobName (g, { name, isEnabled() }, getLocalBounds());
    g.setFont (font (staple::tokens::size::fs1, Weight::medium));
    for (const bool leftSide : { true, false })
    {
        const auto chip = chipBounds (leftSide);
        if (chip.isEmpty())
            continue;
        g.setColour (tokens::colour::fill2);
        g.fillRoundedRectangle (chip, 3.0f);
        g.setColour (tokens::colour::text2);
        g.drawText (sideText (leftSide), chip, juce::Justification::centred, false);
    }
}

void SplitReadout::resized()
{
    if (field != nullptr)
        closeTypeInField (field);
}

bool SplitReadout::typeInto (bool leftSide, const juce::String& text)
{
    auto& side = sideOf (leftSide);
    if (side.parameter == nullptr || text.trim().isEmpty())
        return false;
    float normalised = 0.0f;
    if (side.parsing != nullptr)
    {
        const auto plain = side.parsing (text);
        if (! plain.has_value())
            return false;
        normalised = side.parameter->convertTo0to1 (static_cast<float> (*plain));
    }
    else
        normalised = side.parameter->getValueForText (text);
    side.attachment->setValueAsCompleteGesture (side.parameter->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, normalised)));
    return true;
}

void SplitReadout::openField (bool leftSide)
{
    const auto& side = sideOf (leftSide);
    juce::String plain = side.reading != nullptr ? sideText (leftSide) : side.parameter->getCurrentValueAsText();
    field = makeTypeInField (
        side.parameter->getName (64), plain,
        [this, leftSide] {
            const auto text = closeTypeInField (field);
            typeInto (leftSide, text);
        },
        [this] { closeTypeInField (field); });
    addAndMakeVisible (*field);
    field->setBounds (chipBounds (leftSide).expanded (4.0f, 1.0f).toNearestInt());
    focusTypeInField (*field);
}

void SplitReadout::mouseDoubleClick (const juce::MouseEvent& e)
{
    for (const bool leftSide : { true, false })
        if (chipBounds (leftSide).contains (e.position))
        {
            openField (leftSide);
            return;
        }
}

} // namespace staple
