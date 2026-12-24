#include "LoudnessPanel.h"

#include "Accessibility.h"
#include "LoudnessMeter.h"
#include "MeterNumber.h"
#include "plugkit/LoudnessTargets.h"
#include "ValueText.h"
#include "staple/Fonts.h"
#include "staple/Help.h"
#include "staple/LookAndFeel.h"
#include "staple/controls/HandlePainting.h"

#include <algorithm>
#include <cmath>

namespace plugkit::ui
{
namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;
constexpr int sideLayoutWidth = 660;
constexpr float handleRadius = 4.0f;
const auto dash = juce::String::charToString (0x2014);

juce::String elapsed (int seconds)
{
    const auto two = [] (int n) { return juce::String (n).paddedLeft ('0', 2); };
    return (seconds >= 3600 ? juce::String (seconds / 3600) + ":" : juce::String())
         + two ((seconds / 60) % 60) + ":" + two (seconds % 60);
}
} // namespace

// A single accessible image for the measurement. Keyboard target editing uses
// the same selector and numeric field as pointer entry.
class LoudnessPanel::Bars final : public juce::Component
{
public:
    explicit Bars (LoudnessPanel& p) : panel (p)
    {
        setName ("Loudness");
        setTitle ("Loudness");
        setInterceptsMouseClicks (false, false);
    }

private:
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return accessibility::handler (*this, juce::AccessibilityRole::image, [this] {
            auto text = LoudnessMeter::describe (panel.latest, false);
            text += " Measured " + juce::String (static_cast<int> (panel.latest.seconds)) + " seconds. ";
            if (std::isfinite (panel.target())) text += "Target " + valueText::lufs (panel.target()) + ". " + panel.differenceText();
            if (panel.monitoring()) text += " Measurement held.";
            else if (panel.paused) text += " Measurement paused.";
            return text;
        });
    }

    LoudnessPanel& panel;
};

LoudnessPanel::LoudnessPanel (LoudnessSource& s)
    : EditorTick::Client (static_cast<juce::Component&> (*this)), source (s), bars (std::make_unique<Bars> (*this))
{
    setName ("Loudness Panel");
    setTitle ("Loudness");
    setFocusContainerType (FocusContainerType::focusContainer);
    getProperties().set ("plugkitLiveHelp", true);
    addAndMakeVisible (*bars);
    pause.getProperties().set ("plugkitLiveHelp", true);
    pause.setClickingTogglesState (true);
    pause.onClick = [this] {
        source.pauseLoudness (pause.getToggleState());
        followPause();
        wake();
    };
    restart.onClick = [this] {
        source.restartLoudness();
        wake();
    };
    staple::setHelp (restart, "Start a fresh pass for Integrated, Range, Max true peak and loudness history.", "Restart");
    addChildComponent (pause);
    pause.setVisible (source.canPauseLoudness());
    addAndMakeVisible (restart);
    tick (0.0);
}

LoudnessPanel::~LoudnessPanel() = default;

void LoudnessPanel::setTargetChip (juce::Component* chip)
{
    if (targetChip) removeChildComponent (targetChip.getComponent());
    targetChip = chip;
    if (targetChip) addAndMakeVisible (chip);
    resized();
}

void LoudnessPanel::setAccessory (juce::Component* editor)
{
    if (accessory) removeChildComponent (accessory.getComponent());
    accessory = editor;
    if (accessory) addChildComponent (editor);
    resized();
}

void LoudnessPanel::setMonitor (Monitor mode)
{
    if (monitor == mode) return;
    monitor = mode;
    followPause();
}

void LoudnessPanel::setShowMomentary (bool show)
{
    if (momentary == show) return;
    momentary = show;
    repaint();
    if (onMomentaryChanged) onMomentaryChanged (show);
}

void LoudnessPanel::followPause()
{
    paused = source.loudnessPaused();
    const juce::String action = monitoring() ? "Measurement held" : paused ? "Resume" : "Pause";
    if (pause.getTitle() == action && staple::helpTextOf (pause).isNotEmpty()) return;
    pause.setEnabled (! monitoring());
    pause.setToggleState (paused && ! monitoring(), juce::dontSendNotification);
    pause.setIcon (paused && ! monitoring() ? staple::Icon::play : staple::Icon::pause);
    pause.setTitle (action);
    staple::setHelp (pause, monitoring() ? "Measurement is held while monitoring."
                          : paused ? "Continue measuring from the held readings."
                                   : "Hold the programme readings while audio continues.", action);
    repaint();
}

