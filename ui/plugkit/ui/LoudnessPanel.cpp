// New in plugkit: see LoudnessPanel.h.

#include "plugkit/ui/EditorShell.h"
#include "LoudnessPanel.h"

#include "Accessibility.h"
#include "LoudnessMeter.h"
#include "MeterNumber.h"
#include "staple/Fonts.h"
#include "staple/Help.h"
#include "staple/Tokens.h"

#include <algorithm>
#include <cmath>

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

using Shown = LoudnessPanel::Shown;
using Scale = LoudnessPanel::Scale;

constexpr float corner = 1.0f;
constexpr int chipHeight = 20, buttonSide = 22, rowGap = 4, letterHeight = 12, scaleWidth = 22, lyingNameWidth = 14, lyingEndRoom = 10, standingTopRoom = 6, chipGap = 4;
// Lying: the number's width, the side's least width, and a Target chip's width when it is no TextChip.
constexpr int lyingNumberWidth = 84, lyingSideWidth = 150, lyingTargetWidth = 76;
constexpr float wideBar = 14.0f, narrowBar = 6.0f, barGap = 4.0f;
constexpr int menuRowHeight = 26;

bool sameTenth (double a, double b)
{
    if (! std::isfinite (a) || ! std::isfinite (b))
        return juce::exactlyEqual (a, b);
    return std::lround (a * 10.0) == std::lround (b * 10.0);
}

bool drawsSame (const loudness::Reading& a, const loudness::Reading& b)
{
    return static_cast<int> (a.seconds) == static_cast<int> (b.seconds) && a.rangeReady == b.rangeReady
           && sameTenth (a.loudestShortTerm, b.loudestShortTerm)
           && sameTenth (juce::Decibels::gainToDecibels (a.truePeak), juce::Decibels::gainToDecibels (b.truePeak))
           && sameTenth (a.momentary, b.momentary) && sameTenth (a.shortTerm, b.shortTerm) && sameTenth (a.integrated, b.integrated)
           && sameTenth (a.range, b.range);
}

double valueOf (const loudness::Reading& r, Shown shown)
{
    switch (shown)
    {
        case Shown::momentary:
            return r.momentary;
        case Shown::integrated:
            return r.integrated;
        case Shown::shortTerm:
            break;
    }
    return r.shortTerm;
}

const juce::String minus = juce::String::charToString (0x2212);
} // namespace

// ---- The bars ----------------------------------------------------------------------------------------------------

class LoudnessPanel::Bars final : public juce::Component
{
public:
    explicit Bars (LoudnessPanel& p) : panel (p)
    {
        setName ("Loudness");
        setTitle ("Loudness");
        setInterceptsMouseClicks (false, false);
    }

    // The bars' band, inside the scale and the letters.
    juce::Rectangle<float> rail() const
    {
        auto area = getLocalBounds().toFloat();
        if (panel.lying())
        {
            area.removeFromTop (static_cast<float> (letterHeight) + 2.0f);
            area.removeFromLeft (panel.spacious() ? 78.0f : static_cast<float> (lyingNameWidth));
            if (panel.spacious()) area.removeFromRight (84.0f);
            // Room for the top label, centred on the rail's right end ("-5" was cut in half there).
            area.removeFromRight (static_cast<float> (lyingEndRoom));
            return area;
        }
        area.removeFromBottom (static_cast<float> (letterHeight) + 2.0f);
        area.removeFromLeft (static_cast<float> (scaleWidth));
        // Room for the top label, centred on the rail's top ("-5" was cut in half there).
        area.removeFromTop (static_cast<float> (standingTopRoom));
        return area;
    }

    juce::Rectangle<float> barOf (Shown reading) const
    {
        const auto area = rail();
        const int index = static_cast<int> (reading);
        if (panel.lying())
        {
            if (panel.spacious())
            {
                const float h = reading == panel.shownReading ? 10.0f : 6.0f;
                const float y = area.getY() + (static_cast<float> (index) + 0.5f) * area.getHeight() / 3.0f;
                return { area.getX(), std::floor (y - h / 2), area.getWidth(), h };
            }
            const float rows[] = { wideBar - 4.0f, narrowBar, narrowBar };
            float y = area.getY();
            for (int i = 0; i < index; ++i)
                y += rows[i] + barGap;
            return { area.getX(), y, area.getWidth(), rows[index] };
        }
        const float across = wideBar + 2.0f * (narrowBar + barGap);
        float x = std::floor (area.getCentreX() - across / 2.0f);
        const float widths[] = { wideBar, narrowBar, narrowBar };
        for (int i = 0; i < index; ++i)
            x += widths[i] + barGap;
        return { x, area.getY(), widths[index], area.getHeight() };
    }

