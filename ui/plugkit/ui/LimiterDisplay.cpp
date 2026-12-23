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

using staple::PillButton;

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
        staple::setHelp (tabs.segment (2), "Measure loudness and preview Gain before matching the target.", "Loudness");
    addAndMakeVisible (ceiling);
    staple::setHelp (ceiling, "Drag the line or value to set the peak limit. Shift for fine adjustment. Click the value or press Return to type.", "Ceiling");
    ceiling.setGraphTop (static_cast<float> (ceilingRoom));
    // One graph for both channels with a permanent, editable Ceiling readout above it.
    peaks.setLayout (plugkit::ui::PeakHistoryGraph::Layout::combined);
    ceiling.setCombined (true);

    for (auto* pill : { &unity, &delta })
    {
        pill->setCompact (std::nullopt);
        pill->setClickingTogglesState (true);
        addAndMakeVisible (*pill);
    }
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

    preferences.setChevron (staple::TextChip::footerChevron (10.0f));
    preferences.onClick = [this] {
        preferences.setOpen (true);
        showMenu (displayMenu(), preferences, juce::PopupMenu::Options().withTargetComponent (&preferences),
                  [safe = SafePointer<LimiterDisplay> (this)] (int) { if (safe) safe->preferences.setOpen (false); });
    };
    addAndMakeVisible (preferences);
    updateDisplayLabel();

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
    updateDisplayLabel();
    staple::setHelp (ceiling, view == 0 ? "Drag the line or value to set the peak limit. Shift for fine adjustment. Click the value or press Return to type."
                                       : "Drag the value to set the peak limit. Shift for fine adjustment. Click or press Return to type.", "Ceiling");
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

juce::Rectangle<int> LimiterDisplay::loudnessBounds() const
{
    const auto plot = peaks.plot().toNearestInt();
    const int end = juce::roundToInt (ceiling.pillBounds().getX()) - pillGap;
    const int start = std::max (tabs.getRight() + 16, plot.getX());
    return { start, ceiling.getY(), std::max (0, end - start), static_cast<int> (CeilingLine::pillHeight) };
}

void LimiterDisplay::setLoudness (double shortTerm, double integrated, bool held)
{
    const bool active = EditorShell::signalActivity (*this) > 0.0f;
    const auto reading = [active] (double lufs) {
        return active && std::isfinite (lufs) ? valueText::lufs (lufs) : juce::String::charToString (0x2014) + " LUFS";
    };
    const auto nextShort = reading (shortTerm), nextIntegrated = reading (integrated);
    juce::String status, audibleMode;
    if (held)
    {
        using Mode = LoudnessPanel::Monitor;
        // Unity and Delta can change independently while the readings stay frozen.
        // Use the actual power switch, not the animation, to identify a bypass hold.
        auto* shell = findParentComponentOfClass<EditorShell>();
        const bool unityOn = monitor.unityOn(), deltaOn = monitor.deltaOn();
        const auto mode = shell && shell->header().globalBypass().isBypassed() ? Mode::bypass
                        : unityOn && deltaOn ? Mode::both
                        : unityOn ? Mode::unity : deltaOn ? Mode::delta : Mode::settling;
        if (programme) programme->setMonitor (mode);
        if (active && mode != Mode::bypass)
        {
            status = unityOn || deltaOn || (programme && programme->monitoring()) ? "LUFS held" : "LUFS paused";
            if (unityOn || deltaOn)
                audibleMode = (unityOn && deltaOn ? "Unity + Delta" : unityOn ? "Unity" : "Delta") + juce::String::fromUTF8 (" · ");
        }
    }
    const auto detail = audibleMode + status;
    if (tabs.getDescription() != detail) tabs.setDescription (detail);
    if (holdText != status)
    {
        holdText = status;
        repaint (loudnessBounds());
    }
    // Preserve the numerical readings for screen readers without animating
    // a second set of meters between the tabs and the editable Ceiling.
    const auto readings = "Short Term " + nextShort + ", Integrated " + nextIntegrated;
    const auto description = holdText.isEmpty() ? readings : "Held readings. " + readings + ". " + detail;
    if (peaks.getDescription() != description) peaks.setDescription (description);
}

