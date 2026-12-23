#include "plugkit/ui/staple/controls/ParseValue.h"
#include "LimiterStrip.h"
#include "staple/LookAndFeel.h"

#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Tokens.h"

#include <algorithm>
#include <cmath>

namespace plugkit::ui
{
namespace refined = staple::tokens::knob::refined;
using staple::LabelledKnob;

namespace
{
constexpr auto linkHelp = "Link fast peaks between channels. Use the ring to link the slower recovery.";
constexpr auto releaseLinkHelp = "Link the slow gain reduction between channels. At 100% both sides recover together.";
constexpr auto monoLinkHelp = "Link needs two channels. Switch to stereo to adjust the saved link settings.";

// A small or medium knob's reading, in eq1's readout look (plugkit::ui::valueText).
juce::String readingOf (const LimiterStrip::Parameters& params, const juce::RangedAudioParameter& param, double plain)
{
    if (&param == &params.inflateEffect || &param == &params.transientLink || &param == &params.releaseLink)
        return valueText::percent (plain);
    if (&param == &params.inflateCurve)
        return valueText::signedDb (plain, { .decimals = 0, .unit = false });
    if (&param == &params.clip)
        return plain <= 0.0 ? juce::String ("Off") : valueText::signedDb (plain, { .plus = false });
    return valueText::time (plain);
}

} // namespace

juce::String LimiterStrip::gainText (double db) { return valueText::signedDb (db); }

LimiterStrip::LimiterStrip (Parameters p, juce::Slider& ceiling)
    : plugkit::ui::EditorTick::Client (static_cast<juce::Component&> (*this)),
      params (p),
      gainWheel (params.gain, "Gain", refined::wheelCompact, [] (double db) { return gainText (db); },
                 "Raise Gain to drive the limiter. Alt/Option-drag moves Ceiling the opposite way. Check Ceiling afterwards.")
{
    setName ("LimiterStrip");
    addAndMakeVisible (ground);
    gainWheel.setLook (staple::Knob::Look::refined);
    addAndMakeVisible (gainWheel);
    staple::useUnitEntry (gainWheel.knob(), "dB");
    lookaheadKnob = &addKnob (params.lookahead, "Lookahead", refined::small, staple::Icon::lookahead, "How far ahead it sees a peak coming");
    attackKnob = &addKnob (params.attack, "Attack", refined::small, staple::Icon::attack, "How quickly the slower limiting stage takes over");
    releaseKnob = &addKnob (params.release, "Release", refined::small, staple::Icon::release, "How fast it lets go");
    for (auto* time : { lookaheadKnob, attackKnob, releaseKnob })
        staple::useUnitEntry (time->knob(), "ms");
    transientLinkKnob = &addKnob (params.transientLink, "Link", 76.0f, staple::Icon::transients,
                                  linkHelp);
    effectKnob = &addKnob (params.inflateEffect, "Inflate", 76.0f, staple::Icon::inflate,
                           "How full it sounds; the ring, where in level it adds it");
    clipKnob = &addKnob (params.clip, "Clip", refined::small, staple::Icon::clip, "How much of the peaks it clips before it limits");

    staple::useUnitEntry (transientLinkKnob->knob(), "%");
    staple::useUnitEntry (effectKnob->knob(), "%");

    // The multi-function knobs (Pat, Dec 14) on hairline rings: Release Link on Transients', Inflate Curve on Effect's.
    releaseLinkOnRing = std::make_unique<staple::ParameterRing> (transientLinkKnob->knob(), params.releaseLink);
    curveOnRing = std::make_unique<staple::ParameterRing> (effectKnob->knob(), params.inflateCurve, staple::ParameterRing::Fill::fromCentre);
    staple::useUnitEntry (*curveOnRing, {});
    for (auto* ring : { releaseLinkOnRing.get(), curveOnRing.get() })
    {
        ring->setStyle (staple::ParameterRing::Style::hairline);
        addAndMakeVisible (*ring);
    }
    staple::setHelp (*releaseLinkOnRing, releaseLinkHelp, "Release Link");
    staple::setHelp (*curveOnRing, "Choose whether Inflate adds fullness to quieter or louder sounds.", "Inflate Curve");

    // The two times can be compared without pointing at either knob.
    for (auto* dial : { attackKnob, releaseKnob })
    {
        dial->knob().setNumericFace ([dial] (double) { return dial->valueText(); });
        dial->knob().addListener (this);
    }

    // Auto Release shares its corner placement with the compressor.
    autoRelease.setClickingTogglesState (true);
    autoRelease.setIconSize (13.0f);
    autoRelease.setLitColour (staple::tokens::colour::curveMain);
    autoRelease.onStateChange = [this] { updateTimingHelp(); };
    autoReleaseAttachment = std::make_unique<juce::ButtonParameterAttachment> (params.autoRelease, autoRelease);
    timingPanel = std::make_unique<staple::SlideOutPanel> (*attackKnob, *releaseKnob, &autoRelease);
    timingPanel->setTitle ("Timing");
    addChildComponent (*timingPanel);
    timing.setIconSize (14.0f);
    timing.setIconRotation (juce::MathConstants<float>::pi);
    timing.setRestColour (staple::tokens::colour::text3);
    timing.onClick = [this] { setTimingOpen (! timingOpen(), true); };
    slide.apply = [this] (float progress) {
        timing.setIconRotation ((1.0f - progress) * juce::MathConstants<float>::pi);
        placeTiming();
    };
    addAndMakeVisible (timing);
    updateTimingHelp();

    // Alt-drag Gain moves the Ceiling the other way, 1:1 in dB, as one undo step.
    linkedDrag = std::make_unique<staple::LinkedDrag> (gainWheel.knob(), ceiling, params.ceiling, 1.0);

    int order = 0;
    for (auto* control : tabOrder())
    {
        control->setExplicitFocusOrder (++order);
        if (control == &timing) timingPanel->setExplicitFocusOrder (++order);
    }
    tick (0.0);
}

LimiterStrip::~LimiterStrip()
{
    slide.apply = nullptr;
    autoRelease.onStateChange = nullptr;
    for (auto* dial : { attackKnob, releaseKnob })
        dial->knob().removeListener (this);
}

void LimiterStrip::updateTimingHelp()
{
    const bool automatic = autoRelease.getToggleState();
    const juce::String action = timingOpen() ? "Hide timing" : "Show timing";
    const auto summary = action + ". Attack " + attackKnob->valueText()
                       + (automatic ? ", base Release " : ", Release ") + releaseKnob->valueText()
                       + (automatic ? ". Auto Release on." : ". Auto Release off.");
    staple::setHelp (timing, summary, "Timing");
    timing.setTitle (action);
    timing.setDescription (summary);
    // Auto Release scales the chosen base time. The Release knob stays editable.
    releaseKnob->setHint (automatic ? "Set the base time. Auto Release takes longer to recover after sustained limiting."
                                    : "Set how quickly the limiter recovers after a peak.");
    staple::setHelp (autoRelease, automatic ? "On. Switch off to use the fixed Release time."
                                            : "Off. Switch on to lengthen Release after sustained limiting.", "Auto Release");
}

void LimiterStrip::setTimingOpen (bool open, bool animate)
{
    if (open && compact) return;
    if (! open && timingPanel->hasKeyboardFocus (true) && timing.isShowing())
        timing.grabKeyboardFocus();
    timing.setToggleState (open, juce::dontSendNotification);
    if (animate && isShowing()) slide.towards (open ? 1.0f : 0.0f);
    else slide.jump (open ? 1.0f : 0.0f);
    updateTimingHelp();
}

bool LimiterStrip::keyPressed (const juce::KeyPress& key)
{
    if (! timingOpen() || key != juce::KeyPress::escapeKey) return false;
    setTimingOpen (false, true);
    return true;
}

void LimiterStrip::visibilityChanged()
{
    if (! isShowing() && timingPanel) setTimingOpen (false);
}

LabelledKnob& LimiterStrip::addKnob (juce::RangedAudioParameter& param, const juce::String& label, float diameter, staple::Icon glyph, const juce::String& help)
{
    knobs.push_back (std::make_unique<LabelledKnob> (param, label, diameter, [this, &param] (double plain) { return readingOf (params, param, plain); }, help));
    auto& k = *knobs.back();
    k.setLook (staple::Knob::Look::refined, glyph);
    addAndMakeVisible (k);
    return k;
}

LabelledKnob* LimiterStrip::knob (const juce::String& parameterId)
{
    std::size_t i = 0;
    for (auto* p : { &params.lookahead, &params.attack, &params.release, &params.transientLink, &params.inflateEffect, &params.clip })
    {
        if (p->paramID == parameterId)
            return knobs[i].get();
        ++i;
    }
    return nullptr;
}

std::vector<juce::Component*> LimiterStrip::tabOrder()
{
    if (compact) return { &gainWheel.knob() };
    return { &timing, &lookaheadKnob->knob(), &transientLinkKnob->knob(), releaseLinkOnRing.get(),
             &gainWheel.knob(), &effectKnob->knob(), curveOnRing.get(), &clipKnob->knob() };
}

void LimiterStrip::setMono (bool singleChannel)
{
    if (mono == singleChannel) return;
    mono = singleChannel;
    const bool moveFocus = mono && (transientLinkKnob->hasKeyboardFocus (true) || releaseLinkOnRing->hasKeyboardFocus (true));
    // Neither Link stage has a second channel to follow. Keep both stored values
    // and their space in the row so changing the host layout never moves Gain.
    transientLinkKnob->setEnabled (! mono);
    releaseLinkOnRing->setEnabled (! mono);
    transientLinkKnob->setHint (mono ? monoLinkHelp : linkHelp);
    staple::setHelp (*releaseLinkOnRing, mono ? monoLinkHelp : releaseLinkHelp, "Release Link");
    if (moveFocus && isShowing()) gainWheel.knob().grabKeyboardFocus();
}

void LimiterStrip::setCompact (bool enabled)
{
    if (compact == enabled) return;
    const bool moveFocus = enabled && hasKeyboardFocus (true);
    setTimingOpen (false);
    compact = enabled;
    for (auto* control : std::initializer_list<juce::Component*> {
             &ground, &timing, lookaheadKnob, transientLinkKnob, effectKnob, clipKnob,
             releaseLinkOnRing.get(), curveOnRing.get() })
        control->setVisible (! compact);
    if (moveFocus && isShowing()) gainWheel.knob().grabKeyboardFocus();
    resized();
    tick (0);
    repaint();
}

int LimiterStrip::idealHeight() const { return 232; }

void LimiterStrip::lookAndFeelChanged()
{
    autoRelease.setLitColour (staple::LookAndFeel::accent (*this, staple::tokens::colour::curveMain));
}

void LimiterStrip::tick (double)
{
    if (! compact)
    {
        if (activeProcessing.isNotEmpty())
        {
            activeProcessing.clear();
            setDescription ({});
        }
        return;
    }
    // A hidden processor can still affect the sound. Only show active amounts.
    juce::String next;
    const auto inflate = effectKnob->knob().getValue();
    const auto clip = clipKnob->knob().getValue();
    if (inflate > 0.0) next = "Inflate " + readingOf (params, params.inflateEffect, inflate);
    if (clip > 0.0)
    {
        if (next.isNotEmpty()) next += juce::String::fromUTF8 ("   ·   ");
        next += "Clip " + readingOf (params, params.clip, clip);
    }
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
    const auto columnWidth = [] (LabelledKnob& k) { return std::max (k.knob().getIdealSize() + 16, 104); };
    const auto place = [nameTop, columnWidth] (LabelledKnob& k, int cx) {
        const int w = columnWidth (k);
        k.setBounds (cx - w / 2, nameTop - k.labelTop(), w, k.idealHeight());
    };
    // Leave room on the left before the first click. Keep the row symmetric
    // at minimum Full width and the Gain wheel fixed at every width.
    const int clearance = staple::tokens::slideOut::paddingX + staple::tokens::slideOut::iconGap
                        + timingPanel->idealWidth() + columnWidth (*lookaheadKnob) / 2;
    const int outer = std::min (276, centre - clearance);
    const int inner = 156 - (276 - outer) / 2;
    place (*lookaheadKnob, centre - outer);
    place (*transientLinkKnob, centre - inner);
    place (*effectKnob, centre + inner);
    place (*clipKnob, centre + outer);
    releaseLinkOnRing->setBounds (getLocalArea (&transientLinkKnob->knob(), transientLinkKnob->knob().getLocalBounds()));
    curveOnRing->setBounds (getLocalArea (&effectKnob->knob(), effectKnob->knob().getLocalBounds()));
    timing.setBounds (staple::Wheel::cornerBounds (lookaheadKnob->knob(), *this, staple::Wheel::Corner::upperLeft));
    placeTiming();
}

void LimiterStrip::placeTiming()
{
    const int width = juce::roundToInt (slide.value() * static_cast<float> (timingPanel->idealWidth()));
    if (width > 0 && ! compact)
    {
        const int right = lookaheadKnob->getX() - staple::tokens::slideOut::iconGap;
        const int bottom = getHeight() - bottomPad + staple::tokens::slideOut::paddingY;
        timingPanel->setBounds (right - width, bottom - timingPanel->idealHeight(), width, timingPanel->idealHeight());
    }
    timingPanel->setVisible (width > 0 && ! compact);
}

} // namespace plugkit::ui