    float along (double lufs) const
    {
        const auto area = rail();
        const auto p = static_cast<float> (panel.position (lufs));
        return panel.lying() ? area.getX() + p * area.getWidth() : area.getBottom() - p * area.getHeight();
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = rail();
        if (area.isEmpty())
            return;
        // The scale every 6 LU from the top, a hairline across the rail at each, the top labelled from the Target.
        g.setFont (staple::font (size::fs1));
        const double top = panel.topLufs(), bottom = panel.bottomLufs();
        for (double lufs = top; lufs >= bottom - 1.0e-6; lufs -= (top - bottom) > 30.0 ? 9.0 : 6.0)
        {
            const float at = std::floor (along (lufs));
            g.setColour (colour::gridMajor);
            if (panel.lying())
                g.fillRect (juce::Rectangle<float> (at, area.getY(), 1.0f, area.getHeight()));
            else
                g.fillRect (juce::Rectangle<float> (area.getX(), at, area.getWidth(), 1.0f));
            g.setColour (colour::text3);
            const auto text = LoudnessPanel::scaleLabelText (lufs);
            if (panel.lying())
                g.drawText (text, juce::Rectangle<float> (at - 16.0f, 0.0f, 32.0f, static_cast<float> (letterHeight)), juce::Justification::centred, false);
            else
                g.drawText (text, juce::Rectangle<float> (0.0f, at - 6.0f, static_cast<float> (scaleWidth) - 4.0f, 12.0f), juce::Justification::centredRight, false);
        }

        for (const auto reading : { Shown::shortTerm, Shown::momentary, Shown::integrated })
        {
            const auto bar = barOf (reading);
            g.setColour (colour::meterTrack);
            g.fillRoundedRectangle (bar, corner);
            const double lufs = valueOf (panel.latest, reading);
            if (panel.position (lufs) > 0.0)
            {
                const float edge = along (lufs);
                const auto filled = panel.lying() ? bar.withRight (edge) : bar.withTop (edge);
                const auto ink = panel.colourOf (lufs);
                g.setGradientFill (panel.lying() ? juce::ColourGradient (ink.withAlpha (0.35f), bar.getX(), 0.0f, ink, edge, 0.0f, false)
                                                 : juce::ColourGradient (ink.withAlpha (0.35f), 0.0f, bar.getBottom(), ink, 0.0f, edge, false));
                g.fillRect (filled);
            }
            // The letter naming the bar: under it standing, at its left lying.
            g.setColour (reading == panel.shownReading ? colour::text1 : colour::text3);
            const juce::String letter = reading == Shown::shortTerm ? "S" : reading == Shown::momentary ? "M" : "I";
            if (panel.spacious())
            {
                g.setFont (staple::readoutLabelFont());
                g.drawText (shownName (reading), juce::Rectangle<float> { 0.0f, bar.getCentreY() - 9.0f, 76.0f, 18.0f }, juce::Justification::centredLeft, false);
                // The selected reading already has the large value beside the bars.
                if (reading == panel.shownReading) continue;
                g.setFont (staple::readoutValueFont());
                g.setColour (colour::text1);
                const auto value = std::isfinite (lufs) ? valueText::lufs (lufs) : juce::String::charToString (0x2014);
                g.drawText (value, juce::Rectangle<float> { area.getRight() + 10.0f, bar.getCentreY() - 9.0f, 84.0f, 18.0f }, juce::Justification::centredRight, false);
                g.setFont (staple::font (size::fs1));
            }
            else if (panel.lying())
                g.drawText (letter, juce::Rectangle<float> (area.getX() - static_cast<float> (lyingNameWidth), bar.getY() - 3.0f, 10.0f, bar.getHeight() + 6.0f),
                            juce::Justification::centredLeft, false);
            else
                g.drawText (letter, juce::Rectangle<float> (bar.getCentreX() - 8.0f, area.getBottom() + 2.0f, 16.0f, static_cast<float> (letterHeight)),
                            juce::Justification::centred, false);
        }

        // The Target across all three, a little past them.
        if (std::isfinite (panel.targetLufs) && panel.position (panel.targetLufs) > 0.0)
        {
            const float at = std::floor (along (panel.targetLufs));
            const auto first = barOf (Shown::shortTerm), last = barOf (Shown::integrated);
            g.setColour (colour::text1);
            if (panel.lying())
                g.fillRect (juce::Rectangle<float> (at, first.getY() - 2.0f, 1.0f, last.getBottom() - first.getY() + 4.0f));
            else
                g.fillRect (juce::Rectangle<float> (first.getX() - 3.0f, at, last.getRight() - first.getX() + 6.0f, 1.0f));
        }
    }

private:
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return accessibility::handler (*this, juce::AccessibilityRole::image, [this] {
            auto text = LoudnessMeter::describe (panel.latest, false);
            if (panel.monitoring()) text += " Programme measurement held.";
            else if (panel.source.loudnessPaused()) text += " Programme measurement paused.";
            if (panel.spacious()) text += " Measured " + juce::String (static_cast<int> (panel.latest.seconds)) + " seconds. " + panel.matchPreview();
            return text;
        });
    }

    LoudnessPanel& panel;
};

