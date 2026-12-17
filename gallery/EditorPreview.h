#pragma once

#include "LoudnessPreview.h"
#include "CompressorPreview.h"
#include "plugkit/ui/FooterSelector.h"
#include "plugkit/ui/PresetSettings.h"

#include "GalleryProcessor.h"
#include "plugkit/TwoStageLimiter.h"
#include "plugkit/ui/EditorShell.h"
#include "plugkit/ui/LimiterDisplay.h"
#include "plugkit/ui/LimiterStrip.h"
#include "plugkit/ui/OutputMeter.h"
#include "plugkit/ui/PeakMeter.h"
#include "plugkit/ui/LoudnessPanel.h"
#include "plugkit/ui/staple/controls/MenuChip.h"
#include "plugkit/ui/PluginFooter.h"
#include "plugkit/ui/QualityPopover.h"
#include "plugkit/ui/FooterReadout.h"
#include "plugkit/ui/Session.h"
#include "plugkit/ui/UiScaleMenu.h"

namespace gallery::preview
{
using namespace plugkit::ui;

inline LimiterStrip::Parameters parameters (GalleryProcessor& page)
{
    auto& style = dynamic_cast<juce::AudioParameterChoice&> (page.parameter ("limiter_style"));
    return {
        page.parameter ("limiter_gain"), page.parameter ("ceiling"), page.parameter ("lookahead"),
        page.parameter ("limiter_attack"), page.parameter ("limiter_release"), page.parameter ("transient_link"),
        page.parameter ("release_link"), page.parameter ("inflate_effect"), page.parameter ("inflate_curve"),
        page.parameter ("clip"), page.parameter ("auto_release"), page.parameter ("true_peak"), style };
}

inline std::function<void (int)> chooseStyle (LimiterStrip::Parameters params, EditHistory& history)
{
    return [params, &history] (int index) {
        const auto& timing = plugkit::dynamics::settingsOf (static_cast<plugkit::dynamics::LimiterStyle> (index));
        const auto value = [] (juce::RangedAudioParameter& p, double plain) {
            return NewValue { &p, p.convertTo0to1 (static_cast<float> (plain)) };
        };
        history.setAsOneEdit ({ value (params.style, index), value (params.attack, timing.attackMs),
                                value (params.release, timing.releaseMs) });
    };
}

struct PreviewPeak
{
    double output, input, reduction;
};

// Synthetic sample runs at 48 kHz. Start with five seconds of peaks and advance on editor ticks.
struct PreviewHistory final : plugkit::ui::LevelHistorySource<PreviewPeak>
{
    explicit PreviewHistory (GalleryProcessor& p) : processor (p) {}
    int levelHistoryCapacity() const override { return initial ? 15000 : 128; }
    void skipLevels() override {}
    int readLevels (PreviewPeak* dest, int capacity) override
    {
        const int count = initial ? capacity : std::min (50, capacity);
        initial = false;
        const auto plain = [this] (const char* id) {
            auto& p = processor.parameter (id);
            return p.convertFrom0to1 (p.getValue());
        };
        const double gain = plain ("limiter_gain"), ceiling = plain ("ceiling");
        reduction = 0;
        for (int i = 0; i < count; ++i)
        {
            const double seconds = (frame++ % 18000) / 3000.0;
            const double input = gain - 21.0 + 4.0 * std::sin (seconds * 7.0) + 2.0 * std::sin (seconds * 69.0)
                                 + 22.0 * std::exp (-10.0 * std::fmod (seconds, 0.375));
            const double output = bypass.load() > 0.5f ? input : std::min (ceiling, input);
            dest[i] = { output, input, input - output };
            if (loudness != nullptr) loudness->push (output);
            reduction = std::max (reduction, input - output);
        }
        if (display != nullptr)
            display->setGainReduction (reduction);
        return count;
    }
    juce::Component::SafePointer<plugkit::ui::LimiterDisplay> display;
    GalleryProcessor& processor;
    LoudnessFeed* loudness = nullptr;
    bool initial = true, unity = false, delta = false;
    double reduction = 0;
    unsigned frame = 0;
    std::atomic<float> bypass { 0.0f };
};

// Use a real session with separate factory examples. No product's presets or preferences are touched.
class PreviewShell : public EditorShell
{
public:
    using EditorShell::EditorShell;

