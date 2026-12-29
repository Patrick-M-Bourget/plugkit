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
constexpr int knobDiameter = static_cast<int> (staple::tokens::knob::refined::small);
constexpr int knobPitch = knobDiameter + 32;
constexpr int toggleHeight = 30, toggleGap = 4;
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

void configureGain (staple::Knob& gain, juce::RangedAudioParameter& parameter)
{
    gain.setLook (staple::Knob::Look::refined);
    gain.setNumericFace ([] (double db) { return outputReadoutText (db, outputGainSilentDb); });
    gain.setArcColour (colour::curveMain);
    gain.setBipolar (true);
    gain.setArrowSteps (1.0, 0.1);
    gain.describe (parameter);
    gain.typedValueHint = [] { return "Enter dB"; };
    gain.parseTypedValue = [&gain] (const juce::String& text) { return parseGain (text, gain.getMinimum() <= outputGainSilentDb); };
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

// The face paints its own ring, so hiding the slider alone leaves a
// misleading arc. End the ring edit before detaching it from the face.
void showBalance (staple::Knob& face, staple::ParameterRing& ring, bool available)
{
    if (ring.isVisible() == available) return;
    ring.setEnabled (available);
    ring.setVisible (available);
    if (available)
        ring.setStyle (staple::ParameterRing::Style::hairline);
    else
        face.setRing (nullptr);
}
} // namespace

InputPopover::InputPopover (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& state)
    : FooterPopoverFrame (false), processor (p), gain (knobDiameter, "Input Gain"),
      pan (gain, parameterOf (state, "input_pan"), staple::ParameterRing::Fill::fromCentre),
      attachment (parameterOf (state, "input_gain"), gain)
{
    configureGain (gain, parameterOf (state, "input_gain"));
    configurePanRing (pan, gain, [] { return false; });
    staple::setHelp (gain, "Adjust the signal before processing. Return to type. Double-click for 0 dB.", "Input Gain");
    staple::setHelp (pan, "Balance left and right before processing. Double-click to centre.", "Input Pan");
    gain.setExplicitFocusOrder (1);
    pan.setExplicitFocusOrder (2);
    addAndMakeVisible (gain);
    addAndMakeVisible (pan);
    setCardSize (knobDiameter + 64, 2 * edge + paddingTop + knobDiameter + 2 * ringReach + nameGap + nameHeight + paddingBottom);
    followProcessor();
}

void InputPopover::followProcessor()
{
    // Reverb1 expands a mono source to stereo before applying input balance.
    showBalance (gain, pan, processor.getMainBusNumOutputChannels() > 1);
}

void InputPopover::resized()
{
    auto row = getCardBounds().reduced (edge).withTrimmedTop (paddingTop).withHeight (knobDiameter + 2 * ringReach);
    gain.setSize (gain.getIdealSize(), gain.getIdealSize());
    gain.setTopLeftPosition (row.getCentre() - gain.getFaceCentre().roundToInt());
    pan.setBounds (gain.getBounds());
}

void InputPopover::paint (juce::Graphics& g)
{
    staple::Popover::paint (g);
    const int y = gain.getY() + juce::roundToInt (gain.getFaceCentre().y) + knobDiameter / 2 + nameGap;
    staple::paintKnobName (g, { "Input", true, staple::KnobName::Size::small, true, gain.isLit() }, getCardBounds().withY (y).withHeight (nameHeight));
}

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
        surface.stateChanged();
        const bool midSide = getToggleState();
        setButtonText (midSide ? "M/S" : "L/R");
        setTooltip (midSide ? "Pan Mode M/S: Output Pan balances Mid against Side. Click for L/R"
                            : "Pan Mode L/R: Output Pan balances Left against Right. Click for M/S");
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        g.setFont (textFont());
        g.setColour (surface.paint (g, highlighted, down, true, getToggleState()));
        g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);
    }

private:
    staple::IconSurface surface { *this };
};