// ---- The panel ---------------------------------------------------------------------------------------------------

LoudnessPanel::LoudnessPanel (LoudnessSource& s, Config config)
    : EditorTick::Client (static_cast<juce::Component&> (*this)), source (s), settings (std::move (config))
{
    setName ("Loudness Panel");
    setTitle ("Loudness");
    setFocusContainerType (FocusContainerType::focusContainer);
    bars = std::make_unique<Bars> (*this);
    addAndMakeVisible (*bars);

    staple::ChoiceChip::Config readings;
    readings.rowHeight = menuRowHeight;
    readings.shown = [this] { return static_cast<int> (shownReading); };
    readings.choose = [this] (int index) {
        const auto reading = static_cast<Shown> (index);
        setShown (reading);
        if (onShownChosen) onShownChosen (reading);
    };
    readingButton = std::make_unique<staple::ChoiceChip> ("Loudness Reading",
        juce::StringArray { shownName (Shown::shortTerm), shownName (Shown::momentary), shownName (Shown::integrated) }, readings);
    staple::ChoiceChip::Config scales;
    scales.rowHeight = menuRowHeight;
    scales.shown = [this] { return static_cast<int> (scaleMode); };
    scales.choose = [this] (int index) {
        const auto mode = static_cast<Scale> (index);
        setScale (mode);
        if (onScaleChosen) onScaleChosen (mode);
    };
    scales.text = [this] (int index) { return scaleText (static_cast<Scale> (index)); };
    scaleButton = std::make_unique<staple::ChoiceChip> ("Loudness Scale",
        juce::StringArray { "Target +9", "Target +18", "Absolute" }, scales);
    staple::setHelp (*readingButton, "Choose Short Term (3 seconds), Momentary (0.4 seconds) or Integrated (since Restart).", "Loudness reading");
    staple::setHelp (*scaleButton, "Use a scale around the target or a fixed scale from −36 to 0 LUFS.");
    addAndMakeVisible (*readingButton);
    addAndMakeVisible (*scaleButton);

    pause.getProperties().set ("plugkitLiveHelp", true);
    pause.setClickingTogglesState (true);
    pause.onClick = [this] {
        source.pauseLoudness (pause.getToggleState());
        followPause();
        wake();
    };
    restart.onClick = [this] {
        source.restartLoudness();
        if (awaitingPass)
        {
            awaitingPass = false;
            updateMatchControls();
            repaint();
        }
        wake();
    };
    staple::setHelp (restart, "Start a new measurement for Integrated, Range, Max true peak and Match.");
    addAndMakeVisible (pause);
    addAndMakeVisible (restart);
    follow();
}

LoudnessPanel::~LoudnessPanel() = default;

juce::String LoudnessPanel::shownName (Shown reading)
{
    switch (reading)
    {
        case Shown::momentary:
            return "Momentary";
        case Shown::integrated:
            return "Integrated";
        case Shown::shortTerm:
            break;
    }
    return "Short Term";
}

void LoudnessPanel::setTargetChip (juce::Component* chip)
{
    if (targetChip != nullptr)
        removeChildComponent (targetChip);
    targetChip = chip;
    if (targetChip != nullptr)
    {
        addAndMakeVisible (targetChip);
        targetChip->getProperties().set ("plugkitLiveHelp", true);
    }
    updateMatchControls();
    resized();
}

