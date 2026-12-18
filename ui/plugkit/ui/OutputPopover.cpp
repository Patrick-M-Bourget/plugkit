// New in plugkit, lifted from eq1's plugin/OutputPopover.cpp (eq1 at 9f171ae): its OutputPopover, PanModeChip and
// outputPanText, attached by parameter ID, with the Output Meter toggle optional; listed in eq1#231. Its optional
// pieces (OutputExtras: Ceiling with its ring, Dry and Wet, the Limiter's switch) are new in plugkit, lifted from
// comp1's Output section (plugin/Sections.cpp, comp1 at 07cc5d7).

#include "OutputPopover.h"
#include "OutputReadout.h"
#include "staple/LookAndFeel.h"
#include "staple/Help.h"

#include "staple/Fonts.h"
#include "staple/Light.h"
#include "staple/Painting.h"
#include "staple/Tokens.h"
#include "staple/controls/LabelledKnob.h"
#include "staple/controls/ParseValue.h"
#include "staple/controls/TextChip.h"
#include "ValueText.h"

#include <cmath>
#include <utility>
#include <vector>

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

constexpr int edge = staple::tokens::popover::edge;
// The paddings are inside the card's edge; the readout row is the prototype's 13.5 px, rounded up.
constexpr int cardWidth = 176, paddingTop = 14, paddingSide = 12, paddingBottom = 10, gap = 12;
constexpr int knobDiameter = 64, toggleHeight = 30, toggleGap = 4;
constexpr int chipHeight = 20, chipPadding = 6;
constexpr int cardHeight = edge + paddingTop + knobDiameter + gap + PopoverSlider::height + gap + 1 + gap + toggleHeight + paddingBottom + edge;
// With a Ceiling or an Input the card is wider, a knob column more for each, for the knobs side by side and Pan Mode's
// chip, and the knobs are named under them.
constexpr int cardWidthWithCeiling = 232, extraKnobWidth = cardWidthWithCeiling - cardWidth;
// With a ring on a knob beside another, the columns a little wider again, so the rings keep clear of each other.
constexpr int ringedKnobWidth = extraKnobWidth + 16;
constexpr int nameGap = staple::LabelledKnob::gap, nameHeight = staple::LabelledKnob::labelHeight;
// Dry and Wet's gap between them.
constexpr int levelGap = 8;
// With Output Pan's ring, how far the ring reaches past the knob's face, kept clear above and below it.
constexpr int ringReach = static_cast<int> (staple::ParameterRing::offset + staple::ParameterRing::lane / 2.0f);

// The parameter with this id, which the layout must have (addOutputParameters).
juce::RangedAudioParameter& parameterOf (juce::AudioProcessorValueTreeState& state, const juce::String& id)
{
    auto* parameter = state.getParameter (id);
    jassert (parameter != nullptr); // the Output section's parameters are in the layout (addOutputParameters)
    return *parameter;
}
} // namespace

juce::String outputPanText (double pan, bool midSide)
{
    const int percent = juce::roundToInt (pan);
    if (percent == 0)
        return "Centre";
    return juce::String (std::abs (percent)) + (percent < 0 ? (midSide ? " M" : " L") : (midSide ? " S" : " R"));
}

