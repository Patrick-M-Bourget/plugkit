#pragma once

#include "PluginProcessor.h"
#include "plugkit/ui/EditorShell.h"
#include "plugkit/ui/PluginFooter.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace @NAME@
{

// The footer along the editor's bottom: plugkit's footer row (PluginFooter), with Global Bypass at the far left and,
// at the right, the Output readout, draggable as Output Gain, and the UI Scale menu. A choice the plugin shows in its
// footer goes in with addLeft as a plugkit::ui::FooterSelector; once the body has an advanced row, a
// plugkit::ui::FooterAdvanced that opens it goes in with addRight. It reads the processor on the editor's tick.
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

protected:
    void layOutBody (juce::Rectangle<int> area) override;

private:
    juce::Component bodyComponent;
    Footer footerComponent;
};

} // namespace @NAME@
