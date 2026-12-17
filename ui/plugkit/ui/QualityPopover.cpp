#include "QualityPopover.h"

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
    : oversampling (p.oversampling, history, "Oversampling"),
      dither (p.depth, history, "Dither", ditherChip (p, history))
{
    setTitle ("Quality");
    for (auto* pill : { &truePeak, &dcFilter })
    {
        pill->setClickingTogglesState (true);
        pill->setTitle (pill->getName());
    }
    staple::setHelp (truePeak, "Also catches peaks between samples, which can clip after conversion; costs a little CPU.", "True Peak");
    staple::setHelp (oversampling, "Limits at a higher rate for cleaner peaks and less aliasing; higher costs more CPU.", "Oversampling");
    staple::setHelp (dither, "Adds quiet noise when you export to 16 or 24 bit, so fades stay smooth. Leave Off otherwise.", "Dither");
    staple::setHelp (dcFilter, "Removes any DC offset, which wastes headroom.", "DC Filter");
    truePeakAttachment = std::make_unique<juce::ButtonParameterAttachment> (p.peak, truePeak);
    dcFilterAttachment = std::make_unique<juce::ButtonParameterAttachment> (p.dc, dcFilter);
    int order = 0;
    for (juce::Component* c : std::initializer_list<juce::Component*> { &truePeak, &oversampling, &dither, &dcFilter })
    {
        addAndMakeVisible (*c);
        c->setExplicitFocusOrder (++order);
    }
    const int width = std::max ({ truePeak.idealWidth(), oversampling.getIdealWidth(), dither.getIdealWidth(), dcFilter.idealWidth() });
    const int rows = staple::PillButton::height * 2 + staple::tokens::footer::itemHeight * 2 + rowGap * 3;
    constexpr int edge = staple::tokens::popover::edge;
    setCardSize (width + 2 * (padding + edge), rows + 2 * (padding + edge));
    followProcessor();
}

QualityPopover::~QualityPopover() = default;

void QualityPopover::resized()
{
    constexpr int edge = staple::tokens::popover::edge;
    auto area = getCardBounds().reduced (edge + padding);
    const auto row = [&area] (juce::Component& c, int width, int height) {
        c.setBounds (area.removeFromTop (height).withWidth (std::min (area.getWidth(), width)));
        area.removeFromTop (rowGap);
    };
    row (truePeak, truePeak.idealWidth(), staple::PillButton::height);
    row (oversampling, oversampling.getIdealWidth(), staple::tokens::footer::itemHeight);
    row (dither, dither.getIdealWidth(), staple::tokens::footer::itemHeight);
    row (dcFilter, dcFilter.idealWidth(), staple::PillButton::height);
}

juce::String qualityText (QualityPopover::Parameters p)
{
    juce::StringArray parts;
    if (p.peak.getValue() >= 0.5f)
        parts.add ("TP");
    parts.add (p.oversampling.getCurrentValueAsText());
    if (staple::choiceOf (p.depth) != 0)
        parts.add (p.depth.getCurrentValueAsText());
    if (p.dc.getValue() >= 0.5f)
        parts.add ("DC");
    return parts.joinIntoString (juce::String::fromUTF8 (" \xc2\xb7 "));
}

} // namespace plugkit::ui
