#include "QualityPopover.h"
#include "FooterReadout.h"
#include "ValueText.h"
#include "staple/controls/ParseValue.h"
#include "plugkit/TwoStageLimiter.h"
#include "plugkit/ui/staple/Fonts.h"

#include "plugkit/ui/EditHistory.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Tokens.h"

#include <algorithm>
#include <array>
#include <vector>

namespace plugkit::ui
{

namespace
{
// Dither's codes: Off, then each depth with each Noise Shaping. Codes 1 and 2 are the widest texts, "16 bit (Strong)"
// and "24 bit (Strong)", as plugkit's ChoiceChip sizes its box by the texts of the parameter's own choices (Dither's
// three: codes 0 to 2).
enum class DitherDepth { off, bits16, bits24 };
enum class NoiseShaping { flat, light, strong };
struct DitherChoice
{
    DitherDepth depth;
    NoiseShaping shaping;
};
constexpr std::array<DitherChoice, 7> ditherChoices { { { DitherDepth::off, NoiseShaping::light },
                                                        { DitherDepth::bits16, NoiseShaping::strong },
                                                        { DitherDepth::bits24, NoiseShaping::strong },
                                                        { DitherDepth::bits16, NoiseShaping::flat },
                                                        { DitherDepth::bits16, NoiseShaping::light },
                                                        { DitherDepth::bits24, NoiseShaping::flat },
                                                        { DitherDepth::bits24, NoiseShaping::light } } };
// The menu's order: Off, 16 bit Flat, Light, Strong, then 24 bit the same.
constexpr std::array<int, 7> ditherMenuOrder { 0, 3, 4, 1, 5, 6, 2 };

const DitherChoice& ditherChoiceOf (int code) { return ditherChoices[static_cast<size_t> (std::clamp (code, 0, 6))]; }

float normalisedChoice (juce::RangedAudioParameter& parameter, int choice) { return parameter.convertTo0to1 (static_cast<float> (choice)); }

staple::ChoiceChip::Config ditherChip (QualityPopover::Parameters p, EditHistory& history)
{
    staple::ChoiceChip::Config config;
    config.offered = [] { return std::vector<int> (ditherMenuOrder.begin(), ditherMenuOrder.end()); };
    config.shown = [p] {
        return QualityPopover::ditherCode (staple::choiceOf (p.depth), staple::choiceOf (p.shaping));
    };
    config.text = config.item = [] (int code) { return QualityPopover::ditherText (code); };
    config.choose = [p, &history] (int code) {
        if (code < 0 || code >= static_cast<int> (ditherChoices.size()))
            return;
        const auto& choice = ditherChoiceOf (code);
        auto& depth = p.depth;
        auto& shaping = p.shaping;
        // Off keeps the Noise Shaping it had, for the next time Dither goes on.
        std::vector<plugkit::ui::NewValue> values { { &depth, normalisedChoice (depth, static_cast<int> (choice.depth)) } };
        if (choice.depth != DitherDepth::off)
            values.push_back ({ &shaping, normalisedChoice (shaping, static_cast<int> (choice.shaping)) });
        history.setAsOneEdit (values);
    };
    // A step would write two parameters a step at a time; the menu picks.
    config.steps = false;
    return config;
}
} // namespace

int QualityPopover::ditherCode (int depthIndex, int shapingIndex)
{
    const auto depth = static_cast<DitherDepth> (depthIndex);
    const auto shaping = static_cast<NoiseShaping> (shapingIndex);
    if (depth == DitherDepth::off)
        return 0;
    for (size_t code = 1; code < ditherChoices.size(); ++code)
        if (ditherChoices[code].depth == depth && ditherChoices[code].shaping == shaping)
            return static_cast<int> (code);
    return 0;
}

juce::String QualityPopover::ditherText (int code)
{
    const auto& choice = ditherChoiceOf (code);
    if (choice.depth == DitherDepth::off)
        return "Off";
    const juce::String depth = choice.depth == DitherDepth::bits16 ? "16 bit" : "24 bit";
    const juce::String shaping = choice.shaping == NoiseShaping::flat ? "Flat" : choice.shaping == NoiseShaping::light ? "Light" : "Strong";
    return depth + " (" + shaping + ")";
}

QualityPopover::QualityPopover (Parameters p, EditHistory& history)
    : parameters (p), oversampling (p.oversampling, history, "Oversampling"),
      dither (p.depth, history, "Dither", ditherChip (p, history))
{
    setTitle ("Quality");
    trigger.setInlineLabel ("Quality");
    // Keep the compact summary and its accessible description current even while closed.
    for (auto* param : { &p.peak, &p.oversampling, &p.depth })
        readings.push_back (std::make_unique<juce::ParameterAttachment> (*param, [this] (float) { updateReadout(); }));
    updateReadout();
    for (auto* pill : { &truePeak, &dcFilter })
    {
        pill->setClickingTogglesState (true);
        pill->setTitle (pill->getName());
    }
    staple::setHelp (truePeak, "Catch peaks between samples. Check the resulting latency below.", "True Peak");
    staple::setHelp (oversampling, "Higher rates can reduce aliasing and use more CPU. Check the latency below.", "Oversampling");
    staple::setHelp (dither, "Adds quiet noise when you export to 16 or 24 bit, so fades stay smooth. Leave Off otherwise.", "Dither");
    staple::setHelp (dcFilter, "Removes any DC offset, which wastes headroom.", "DC Filter");
    truePeakAttachment = std::make_unique<juce::ButtonParameterAttachment> (p.peak, truePeak);
    dcFilterAttachment = std::make_unique<juce::ButtonParameterAttachment> (p.dc, dcFilter);
    int order = 0;
    for (juce::Component* c : std::initializer_list<juce::Component*> { &truePeak, &dcFilter, &oversampling, &dither })
    {
        addAndMakeVisible (*c);
        c->setExplicitFocusOrder (++order);
    }
    if (p.lookahead)
    {
        lookaheadAttachment = std::make_unique<juce::SliderParameterAttachment> (*p.lookahead, lookahead);
        lookahead.describe (*p.lookahead);
        lookahead.setArrowSteps (0.1, 0.01);
        lookahead.setEditableReadout (true);
        lookahead.textFromValueFunction = [] (double ms) { return valueText::time (ms, { .belowTenMs = 2 }); };
        staple::useUnitEntry (lookahead, "ms");
        staple::setHelp (lookahead, "Drag the track or click the value to enter 0–5 ms. Longer times add latency.", "Lookahead");
        addAndMakeVisible (lookahead);
        lookahead.setExplicitFocusOrder (++order);
    }
    oversampling.alignLabelsWith (dither);
    const int width = std::max ({ 210, truePeak.idealWidth() + rowGap + dcFilter.idealWidth(),
                                  oversampling.getIdealWidth(), dither.getIdealWidth() });
    const int rows = staple::PillButton::height + staple::tokens::footer::itemHeight * 2 + rowGap * 2
                   + (p.lookahead ? PopoverSlider::height + rowGap : 0)
                   + (p.lookahead && p.sampleRate ? latencyHeight + rowGap : 0);
    constexpr int edge = staple::tokens::popover::edge;
    setCardSize (width + 2 * (padding + edge), rows + 2 * (padding + edge));
    followProcessor();
}

QualityPopover::~QualityPopover() = default;

void QualityPopover::resized()
{
    constexpr int edge = staple::tokens::popover::edge;
    auto area = getCardBounds().reduced (edge + padding);
    auto toggles = area.removeFromTop (staple::PillButton::height);
    truePeak.setBounds (toggles.removeFromLeft ((toggles.getWidth() - rowGap) / 2));
    dcFilter.setBounds (toggles.withTrimmedLeft (rowGap));
    area.removeFromTop (rowGap);
    oversampling.setBounds (area.removeFromTop (staple::tokens::footer::itemHeight));
    area.removeFromTop (rowGap);
    dither.setBounds (area.removeFromTop (staple::tokens::footer::itemHeight));
    if (parameters.lookahead)
        lookahead.setBounds (area.withTrimmedTop (rowGap).removeFromTop (PopoverSlider::height));
}

void QualityPopover::followProcessor()
{
    if (! parameters.lookahead || ! parameters.sampleRate) return;
    const auto rate = parameters.sampleRate();
    juce::String next;
    if (rate > 0)
    {
        const auto& p = parameters;
        const auto ahead = p.lookahead->convertFrom0to1 (p.lookahead->getValue());
        const int samples = plugkit::dynamics::TwoStageLimiter::latencySamples (
            rate, static_cast<plugkit::Oversampling> (staple::choiceOf (p.oversampling)), ahead, p.peak.getValue() >= 0.5f);
        next = juce::String (1000.0 * samples / rate, samples == 0 ? 0 : 2) + " ms  (" + juce::String (samples)
             + (samples == 1 ? " sample)" : " samples)");
    }
    if (latency == next) return;
    latency = next;
    setDescription (latency.isEmpty() ? juce::String() : "Latency " + latency);
    repaint();
}

void QualityPopover::paint (juce::Graphics& g)
{
    FooterPopoverFrame::paint (g);
    if (latency.isEmpty()) return;
    auto row = getCardBounds().reduced (padding + staple::tokens::popover::edge).removeFromBottom (latencyHeight);
    g.setFont (staple::font (staple::tokens::size::fs3));
    g.setColour (staple::tokens::colour::text2);
    g.drawText ("Latency", row.removeFromLeft (55), juce::Justification::centredLeft);
    g.setColour (staple::tokens::colour::text1);
    g.drawText (latency, row, juce::Justification::centredRight);
}

juce::String QualityPopover::summary() const { return qualityText (parameters); }

void QualityPopover::updateReadout()
{
    const auto text = summary();
    if (text == trigger.getButtonText()) return;

    const auto oversamplingText = staple::choiceOf (parameters.oversampling) == 0
                                    ? juce::String ("off") : parameters.oversampling.getCurrentValueAsText().replace ("x", " times");
    const auto ditherText = staple::choiceOf (parameters.depth) == 0 ? juce::String ("off") : parameters.depth.getCurrentValueAsText();
    trigger.setDescription (juce::String (parameters.peak.getValue() >= 0.5f ? "True Peak on" : "True Peak off")
                            + ", oversampling " + oversamplingText + ", dither " + ditherText);
    trigger.setButtonText (text);
}

juce::String qualityText (const QualityPopover::Parameters& p)
{
    juce::StringArray parts;
    parts.add (p.peak.getValue() >= 0.5f ? "TP" : "Sample Peak");
    parts.add (staple::choiceOf (p.oversampling) == 0 ? "No OS" : p.oversampling.getCurrentValueAsText().replace ("x", juce::String::charToString (0xd7)));
    if (staple::choiceOf (p.depth) != 0)
        parts.add (p.depth.getCurrentValueAsText());
    return parts.joinIntoString (juce::String::fromUTF8 (" \xc2\xb7 "));
}

} // namespace plugkit::ui
