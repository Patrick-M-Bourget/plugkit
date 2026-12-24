// New in plugkit, lifted from eq1's plugin/FooterBar.cpp (eq1 at dbb1127): its OutputReadout and outputReadoutText,
// taking Output Gain's silent bottom; listed in eq1#231.

#include "OutputReadout.h"

#include "ValueText.h"
#include "staple/Fonts.h"
#include "staple/LookAndFeel.h"
#include "staple/Tokens.h"

#include <algorithm>

#include <cmath>

namespace plugkit::ui
{

juce::String outputReadoutText (double db, double silentDb)
{
    const bool silent = ! std::isfinite (db) || db <= silentDb;
    return valueText::signedDb (silent ? -std::numeric_limits<double>::infinity() : db, { .plusAtZero = true });
}

OutputReadout::OutputReadout (bool input)
    : FooterReadout (input ? "Input" : "Output", input ? "IN" : "OUT",
                     input ? "Input: trim before processing" : "Output: trim after processing. Click for output controls"),
      isInput (input)
{
    setButtonText (outputReadoutText (0.0));
}

int OutputReadout::preferredWidth() const
{
    return std::max ({ staple::tokens::footer::outputWidth, idealWidthFor (getButtonText()),
                       widestIdealWidth ({ outputReadoutText (-99.9), outputReadoutText (99.9), outputReadoutText (-std::numeric_limits<double>::infinity()) }) });
}

void OutputReadout::setMonitorActive (bool active)
{
    if (! monitorSlot)
    {
        monitorSlot = true;
        setPadding (20.0f, 6.0f);
        if (auto* parent = getParentComponent()) parent->resized();
    }
    if (monitoring == active) return;
    monitoring = active;
    repaint();
}

void OutputReadout::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    FooterReadout::paintButton (g, highlighted, down);
    if (! monitoring) return;
    g.setColour (staple::LookAndFeel::accent (*this, staple::tokens::colour::curveMain));
    g.setFont (staple::font (staple::tokens::size::fs4, staple::Weight::semiBold));
    g.drawText ("=", getLocalBounds().removeFromLeft (20), juce::Justification::centred);
}

void OutputReadout::makeDraggable()
{
    outputGain().setArrowSteps (1.0, 0.1);
    if (isInput)
    {
        FooterReadout::makeDraggable ("Input Gain", "Input: Drag, scroll or use arrows. Shift for fine steps. Double-click or press Home for 0 dB. Click for input controls.");
        return;
    }
    FooterReadout::makeDraggable ("Output Gain", "Output: Drag, scroll or use arrows. Shift for fine steps. Double-click or press Home for 0 dB. Click for output controls.");
}

} // namespace plugkit::ui