void LoudnessPanel::setAccessory (juce::Component* a)
{
    if (accessory != nullptr)
        removeChildComponent (accessory);
    accessory = a;
    if (accessory != nullptr)
    {
        addAndMakeVisible (accessory);
        accessory->getProperties().set ("plugkitLiveHelp", true);
    }
    updateMatchControls();
    resized();
}

void LoudnessPanel::setShown (Shown reading)
{
    shownReading = reading;
    follow();
    repaint();
}

void LoudnessPanel::setScale (Scale mode)
{
    scaleMode = mode;
    follow();
    repaint();
}

double LoudnessPanel::shownLufs() const { return valueOf (latest, shownReading); }

juce::String LoudnessPanel::numberText() const { return meterNumberText (shownLufs()); }

juce::Colour LoudnessPanel::colourOf (double lufs) const
{
    if (! std::isfinite (targetLufs) || ! std::isfinite (lufs))
        return std::isfinite (lufs) ? colour::text1 : colour::text3;
    if (lufs > targetLufs + 1.0)
        return colour::meterClip;
    if (lufs >= targetLufs - 1.0)
        return colour::meter3;
    return colour::meter1;
}

double LoudnessPanel::bottomLufs() const
{
    if (scaleMode == Scale::absolute || ! std::isfinite (targetLufs))
        return LoudnessMeter::bottomLufs;
    return targetLufs - (scaleMode == Scale::plus9 ? 18.0 : 27.0);
}

double LoudnessPanel::topLufs() const
{
    if (scaleMode == Scale::absolute || ! std::isfinite (targetLufs))
        return LoudnessMeter::topLufs;
    return targetLufs + (scaleMode == Scale::plus9 ? 9.0 : 18.0);
}

double LoudnessPanel::position (double lufs) const
{
    if (! std::isfinite (lufs))
        return 0.0;
    return std::clamp ((lufs - bottomLufs()) / (topLufs() - bottomLufs()), 0.0, 1.0);
}

juce::String LoudnessPanel::scaleText() const { return scaleText (scaleMode); }

juce::String LoudnessPanel::scaleText (Scale mode) const
{
    if (mode == Scale::absolute)
        return "Abs";
    const auto step = juce::String (mode == Scale::plus9 ? "+9" : "+18");
    const auto name = settings.targetShortName ? settings.targetShortName() : juce::String();
    return name.isEmpty() ? step : name + " " + step;
}

void LoudnessPanel::follow()
{
    readingButton->refresh();
    scaleButton->refresh();
    followPause();
    pause.setVisible (source.canPauseLoudness());
    resized();
}

void LoudnessPanel::followPause()
{
    const bool paused = source.loudnessPaused();
    pause.setToggleState (paused, juce::dontSendNotification);
    const juce::String action = monitoring() ? "Measurement held" : paused ? "Resume" : "Pause";
    if (pause.getTitle() == action && staple::helpTextOf (pause).isNotEmpty()) return;
    pause.setTitle (action);
    staple::setHelp (pause, monitoring() ? "Measurement is held while monitoring."
                           : paused ? "Continue measuring from the held readings."
                                    : "Hold the programme readings while audio continues.");
    updateMatchControls();
    repaint();
}

void LoudnessPanel::tick (double)
{
    // A second orientation can pause the same source while its samples stay unchanged.
    followPause();
    auto reading = source.readLoudness();
    if (EditorShell::signalActivity (*this) <= 0) reading = {};
    const double newTarget = source.loudnessTargetLufs();
    const bool targetMoved = ! juce::exactlyEqual (newTarget, targetLufs);
    moving = ! drawsSame (reading, latest) || targetMoved;
    latest = reading;
    if (! moving)
        return;
    targetLufs = newTarget;
    if (targetMoved)
        follow();
    if (auto* handler = bars->getAccessibilityHandler())
        handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
    repaint();
}

juce::String LoudnessPanel::scaleLabelText (double lufs)
{
    // Whole LU, a true minus: the scale's steps are whole, and "−5.0" in the 22 px standing scale was cut to "−5.".
    const auto whole = static_cast<int> (std::lround (lufs));
    return whole < 0 ? juce::String::fromUTF8 ("\xe2\x88\x92") + juce::String (-whole) : juce::String (whole);
}