OutputPopover::OutputPopover (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& state, Options o)
    : processor (p), options (std::move (o)), outputGain (static_cast<float> (knobDiameter), "Output Gain"), panMode (std::make_unique<PanModeChip>()),
      phaseInvert ("Phase Invert", staple::Icon::phaseInvert), autoGain ("Auto Gain", std::nullopt, "A")
{
    const auto& ids = options.ids;
    outputGainAttachment = std::make_unique<SliderAttachment> (state, ids.outputGain, outputGain);
    configureGain (outputGain, parameterOf (state, ids.outputGain));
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
    if (auto* parameter = state.getParameter ("mix"))
    {
        mix = std::make_unique<staple::Knob> (knobDiameter, "Mix");
        mix->setLook (staple::Knob::Look::refined);
        mix->setArcColour (colour::curveMain);
        mix->setNumericFace ([] (double value) { return juce::String (juce::roundToInt (value)) + "%"; });
        mix->setArrowSteps (1.0, 0.1);
        mixAttachment = std::make_unique<SliderAttachment> (state, "mix", *mix);
        mix->describe (*parameter);
        staple::useUnitEntry (*mix, "%");
        mix->setHelpText ("Blend dry and wet. Press Return to type. Use 100% wet on an effects return. Double-click for the default blend.");
        staple::setHelp (*mix, mix->getHelpText(), "Mix");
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
    if (ceiling != nullptr)
        staple::setHelp (*ceiling, "The highest level the output may reach; drag down to leave more headroom", ceiling->getTitle());
    if (dry != nullptr)
        staple::setHelp (*dry, staple::helpLineOf (extras.dryTooltip), dry->getTitle());
    if (wet != nullptr)
        staple::setHelp (*wet, staple::helpLineOf (extras.wetTooltip), wet->getTitle());
    if (limiter != nullptr)
        staple::setHelp (*limiter, staple::helpLineOf (extras.limiterTooltip), limiter->getTitle());
    // Output Pan's readout names Pan Mode's sides.
    panMode->onStateChange = [this] {
        outputPan.repaint();
        if (panRing != nullptr)
            outputGain.ringChanged();
    };

    int order = 0;
    juce::Component* pan = panRing != nullptr ? static_cast<juce::Component*> (panRing.get()) : &outputPan;
    // With the ring, Output Pan follows Output Gain, as a knob's ring follows its knob.
    for (juce::Component* control : std::initializer_list<juce::Component*> { &outputGain, panRing.get(), mix.get(),
                                                                                ceiling.get(), panMode.get(),
                                                                                panRing != nullptr ? nullptr : pan, dry.get(), wet.get(),
                                                                                &phaseInvert, hasAutoGainToggle() ? &autoGain : nullptr, limiter.get() })
    {
        if (control == nullptr)
            continue;
        control->setExplicitFocusOrder (++order);
        addAndMakeVisible (*control);
    }

    for (auto* knob : { &outputGain, mix.get(), ceiling.get() })
        if (knob != nullptr)
            knob->onLitChange = [this, knob] { repaint (nameArea (*knob)); };
    followProcessor();
    sizeForControls();
}

void OutputPopover::setMonitorToggle (OutputToggle& button)
{
    jassert (! hasAutoGainToggle());
    if (hasAutoGainToggle()) return;
    if (monitor) removeChildComponent (monitor.getComponent());
    monitor = &button;
    button.setExplicitFocusOrder (phaseInvert.getExplicitFocusOrder() + 1);
    addAndMakeVisible (button);
    resized();
}

void OutputPopover::sizeForControls()
{
    const int width = knobCount() == 1 ? cardWidth : 2 * (edge + paddingSide) + knobCount() * knobPitch;
    const int height = 2 * edge + paddingTop + paddingBottom + knobDiameter + (panRing ? 2 * ringReach : outputPan.isVisible() ? gap + PopoverSlider::height : 0)
                       + (knobCount() > 1 ? nameGap + nameHeight : 0)
                       + (showLevels ? gap + 2 * PopoverSlider::height + levelGap : 0) + 2 * gap + 1 + toggleHeight;
    setCardSize (width, height);
    resized();
}

OutputPopover::~OutputPopover()
{
    // Before the ring the knob draws goes.
    if (ceiling != nullptr)
        ceiling->setRing (nullptr);
    panRing.reset();
}

juce::String OutputPopover::panReadout() const
{
    return outputPanText (panRing != nullptr ? panRing->getValue() : outputPan.getValue(), panMode->getToggleState());
}

void OutputPopover::followProcessor()
{
    // Hold legacy controls in place during edits. Re-evaluate their need on the next open.
    const bool legacy = options.legacyExtras;
    const bool useLimiter = limiter && (! legacy || limiter->getToggleState() || (isOpen() && showLimiter));
    const bool useCeiling = ceiling && (! legacy || useLimiter);
    const bool useLevels = dry && (! legacy || dry->getValue() > dry->getMinimum()
                                   || std::abs (wet->getValue()) > 0.0001 || (isOpen() && showLevels));
    if (useLimiter != showLimiter || useCeiling != showCeiling || useLevels != showLevels)
    {
        showLimiter = useLimiter;
        showCeiling = useCeiling;
        showLevels = useLevels;
        sizeForControls();
    }
    if (limiter) limiter->setVisible (showLimiter);
    if (ceiling) ceiling->setVisible (showCeiling);
    if (dry) dry->setVisible (showLevels);
    if (wet) wet->setVisible (showLevels);
    // The track can change between mono and stereo while the editor is open.
    const bool stereo = processor.getMainBusNumOutputChannels() > 1;
    if (panRing)
        showBalance (outputGain, *panRing, stereo);
    else
    {
        outputPan.setEnabled (stereo);
        outputPan.setVisible (stereo);
    }
    if (panMode->isVisible() != stereo)
    {
        panMode->setEnabled (stereo);
        panMode->setVisible (stereo);
        sizeForControls();
    }
}

void OutputPopover::paint (juce::Graphics& g)
{
    staple::Popover::paint (g);
    // The line between Output Pan (or, with its ring, the knobs) and the toggles.
    g.setColour (colour::line2);
    g.fillRect (divider);
    // Captions share a baseline.
    if (knobCount() > 1)
        for (auto* knob : { &outputGain, mix.get(), showCeiling ? ceiling.get() : nullptr })
            if (knob != nullptr)
            {
                const auto label = knob == &outputGain ? "Output" : knob == mix.get() ? "Mix" : "Ceiling";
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
    auto knobRow = area.removeFromTop (knobDiameter + (panRing != nullptr ? 2 * ringReach : 0));

    const auto place = [] (staple::Knob& knob, juce::Point<int> centre) {
        const int knobSize = knob.getIdealSize();
        knob.setSize (knobSize, knobSize);
        knob.setTopLeftPosition (centre - knob.getFaceCentre().roundToInt());
    };
    if (knobCount() == 1)
        place (outputGain, knobRow.getCentre());
    else
    {
        // Output Gain, Mix and Ceiling, those there are, in even columns.
        auto columns = knobRow;
        const int column = columns.getWidth() / knobCount();
        for (auto* knob : { &outputGain, mix.get(), showCeiling ? ceiling.get() : nullptr })
            if (knob != nullptr)
                place (*knob, columns.removeFromLeft (column).getCentre());
        area.removeFromTop (nameGap + nameHeight);
    }
    if (panRing != nullptr)
        panRing->setBounds (outputGain.getBounds());
    else if (outputPan.isVisible())
    {
        area.removeFromTop (gap);
        outputPan.setBounds (area.removeFromTop (PopoverSlider::height));
    }
    if (showLevels)
    {
        area.removeFromTop (gap);
        dry->setBounds (area.removeFromTop (PopoverSlider::height));
        area.removeFromTop (levelGap);
        wet->setBounds (area.removeFromTop (PopoverSlider::height));
    }
    area.removeFromTop (gap);
    divider = area.removeFromTop (1);
    area.removeFromTop (gap);
    std::vector<juce::Component*> toggles;
    if (panMode->isVisible()) toggles.push_back (panMode.get());
    toggles.push_back (&phaseInvert);
    if (hasAutoGainToggle())
        toggles.push_back (&autoGain);
    else if (monitor)
        toggles.push_back (monitor.getComponent());
    if (showLimiter)
        toggles.push_back (limiter.get());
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
