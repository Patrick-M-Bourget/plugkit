#include "plugkit/ui/EditorShell.h"
#include "LimiterDisplay.h"
#include "LoudnessPanel.h"
#include "PluginFooter.h"
#include "ShowMenu.h"
#include "staple/LookAndFeel.h"

#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Painting.h"
#include "plugkit/ui/staple/Tokens.h"

#include <algorithm>
#include <cmath>

namespace plugkit::ui
{

namespace colour = staple::tokens::colour;

static constexpr int monitorSide = staple::tokens::footer::itemHeight;

LimiterDisplay::~LimiterDisplay() { removeChildComponent (&peaks); }

LimiterDisplay::LimiterDisplay (PeakHistoryGraph& plot, juce::RangedAudioParameter& ceilingDb, Monitor callbacks, LoudnessPanel* panel)
    : EditorTick::Client (static_cast<juce::Component&> (*this)),
      monitor (std::move (callbacks)), programme (panel),
      tabs ("View", panel ? juce::StringArray { "Level", "VU", "Loudness" } : juce::StringArray { "Level", "VU" },
            [this] (int view) { select (view); }), peaks (plot), ceiling (ceilingDb)
{
    setName ("LimiterDisplay");
    addAndMakeVisible (peaks);
    addChildComponent (vu);
    if (programme)
    {
        addChildComponent (programme);
        programme->setExplicitFocusOrder (7);
    }
    tabs.setRefined (true);
    tabs.setChosen (0);
    addAndMakeVisible (tabs);
    staple::setHelp (tabs, programme ? "Level shows peaks, VU tracks average output and Loudness measures the programme."
                                      : "Level shows peak history and reduction. VU follows average output level.", "View");
    staple::setHelp (tabs.segment (0), "Follow the output and gain reduction. Hover over a hit to inspect it.", "Level");
    staple::setHelp (tabs.segment (1), "Compare average output levels. Choose a reference below the needles.", "VU");
    if (programme)
        staple::setHelp (tabs.segment (2), "Compare Integrated loudness with a target and inspect the last 30 seconds.", "Loudness");
    addAndMakeVisible (ceiling);
    staple::setHelp (ceiling, "Drag the line or value to set the peak limit. Shift for fine adjustment. Click the value or press Return to type.", "Ceiling");
    ceiling.setGraphTop (static_cast<float> (ceilingRoom));
    // Standalone displays keep the readout above the graph until the editor attaches OUT.
    peaks.setLayout (plugkit::ui::PeakHistoryGraph::Layout::combined);
    ceiling.setCombined (true);

    delta.setTitle ("Delta");
    delta.setIconSize (14.0f);
    delta.setClickingTogglesState (true);
    addAndMakeVisible (unity);
    addAndMakeVisible (delta);
    unity.setToggleState (monitor.unityOn(), juce::dontSendNotification);
    delta.setToggleState (monitor.deltaOn(), juce::dontSendNotification);
    peaks.setDelta (delta.getToggleState());
    updateMonitorHelp();
    unity.onClick = [this] {
        monitor.setUnity (unity.getToggleState());
        updateMonitorHelp();
    };
    delta.onClick = [this] {
        monitor.setDelta (delta.getToggleState());
        peaks.setDelta (delta.getToggleState());
        updateMonitorHelp();
    };

    preferences.setButtonText ("Display");
    preferences.setTextIsValue (false);
    preferences.setOpen (false);
    preferences.onClick = [this] {
        preferences.setOpen (true);
        showMenu (displayMenu(), preferences, juce::PopupMenu::Options().withTargetComponent (&preferences),
                  [safe = SafePointer<LimiterDisplay> (this)] (int) { if (safe) safe->preferences.setOpen (false); });
    };
    addAndMakeVisible (preferences);
    updateHistoryHelp();

    // Tab, as the eye goes: the top bar left to right, then the Ceiling Line.
    int order = 0;
    for (juce::Component* c : { static_cast<juce::Component*> (&unity), static_cast<juce::Component*> (&delta),
                                static_cast<juce::Component*> (&preferences), static_cast<juce::Component*> (&tabs), static_cast<juce::Component*> (&ceiling), static_cast<juce::Component*> (&vu) })
        c->setExplicitFocusOrder (++order);
    setGainReduction (0.0);
    tick (0.0);
}

juce::String LimiterDisplay::stateTextFor (double gainReductionDb)
{
    if (! (gainReductionDb >= clearBelowDb))
        return "Clear";
    return valueText::signedDb (gainReductionDb, { .decimals = 1, .plus = false });
}

void LimiterDisplay::select (int view)
{
    const int previous = tabs.chosen();
    setView (view);
    if (tabs.chosen() != previous && onViewChanged) onViewChanged (tabs.chosen());
}

void LimiterDisplay::setView (int view)
{
    if (! juce::isPositiveAndBelow (view, programme ? 3 : 2) || view == tabs.chosen()) return;
    // Session restore can switch views while a child of the old view has focus.
    const bool leavingControl = (view != 1 && vu.hasKeyboardFocus (true))
                             || (view != 2 && programme && programme->hasKeyboardFocus (true));
    tabs.setChosen (view);
    if (leavingControl && tabs.isShowing()) tabs.segment (view).grabKeyboardFocus();
    peaks.setVisible (view == 0);
    vu.setVisible (view == 1);
    if (programme) programme->setVisible (view == 2);
    ceiling.showLine (view == 0);
    repaint();
}

void LimiterDisplay::setGainReduction (double db)
{
    if (EditorShell::signalActivity (*this) <= 0) db = 0;
    const auto text = stateTextFor (db);
    if (text == state)
        return;
    state = text;
    limiting = db >= clearBelowDb;
    repaint (topBar());
}

bool LimiterDisplay::sharesTargetRow() const
{
    return programme && out && getWidth() - tabs.getRight() >= LoudnessPanel::targetWidth + 32;
}

juce::Rectangle<int> LimiterDisplay::loudnessBounds() const
{
    const int start = tabs.getRight() + 16;
    const bool target = tabs.chosen() == 2 && sharesTargetRow();
    const int end = target ? programme->getRight() - LoudnessPanel::targetWidth - pillGap
                  : out ? getWidth() : juce::roundToInt (ceiling.pillBounds().getX()) - pillGap;
    // In Compact the whole tab row is spoken for. Keep the hold indication
    // on the free right end of the Integrated row without moving the plot.
    if (target && end - start < 100)
    {
        const auto number = programme->numberArea();
        return { programme->getRight() - 220, programme->getY() + number.getY(), 220, number.getHeight() };
    }
    return { start, tabs.getY(), std::max (0, end - start), tabs.getHeight() };
}

void LimiterDisplay::setLoudness (double shortTerm, double integrated, bool held, bool monitoring)
{
    const bool active = EditorShell::signalActivity (*this) > 0.0f;
    const auto reading = [active] (double lufs) {
        return active && std::isfinite (lufs) ? valueText::lufs (lufs) : juce::String::charToString (0x2014) + " LUFS";
    };
    const auto nextShort = reading (shortTerm), nextIntegrated = reading (integrated);
    juce::String status, audibleMode;
    using Mode = LoudnessPanel::Monitor;
    if (! held && programme) programme->setMonitor (Mode::none);
    if (held)
    {
        // Unity and Delta can change independently while the readings stay frozen.
        // Use the actual power switch, not the animation, to identify a bypass hold.
        auto* shell = findParentComponentOfClass<EditorShell>();
        const bool unityOn = monitor.unityOn(), deltaOn = monitor.deltaOn();
        const auto mode = shell && shell->header().globalBypass().isBypassed() ? Mode::bypass
                        : unityOn && deltaOn ? Mode::both
                        : unityOn ? Mode::unity : deltaOn ? Mode::delta : monitoring ? Mode::settling : Mode::none;
        if (programme) programme->setMonitor (mode);
        if (active && mode != Mode::bypass)
        {
            status = mode != Mode::none ? "LUFS held" : "LUFS paused";
            if (unityOn || deltaOn)
                audibleMode = (unityOn && deltaOn ? "Unity + Delta" : unityOn ? "Unity" : "Delta") + juce::String::fromUTF8 (" · ");
        }
    }
    const auto detail = audibleMode + status;
    if (tabs.getDescription() != detail || holdText != status)
    {
        tabs.setDescription (detail);
        holdText = status;
        repaint (loudnessBounds());
    }
    // Preserve the numerical readings for screen readers without animating
    // a second set of meters between the tabs and the editable Ceiling.
    const auto readings = "Short Term " + nextShort + ", Integrated " + nextIntegrated;
    const auto description = (peaks.speed() == PeakHistoryGraph::Speed::off ? juce::String ("History speed is Off. ") : juce::String())
                           + (held ? "Held readings. " + readings : readings) + (detail.isEmpty() ? juce::String() : ". " + detail);
    if (peaks.getDescription() != description) peaks.setDescription (description);
}

void LimiterDisplay::paintHold (juce::Graphics& g) const
{
    if (holdText.isEmpty()) return;
    g.setFont (staple::readoutLabelFont());
    g.setColour (colour::text2);
    const auto details = tabs.getDescription();
    const auto caption = tabs.chosen() == 2 && staple::textWidth (staple::readoutLabelFont(), details) <= loudnessBounds().getWidth()
                       ? details : holdText;
    const auto bounds = loudnessBounds();
    g.drawText (caption, bounds, bounds.getY() == tabs.getY() ? juce::Justification::centredLeft : juce::Justification::centredRight, false);
}

void LimiterDisplay::updateHistoryHelp()
{
    const bool stopped = peaks.speed() == PeakHistoryGraph::Speed::off;
    staple::setHelp (peaks, stopped ? "History speed is Off. Choose a speed in Display to resume scrolling."
                                    : "Hover over a hit to inspect its peaks and reduction. Choose the history speed in Display.", "Level");
    preferences.setDescription (stopped ? "Level history speed is Off" : "");
}

void LimiterDisplay::setHistorySpeed (PeakHistoryGraph::Speed speed)
{
    // An asynchronous menu action can arrive after a session restored another tab.
    if (tabs.chosen() != 0) return;
    peaks.setSpeed (speed);
    updateHistoryHelp();
}

void LimiterDisplay::setOutputScale (int index)
{
    const auto scales = PeakMeter::standardScales();
    if (! juce::isPositiveAndBelow (index, static_cast<int> (scales.size()))) return;
    const auto& scale = scales[static_cast<size_t> (index)];
    if (scale.loudness) return;
    rangeIndex = index;
    if (out) out->setScale (scale);
}

juce::PopupMenu LimiterDisplay::displayMenu()
{
    juce::PopupMenu menu;
    SafePointer<LimiterDisplay> safe (this);
    if (tabs.chosen() == 0)
    {
        menu.addSectionHeader ("History speed");
        const auto names = PeakHistoryGraph::speedNames();
        for (int i = 0; i < names.size(); ++i)
        {
            const auto speed = static_cast<PeakHistoryGraph::Speed> (i);
            menu.addItem (names[i], true, speed == peaks.speed(), [safe, speed] { if (safe) safe->setHistorySpeed (speed); });
        }
    }
    if (tabs.chosen() == 2 && programme)
        menu.addItem ("Show Momentary", true, programme->showsMomentary(), [safe] {
            if (safe && safe->tabs.chosen() == 2 && safe->programme)
                safe->programme->setShowMomentary (! safe->programme->showsMomentary());
        });
    menu.addSectionHeader ("OUT scale");
    const auto scales = PeakMeter::standardScales();
    for (size_t i = 0; i < scales.size(); ++i)
        if (! scales[i].loudness)
        {
            const auto index = static_cast<int> (i);
            menu.addItem (scales[i].name, true, index == rangeIndex, [safe, index] { if (safe) safe->setOutputScale (index); });
        }
    return menu;
}

void LimiterDisplay::updateMonitorHelp()
{
    if (auto* footer = delta.findParentComponentOfClass<PluginFooter>())
        footer->outputReadout().setMonitorActive (unity.getToggleState());
    staple::setHelp (unity, unity.getToggleState() ? "Level compensation stays on after closing. Click again to turn it off before export."
                                                  : "Reduce louder output for comparison. Allow three seconds to settle. This holds LUFS readings.", "Unity");
    staple::setHelp (delta, delta.getToggleState() ? "Difference signal stays on after closing. Lower the volume and click again before export."
                                                  : "Hear the difference made by limiting, Inflate and Clip. This holds LUFS readings.", "Delta");
}

void LimiterDisplay::tick (double)
{
    // Preset recall can reset the listening modes without a click.
    if (unity.getToggleState() != monitor.unityOn() || delta.getToggleState() != monitor.deltaOn())
    {
        unity.setToggleState (monitor.unityOn(), juce::dontSendNotification);
        delta.setToggleState (monitor.deltaOn(), juce::dontSendNotification);
        updateMonitorHelp();
    }
    if (peaks.delta() != monitor.deltaOn())
        peaks.setDelta (monitor.deltaOn());
    if (const bool mono = monitor.mono(); peaks.mono() != mono)
        peaks.setMono (mono);

}

juce::Rectangle<int> LimiterDisplay::topBar() const
{
    return { 0, topBarTop, getWidth(), monitorSide };
}

void LimiterDisplay::attachFooter (PluginFooter& footer, PeakMeter& output)
{
    out = &output;
    staple::setHelp (ceiling, "Drag the OUT marker, value or Level line to set the peak limit. Shift for fine adjustment. Click the value or press Return to type.", "Ceiling");
    setOutputScale (rangeIndex);
    footer.outputPopover().setMonitorToggle (unity);
    footer.outputReadout().setMonitorActive (unity.getToggleState());
    footer.addLeft (delta, [] { return monitorSide; });
    footer.addLeft (preferences, [this] { return preferences.getIdealWidth(); });
    resized();
}

void LimiterDisplay::resized()
{
    const int rowY = unity.getParentComponent() != this ? topBarTop : topBar().getBottom() + 6;
    tabs.setBounds (juce::roundToInt (PeakHistoryGraph::labelsLeft), rowY, tabs.idealWidth(), staple::SegmentedSwitch::height);
    if (programme)
    {
        const bool share = sharesTargetRow();
        programme->setTargetHeaderHeight (share ? tabs.getHeight() : 0);
        programme->setBounds (getLocalBounds().withTrimmedTop (share ? rowY : rowY + ceilingRoom + 4).withTrimmedBottom (4).reduced (16, 0));
    }
    if (ceiling.getParentComponent() == this) ceiling.setBounds (getLocalBounds().withTrimmedTop (rowY));
    peaks.setBounds (getLocalBounds().withTrimmedTop (ceilingRoom + rowY));
    vu.setBounds (peaks.getBounds().reduced (6, 0));
    if (unity.getParentComponent() != this) return;

    const auto bar = topBar().reduced (topBarSide, 0);
    // The controls after the State Light, its gap after the longest word it can show ("24.0 dB"), so they stay put as it
    // changes.
    const int word = std::max (staple::textWidth (staple::capsLabelFont(), "CLEAR"), staple::textWidth (staple::readoutValueFont(), "24.0 dB"));
    int x = bar.getX() + staple::stateLightWordInset + word + pillGap * 2;
    unity.setBounds (x, bar.getY(), monitorSide, monitorSide);
    delta.setBounds (unity.getRight() + pillGap, bar.getY(), monitorSide, monitorSide);
    const int width = preferences.getIdealWidth();
    preferences.setBounds (bar.getRight() - width, bar.getY(), width, monitorSide);
}

void LimiterDisplay::paintOverChildren (juce::Graphics& g)
{
    EditorShell::paintSignal (*this, g, [&] { paintHold (g); });
    // The assembled editor has a dedicated GR meter and peak readout.
    if (unity.getParentComponent() != this || EditorShell::signalActivity (*this) <= 0) return;
    const auto bar = topBar().reduced (topBarSide, 0).toFloat();
    // The State Light: curve-main with the Gain Reduction as a reading ("2.4 dB", in eq1's readout look) while the limiter
    // takes something off, quiet with the word "Clear" while it takes nothing.
    const auto light = bar.withWidth (static_cast<float> (unity.getX()) - bar.getX());
    staple::paintStateLight (g, light, limiting ? staple::LookAndFeel::accent (*this, colour::curveMain) : colour::text4, limiting ? juce::String() : state);
    if (limiting)
    {
        g.setFont (staple::readoutValueFont());
        g.setColour (colour::text1);
        g.drawText (state, light.withTrimmedLeft (static_cast<float> (staple::stateLightWordInset)), juce::Justification::centredLeft, false);
    }
}

} // namespace plugkit::ui