    // Mount an existing study in the production shell. The specimen owns the controls.
    void mount (juce::Component& stage, PluginFooter& footer)
    {
        const auto children = stage.getChildren();
        for (auto* child : children)
            study.addChildComponent (child);
        content().addAndMakeVisible (study);
        study.setExplicitFocusOrder (firstFocusOrder);
        footer.uiScaleMenu().onPicked = [this] (int) { applyUiScale(); };
        stapleLookAndFeel().setRefinedSurfaces (true);
        open (footer);
    }
    void layOutBody (juce::Rectangle<int> area) override { study.setBounds (area); }
    juce::Component study;
    void takePalette (juce::LookAndFeel& look)
    {
        using L = staple::LookAndFeel;
        for (int id : { L::fillId, L::accentId, L::inkId, int (juce::TooltipWindow::backgroundColourId),
                        int (juce::TooltipWindow::outlineColourId), int (juce::PopupMenu::backgroundColourId),
                        int (juce::PopupMenu::highlightedBackgroundColourId) })
            if (look.isColourSpecified (id))
                stapleLookAndFeel().setColour (id, look.findColour (id));
        sendLookAndFeelChange();
    }
};

class Editor final : public PreviewShell
{
public:
    static constexpr int width = 1000, height = 618;

    static Session::Config commonConfig (GalleryProcessor&)
    {
        static constexpr char gentle[] = R"(<plugkit_gallery version="1"><PARAM id="limiter_gain" value="2"/><PARAM id="ceiling" value="-1"/></plugkit_gallery>)";
        static constexpr char drive[] = R"(<plugkit_gallery version="1"><PARAM id="limiter_gain" value="10"/><PARAM id="ceiling" value="-3"/></plugkit_gallery>)";
        Session::Config c;
        c.productName = "PlugKit Gallery";
        c.presetFileExtension = ".gallerypreset";
        c.isPresetSetting = [] (const juce::RangedAudioParameter& p) { return p.getParameterID() != "bypass"; };
        c.factoryPresets = { { "Gentle", gentle, sizeof (gentle) - 1 }, { "Driven", drive, sizeof (drive) - 1 } };
        c.window = { { width, height }, { width, height }, { width, height } };
        return c;
    }

    static PluginFooter::Config footerConfig (GalleryProcessor& p)
    {
        PluginFooter::Config c;
        c.globalBypassId = "bypass";
        c.outputGainId = "output_gain";
        c.read = [&p] {
            auto& gain = p.parameter ("output_gain");
            return PluginFooter::Reading { gain.convertFrom0to1 (gain.getValue()), p.parameter ("bypass").getValue() > 0.5f };
        };
        c.popover.emplace();
        c.popover->panRing = true;
        return c;
    }

    static Session::Config configForGallery (GalleryProcessor& p)
    {
        auto c = commonConfig (p);
        c.compactWindow = { { 960, 496 }, { 960, 496 }, { 960, 496 } };
        return c;
    }
    static PluginFooter::Config limiterFooter (GalleryProcessor& p)
    {
        auto c = footerConfig (p);
        c.viewSwitch = true;
        return c;
    }
    Editor (GalleryProcessor& p, Session& session)
        : PreviewShell (p, session, { "limiter1", "bypass" }), source (p), history (*this, source),
          graph (history, &PreviewPeak::output, &PreviewPeak::output, &PreviewPeak::input, &PreviewPeak::input, p, source.bypass),
          display (graph, p.parameter ("ceiling"), {
              [this] { return source.unity; }, [this] { return source.delta; }, [] { return false; },
              [this] (bool on) { source.unity = on; }, [this] (bool on) { source.delta = on; } }),
          meter (p), strip (parameters (p), LimiterStrip::Variant::full, chooseStyle (parameters (p), session.editHistory())),
          sessionRef (session),
          compactStrip (parameters (p), LimiterStrip::Variant::compact, chooseStyle (parameters (p), session.editHistory())),
          compactPeak (history, { &PreviewPeak::output }, "Output", { .orientation = PeakMeter::Orientation::lying, .lowDb = -32.0, .scaleStepDb = 4.0 }),
          compactReduction (history, { &PreviewPeak::reduction }, "Gain Reduction", { .orientation = PeakMeter::Orientation::lying, .kind = PeakMeter::Kind::reduction, .lowDb = -32.0 }),
          loudnessPanel (*feed, { .orientation = LoudnessPanel::Orientation::lying }),
          scaleChip ("Meter Scale", PeakMeter::scaleNames (scales), [this] { return scaleIndex; }, [this] (int index) {
              scaleIndex = index;
              compactPeak.setScale (scales.at (static_cast<size_t> (index)));
              resized();
          }),
          footer (p, p.parameterState(), session, limiterFooter (p)),
          qualityParameters { p.parameter ("true_peak"), p.parameter ("oversampling"), p.parameter ("dither"),
                              p.parameter ("shaping"), p.parameter ("dc_filter") },
          qualityCard (qualityParameters, session.editHistory()),
          followBypass (p.parameter ("bypass"), [this] (float value) { source.bypass.store (value); })
    {
        qualityCard.attachTo (quality, footer);
        quality.setButtonText (qualityText (qualityParameters));
        footer.addLeft (quality);
        for (auto* parameter : { &qualityParameters.peak, &qualityParameters.oversampling, &qualityParameters.depth, &qualityParameters.dc })
            readings.push_back (std::make_unique<juce::ParameterAttachment> (*parameter, [this] (float) {
                quality.setButtonText (qualityText (qualityParameters));
                footer.resized();
            }));
        followBypass.sendInitialUpdate();
        source.display = &display;
        source.loudness = feed.get();
        graph.setLoudnessLine ([this] { return feed->readLoudness().shortTerm; });
        footer.viewSwitch().onPicked = [this] { applyUiScale(); };
        history.tick (0);
        int order = firstFocusOrder;
        for (juce::Component* child : std::initializer_list<juce::Component*> { &display, &meter, &strip, &compactStrip, &scaleChip, &compactPeak, &compactReduction, &loudnessPanel })
        {
            content().addAndMakeVisible (*child);
            child->setExplicitFocusOrder (order++);
        }
        footer.uiScaleMenu().onPicked = [this] (int) { applyUiScale(); };
        stapleLookAndFeel().setRefinedSurfaces (true);
        open (footer);
    }