namespace
{
// Host gain parsers may treat malformed text as zero. Keep a typo or a
// frequency suffix from changing level when editing the Output panel.
std::optional<double> parseGain (const juce::String& text, bool silent, const juce::String& unit = {})
{
    auto t = text.trim().toLowerCase().replaceCharacter (juce::juce_wchar (0x2212), '-');
    // A ceiling may include its reference in the readout, e.g. dBFS in comp1.
    if (unit.startsWithIgnoreCase ("db") && t.endsWithIgnoreCase (unit))
        t = t.dropLastCharacters (unit.length()).trimEnd();
    else if (t.endsWith ("db"))
        t = t.dropLastCharacters (2).trimEnd();
    if (silent && (t == "-inf" || t == juce::String::fromUTF8 ("-∞")))
        return outputGainSilentDb;
    if (! t.containsOnly ("0123456789.,+-"))
        return std::nullopt;
    const auto value = staple::parseValue (t);
    if (! value || ! std::isfinite (*value)) return std::nullopt;
    return value;
}

// Accept the exact readout, a signed percentage, or a centre command.
// Never turn an unrecognised direction into a positive pan or a reset.
std::optional<double> parsePan (const juce::String& text, bool midSide)
{
    auto t = text.trim().toLowerCase();
    if (t == "centre" || t == "center" || t == "c")
        return 0.0;
    const bool negative = t.endsWithChar (midSide ? 'm' : 'l');
    const bool positive = t.endsWithChar (midSide ? 's' : 'r');
    if (negative || positive)
        t = t.dropLastCharacters (1).trimEnd();
    if (t.endsWithChar ('%'))
        t = t.dropLastCharacters (1).trimEnd();
    if (! t.replaceCharacter (juce::juce_wchar (0x2212), '-').containsOnly ("0123456789.,+-"))
        return std::nullopt;
    const auto amount = staple::parseValue (t);
    if (! amount || ! std::isfinite (*amount) || ((negative || positive) && *amount < 0))
        return std::nullopt;
    return negative ? -*amount : *amount;
}

void configurePanRing (staple::ParameterRing& ring, const staple::Knob& gain, std::function<bool()> midSide)
{
    ring.setStyle (staple::ParameterRing::Style::hairline);
    ring.setColour (gain.getArcColour());
    ring.setArrowSteps (5.0, 1.0);
    ring.spokenValue = [midSide] (double pan) { return outputPanText (pan, midSide()); };
    ring.textFromValueFunction = ring.spokenValue;
    ring.typedValueHint = [midSide] { return midSide() ? "Use M or S" : "Use L or R"; };
    ring.parseTypedValue = [midSide] (const juce::String& text) { return parsePan (text, midSide()); };
}
} // namespace

// Pan Mode's chip: "L/R" or "M/S"; a click switches.
class OutputPopover::PanModeChip final : public staple::TextChip
{
public:
    PanModeChip() : staple::TextChip ("Pan Mode", Look::filled, size::fs1, staple::Weight::semiBold)
    {
        setClickingTogglesState (true);
        setTitle ("Pan Mode");
        setTextIsValue (true);
        buttonStateChanged();
    }

    void buttonStateChanged() override
    {
        const bool midSide = getToggleState();
        setButtonText (midSide ? "M/S" : "L/R");
        setTooltip (midSide ? "Pan Mode M/S: Output Pan balances Mid against Side. Click for L/R"
                            : "Pan Mode L/R: Output Pan balances Left against Right. Click for M/S");
    }

    int idealWidth() const { return staple::textWidth (textFont(), "M/S") + 2 * chipPadding; }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const float alpha = staple::enabledAlpha (*this);
        g.setColour (staple::lit (colour::fill1, highlighted, down).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), size::r1);
        g.setFont (textFont());
        const auto ink = getToggleState() ? staple::LookAndFeel::accent (*this, colour::curveMain)
                                          : (highlighted || down ? colour::text1 : colour::text2);
        g.setColour (ink.withMultipliedAlpha (alpha));
        g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);
    }
};

