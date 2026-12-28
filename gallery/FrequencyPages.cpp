#include "EditorStudies.h"

#include "EqPreview.h"
#include "plugkit/ui/AnalyzerPopover.h"
#include "plugkit/ui/NoiseView.h"
#include "plugkit/ui/OutputMeter.h"
#include "plugkit/ui/PluginFooter.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/display/GridLayer.h"
#include "plugkit/ui/eq/BandPanel.h"
#include "plugkit/ui/eq/CurvesLayer.h"
#include "plugkit/ui/eq/DetectionRangeBar.h"
#include "plugkit/ui/eq/DynamicsSection.h"
#include "plugkit/ui/eq/EqDisplay.h"
#include "plugkit/ui/eq/GhostLayer.h"
#include "plugkit/ui/eq/HandlesLayer.h"
#include "plugkit/ui/eq/HoverCard.h"
#include "plugkit/ui/eq/ShapeIcon.h"
#include "plugkit/ui/staple/controls/ChoiceChip.h"
#include "plugkit/ui/staple/controls/CyclingRow.h"
#include "plugkit/ui/staple/controls/DisplayRangeChip.h"
#include "plugkit/ui/staple/controls/Overlay.h"
#include "plugkit/ui/staple/controls/RangeBar.h"

#include <cmath>
#include <set>