void LoudnessPanel::updateHelp()
{
    using Gain = LoudnessSource::GainState;
    const auto advice = [&]() -> const char* {
        if (monitoring()) return "Measurement held. Turn off listening modes and bypass, then play audio to continue.";
        if (source.settingsChangedDuringPass())
            return "This pass includes different processing settings. Restart and play the track from the beginning to check the result.";
        if (! std::isfinite (shownLufs())) return paused ? "Resume and play audio to start measuring." : "Play the track from the start to measure Integrated loudness.";
        if (std::isfinite (target()))
        {
            const double delta = differenceLu();
            const auto gain = source.loudnessGainState();
            if (delta > 0 && gain == Gain::minimum)
                return "Above target with Gain at zero. Lower In if needed, then restart and measure the whole track.";
            if (delta < 0 && gain == Gain::maximum)
                return "Below target with Gain at maximum. Check the input level and listen for excessive limiting.";
            if (gain != Gain::unavailable && std::abs (delta) > 0)
                return delta > 0 ? "Above target. Try lowering Gain and measure a fresh pass."
                                              : "Below target. Raise Gain by ear while watching GR, then measure a fresh pass.";
        }
        return "Integrated covers the measured pass. Hover to inspect Short Term. Drag the target line to change the reference only.";
    }();
    if (staple::helpTextOf (*this) != advice) staple::setHelp (*this, advice, "Loudness");
}

void LoudnessPanel::tick (double)
{
    followPause();
    const auto next = source.readLoudness();
    const double reference = source.loudnessTargetLufs();
    const bool referenceChanged = ! juce::exactlyEqual (reference, targetLufs);
    const bool useEditor = customTarget && customTarget();
    if (referenceChanged) cancelDrag();
    // Each completed history step advances seconds. Peak updates may arrive between steps.
    moving = referenceChanged || useEditor != custom || ! juce::exactlyEqual (next.seconds, latest.seconds)
        || ! juce::exactlyEqual (next.truePeak, latest.truePeak) || ! juce::exactlyEqual (next.integrated, latest.integrated)
        || ! juce::exactlyEqual (next.shortTerm, latest.shortTerm) || ! juce::exactlyEqual (next.momentary, latest.momentary)
        || ! juce::exactlyEqual (next.range, latest.range) || next.rangeReady != latest.rangeReady;
    if (moving)
    {
        latest = next;
        targetLufs = reference;
    }
    updateHelp();
    if (! moving) return;
    if (useEditor != custom) resized();
    if (auto* handler = bars->getAccessibilityHandler())
        handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
    repaint();
}

juce::String LoudnessPanel::numberText() const
{
    return std::isfinite (shownLufs()) ? meterNumberText (shownLufs()) : dash;
}

double LoudnessPanel::differenceLu() const
{
    // Compare the numbers the user sees, including the last 0.1 LU.
    return (std::round (shownLufs() * 10.0) - std::round (target() * 10.0)) / 10.0;
}

juce::String LoudnessPanel::differenceText() const
{
    if (! std::isfinite (shownLufs())) return "Waiting for audio";
    if (! std::isfinite (target())) return {};
    const double difference = differenceLu();
    if (std::abs (difference) < 0.05) return "On target";
    return valueText::lu (std::abs (difference)) + (difference > 0.0 ? " above" : " below");
}

// Stable intervals. Only choosing a different target can move the scale.
// During a gesture the original scale remains fixed until release.
double LoudnessPanel::topLufs() const
{
    return 0.0;
}

double LoudnessPanel::bottomLufs() const
{
    if (! std::isfinite (targetLufs)) return -36.0;
    return std::min (-24.0, std::floor ((targetLufs - 6.0) / 6.0) * 6.0);
}

