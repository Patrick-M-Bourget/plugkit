#pragma once

#include "eq/EqDisplay.h"
#include "staple/controls/SegmentedSwitch.h"
#include "plugkit/ShapeDesign.h"
#include "staple/Help.h"
#include "staple/controls/IconButton.h"

namespace plugkit::ui::detector
{
// Compact compressors keep the same audition target without the view switch.
// Return the remaining space for controls specific to the selected view.
inline juce::Rectangle<int> layOutToolbar (juce::Rectangle<int> row, staple::SegmentedSwitch& views,
                                            staple::IconButton& listen)
{
    if (views.isVisible())
    {
        const int width = views.idealWidth();
        views.setBounds (row.removeFromLeft (width).withSizeKeepingCentre (width, views.height));
        row.removeFromLeft (8);
    }
    listen.setBounds (row.removeFromLeft (24));
    return row;
}

inline void configureDisplay (eq::EqDisplay& display)
{
    display.cardDuringDrag = true;
    display.setHasFocusOutline (true);
    display.setDisplayHelp ("Drag a node to activate and adjust it. Hover for controls or focus a node and press Return.", "Detector");
}

// Only the filtered key belongs behind the detector curve. A control study
// without an analysis source should still expose the same editable nodes.
inline AnalyzerSettings filteredKey (bool hasSource = true)
{
    AnalyzerSettings settings;
    settings.showPreEq = settings.showSidechain = settings.peakHold = false;
    settings.showPostEq = hasSource;
    return settings;
}

// Keep the real compressor and its isolated Gallery study on the same fixed filters.
inline void configureCompressorBands (eq::BandParameters& bands, juce::RangedAudioParameter& low,
                                      juce::RangedAudioParameter& middle, juce::RangedAudioParameter& high,
                                      juce::RangedAudioParameter& shape)
{
    bands.setFixed (1, { .shape = Shape::LowCut, .q = butterworthQ });
    bands.setFixed (2, { .shape = Shape::Bell });
    bands.setFixed (3, { .shape = Shape::HighCut, .q = butterworthQ });
    bands.setFixedName (1, "Low Cut");
    bands.setFixedName (2, "Free Band");
    bands.setFixedName (3, "High Cut");
    bands.setDetector (1, low);
    bands.setDetector (2, middle, &shape);
    bands.setDetector (3, high);
}

// Source and filter switches latch. Detector audition lasts only while held.
inline void configureSwitch (staple::IconButton& button, bool latching)
{
    button.setTitle (button.getName());
    button.setClickingTogglesState (latching);
    button.setWantsKeyboardFocus (true);
    button.setLitColour (button.getIcon() == staple::Icon::headphones ? staple::tokens::colour::anSc
                                                                    : staple::tokens::colour::curveMain);
}

inline void updateAuditionHelp (staple::IconButton& button)
{
    const auto& properties = button.getProperties();
    const int status = properties["plugkitAuditionStatus"];
    const auto text = status == 2 ? juce::String ("Enable the sidechain in your DAW or select Internal to listen.")
                    : status == 1 ? juce::String ("Turn off Global Bypass to listen.")
                    : button.getToggleState() ? juce::String ("Listening to the key. Release to return to the mix. Escape cancels a Space hold.")
                                              : properties["plugkitAuditionHelp"].toString();
    staple::setLiveHelp (button, text, button.getName());
}

inline void configureAudition (staple::IconButton& button, std::function<void (bool)> listen,
                               const juce::String& help = "Hold to hear the detector. Release to return to the mix. With focus, hold Space.")
{
    configureSwitch (button, false);
    button.setSpaceHoldEnabled (true);
    button.getProperties().set ("plugkitAuditionHelp", help);
    updateAuditionHelp (button);
    button.onStateChange = [&button, onListen = std::move (listen)] {
        const bool held = button.getState() == juce::Button::buttonDown;
        if (held == button.getToggleState()) return;
        button.setToggleState (held, juce::dontSendNotification);
        updateAuditionHelp (button);
        onListen (held);
    };
}

// A silent, connected sidechain remains a valid source. Only the host bus layout
// determines availability. Callers also clear any held processor request on false.
inline bool updateAuditionAvailability (staple::IconButton& button, bool bypassed, bool missingKey)
{
    auto& properties = button.getProperties();
    const bool available = ! bypassed && ! missingKey;
    button.setEnabled (available);
    if (properties.set ("plugkitAuditionStatus", missingKey ? 2 : bypassed ? 1 : 0))
        updateAuditionHelp (button);
    return available;
}

// Key Listen is a hold. End the physical press as well as its highlight, so
// changing view or a cancelled processor request cannot restart the audition.
inline void releaseAudition (staple::IconButton& button)
{
    if (button.isDown()) button.setState (juce::Button::buttonNormal);
}

// A preset or view change can end a hold before the physical release.
// Leave Space captured until key-up so repeat cannot re-enter audition.
inline void showAudition (staple::IconButton& button, bool listening)
{
    if (! listening) releaseAudition (button);
    if (button.getToggleState() != listening)
    {
        button.setToggleState (listening, juce::dontSendNotification);
        updateAuditionHelp (button);
    }
}

inline bool syncAudition (staple::IconButton& button, bool bypassed, bool missingKey, bool held)
{
    const bool available = updateAuditionAvailability (button, bypassed, missingKey);
    const bool listening = available && button.isShowing() && held;
    showAudition (button, listening);
    return listening;
}
} // namespace plugkit::ui::detector