namespace gallery::catalogue
{
// Views and painters -----------------------------------------------------------------------------------------------

using preview::LiveEq;

void analyzerControl (Specimen& s, GalleryProcessor& processor, preview::EqOutput& output,
                      juce::Rectangle<int> bounds, plugkit::ui::PluginFooter* footer = nullptr)
{
    using namespace plugkit::ui;
    auto& button = s.make<AnalyzerButton>();
    if (! footer) button.setName ("Analyzer study");
    auto refresh = [source = juce::Component::SafePointer<AnalyzerButton> (&button), &processor, footer] {
        if (source && source->updateSources (processor.analyzer) && footer) footer->resized();
    };
    refresh();
    output.refreshAnalyzer.push_back (refresh);
    auto& popover = s.make<AnalyzerPopover> ([&processor] { return processor.analyzer; }, [&processor, refresh] (AnalyzerSettings next) {
        processor.analyzer = next;
        if (processor.applyAnalyzer) processor.applyAnalyzer (next);
        refresh();
    });
    if (! footer) popover.setName ("Analyzer study settings");
    if (footer)
        popover.attachTo (*footer, button);
    else
    {
        popover.FooterPopoverFrame::attachTo (button, s.stage());
        s.place (button, bounds.withWidth (button.getIdealWidth()));
        s.setOnShown ([&button] { if (! button.isOpen()) button.onClick(); });
    }
}

plugkit::ui::GainScaleReadout& gainScaleControl (Specimen& s, GalleryProcessor& processor)
{
    auto& scale = s.make<plugkit::ui::GainScaleReadout>();
    auto& parameter = processor.parameter ("gain_scale");
    s.make<Attachment> (parameter, scale);
    scale.describe (parameter);
    s.make<juce::ParameterAttachment> (processor.parameter ("bypass"), [&scale] (float bypass) {
        scale.setNotApplied (bypass > 0.5f);
    }).sendInitialUpdate();
    return scale;
}

plugkit::ui::PluginFooter& eqFooter (PageContext& page, Specimen& s, LiveEq& live, preview::EqOutput& output, plugkit::ui::Session& session)
{
    using namespace plugkit::ui;
    auto& processor = page.processor;
    auto& state = processor.parameterState();
    live.bypass = state.getRawParameterValue ("bypass");
    live.parameters.gainScale = [scale = state.getRawParameterValue ("gain_scale")] { return scale->load() * 0.01; };
    auto config = preview::Editor::footerConfig (processor);
    config.popover->panRing = true;
    config.read = [&output, &live] {
        return PluginFooter::Reading { output.parameters.read().gainDb, live.bypassed(), false, output.compensation };
    };
    auto& strip = s.make<PluginFooter> (processor, state, session, config);
    live.analyzer = &processor.analyzer;
    analyzerControl (s, processor, output, {}, &strip);
    strip.addRight (gainScaleControl (s, processor));
    return strip;
}

// Display preferences live on the editor, outside APVTS. Reuse each menu's own callbacks so that
// selecting here updates the actual display, including its target labels and automatic range changes.
void choiceStudy (PageContext& page, staple::ChoiceChip& fallback, const juce::String& title,
                  const juce::String& header, const juce::String& note)
{
    auto* source = page.liveEditor ? descendant<staple::ChoiceChip> (*page.liveEditor, fallback.getTitle()) : &fallback;
    if (! source) source = &fallback;
    auto& s = page.add (title, header, note, 292, 52);
    auto& chip = s.make<staple::ChoiceChip> (source->getTitle(), source->choiceNames(), source->choiceConfig());
    chip.setName (source->getTitle() + " study");
    s.place (chip, s.stageBounds().withSizeKeepingCentre (chip.widestIdealWidth(), 26));
    s.setHoverTarget (chip);
}

preview::EqOutput& dynamicPage (PageContext& page, const std::shared_ptr<LiveEq>& dynamics)
{
    namespace eq = plugkit::ui::eq;
    // EQ1 extends its display through the shell's left padding.
    constexpr int width = t::layout::editorLargeWidth - t::layout::outerPadding, height = t::layout::editorLargeHeight - shellHeight (0);
    constexpr int plotWidth = width - t::layout::gap - t::layout::meterWidth;
    auto& s = page.add ("eq1   /   Gain and Dynamic Range study", "eq/BandPanel.h   +   eq/DynamicRangeRing.h",
                        "Independent bands with simulated input. Drag Gain for the resting value and its ring for signed range. "
                        "Band 3 cuts, Band 5 boosts. Switch Band/Free for detection limits. Hold headphones to simulate audition. Drag the percentage to scale gain and range together. Signals are simulated.", t::layout::editorLargeWidth, shellHeight (height));
    auto& live = s.keep (dynamics);
    staple::markOverlayLayer (s.stage());
    auto& frame = studyFrame (page, s, "eq1");
    auto& output = s.make<preview::EqOutput> (live, page.processor);
    auto& footer = eqFooter (page, s, live, output, frame.session);
    for (int slot : { 3, 5 })
    {
        auto& p = *live.parameters.find (slot, eq::field::dynamicRange);
        p.setValueNotifyingHost (p.convertTo0to1 (slot == 3 ? -8.0f : 7.0f));
    }
    auto& display = s.make<eq::EqDisplay> (live, live.editing);
    s.place (display, { 0, 0, plotWidth, height });
    auto& zoom = s.make<staple::DisplayRangeChip> ([&live] { return live.rangeDb; }, [&live] (int db) { live.rangeDb = db; });
    s.place (zoom, {});
    choiceStudy (page, zoom, "eq1   /   Display range", "DisplayRangeChip.h  +  ChoiceChip.h",
                 juce::String::fromUTF8 ("Choose ±6, ±12 or ±30 dB. The display zooms out if you drag a band beyond the selected range."));
    auto& panel = s.make<eq::BandPanel> (live, live.editing);
    s.stage().addChildComponent (panel);
    eq::DynamicsSection::Detector detector {
        [&live] (int slot) { return slot > 0 && slot <= live.editing.slots() ? live.envelopes[static_cast<size_t> (slot)].level : -80.0; },
        [&live] (int slot) { live.auditionSlot = slot; }
    };
    panel.setDynamicsSection (std::make_unique<eq::DynamicsSection> (live.parameters, live.history, std::move (detector)));
    auto& range = s.make<eq::DetectionRangeBar> (live.parameters, panel);
    s.stage().addChildComponent (range);
    eq::connectBandControls (display, panel, range, zoom);
    eq::layOutBandControls (display, panel, range, zoom);
    display.selectBand (3);
    auto& meter = s.make<plugkit::ui::OutputMeter> (output);
    s.place (meter, { width - t::layout::meterWidth, 0, t::layout::meterWidth, height });
    output.startPreview();
    for (auto* child : panel.getChildren())
        if (auto* knob = dynamic_cast<staple::Knob*> (child); knob != nullptr && knob->getName() == "Gain")
            s.setHoverTarget (*knob, { 0, -juce::roundToInt (knob->getFaceRadius() + t::knob::ringOffset) });

    frame.editor.mount (s.stage(), footer, true);
    s.place (frame, s.stageBounds());
    fitStudy (s, frame, width, height);
    return output;
}

void noisePage (PageContext& page)
{
    auto& specimen = page.add ("Noise spectrum", "ui/plugkit/ui/NoiseView.h",
                               "Synthetic input and a slow noise average in dBFS. The vertical lines mark eight harmonics of 60 Hz.", 900, 300);
    auto& view = specimen.make<plugkit::ui::NoiseView>();
    view.prepare (48000);
    view.showRolling();
    view.setHum (60, 8, 0.94);
    plugkit::MeanTap tap;
    tap.prepare (48000);
    juce::Random noise (20261217);
    for (int frame = 0; frame < 120; ++frame)
    {
        for (int i = 0; i < 800; ++i)
        {
            const double t = juce::MathConstants<double>::twoPi * (800 * frame + i) / 48000;
            double sample = 0.025 * (noise.nextDouble() - 0.5);
            for (int h = 1; h <= 8; ++h)
                sample += std::sin (60 * h * t) * 0.04 / h;
            if (frame >= 114)
                sample += 0.15 * std::sin (880 * t);
            tap.push (float (sample));
        }
        view.advance (tap, 1.0 / 60);
    }
    specimen.place (view, specimen.stageBounds());
    specimen.setFixed (true);
}

void eqPage (PageContext& page)
{
    const auto dynamics = std::make_shared<LiveEq>();
    auto& output = dynamicPage (page, dynamics);
    {
        auto& s = page.add ("eq1   /   Gain Scale", "FooterReadout.h  /  GainScaleReadout",
                            "Drag to scale all bands together. Arrow keys step 5%, or 1% with Shift. Double-click for 100%.", 286, 56);
        auto& scale = gainScaleControl (s, page.processor);
        s.place (scale, s.stageBounds().withSizeKeepingCentre (scale.getIdealWidth(), t::footer::itemHeight));
        s.setHoverTarget (scale);
    }
    {
        auto& s = page.add ("eq1   /   Detection range", controls + "RangeBar.h",
                            "Linked to Band 3 in Gain and Dynamic Range. Choose Free there, then drag either end here or move the interval.", 414, 228);
        auto& bar = s.make<staple::RangeBar> ("Detection Low", "Detection High", "Detection Range");
        auto& bands = s.keep (dynamics).parameters;
        bar.setName ("Band 3 range study");
        bar.setRangeColour (t::band[2]);
        s.make<Attachment> (*bands.find (3, "detection_low"), bar.lowHandle());
        s.make<Attachment> (*bands.find (3, "detection_high"), bar.highHandle());
        s.place (bar, staple::RangeBar::boundsAbove (s.stageBounds(), 198));
    }
    {
        auto& s = page.add ("eq1   /   Analyzer", "ui/plugkit/ui/AnalyzerPopover.h",
                            "Change Pre, Post or Tilt here or in the EQ footer. Both displays follow the same settings.", 286, 310);
        analyzerControl (s, page.processor, output, { 13, 270, 0, 28 });
    }
    // Share one six-band exercise across the three editable examples. The
    // production EQ and the signed-range demonstration keep their own bands.
    namespace eq = plugkit::ui::eq;
    const auto exercise = std::make_shared<LiveEq>();
    const juce::Point<float> node { 198.0f, 178.0f };
    juce::Component::SafePointer<eq::HoverCard> pinned;
    juce::Component::SafePointer<eq::EqDisplay> graph;
    {
        auto& s = page.add ("EQ display", "ui/plugkit/ui/eq/EqDisplay.h, HoverCard.h, EqHost.h",
                            "A fixed Low Cut, two Bells and three free slots. Drag a node or choose one to edit in the Band panel and pinned card. "
                            "Double-click empty space to add a Bell in a free slot.",
                            560, 240);
        auto& live = s.keep (exercise);
        auto& display = s.make<plugkit::ui::eq::EqDisplay> (live, live.editing);
        s.place (display, s.stageBounds());
        graph = &display;
        display.setName ("Band display study");
    }
    {
        auto& s = page.add ("eq1   /   Node hover card", "ui/plugkit/ui/eq/HoverCard.h",
                            "Select a band in the EQ display. This card and the Band panel follow that band. These edits stay in the exercise.", 396, 220);
        auto& live = s.keep (exercise);
        auto& card = s.make<eq::HoverCard> (live, live.editing);
        pinned = &card;
        card.setName ("Band card study");
        auto& marker = s.make<Painted> ([node, &card] (juce::Graphics& g, juce::Rectangle<int> area) {
            if (card.shownSlot() == 0) return;
            const auto band = eq::bandColour (card.shownSlot());
            g.setColour (band.withAlpha (0.3f));
            g.drawHorizontalLine (178, 0.0f, static_cast<float> (area.getWidth()));
            g.setColour (band);
            g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre (node));
        });
        s.place (marker, s.stageBounds());
        s.place (card, s.stageBounds());
        s.setHoverTarget (card);
    }
    {
        auto& s = page.add ("Band panel", "ui/plugkit/ui/eq/BandPanel.h, DynamicRangeRing.h",
                            "Use the arrows to step through the example bands. Watch the selected node and its card follow the panel. "
                            "If the panel is empty, select a node in the EQ display.",
                            560, 170);
        auto& live = s.keep (exercise);
        auto& panel = s.make<plugkit::ui::eq::BandPanel> (live, live.editing);
        s.place (panel, s.stageBounds());
        panel.setAnchor ({ s.stageBounds().getCentreX(), s.stageBounds().getBottom() - 8 });
        panel.setName ("Band panel study");
        panel.onSelectBand = [graph] (int slot) { if (graph) graph->selectBand (slot); };
        graph->onSelectionChanged = [target = juce::Component::SafePointer<eq::BandPanel> (&panel), pinned, node] (int slot) {
            if (target) target->show (slot);
            if (pinned && pinned->getParentComponent())
            {
                if (slot > 0) pinned->show (slot, node, pinned->getParentComponent()->getLocalBounds());
                else pinned->hide();
                pinned->getParentComponent()->repaint();
            }
        };
        graph->selectBand (3);
    }
    {
        auto& s = page.add ("EQ curves, handles and ghost", "ui/plugkit/ui/eq/CurvesLayer.h, HandlesLayer.h, GhostLayer.h  (painters)",
                            "Static example. Compare the six individual curves with their sum and the Bell preview.",
                            396, 170);
        struct Bands
        {
            std::vector<plugkit::ui::eq::DisplayBand> bands = std::vector<plugkit::ui::eq::DisplayBand> (6);
            std::vector<double> gains = std::vector<double> (6);
            std::vector<float> hover = std::vector<float> (6);
            std::set<int> selected { 3 };
            plugkit::ui::eq::CurveCache curves;
            staple::SoftShadowCache shadows;
        };
        auto& state = s.keep (std::make_shared<Bands>());
        const auto add = [&state] (int slot, plugkit::Shape shape, double frequency, double gain, double q) {
            auto& band = state.bands[static_cast<size_t> (slot - 1)].eq;
            band = { .inUse = true, .shape = shape, .frequency = frequency, .gain = gain, .q = q, .slope = 24.0 };
            state.gains[static_cast<size_t> (slot - 1)] = gain;
        };
        add (1, plugkit::Shape::LowCut, 60.0, 0.0, 0.7);
        add (3, plugkit::Shape::Bell, 400.0, 4.0, 1.2);
        add (4, plugkit::Shape::Bell, 2500.0, -5.0, 2.0);
        add (6, plugkit::Shape::HighShelf, 9000.0, -4.0, 0.7);
        auto& painted = s.make<Painted> ([&state, &s] (juce::Graphics& g, juce::Rectangle<int> area) {
            namespace eq = plugkit::ui::eq;
            g.setColour (colour::bg0);
            g.fillRoundedRectangle (area.toFloat(), t::size::r2);
            const eq::DisplayGeometry geometry { .width = area.getWidth(), .height = area.getHeight(), .rangeDb = 12 };
            plugkit::ui::display::paintGrid (g, geometry);
            const eq::EqFrame frame { .bands = state.bands, .drawnGains = state.gains, .selected = state.selected, .hover = state.hover };
            state.curves.update (geometry, frame);
            state.curves.paint (g, frame, staple::LookAndFeel::accent (s, colour::curveMain));
            eq::paintGhostCurve (g, geometry, eq::ghostBell (geometry, { geometry.xOf (150.0), geometry.yOf (-6.0) }), 48000.0, 1.0f);
            eq::paintHandles (g, geometry, frame, state.shadows, {});
        });
        s.place (painted, s.stageBounds());
        s.setFixed (true);
    }
}
} // namespace gallery::catalogue
