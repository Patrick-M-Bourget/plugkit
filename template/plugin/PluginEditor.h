#pragma once

#include "PluginProcessor.h"
#include "plugkit/ui/EditorShell.h"
#include "plugkit/ui/PluginFooter.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace @NAME@
{

// PluginFooter reserves the edges for Input, Output and UI Scale. Add product selectors between them.
class Footer final : public plugkit::ui::PluginFooter
{
public:
    explicit Footer (PluginProcessor& processor);
};

// @PRODUCT@'s editor: plugkit's Editor Shell (the header, the Preset browser, A/B Compare, undo and redo, the UI Scale
// and the editor-wide keys) with the plugin's own body, empty for now, and its footer.
class PluginEditor final : public plugkit::ui::EditorShell
{
public:
    explicit PluginEditor (PluginProcessor& processor);

    // The body's area: what the plugin's own controls fill.
    juce::Component& body() { return bodyComponent; }
    Footer& footer() { return footerComponent; }

private:
    juce::Component bodyComponent;
    Footer footerComponent;
};

} // namespace @NAME@