staple::ChoiceChip& LoudnessPanel::readingChip() { return *readingButton; }
staple::ChoiceChip& LoudnessPanel::scaleChip() { return *scaleButton; }

juce::Rectangle<int> LoudnessPanel::barsArea() const { return bars->getBounds(); }

juce::Rectangle<float> LoudnessPanel::barArea (Shown reading) const { return bars->barOf (reading) + bars->getPosition().toFloat(); }

void LoudnessPanel::resized()
{
    auto area = getLocalBounds();
    const auto chipWidth = [] (staple::TextChip& chip, int most) { return std::min (most, chip.getIdealWidth()); };
    const int numberHeight = static_cast<int> (numberSize) + 4;
    if (spacious())
    {
        // Leave the same controls in reach at the minimum editor height.
        auto bottom = area.removeFromBottom (30).withSizeKeepingCentre (area.getWidth(), 24);
        if (pause.isVisible()) pause.setBounds (bottom.removeFromLeft (24));
        restart.setBounds (bottom.removeFromLeft (24));
        bottom.removeFromLeft (6);
        scaleButton->setBounds (bottom.removeFromLeft (scaleButton->getIdealWidth()));
        if (accessory) accessory->setBounds (bottom.removeFromRight (76));
        bottom.removeFromRight (8);
        if (targetChip) targetChip->setBounds (bottom.removeFromRight (100));
        area.removeFromTop (30);
        // At minimum height the reading needs the full column. Wrap the proposal
        // under the bars alone so it never competes with the reading menu.
        const int sideWidth = getWidth() > 660 ? 144 : 108;
        auto side = area.removeFromLeft (sideWidth);
        if (wrapProposal()) area.removeFromBottom (30);
        auto middle = area.withSizeKeepingCentre (area.getWidth(), std::min (area.getHeight(), 126));
        if (area.getHeight() >= 84) side.setCentre (side.getCentreX(), middle.getCentreY());
        numberBox = side.withSizeKeepingCentre (side.getWidth(), numberHeight).translated (0, -12);
        readingButton->setBounds (side.withSizeKeepingCentre (chipWidth (*readingButton, side.getWidth()), 24).translated (0, 16));
        middle.removeFromLeft (16);
        bars->setBounds (middle);
        return;
    }
    if (! lying())
    {
        numberBox = area.removeFromTop (numberHeight);
        readingButton->setBounds (area.removeFromTop (chipHeight).withSizeKeepingCentre (chipWidth (*readingButton, area.getWidth()), chipHeight));
        area.removeFromTop (rowGap * 2);
        if (targetChip != nullptr)
        {
            const auto row = area.removeFromBottom (chipHeight);
            targetChip->setBounds (row);
            area.removeFromBottom (rowGap);
        }
        if (accessory != nullptr)
        {
            accessory->setBounds (area.removeFromBottom (chipHeight).reduced (4, 0));
            area.removeFromBottom (rowGap);
        }
        auto controls = area.removeFromBottom (buttonSide);
        area.removeFromBottom (rowGap * 2);
        if (pause.isVisible())
            pause.setBounds (controls.removeFromLeft (buttonSide));
        restart.setBounds (controls.removeFromLeft (buttonSide));
        // The scale chip beside pause and restart when its whole text fits there; else on a row of its own over them, as
        // wide as the panel ("Strm +9" was cut to "Strm ..." in the 104 px meter column).
        if (scaleButton->getIdealWidth() <= controls.getWidth())
        {
            const int scaleWidth = scaleButton->getIdealWidth();
            scaleButton->setBounds (controls.removeFromRight (scaleWidth).withSizeKeepingCentre (scaleWidth, chipHeight));
        }
        else
        {
            const auto row = area.removeFromBottom (chipHeight);
            area.removeFromBottom (rowGap);
            const int scaleWidth = chipWidth (*scaleButton, row.getWidth());
            scaleButton->setBounds (row.withSizeKeepingCentre (scaleWidth, chipHeight));
        }
        bars->setBounds (area);
        return;
    }
    // Lying: the number and its controls at the right, the bars across the rest. The side is as wide as its widest row
    // (the number and the reading chip; pause, restart, the Target chip and the scale chip), so no chip is cut short, and
    // never more than half the panel.
    const auto idealOf = [] (juce::Component* chip, int otherwise)
    {
        auto* text = dynamic_cast<staple::TextChip*> (chip);
        return text != nullptr ? text->getIdealWidth() : otherwise;
    };
    const int buttons = (pause.isVisible() ? 2 : 1) * buttonSide + chipGap;
    const int targetWidth = targetChip != nullptr ? idealOf (targetChip, lyingTargetWidth) : 0;
    const int topRow = lyingNumberWidth + readingButton->getIdealWidth();
    const int controlsRow = buttons + (targetChip != nullptr ? targetWidth + chipGap : 0) + scaleButton->getIdealWidth();
    auto side = area.removeFromRight (std::min (area.getWidth() / 2, std::max ({ lyingSideWidth, topRow, controlsRow })));
    area.removeFromRight (12);
    bars->setBounds (area);
    auto top = side.removeFromTop (numberHeight);
    numberBox = top.removeFromLeft (lyingNumberWidth);
    readingButton->setBounds (top.withSizeKeepingCentre (chipWidth (*readingButton, top.getWidth()), chipHeight));
    side.removeFromTop (rowGap);
    auto controls = side.removeFromTop (buttonSide);
    if (pause.isVisible())
        pause.setBounds (controls.removeFromLeft (buttonSide));
    restart.setBounds (controls.removeFromLeft (buttonSide));
    controls.removeFromLeft (chipGap);
    // Measured before the row gives the Target chip its room (as standing): after, the scale chip could get none.
    const int scaleWidth = chipWidth (*scaleButton, controls.getWidth());
    if (targetChip != nullptr)
    {
        const int width = std::max (0, std::min (targetWidth, controls.getWidth() - scaleWidth - chipGap));
        targetChip->setBounds (controls.removeFromLeft (width).withSizeKeepingCentre (width, chipHeight));
        controls.removeFromLeft (chipGap);
    }
    scaleButton->setBounds (controls.removeFromRight (scaleWidth).withSizeKeepingCentre (scaleWidth, chipHeight));
    if (accessory != nullptr)
    {
        side.removeFromTop (rowGap);
        accessory->setBounds (side.removeFromTop (chipHeight).withWidth (std::min (side.getWidth(), 76)));
    }
}