OutputPopover::OutputPopover (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& state, Options o)
    : processor (p), options (std::move (o)), outputGain (static_cast<float> (knobDiameter), "Output Gain"), panMode (std::make_unique<PanModeChip>()),
      phaseInvert ("Phase Invert", staple::Icon::phaseInvert), autoGain ("Auto Gain", std::nullopt, "A")
{
    const auto& ids = options.ids;
    outputGain.setLook (staple::Knob::Look::refined);
    outputGain.setNumericFace ([] (double db) { return outputReadoutText (db, outputGainSilentDb); });
    outputGain.setArcColour (colour::curveMain);
    outputGain.setBipolar (true);
    outputGain.setArrowSteps (1.0, 0.1);
    outputGainAttachment = std::make_unique<SliderAttachment> (state, ids.outputGain, outputGain);
    outputGain.describe (parameterOf (state, ids.outputGain));
    outputGain.typedValueHint = [] { return "Enter dB"; };
    outputGain.parseTypedValue = [this] (const juce::String& text) {
        return parseGain (text, outputGain.getMinimum() <= outputGainSilentDb);
    };
    if (options.panRing)
    {
        // Output Pan around Output Gain, from 12 o'clock either way, read as the slider's readout reads it.
        panRing = std::make_unique<staple::ParameterRing> (outputGain, parameterOf (state, ids.outputPan), staple::ParameterRing::Fill::fromCentre);
        configurePanRing (*panRing, outputGain, [this] { return panMode->getToggleState(); });
    }
    else
    {
        // Whole percent, 5 a key (1 with Shift), double-click to centre; its ends and its readout beneath it.
        outputPan.setArrowSteps (5.0, 1.0);
        outputPan.setDoubleClickReturnValue (true, 0.0);
        outputPan.setDragStep (1.0);
        outputPan.setTooltip ("Output Pan: drag; double-click to centre");
        outputPan.readout = [this] (double pan) -> PopoverSlider::Readout {
            const bool midSide = panMode->getToggleState();
            return { midSide ? "Mid" : "L", outputPanText (pan, midSide), midSide ? "Side" : "R" };
        };
        outputPanAttachment = std::make_unique<SliderAttachment> (state, ids.outputPan, outputPan);
        outputPan.describe (parameterOf (state, ids.outputPan));
    }
    panModeAttachment = std::make_unique<ButtonAttachment> (state, ids.panMode, *panMode);
    phaseInvertAttachment = std::make_unique<ButtonAttachment> (state, ids.phaseInvert, phaseInvert);
    if (ids.hasAutoGain())
        autoGainAttachment = std::make_unique<ButtonAttachment> (state, ids.autoGain, autoGain);
    panMode->setTitle (parameterOf (state, ids.panMode).getName (100));
    phaseInvert.setTitle (parameterOf (state, ids.phaseInvert).getName (100));
    if (ids.hasAutoGain())
        autoGain.setTitle (parameterOf (state, ids.autoGain).getName (100));

    phaseInvert.setTooltip ("Phase Invert");
    autoGain.setTooltip (options.autoGainTooltip);
    if (options.input.has())
    {
        // Input Gain, with Input Pan around it from 12 o'clock either way, read as Output Pan's slider reads L/R.
        auto& gain = parameterOf (state, options.input.gain);
        inputGain = std::make_unique<staple::Knob> (static_cast<float> (knobDiameter), "Input Gain");
        inputGain->setLook (staple::Knob::Look::refined);
        inputGain->setNumericFace ([] (double db) { return outputReadoutText (db); });
        inputGain->setArcColour (colour::curveMain);
        inputGain->setBipolar (true);
        inputGain->setArrowSteps (1.0, 0.1);
        inputGainAttachment = std::make_unique<SliderAttachment> (state, options.input.gain, *inputGain);
        inputGain->describe (gain);
        inputGain->typedValueHint = [] { return "Enter dB"; };
        inputGain->parseTypedValue = [] (const juce::String& text) { return parseGain (text, false); };
        inputGain->setTitle (gain.getName (100));
        inputGain->setTooltip (options.input.gainTooltip);
        inputPan = std::make_unique<staple::ParameterRing> (*inputGain, parameterOf (state, options.input.pan), staple::ParameterRing::Fill::fromCentre);
        configurePanRing (*inputPan, *inputGain, [] { return false; });
    }
    const auto& extras = options.extras;
    if (extras.hasCeiling())
    {
        ceiling = std::make_unique<staple::Knob> (static_cast<float> (knobDiameter), "Ceiling");
        ceiling->setLook (staple::Knob::Look::refined);
        ceiling->setDecibelFace();
        ceiling->setArcColour (colour::curveMain);
        ceilingAttachment = std::make_unique<SliderAttachment> (state, extras.ceiling, *ceiling);
        auto& parameter = parameterOf (state, extras.ceiling);
        ceiling->describe (parameter);
        ceiling->typedValueHint = [unit = parameter.getLabel()] { return "Enter " + (unit.isEmpty() ? juce::String ("dB") : unit); };
        ceiling->parseTypedValue = [unit = parameter.getLabel()] (const juce::String& text) { return parseGain (text, false, unit); };
        ceiling->setTitle (parameter.getName (100));
        // Made before the knob is put under the editor, as it joins the editor's tick with it.
        if (extras.limiterGainReduction != nullptr)
        {
            ring = std::make_unique<staple::LevelRing> (*ceiling, parameter, extras.limiterGainReduction, staple::LevelRing::Reading { true, colour::dynRange });
            ceiling->setRing (ring.get());
        }
    }
    if (extras.hasDryWet())
    {
        const auto level = [&state] (std::unique_ptr<PopoverSlider>& slider, std::unique_ptr<SliderAttachment>& attachment, const juce::String& id,
                                     const juce::String& tooltip) {
            auto& parameter = parameterOf (state, id);
            slider = std::make_unique<PopoverSlider> (PopoverSlider::Fill::fromLeft, parameter.getName (100));
            attachment = std::make_unique<SliderAttachment> (state, id, *slider);
            slider->describe (parameter);
            slider->readout = [title = slider->getTitle()] (double db) {
                return PopoverSlider::Readout { title, {}, std::isinf (db) ? juce::String ("Off") : valueText::signedDb (db) };
            };
            slider->setTooltip (tooltip);
        };
        level (dry, dryAttachment, extras.dry, extras.dryTooltip);
        level (wet, wetAttachment, extras.wet, extras.wetTooltip);
    }
    if (extras.hasLimiter())
    {
        limiter = std::make_unique<OutputToggle> ("Limiter", std::nullopt, "L");
        limiterAttachment = std::make_unique<ButtonAttachment> (state, extras.limiter, *limiter);
        limiter->setTitle (parameterOf (state, extras.limiter).getName (100));
        limiter->setTooltip (extras.limiterTooltip);
    }
    if (options.isMeterShown != nullptr && options.setMeterShown != nullptr)
    {
        showMeter = std::make_unique<OutputToggle> ("Output Meter", staple::Icon::meter);
        showMeter->setTooltip ("Show or hide the Output Meter");
        showMeter->onClick = [this] {
            options.setMeterShown (showMeter->getToggleState());
            if (onMeterToggled != nullptr)
                onMeterToggled();
        };
    }
    // What each says in the help strip: the plugin's tooltips where it gives them, without their leading name.
    staple::setHelp (outputGain, "Drag up for louder. Return to type. Arrows step 1 dB. Hold Shift with arrows or wheel for 0.1 dB. Double-click for 0 dB.", "Output Gain");
    if (panRing != nullptr)
        staple::setHelp (*panRing, "Drag to balance. Return to type. Double-click to centre. Arrows step 5%. Hold Shift with arrows or wheel for 1%.", "Output Pan");
    else
        staple::setHelp (outputPan, "Moves the output toward one side; double-click to centre", "Output Pan");
    staple::setHelp (*panMode, "Whether Output Pan balances Left against Right, or Mid against Side", "Pan Mode");
    staple::setHelp (phaseInvert, "Flips the output's polarity, to line it up with another track", "Phase Invert");
    if (ids.hasAutoGain())
        staple::setHelp (autoGain, staple::helpLineOf (options.autoGainTooltip), autoGain.getTitle());
    if (inputGain != nullptr)
    {
        staple::setHelp (*inputGain, staple::helpLineOf (options.input.gainTooltip), inputGain->getTitle());
        staple::setHelp (*inputPan, "Drag to balance. Return to type. Double-click to centre. Arrows step 5%. Hold Shift with arrows or wheel for 1%.", "Input Pan");
    }
    if (ceiling != nullptr)
        staple::setHelp (*ceiling, "The highest level the output may reach; drag down to leave more headroom", ceiling->getTitle());
    if (dry != nullptr)
        staple::setHelp (*dry, staple::helpLineOf (extras.dryTooltip), dry->getTitle());
    if (wet != nullptr)
        staple::setHelp (*wet, staple::helpLineOf (extras.wetTooltip), wet->getTitle());
    if (limiter != nullptr)
        staple::setHelp (*limiter, staple::helpLineOf (extras.limiterTooltip), limiter->getTitle());
    if (showMeter != nullptr)
        staple::setHelp (*showMeter, "Shows or hides the Output Meter", "Output Meter");

    // Output Pan's readout names Pan Mode's sides.
    panMode->onStateChange = [this] {
        outputPan.repaint();
        if (panRing != nullptr)
            outputGain.ringChanged();
    };

    int order = 0;
    juce::Component* pan = panRing != nullptr ? static_cast<juce::Component*> (panRing.get()) : &outputPan;
    // With the ring, Output Pan follows Output Gain, as a knob's ring follows its knob.
    for (juce::Component* control : std::initializer_list<juce::Component*> { inputGain.get(), inputPan.get(), &outputGain, panRing.get(),
                                                                                ceiling.get(), panMode.get(),
                                                                                panRing != nullptr ? nullptr : pan, dry.get(), wet.get(),
                                                                                &phaseInvert, hasAutoGainToggle() ? &autoGain : nullptr, limiter.get(),
                                                                                showMeter.get() })
    {
        if (control == nullptr)
            continue;
        control->setExplicitFocusOrder (++order);
        addAndMakeVisible (*control);
    }

    if (knobCount() > 1)
        for (auto* knob : { inputGain.get(), &outputGain, ceiling.get() })
            if (knob != nullptr)
                knob->onLitChange = [this, knob] { repaint (nameArea (*knob)); };

    // A ring on either knob makes the row the ring's height.
    const bool ringRow = panRing != nullptr || inputPan != nullptr;
    setCardSize (cardWidth + (knobCount() - 1) * (ringRow ? ringedKnobWidth : extraKnobWidth),
                 cardHeight + (knobCount() > 1 ? nameGap + nameHeight : 0) + (dry != nullptr ? 2 * (gap + PopoverSlider::height) - gap + levelGap : 0)
                     + (ringRow ? 2 * ringReach : 0) - (panRing != nullptr ? gap + PopoverSlider::height : 0));
    followProcessor();
}