double LoudnessPanel::position (double lufs) const
{
    if (! std::isfinite (lufs)) return 0.0;
    return std::clamp ((lufs - bottomLufs()) / (topLufs() - bottomLufs()), 0.0, 1.0);
}

float LoudnessPanel::yAt (double lufs) const
{
    return static_cast<float> (plot.getBottom() - position (lufs) * plot.getHeight());
}

void LoudnessPanel::setTargetHeaderHeight (int height)
{
    if (headerHeight == height) return;
    headerHeight = height;
    resized();
}

void LoudnessPanel::resized()
{
    const bool wide = getWidth() >= sideLayoutWidth;
    auto body = getLocalBounds();
    auto controls = body.removeFromTop (headerHeight);
    if (headerHeight > 0) body.removeFromTop (6);
    auto lead = wide ? body.removeFromLeft (getWidth() / 4) : body.removeFromTop (54);
    if (wide) body.removeFromLeft (8);
    if (headerHeight == 0)
        controls = wide ? body.removeFromTop (30) : lead.removeFromRight (targetWidth).withSizeKeepingCentre (targetWidth, 28);
    custom = customTarget && customTarget();
    if (accessory)
    {
        if (! custom && accessory->hasKeyboardFocus (true) && targetChip && targetChip->isShowing()) targetChip->grabKeyboardFocus();
        accessory->setVisible (custom);
        if (custom)
        {
            accessory->setBounds (controls.removeFromRight (92));
            controls.removeFromRight (4);
        }
    }
    if (targetChip)
        targetChip->setBounds (controls.removeFromRight (custom ? targetWidth - 96 : targetWidth));

    statistics = body.removeFromBottom (42);
    auto clock = wide ? lead.removeFromBottom (42) : statistics.removeFromLeft (112);
    auto buttons = clock.withSizeKeepingCentre (pause.isVisible() ? 112 : 88, 24);
    if (pause.isVisible()) pause.setBounds (buttons.removeFromLeft (24));
    restart.setBounds (buttons.removeFromLeft (24));
    timeBox = buttons;
    if (wide)
    {
        numberBox = lead.withSizeKeepingCentre (lead.getWidth(), 42);
        comparison = numberBox.withY (numberBox.getBottom() + 4).withHeight (18);
    }
    else
    {
        numberBox = lead.removeFromLeft (getWidth() >= 460 ? 118 : 106).removeFromBottom (34);
        comparison = lead.removeFromBottom (34);
    }
    plot = body.withTrimmedRight (34).withTrimmedBottom (20).withTrimmedTop (7);
    bars->setBounds (plot);
    repaint();
}

void LoudnessPanel::paint (juce::Graphics& g)
{
    const bool wide = getWidth() >= sideLayoutWidth;
    const auto alignment = wide ? juce::Justification::centred : juce::Justification::centredLeft;
    g.setFont (staple::capsLabelFont());
    g.setColour (colour::text2);
    g.drawText ("INTEGRATED", numberBox.withY (numberBox.getY() - 18).withHeight (16), alignment, false);
    g.setFont (staple::font (wide ? size::loudnessValue * 1.4f : size::loudnessValue, staple::Weight::semiBold));
    g.setColour (colour::text1);
    g.drawText (numberText(), numberBox, alignment, false);
    const int digits = staple::textWidth (g.getCurrentFont(), numberText());
    g.setFont (staple::labelFont());
    g.setColour (colour::text2);
    const int unitsX = (wide ? numberBox.getCentreX() + digits / 2 : numberBox.getX() + digits) + 5;
    g.drawText ("LUFS", unitsX, numberBox.getCentreY() - 2, 34, 14, juce::Justification::centredLeft, false);
    g.drawText (differenceText(), comparison, alignment, false);
    g.setFont (staple::readoutValueFont());
    g.drawText (elapsed (static_cast<int> (latest.seconds)), timeBox, juce::Justification::centred, false);

    const auto metric = [&] (int i, const juce::String& name, const juce::String& value) {
        auto area = statistics.withX (statistics.getX() + i * statistics.getWidth() / 3).withWidth (statistics.getWidth() / 3);
        g.setFont (staple::readoutLabelFont());
        g.setColour (colour::text2);
        g.drawText (name, area.removeFromTop (18), juce::Justification::centred, false);
        g.setFont (staple::readoutValueFont());
        g.setColour (colour::text1);
        g.drawText (value, area.removeFromTop (18), juce::Justification::centred, false);
    };
    metric (0, "Short term", std::isfinite (latest.shortTerm) ? valueText::lufs (latest.shortTerm) : dash);
    metric (1, "Range", latest.rangeReady ? valueText::lu (latest.range) : dash);
    metric (2, "Max true peak", latest.truePeak > 0.0 ? valueText::ceiling (juce::Decibels::gainToDecibels (latest.truePeak), true) : dash);
    if (! plot.isEmpty()) paintHistory (g);
}