void LoudnessPanel::setMatchPlan (MatchPlan next)
{
    if (matchLinked && proposal == next) return;
    matchLinked = true;
    proposal = next;
    if (next.state != MatchPlan::State::noReading && ! monitoring()) awaitingPass = false;
    followPause();
    updateMatchControls();
    repaint();
}

void LoudnessPanel::matchApplied()
{
    awaitingPass = true;
    setMatchPlan ({ MatchPlan::State::noReading });
}

void LoudnessPanel::updateMatchControls()
{
    if (! matchLinked) return;
    using State = MatchPlan::State;
    const bool ready = proposal.state == State::ready;
    const bool paused = source.loudnessPaused();
    auto help = matchHelp (proposal);
    if (monitoring()) help = matchPreview() + ".";
    else if (proposal.state == State::noReading)
    {
        if (awaitingPass)
            help = paused ? "Gain changed. Resume and play the full programme to check Integrated."
                          : "Gain changed. Play the full programme to check Integrated.";
        else if (paused)
            help = "Resume measurement and play at least 3 seconds of a loud passage.";
        else
            help = "Play a loud passage for at least 3 seconds to measure short-term loudness.";
    }

    // Disabled controls drop out of Tab order. Keep their reason on Target.
    auto* fallback = targetChip && targetChip->isShowing() ? targetChip : nullptr;
    if (fallback && ((! ready && accessory && accessory->hasKeyboardFocus (true))
                     || (monitoring() && pause.hasKeyboardFocus (true))))
        fallback->grabKeyboardFocus();
    pause.setEnabled (! monitoring());
    if (accessory)
    {
        accessory->setEnabled (ready);
        staple::setHelp (*accessory, help, "Match");
    }
    if (targetChip)
        staple::setHelp (*targetChip, ready ? "The loudness to aim for" : "Match unavailable. " + help, "Target");
}

void LoudnessPanel::setMonitor (Monitor mode)
{
    if (monitor == mode) return;
    monitor = mode;
    if (monitoring())
    {
        updateMatchControls();
        repaint();
    }
}

