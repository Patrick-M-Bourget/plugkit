#include "plugkit/ui/EditorShell.h"
#include "LimiterDisplay.h"
#include "PluginFooter.h"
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

LimiterDisplay::LimiterDisplay (PeakHistoryGraph& plot, juce::RangedAudioParameter& ceilingDb, Monitor callbacks)
    : EditorTick::Client (static_cast<juce::Component&> (*this)),
      monitor (std::move (callbacks)), peaks (plot), ceiling (ceilingDb),
      speed ("Display Speed", plugkit::ui::PeakHistoryGraph::speedNames(), [this] { return static_cast<int> (peaks.speed()); },
             [this] (int index) { peaks.setSpeed (static_cast<plugkit::ui::PeakHistoryGraph::Speed> (index)); }, "Display: ")
{
    setName ("LimiterDisplay");
    addAndMakeVisible (peaks);
    addAndMakeVisible (ceiling);
    staple::setHelp (ceiling, "Drag down to leave more headroom; the output never goes above this line.", "Ceiling");
    ceiling.setGraphTop (static_cast<float> (ceilingRoom));
    // One combined waveform (Pat, Dec 13, as Pro-L 2's): the louder channel rising from the bottom, what the limiter took
    // off hanging from the top with a tag on each half-second's deepest, and the Short-term loudness as an orange line,
    // with one Ceiling Line across it.
    peaks.setLayout (plugkit::ui::PeakHistoryGraph::Layout::combined);
    ceiling.setCombined (true);

    // Unity: hear the limiting at the level that went in. Delta: hear only what it takes away.
    // What each does shows in the help strip under the footer (staple::setHelp).
    for (auto [pill, help] : { std::pair { &unity, "Hear it at the level it went in, to judge the sound, not the loudness" },
                               std::pair { &delta, "Hear only what the limiter takes away" } })
    {
        pill->setCompact (std::nullopt);
        staple::setHelp (*pill, help, pill->getButtonText());
        addAndMakeVisible (*pill);
    }
    unity.setClickingTogglesState (true);
    delta.setClickingTogglesState (true);
    unity.setToggleState (monitor.unityOn(), juce::dontSendNotification);
    delta.setToggleState (monitor.deltaOn(), juce::dontSendNotification);
    unity.onClick = [this] { monitor.setUnity (unity.getToggleState()); };
    delta.onClick = [this] {
        monitor.setDelta (delta.getToggleState());
        peaks.setDelta (delta.getToggleState());
    };

    staple::setHelp (speed, "How fast the history scrolls by", "Display Speed");
    addAndMakeVisible (speed);

    // Tab, as the eye goes: the top bar left to right, then the Ceiling Line.
    int order = 0;
    for (juce::Component* c : { static_cast<juce::Component*> (&unity), static_cast<juce::Component*> (&delta),
                                static_cast<juce::Component*> (&speed), static_cast<juce::Component*> (&ceiling) })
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

void LimiterDisplay::tick (double)
{
    // A load or a Preset turns Unity and Delta off (PluginProcessor's migrate): the pills follow.
    if (unity.getToggleState() != monitor.unityOn())
        unity.setToggleState (monitor.unityOn(), juce::dontSendNotification);
    if (delta.getToggleState() != monitor.deltaOn())
        delta.setToggleState (monitor.deltaOn(), juce::dontSendNotification);
    if (peaks.delta() != monitor.deltaOn())
        peaks.setDelta (monitor.deltaOn());
    if (const bool mono = monitor.mono(); peaks.mono() != mono)
        peaks.setMono (mono);

}

juce::Rectangle<int> LimiterDisplay::topBar() const
{
    return { 0, topBarTop, getWidth(), PillButton::compactHeight };
}

void LimiterDisplay::attachFooter (PluginFooter& footer, staple::PillButton& loudness)
{
    footer.addLeft (unity, [this] { return unity.idealWidth(); });
    footer.addLeft (delta, [this] { return delta.idealWidth(); });
    speed.setChevron (staple::TextChip::Chevron { .icon = staple::Icon::chevronUp });
    footer.addLeft (speed, [] { return 128; });
    footer.addLeft (loudness, [&loudness] { return loudness.idealWidth(); });
    resized();
}

void LimiterDisplay::resized()
{
    if (unity.getParentComponent() != this)
    {
        peaks.setBounds (getLocalBounds().withTrimmedTop (ceilingRoom + topBarTop));
        ceiling.setBounds (getLocalBounds().withTrimmedTop (topBarTop));
        return;
    }
    const auto bar = topBar().reduced (topBarSide, 0);
    // The pills after the State Light, its gap after the longest word it can show ("24.0 dB"), so they stay put as it
    // changes.
    const int word = std::max (staple::textWidth (staple::capsLabelFont(), "CLEAR"), staple::textWidth (staple::readoutValueFont(), "24.0 dB"));
    int x = bar.getX() + staple::stateLightWordInset + word + pillGap * 2;
    for (auto* pill : { &unity, &delta })
    {
        pill->setBounds (x, bar.getY(), pill->idealWidth(), PillButton::compactHeight);
        x += pill->idealWidth() + pillGap;
    }
    const int speedWidth = speed.getIdealWidth();
    speed.setBounds (bar.getRight() - speedWidth, bar.getY(), speedWidth, PillButton::compactHeight);

    // The graph fills the display, as eq1's and gate1's do, the top bar over it, with room for the Ceiling Line's pill at
    // the top.
    auto graphArea = getLocalBounds().withTrimmedTop (bar.getBottom() + 6 + ceilingRoom);
    peaks.setBounds (graphArea);
    ceiling.setBounds (graphArea.withTop (graphArea.getY() - ceilingRoom));
}

void LimiterDisplay::paintOverChildren (juce::Graphics& g)
{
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