    void layOutBody (juce::Rectangle<int> area) override
    {
        const bool compact = sessionRef.view() == Session::View::compact;
        const bool loudness = scales.at (static_cast<size_t> (scaleIndex)).loudness;
        for (auto* control : std::initializer_list<juce::Component*> { &display, &meter, &strip })
            control->setVisible (! compact);
        compactStrip.setVisible (compact);
        scaleChip.setVisible (compact);
        compactPeak.setVisible (compact && ! loudness);
        compactReduction.setVisible (compact && ! loudness);
        loudnessPanel.setVisible (compact && loudness);
        if (compact)
        {
            compactStrip.setBounds (area.removeFromTop (compactStrip.idealHeight()));
            area.removeFromTop (10);
            auto meters = area.reduced (12, 0);
            scaleChip.setBounds (meters.removeFromLeft (std::max (92, scaleChip.getIdealWidth())).removeFromTop (staple::tokens::footer::itemHeight));
            meters.removeFromLeft (20);
            loudnessPanel.setBounds (meters);
            compactPeak.setBounds (meters.removeFromTop (34));
            meters.removeFromTop (10);
            compactReduction.setBounds (meters.removeFromTop (34));
            return;
        }
        strip.setBounds (area.removeFromBottom (strip.idealHeight()));
        area.removeFromBottom (12);
        meter.setBounds (area.removeFromRight (staple::tokens::layout::meterWidth));
        area.removeFromRight (12);
        display.setBounds (area);
    }

    std::shared_ptr<LoudnessFeed> feed = std::make_shared<LoudnessFeed>();
    PreviewHistory source;
    LevelHistory<PreviewPeak> history;
    PeakHistoryGraph graph;
    LimiterDisplay display;
    OutputMeter meter;
    LimiterStrip strip;
    Session& sessionRef;
    LimiterStrip compactStrip;
    PeakMeter compactPeak, compactReduction;
    LoudnessPanel loudnessPanel;
    const std::vector<PeakMeter::Scale> scales = PeakMeter::standardScales();
    int scaleIndex = 1;
    staple::MenuChip scaleChip;
    PluginFooter footer;
    QualityPopover::Parameters qualityParameters;
    FooterReadout quality { "Quality", "Quality", "Set True Peak, oversampling, dither and DC filtering." };
    QualityPopover qualityCard;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> readings;
    juce::ParameterAttachment followBypass;
};

class CompressorEditor final : public PreviewShell
{
public:
    static constexpr int width = 600, height = 420;

    static Session::Config configForGallery (GalleryProcessor& galleryProcessor)
    {
        static constexpr char light[] = R"(<plugkit_gallery version="1"><PARAM id="comp_threshold" value="-14"/></plugkit_gallery>)";
        static constexpr char firm[] = R"(<plugkit_gallery version="1"><PARAM id="comp_threshold" value="-28"/></plugkit_gallery>)";
        auto c = Editor::commonConfig (galleryProcessor);
        c.productName = "PlugKit Gallery Comp1";
        c.presetFileExtension = ".comp1gallerypreset";
        c.factoryPresets = { { "Light touch", light, sizeof (light) - 1 }, { "Firm control", firm, sizeof (firm) - 1 } };
        c.isPresetSetting = [] (const juce::RangedAudioParameter& p) {
            return p.getParameterID() != "bypass" && p.getParameterID() != "comp_view";
        };
        // The two one-setting factory presets change only Threshold. A sparse
        // preset would otherwise reset every omitted parameter to its default.
        c.migrate = [&galleryProcessor, include = c.isPresetSetting] (juce::ValueTree& tree) {
            if (tree.getNumChildren() != 1 || tree.getChild (0)["id"].toString() != "comp_threshold")
                return;
            auto settings = capturePresetSettings (galleryProcessor.parameterState(), include, tree.getType());
            settings.getChildWithProperty ("id", "comp_threshold").setProperty ("value", tree.getChild (0)["value"], nullptr);
            settings.getChildWithProperty ("id", "comp_follow").setProperty ("value", 0, nullptr);
            tree = settings;
        };
        c.window = { { width, height }, { width, height }, { width, height } };
        return c;
    }