void LimiterDisplay::paintHold (juce::Graphics& g) const
{
    if (holdText.isEmpty()) return;
    // The two latching footer buttons already identify the audible signal.
    g.setFont (staple::readoutLabelFont());
    g.setColour (colour::text2);
    g.drawText (holdText, loudnessBounds(), juce::Justification::centredLeft, false);
}

void LimiterDisplay::updateDisplayLabel()
{
    preferences.setButtonText (tabs.chosen() == 0 && peaks.speed() == PeakHistoryGraph::Speed::off ? "Scroll Off" : "Display");
}

void LimiterDisplay::setHistorySpeed (PeakHistoryGraph::Speed speed)
{
    // An asynchronous menu action can arrive after a session restored another tab.
    if (tabs.chosen() != 0) return;
    peaks.setSpeed (speed);
    updateDisplayLabel();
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
    unity.setButtonText (unity.getToggleState() ? "Unity On" : "Unity");
    delta.setButtonText (delta.getToggleState() ? "Delta On" : "Delta");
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
    return { 0, topBarTop, getWidth(), PillButton::compactHeight };
}

// Reserve the active label so the next control stays under the pointer in both layouts.
static int monitorWidth (const PillButton& button)
{
    if (button.getToggleState()) return button.idealWidth();
    const auto font = staple::labelFont();
    return button.idealWidth() + staple::textWidth (font, button.getButtonText() + " On")
                               - staple::textWidth (font, button.getButtonText());
}

void LimiterDisplay::attachFooter (PluginFooter& footer, PeakMeter& output)
{
    out = &output;
    setOutputScale (rangeIndex);
    // Inline footer toggles have no pill border. Reserve the active text
    // plus the footer inset.
    const auto inlineWidth = [] (const PillButton& button) {
        const auto full = button.getButtonText() + (button.getToggleState() ? "" : " On");
        return staple::textWidth (staple::labelFont(), full) + staple::tokens::footer::inset;
    };
    footer.addLeft (unity, [this, inlineWidth] { return inlineWidth (unity); });
    footer.addLeft (delta, [this, inlineWidth] { return inlineWidth (delta); });
    footer.addLeft (preferences, [this] { return preferences.widestIdealWidth ({ "Display", "Scroll Off" }); });
    resized();
}

void LimiterDisplay::resized()
{
    const int rowY = unity.getParentComponent() != this ? topBarTop : topBar().getBottom() + 6;
    tabs.setBounds (juce::roundToInt (PeakHistoryGraph::labelsLeft), rowY, tabs.idealWidth(), staple::SegmentedSwitch::height);
    if (programme) programme->setBounds (getLocalBounds().withTrimmedTop (rowY + ceilingRoom).reduced (16, 4));
    ceiling.setBounds (getLocalBounds().withTrimmedTop (rowY));
    peaks.setBounds (getLocalBounds().withTrimmedTop (ceilingRoom + rowY));
    vu.setBounds (peaks.getBounds().reduced (6, 0));
    if (unity.getParentComponent() != this) return;

    const auto bar = topBar().reduced (topBarSide, 0);
    // The pills after the State Light, its gap after the longest word it can show ("24.0 dB"), so they stay put as it
    // changes.
    const int word = std::max (staple::textWidth (staple::capsLabelFont(), "CLEAR"), staple::textWidth (staple::readoutValueFont(), "24.0 dB"));
    int x = bar.getX() + staple::stateLightWordInset + word + pillGap * 2;
    for (auto* pill : { &unity, &delta })
    {
        pill->setBounds (x, bar.getY(), monitorWidth (*pill), PillButton::compactHeight);
        x += monitorWidth (*pill) + pillGap;
    }
    const int width = preferences.widestIdealWidth ({ "Display", "Scroll Off" });
    preferences.setBounds (bar.getRight() - width, bar.getY(), width, PillButton::compactHeight);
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