void LoudnessPanel::paintHistory (juce::Graphics& g)
{
    const auto accent = staple::LookAndFeel::accent (*this, colour::curveMain);
    const auto area = plot.toFloat();
    const auto x = area.getX(), end = area.getRight(), baseline = area.getBottom();
    const auto ink = colour::text1.withAlpha (0.075f);
    const bool hasTarget = std::isfinite (target());
    const auto line = yAt (target());
    g.setFont (staple::font (size::fs1));
    const int interval = plot.getHeight() < 100 ? 12 : 6;
    for (int level = static_cast<int> (topLufs()); level >= static_cast<int> (bottomLufs()); level -= interval)
    {
        const auto y = yAt (level);
        if (hasTarget && std::abs (line - y) < 14.0f) continue;
        g.setColour (ink);
        g.drawHorizontalLine (juce::roundToInt (y), x, end);
        g.setColour (colour::text3);
        g.drawText (juce::String (level), plot.getRight() + 5, juce::roundToInt (y) - 7, 29, 14, juce::Justification::centredLeft, false);
    }
    for (int i = 0; i < 3; ++i)
    {
        const int at = plot.getX() + i * plot.getWidth() / 3;
        g.setColour (ink);
        g.drawVerticalLine (at, area.getY(), baseline);
        g.setColour (colour::text3);
        g.drawText (juce::String (10 * i - 30) + " s", at - (i == 0 ? 0 : 16), plot.getBottom() + 2, 36, 14,
                    i == 0 ? juce::Justification::centredLeft : juce::Justification::centred, false);
    }

    const auto& history = latest.history;
    const float step = area.getWidth() / static_cast<float> (loudness::History::capacity - 1);
    const auto xAt = [&] (int index) { return end - static_cast<float> (history.size() - 1 - index) * step; };
    const auto trace = [&] (bool fast) {
        juce::Path stroke, fill;
        bool active = false;
        for (int i = 0; i < history.size(); ++i)
        {
            const auto point = history[i];
            const auto value = fast ? point.momentary : point.shortTerm;
            if (! std::isfinite (value))
            {
                active = false;
                continue;
            }
            const float at = xAt (i), y = yAt (value);
            if (! active)
            {
                stroke.startNewSubPath (at, y);
                fill.startNewSubPath (at, baseline);
            }
            else stroke.lineTo (at, y);
            fill.lineTo (at, y);
            active = true;
            if (! fast && (i + 1 == history.size() || ! std::isfinite (history[i + 1].shortTerm)))
            {
                fill.lineTo (at, baseline);
                fill.closeSubPath();
            }
        }
        if (! fast)
        {
            g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.23f), x, area.getY(),
                                                     accent.withAlpha (0.015f), x, baseline, false));
            g.fillPath (fill);
        }
        g.setColour (fast ? colour::text3 : accent);
        g.strokePath (stroke, juce::PathStrokeType (fast ? 1.0f : 1.55f, juce::PathStrokeType::curved));
    };
    if (momentary) trace (true);
    trace (false);
    fades.paint (g, *this, plot);

    const bool hot = dragValue || nearTarget (pointer);
    if (hasTarget)
    {
        g.setColour (hot ? colour::text1 : colour::text2);
        constexpr float dashes[] { 4.0f, 4.0f };
        g.drawDashedLine ({ x, line, end, line }, dashes, 2);
        g.drawText (meterNumberText (target()), plot.getRight() + 2, juce::roundToInt (line) - 7,
                    32, 14, juce::Justification::centredLeft, false);
        if (onTargetDrag)
            staple::handles::paint (g, { end - 12.0f, line }, { handleRadius, dragValue.has_value(), hot, 1.0f, colour::text1 });
    }
    // Even on target, keep the trace readable. Reserve the handle itself
    // and an active drag for target feedback.
    if (dragValue || (hot && pointer.x > end - 22.0f))
    {
        staple::handles::paintReadout (g, { std::clamp (pointer.x, x, end), line }, handleRadius, static_cast<float> (getWidth()),
                                       "Target", valueText::lufs (target()), this);
    }
    else if (area.contains (pointer))
    {
        const int ago = juce::roundToInt ((end - pointer.x) / step);
        const int index = history.size() - 1 - ago;
        if (index < 0) return;
        const auto point = history[index];
        const bool useMomentary = momentary && std::isfinite (point.momentary)
            && (! std::isfinite (point.shortTerm) || std::abs (pointer.y - yAt (point.momentary)) < std::abs (pointer.y - yAt (point.shortTerm)));
        const double value = useMomentary ? point.momentary : point.shortTerm;
        if (! std::isfinite (value)) return;
        const float at = xAt (index), y = yAt (value);
        g.setColour (colour::text3);
        g.drawVerticalLine (juce::roundToInt (at), area.getY(), baseline);
        g.setColour (useMomentary ? colour::text1 : accent);
        g.fillEllipse (at - 3.0f, y - 3.0f, 6.0f, 6.0f);
        const auto title = juce::String (useMomentary ? "Momentary  " : "Short term  ") + juce::String (ago * loudness::stepSeconds, 1) + " s ago";
        staple::handles::paintReadout (g, { at, y }, handleRadius, static_cast<float> (getWidth()), title, valueText::lufs (value), this);
    }
}

