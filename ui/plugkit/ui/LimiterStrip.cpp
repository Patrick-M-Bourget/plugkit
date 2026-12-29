#include "plugkit/ui/staple/controls/ParseValue.h"
#include "LimiterStrip.h"
#include "staple/LookAndFeel.h"

#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Tokens.h"

#include <algorithm>

namespace plugkit::ui
{
namespace refined = staple::tokens::knob::refined;
using staple::LabelledKnob;

namespace
{
constexpr auto linkHelp = "Link fast peaks between channels. Use the ring to link the slower recovery.";
constexpr auto releaseLinkHelp = "Link the slow gain reduction between channels. At 100% both sides recover together.";
constexpr auto monoLinkHelp = "Link needs two channels. Switch to stereo to adjust the saved link settings.";

constexpr float ringDiameter = 76.0f;
juce::String timeText (double ms) { return valueText::time (ms); }
juce::String clipText (double db)
{
    return db <= 0.0 ? juce::String() : valueText::signedDb (db, { .plus = false });
}

} // namespace

juce::String LimiterStrip::gainText (double db) { return valueText::signedDb (db); }

LimiterStrip::LimiterStrip (Parameters p, juce::Slider& ceiling)
    : params (p),
      gainWheel (params.gain, "Gain", refined::wheelCompact, [] (double db) { return gainText (db); },
                 "Raise Gain to drive the limiter. Alt/Option-drag moves Ceiling the opposite way. Check Ceiling afterwards."),
      transientLink (p.transientLink, "Link", ringDiameter, valueText::percent, linkHelp),
      attack (p.attack, "Attack", refined::medium, timeText, "How quickly the slower limiting stage takes over."),
      release (p.release, "Release", refined::medium, timeText),
      inflate (p.inflateEffect, "Inflate", ringDiameter, valueText::percent, "Add fullness. Use the ring to choose which levels to emphasise."),
      releaseLinkOnRing (transientLink.knob(), p.releaseLink),
      curveOnRing (inflate.knob(), p.inflateCurve, staple::ParameterRing::Fill::fromCentre),
      autoReleaseAttachment (p.autoRelease, autoRelease),
      linkedDrag (gainWheel.knob(), ceiling, p.ceiling, 1.0)
{
    setName ("LimiterStrip");
    addAndMakeVisible (ground);
    gainWheel.setLook (staple::Knob::Look::refined, staple::Icon::clip);
    gainWheel.setSatellite (params.clip, "Clip", clipText, "Clip peaks before limiting. Turn down to zero to switch clipping off.");
    addAndMakeVisible (gainWheel);
    staple::useUnitEntry (gainWheel.knob(), "dB");
    gainWheel.satellite()->parseTypedValue = [] (const juce::String& text) -> std::optional<double> {
        if (text.trim().equalsIgnoreCase ("off")) return 0.0;
        return staple::parseValue (text, "dB");
    };

    transientLink.setLook (staple::Knob::Look::refined, staple::Icon::transients);
    inflate.setLook (staple::Knob::Look::refined, staple::Icon::inflate);
    for (auto* amount : { &transientLink, &inflate })
    {
        staple::useUnitEntry (amount->knob(), "%");
        addAndMakeVisible (*amount);
    }
    staple::useUnitEntry (curveOnRing, {});
    for (auto* ring : { &releaseLinkOnRing, &curveOnRing })
    {
        ring->setStyle (staple::ParameterRing::Style::hairline);
        addAndMakeVisible (*ring);
    }
    staple::setHelp (releaseLinkOnRing, releaseLinkHelp, "Release Link");
    staple::setHelp (curveOnRing, "Choose whether Inflate adds fullness to quieter or louder sounds.", "Inflate Curve");

    for (auto* dial : { &attack, &release })
    {
        dial->setLook (staple::Knob::Look::refined);
        dial->knob().setNumericFace (timeText);
        staple::useUnitEntry (dial->knob(), "ms");
        addAndMakeVisible (*dial);
    }
    autoRelease.setClickingTogglesState (true);
    autoRelease.setIconSize (13.0f);
    autoRelease.setLitColour (staple::tokens::colour::curveMain);
    autoRelease.onStateChange = [this] { updateReleaseHelp(); };
    addAndMakeVisible (autoRelease);
    updateReleaseHelp();

    inflate.knob().addListener (this);
    int order = 0;
    for (auto* control : tabOrder())
    {
        control->setExplicitFocusOrder (++order);
        // JUCE orders sibling containers first, then visits their children.
        auto* owner = control->getParentComponent();
        if (owner != this && owner->getExplicitFocusOrder() == 0)
            owner->setExplicitFocusOrder (order);
    }
}

LimiterStrip::~LimiterStrip()
{
    autoRelease.onStateChange = nullptr;
    inflate.knob().removeListener (this);
}

void LimiterStrip::updateReleaseHelp()
{
    const bool automatic = autoRelease.getToggleState();
    // Auto Release scales the chosen base time. The Release knob stays editable.
    release.setHint (automatic ? "Set the base time. Auto Release takes longer to recover after sustained limiting."
                              : "Set how quickly the limiter recovers after a peak.");
    staple::setHelp (autoRelease, automatic ? "On. Switch off to use the fixed Release time."
                                            : "Off. Switch on to lengthen Release after sustained limiting.", "Auto Release");
}

LabelledKnob* LimiterStrip::knob (const juce::String& parameterId)
{
    if (parameterId == params.transientLink.paramID) return &transientLink;
    if (parameterId == params.attack.paramID) return &attack;
    if (parameterId == params.release.paramID) return &release;
    if (parameterId == params.inflateEffect.paramID) return &inflate;
    return nullptr;
}

std::vector<juce::Component*> LimiterStrip::tabOrder()
{
    if (compact) return { &gainWheel.knob(), gainWheel.satellite() };
    return { &transientLink.knob(), &releaseLinkOnRing, &attack.knob(), &gainWheel.knob(), gainWheel.satellite(),
             &release.knob(), &autoRelease, &inflate.knob(), &curveOnRing };
}

void LimiterStrip::setMono (bool singleChannel)
{
    if (mono == singleChannel) return;
    mono = singleChannel;
    const bool moveFocus = mono && (transientLink.hasKeyboardFocus (true) || releaseLinkOnRing.hasKeyboardFocus (true));
    // Neither Link stage has a second channel to follow. Keep both stored values
    // and their space in the row so changing the host layout never moves Gain.
    transientLink.setEnabled (! mono);
    releaseLinkOnRing.setEnabled (! mono);
    transientLink.setHint (mono ? monoLinkHelp : linkHelp);
    staple::setHelp (releaseLinkOnRing, mono ? monoLinkHelp : releaseLinkHelp, "Release Link");
    if (moveFocus && isShowing()) gainWheel.knob().grabKeyboardFocus();
}

void LimiterStrip::setCompact (bool enabled)
{
    if (compact == enabled) return;
    const bool moveFocus = enabled && hasKeyboardFocus (true) && ! gainWheel.hasKeyboardFocus (true);
    compact = enabled;
    for (auto* control : std::initializer_list<juce::Component*> {
             &ground, &transientLink, &attack, &release, &autoRelease, &inflate, &releaseLinkOnRing, &curveOnRing })
        control->setVisible (! compact);
    if (moveFocus && isShowing()) gainWheel.knob().grabKeyboardFocus();
    resized();
    updateInflateStatus();
    repaint();
}

int LimiterStrip::idealHeight() const { return 232; }

void LimiterStrip::lookAndFeelChanged()
{
    autoRelease.setLitColour (staple::LookAndFeel::accent (*this, staple::tokens::colour::curveMain));
}

void LimiterStrip::updateInflateStatus()
{
    // Inflate can still affect the sound while its control is hidden.
    juce::String next;
    if (compact && inflate.knob().getValue() > 0.0)
        next = "Inflate " + valueText::percent (inflate.knob().getValue());
    if (activeProcessing == next) return;
    activeProcessing = next;
    setDescription (next);
    repaint();
}

void LimiterStrip::paint (juce::Graphics& g)
{
    if (! compact || activeProcessing.isEmpty()) return;
    g.setFont (staple::readoutLabelFont());
    g.setColour (staple::tokens::colour::text3);
    g.drawText (activeProcessing, 0, gainWheel.getBottom() + 10, getWidth(), 18, juce::Justification::centred, false);
}

void LimiterStrip::resized()
{
    if (compact)
    {
        gainWheel.setBounds (getLocalBounds().withSizeKeepingCentre (gainWheel.idealWidth(), gainWheel.idealHeight()));
        return;
    }
    const int centre = getWidth() / 2;
    ground.setBounds (getLocalBounds());
    ground.setBulge (static_cast<float> (centre), refined::wheelCompact);
    const int nameTop = getHeight() - bottomPad - LabelledKnob::labelHeight;
    gainWheel.setBounds (centre - gainWheel.idealWidth() / 2, nameTop - gainWheel.labelTop(),
                         gainWheel.idealWidth(), gainWheel.idealHeight());
    // Align the four faces and their names even though the outer pair have rings.
    namespace spacing = staple::tokens::strip;
    const int inner = std::min (spacing::mediumToWheel, (centre - 64) * 3 / 5);
    const int outer = std::min (centre - 64, inner + spacing::toMedium);
    const int axis = nameTop - attack.labelTop() + attack.knob().getIdealSize() / 2;
    const auto place = [axis, nameTop] (LabelledKnob& dial, int cx) {
        const int side = dial.knob().getIdealSize();
        dial.alignInColumn ({ cx - side / 2, 0, side, nameTop }, axis, nameTop);
    };
    place (transientLink, centre - outer);
    place (attack, centre - inner);
    place (release, centre + inner);
    place (inflate, centre + outer);
    releaseLinkOnRing.setBounds (getLocalArea (&transientLink.knob(), transientLink.knob().getLocalBounds()));
    curveOnRing.setBounds (getLocalArea (&inflate.knob(), inflate.knob().getLocalBounds()));
    autoRelease.setBounds (staple::Wheel::cornerBounds (release.knob(), *this, staple::Wheel::Corner::upperRight));
}

} // namespace plugkit::ui