    static PluginFooter::Config footerConfig (Compressor& model)
    {
        auto c = Editor::footerConfig (model.processor);
        c.read = [&model] { return PluginFooter::Reading { model.outputTrim(), model.value ("bypass") > 0.5 }; };
        return c;
    }

    CompressorEditor (GalleryProcessor& p, Session& session, Compressor& model)
        : PreviewShell (p, session, { "comp1", "bypass" }), footer (p, p.parameterState(), session, footerConfig (model)),
          source (p.parameter ("comp_source"), session.editHistory(), "Source"),
          style (p.parameter ("comp_style"), session.editHistory(), "Style"),
          view (p.parameter ("comp_view"), session.editHistory(), "View")
    {
        content().addAndMakeVisible (body);
        body.setExplicitFocusOrder (firstFocusOrder);
        slot.addAndMakeVisible (source);
        slot.addAndMakeVisible (style);
        footer.addLeft (slot, [this] { return quick ? source.getIdealWidth() : style.getIdealWidth(); });
        footer.addRight (view);
        footer.uiScaleMenu().onPicked = [this] (int) { applyUiScale(); };
        stapleLookAndFeel().setRefinedSurfaces (true);
        open (footer);
    }

    void showQuick (bool on)
    {
        quick = on;
        source.setVisible (on);
        style.setVisible (! on);
        footer.resized();
        resized();
    }

    void layOutBody (juce::Rectangle<int> area) override
    {
        const int w = quick ? width - 28 : 632, h = quick ? 236 : 316;
        body.setSize (w, h);
        body.setTransform (juce::RectanglePlacement (juce::RectanglePlacement::centred)
                               .getTransformToFit (body.getLocalBounds().toFloat(), area.toFloat()));
    }

    struct SelectorSlot final : juce::Component
    {
        void resized() override
        {
            for (auto* child : getChildren())
                child->setBounds (getLocalBounds());
        }
    };
    bool quick = true;
    juce::Component body;
    PluginFooter footer;
    SelectorSlot slot;
    FooterSelector source, style, view;
};

// Fit 100% in the card. Larger host scale settings scroll inside it instead of clipping the footer.
template <typename Shell>
class EditorFrame final : public juce::Component
{
public:
    template <typename... Args>
    EditorFrame (GalleryProcessor& p, float scale, Args&... args)
        : session (p, p.parameterState(), Shell::configForGallery (p)), editor (p, session, args...)
    {
        initialise (scale);
    }
    EditorFrame (GalleryProcessor& p, Session::Config config, const juce::String& title)
        : session (p, p.parameterState(), std::move (config)), editor (p, session, EditorShell::Config { title, "bypass" })
    {
        initialise (1.0f);
    }
    void initialise (float scale)
    {
        editor.setTransform (juce::AffineTransform::scale (scale));
        canvas.addAndMakeVisible (editor);
        canvas.childBoundsChanged (&editor);
        viewport.setViewedComponent (&canvas, false);
        addAndMakeVisible (viewport);
    }
    ~EditorFrame() override { viewport.setViewedComponent (nullptr, false); }
    void resized() override { viewport.setBounds (getLocalBounds()); }
    void lookAndFeelChanged() override { editor.takePalette (getLookAndFeel()); }

    // The viewport scrolls physical pixels. Its child must have the transformed size,
    // while the editor keeps the logical dimensions used for host scaling.
    struct Canvas final : juce::Component
    {
        void childBoundsChanged (juce::Component* child) override
        {
            const auto bounds = getLocalArea (child, child->getLocalBounds());
            setSize (bounds.getWidth(), bounds.getHeight());
        }
    };
    Session session;
    Canvas canvas;
    Shell editor;
    juce::Viewport viewport;
};
using Frame = EditorFrame<Editor>;
using CompressorFrame = EditorFrame<CompressorEditor>;
} // namespace gallery::preview
