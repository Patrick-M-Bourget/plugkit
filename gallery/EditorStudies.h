#pragma once

// Shared layout and signal bindings for linked and standalone editor studies.
#include "PageBuilders.h"
#include "EditorPreview.h"
#include "StereoOutput.h"

namespace gallery::catalogue
{
// The simulated product studies share the production header, footer, help and scaling.
constexpr int shellWidth (int width) { return width + 2 * staple::tokens::layout::outerPadding; }
constexpr int shellHeight (int height)
{
    namespace layout = staple::tokens::layout;
    return height + 2 * (layout::outerPadding + layout::gap) + layout::headerHeight + layout::footerHeight
           + plugkit::ui::EditorShell::helpGap + plugkit::ui::HelpStrip::openHeight;
}

using StudyFrame = preview::EditorFrame<preview::PreviewShell>;
plugkit::ui::EditHistory& studyEdits (PageContext& page, Specimen& s);
StudyFrame& studyFrame (PageContext& page, Specimen& s, const juce::String& name);
StudyFrame& mountStudy (PageContext& page, Specimen& s, const juce::String& name, preview::StereoOutput* levels = nullptr);
void fitStudy (Specimen& s, StudyFrame& frame, int width, int height);
void fitLinkedStudy (Specimen& s, int width, int height);
void studyMeter (Specimen& s, int width, int bottom, preview::StereoOutput& levels, juce::RangedAudioParameter& listen);
void followKeyAvailability (PageContext& page, Specimen& s, staple::IconButton& button,
                            const char* source, juce::RangedAudioParameter& listen);
} // namespace gallery::catalogue