juce::String LoudnessPanel::matchPreview() const
{
    using State = MatchPlan::State;
    switch (proposal.state)
    {
        case State::noTarget: return "Choose a target";
        case State::noReading:
            if (awaitingPass) return source.loudnessPaused() ? "Gain changed. Resume for a full pass" : "Gain changed. Play a full pass";
            return source.loudnessPaused() ? "Resume to measure" : "Play 3 seconds to match";
        case State::monitoring:
            switch (monitor)
            {
                case Monitor::unity: return "Turn off Unity to match";
                case Monitor::delta: return "Turn off Delta to match";
                case Monitor::both: return "Turn off Unity and Delta to match";
                case Monitor::bypass: return "Enable limiter to match";
                case Monitor::settling: return "Play audio to resume";
            }
            break;
        case State::compensated: return "Turn off Auto Gain";
        case State::parallel: return "Set Mix to 100%";
        case State::aligned: return "On target";
        case State::atMinimum:
        case State::atMaximum:
        {
            const juce::String limit = proposal.state == State::atMinimum ? "Gain at minimum" : "Gain at maximum";
            return std::isfinite (latest.loudestShortTerm)
                ? "Max short term " + valueText::lufs (latest.loudestShortTerm) + "    " + limit : limit;
        }
        case State::ready:
        {
            auto text = valueText::signedDb (proposal.gainDb);
            if (proposal.limited) text += " (limit)";
            const auto peak = valueText::lufs (proposal.loudest);
            return "Max short term " + peak + "   " + juce::String::charToString (0x2192) + "   Gain " + text;
        }
    }
    return {};
}

void LoudnessPanel::paintSummary (juce::Graphics& g) const
{
    const auto dash = juce::String::charToString (0x2014);
    auto top = getLocalBounds().removeFromTop (30);
    // The maximum peak has the longest label and unit. Give it extra width at narrow sizes.
    const int width = std::min (top.getWidth() / 3, (top.getWidth() - 180) / 2);
    auto pair = [&] (juce::Rectangle<int> row, const juce::String& label, const juce::String& value) {
        g.setFont (staple::readoutLabelFont());
        g.setColour (colour::text3);
        g.drawText (label, row.removeFromLeft (staple::textWidth (staple::readoutLabelFont(), label) + 10), juce::Justification::centredLeft, false);
        g.setColour (colour::text1);
        g.setFont (staple::readoutValueFont());
        g.drawText (value, row, juce::Justification::centredLeft, false);
    };
    const auto time = static_cast<int> (latest.seconds);
    const auto elapsed = juce::String (time / 60).paddedLeft ('0', 2) + ":" + juce::String (time % 60).paddedLeft ('0', 2);
    pair (top.removeFromLeft (width), "Measured", elapsed);
    pair (top.removeFromLeft (width), "Range", latest.rangeReady ? juce::String (latest.range, 1) + " LU" : dash);
    pair (top, "Max true peak", latest.truePeak > 0 ? juce::String (juce::Decibels::gainToDecibels (latest.truePeak), 1) + " dBTP" : dash);
    if (! targetChip || ! accessory) return;
    auto row = getLocalBounds().removeFromBottom (30).withLeft (scaleButton->getRight() + 8).withRight (targetChip->getX() - 8);
    g.setColour (colour::text2);
    g.setFont (staple::readoutLabelFont());
    if (wrapProposal() || row.getWidth() > 290)
        g.drawText ("Target", row.removeFromRight (44), juce::Justification::centredRight, false);
    // The tabs already identify a listening hold. Keep recovery instructions
    // available on Target, Match and the accessible description of the meters.
    if (monitoring() && (monitor == Monitor::unity || monitor == Monitor::delta || monitor == Monitor::both)) return;
    if (wrapProposal())
        row = getLocalBounds().removeFromBottom (60).removeFromTop (30).withLeft (bars->getX());
    g.drawText (matchPreview(), row, juce::Justification::centred, false);
}

void LoudnessPanel::paint (juce::Graphics& g)
{
    if (spacious())
    {
        paintSummary (g);
        g.setFont (staple::capsLabelFont());
        g.setColour (colour::text3);
        g.drawText ("LUFS", numberBox.translated (0, -24), juce::Justification::centred, false);
    }
    // The number: the chosen reading, coloured against the Target.
    g.setFont (staple::font (numberSize, staple::Weight::semiBold));
    g.setColour (colourOf (shownLufs()));
    g.drawText (numberText(), numberBox, lying() && ! spacious() ? juce::Justification::centredLeft : juce::Justification::centred, false);
}

} // namespace plugkit::ui