OutputPopover::~OutputPopover()
{
    // Before the ring the knob draws goes.
    if (ceiling != nullptr)
        ceiling->setRing (nullptr);
    panRing.reset();
    inputPan.reset();
}

juce::String OutputPopover::panReadout() const
{
    return outputPanText (panRing != nullptr ? panRing->getValue() : outputPan.getValue(), panMode->getToggleState());
}

void OutputPopover::followProcessor()
{
    if (showMeter != nullptr)
        showMeter->setToggleState (options.isMeterShown(), juce::dontSendNotification);
    // The track can change between mono and stereo while the editor is open.
    const bool stereo = processor.getMainBusNumOutputChannels() > 1;
    juce::Component& pan = panRing != nullptr ? static_cast<juce::Component&> (*panRing) : outputPan;
    if (pan.isEnabled() != stereo || panMode->isEnabled() != stereo)
    {
        pan.setEnabled (stereo);
        panMode->setEnabled (stereo);
        repaint();
    }
}

void OutputPopover::paint (juce::Graphics& g)
{
    staple::Popover::paint (g);
    // The line between Output Pan (or, with its ring, the knobs) and the toggles.
    g.setColour (colour::line2);
    g.fillRect (divider);
    // With an Input or a Ceiling, the knobs named under them.
    if (knobCount() > 1)
        for (auto* knob : { inputGain.get(), static_cast<staple::Knob*> (&outputGain), ceiling.get() })
            if (knob != nullptr)
            {
                const auto label = knob == &outputGain ? "Output" : knob == inputGain.get() ? "Input" : "Ceiling";
                staple::paintKnobName (g, { label, true, staple::KnobName::Size::small, true, knob->isLit() }, nameArea (*knob));
            }
}