bool LoudnessPanel::nearTarget (juce::Point<float> point) const
{
    return onTargetDrag && std::isfinite (target()) && plot.toFloat().expanded (0.0f, 7.0f).contains (point)
        && std::abs (point.y - yAt (target())) <= 7.0f;
}

void LoudnessPanel::mouseMove (const juce::MouseEvent& event)
{
    pointer = event.position;
    setMouseCursor (nearTarget (pointer) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void LoudnessPanel::mouseExit (const juce::MouseEvent&)
{
    if (! dragValue) pointer = { -1, -1 };
    repaint();
}

void LoudnessPanel::mouseDown (const juce::MouseEvent& event)
{
    if (event.mods.isLeftButtonDown() && nearTarget (event.position))
    {
        pointer = event.position;
        dragValue = targetLufs;
        repaint();
    }
}

void LoudnessPanel::mouseDrag (const juce::MouseEvent& event)
{
    if (! dragValue || plot.isEmpty()) return;
    pointer = event.position;
    const double distance = event.position.y - event.getMouseDownPosition().toFloat().y;
    const auto change = distance * (topLufs() - bottomLufs()) / plot.getHeight();
    const double step = loudness::customLufsStep;
    const auto value = targetLufs - change * (event.mods.isShiftDown() ? 0.1 : 1.0);
    dragValue = std::clamp (std::round (value / step) * step, static_cast<double> (loudness::minCustomLufs),
                            static_cast<double> (loudness::maxCustomLufs));
    repaint();
}

void LoudnessPanel::mouseUp (const juce::MouseEvent& event)
{
    if (! dragValue) return;
    const auto value = *dragValue;
    cancelDrag();
    if (onTargetDrag && std::abs (value - targetLufs) > 0.05 && juce::exactlyEqual (source.loudnessTargetLufs(), targetLufs))
    {
        onTargetDrag (value);
        tick (0.0);
    }
    mouseMove (event);
}

void LoudnessPanel::cancelDrag()
{
    dragValue.reset();
    pointer = { -1, -1 };
    repaint();
}

bool LoudnessPanel::keyPressed (const juce::KeyPress& key)
{
    if (dragValue && key == juce::KeyPress::escapeKey)
    {
        cancelDrag();
        return true;
    }
    return false;
}

void LoudnessPanel::visibilityChanged()
{
    if (! isVisible()) cancelDrag();
}

} // namespace plugkit::ui