juce::Rectangle<int> OutputPopover::nameArea (const staple::Knob& knob) const
{
    const int faceBottom = knob.getY() + juce::roundToInt (knob.getFaceCentre().y) + knobDiameter / 2;
    return { knob.getBounds().getCentreX() - knobColumn / 2, faceBottom + nameGap, knobColumn, nameHeight };
}

void OutputPopover::resized()
{
    auto area = getCardBounds().reduced (edge).withTrimmedTop (paddingTop).withTrimmedBottom (paddingBottom).reduced (paddingSide, 0);
    // With Output Pan's ring, the row is the ring's height, the knob's face in its middle.
    auto knobRow = area.removeFromTop (knobDiameter + (panRing != nullptr || inputPan != nullptr ? 2 * ringReach : 0));

    // Pan Mode's chip at the row's bottom right.
    panMode->setBounds (knobRow.withTop (knobRow.getBottom() - chipHeight).withLeft (knobRow.getRight() - panMode->idealWidth()));
    // The face centred in the row, its shadow below; with a Ceiling, the two in columns left of Pan Mode's chip, their
    // names under them.
    const auto place = [] (staple::Knob& knob, juce::Point<int> centre) {
        const int knobSize = knob.getIdealSize();
        knob.setSize (knobSize, knobSize);
        knob.setTopLeftPosition (centre - knob.getFaceCentre().roundToInt());
    };
    if (knobCount() == 1)
        place (outputGain, knobRow.getCentre());
    else
    {
        // Input, Output Gain and Ceiling, those there are, in even columns.
        auto columns = knobRow.withTrimmedRight (panMode->getWidth());
        const int column = columns.getWidth() / knobCount();
        for (auto* knob : { inputGain.get(), static_cast<staple::Knob*> (&outputGain), ceiling.get() })
            if (knob != nullptr)
                place (*knob, columns.removeFromLeft (column).getCentre());
        area.removeFromTop (nameGap + nameHeight);
    }
    if (inputPan != nullptr)
        inputPan->setBounds (inputGain->getBounds());
    if (panRing != nullptr)
        panRing->setBounds (outputGain.getBounds());
    else
    {
        area.removeFromTop (gap);
        outputPan.setBounds (area.removeFromTop (PopoverSlider::height));
    }
    if (dry != nullptr)
    {
        area.removeFromTop (gap);
        dry->setBounds (area.removeFromTop (PopoverSlider::height));
        area.removeFromTop (levelGap);
        wet->setBounds (area.removeFromTop (PopoverSlider::height));
    }
    area.removeFromTop (gap);
    divider = area.removeFromTop (1);
    area.removeFromTop (gap);
    // The toggles share the row: three, as eq1's, two without the Output Meter's or Auto Gain, or Phase Invert alone.
    std::vector<juce::Component*> toggles { &phaseInvert };
    if (hasAutoGainToggle())
        toggles.push_back (&autoGain);
    if (limiter != nullptr)
        toggles.push_back (limiter.get());
    if (showMeter != nullptr)
        toggles.push_back (showMeter.get());
    auto row = area.removeFromTop (toggleHeight);
    const int count = static_cast<int> (toggles.size());
    const int toggleWidth = (row.getWidth() - (count - 1) * toggleGap) / count;
    for (auto* toggle : toggles)
    {
        toggle->setBounds (row.removeFromLeft (toggleWidth));
        row.removeFromLeft (toggleGap);
    }
}

} // namespace plugkit::ui
