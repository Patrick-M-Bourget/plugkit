#pragma once

#include "plugkit/ui/FooterAdvanced.h"

#include "plugkit/Dither.h"
#include "plugkit/OnePole.h"
#include "plugkit/Smoother.h"

#include "LoudnessPreview.h"
#include "CompressorPreview.h"
#include "plugkit/ui/FooterSelector.h"
#include "plugkit/ui/PresetSettings.h"

#include "GalleryProcessor.h"
#include "plugkit/TwoStageLimiter.h"
#include "plugkit/DelayLine.h"
#include "plugkit/ui/staple/Help.h"
#include <numbers>
#include "plugkit/ui/EditorShell.h"
#include "plugkit/ui/LimiterDisplay.h"
#include "plugkit/ui/LimiterStrip.h"
#include "plugkit/ui/MeterLabel.h"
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

inline PeakMeter::Config limiterOutput (GalleryProcessor& page, PeakMeter::Orientation orientation)
{
    const bool compact = orientation == PeakMeter::Orientation::lying;
    return { .orientation = orientation, .lowDb = compact ? -32.0 : -48.0, .highDb = 0,
             .scaleStepDb = compact ? 4.0 : 0.0, .barNames = { "Left", "Right" },
             .numberColour = [ceiling = page.parameterState().getRawParameterValue ("ceiling")] (double peak) {
                 return PeakMeter::ceilingColour (peak, ceiling->load());
             } };
}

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
    double output, rightOutput, input, rightInput, reduction;
};

// The editor and its study subscribe to one history. Process a deterministic stereo
// source in limiter1's 16-sample runs, without opening an audio device.
struct PreviewHistory final : plugkit::ui::LevelHistorySource<PreviewPeak>
{
    explicit PreviewHistory (GalleryProcessor& p) : processor (p), output (p.parameterState())
    {
        dc.prepare (2, 48000, 10.0);
        dcShare.configure (plugkit::glideTimeConstantSeconds * 48000, 1.0e-6);
        dither.prepare (48000, 2);
        delay.prepare (2, plugkit::dynamics::TwoStageLimiter::latencySamples (48000, plugkit::Oversampling::x8, 5, true));
    }
    int levelHistoryCapacity() const override { return initial ? 15000 : 128; }
    void skipLevels() override {}
    plugkit::dynamics::TwoStageSettings settings()
    {
        const auto plain = [this] (const char* id) {
            auto& p = processor.parameter (id);
            return p.convertFrom0to1 (p.getValue());
        };
        return { .gainDb = plain ("limiter_gain"), .ceilingDb = plain ("ceiling"),
                 .style = static_cast<plugkit::dynamics::LimiterStyle> (static_cast<int> (plain ("limiter_style"))),
                 .attackMs = plain ("limiter_attack"), .releaseMs = plain ("limiter_release"),
                 .autoRelease = plain ("auto_release") > 0.5f,
                 .transientLink = plain ("transient_link") / 100.0, .releaseLink = plain ("release_link") / 100.0,
                 .truePeak = plain ("true_peak") > 0.5f,
                 .oversampling = static_cast<plugkit::Oversampling> (static_cast<int> (plain ("oversampling"))),
                 .lookaheadMs = plain ("lookahead"), .inflateEffect = plain ("inflate_effect") / 100.0,
                 .inflateCurve = plain ("inflate_curve") / 50.0, .clipDb = plain ("clip"),
                 .unity = unity, .delta = delta };
    }
    int readLevels (PreviewPeak* dest, int capacity) override
    {
        const int count = initial ? capacity : std::min (50, capacity);
        const auto config = settings();
        if (initial) limiter.prepare (48000, 2, 16, config);
        else limiter.set (config, false);
        limiter.setOutput (output.read(), 0, initial);
        const double filter = processor.parameter ("dc_filter").getValue();
        if (initial) dcShare.reset (filter);
        else dcShare.setTarget (filter);
        dither.set (static_cast<plugkit::Dither::Depth> (staple::choiceOf (processor.parameter ("dither"))),
                    static_cast<plugkit::Dither::Shaping> (staple::choiceOf (processor.parameter ("shaping"))));
        initial = false;
        const bool dry = bypass.load() > 0.5f;
        const auto gain = plugkit::decibelsToGain (config.gainDb);
        double peakReduction = 0;
        for (int i = 0; i < count; ++i)
        {
            float left[16], right[16], dryLeft[16], dryRight[16];
            float* wet[] { left, right };
            float* reference[] { dryLeft, dryRight };
            const double seconds = (frame++ % 18000) / 3000.0;
            const double amplitude = plugkit::decibelsToGain (-21.0 + 4.0 * std::sin (seconds * 7.0)
                + 2.0 * std::sin (seconds * 69.0) + 22.0 * std::exp (-10.0 * std::fmod (seconds, 0.375)));
            for (int j = 0; j < 16; ++j)
            {
                const double angle = 2 * std::numbers::pi * (seconds + j / 48000.0);
                left[j] = static_cast<float> (amplitude * (0.8 * std::sin (angle * 120) + 0.2 * std::sin (angle * 1100)));
                right[j] = static_cast<float> (amplitude * (0.6 * std::sin (angle * 120) + 0.3 * std::sin (angle * 730)));
            }
            delay.process ({ wet, 2, 16 }, { reference, 2, 16 }, limiter.latencySamples());
            // Keep the dry reference untouched. Match limiter1's DC stage before
            // limiting and quantize only after the output stage.
            for (int j = 0; j < 16; ++j)
            {
                const auto share = dcShare.next();
                for (int ch = 0; ch < 2; ++ch)
                {
                    auto& sample = wet[ch][j];
                    sample = static_cast<float> (sample + share * (static_cast<double> (dc.process (ch, sample)) - sample));
                }
            }
            limiter.process ({ wet, 2, 16 });
            dither.process (wet, 2, 16);
            auto** samples = dry ? reference : wet;
            const auto peakDb = [] (const float* block, double scale) {
                const auto peak = juce::FloatVectorOperations::findMinAndMax (block, 16);
                return juce::Decibels::gainToDecibels (std::max (-peak.getStart(), peak.getEnd()) * scale);
            };
            const double drive = dry ? 1.0 : gain;
            const auto gr = limiter.takeReduction();
            const double amount = dry ? 0 : gr.transientDb + gr.releaseDb + gr.catchDb;
            dest[i] = { peakDb (samples[0], 1), peakDb (samples[1], 1),
                        peakDb (dryLeft, drive), peakDb (dryRight, drive), amount };
            if (loudness != nullptr) loudness->push (samples);
            peakReduction = std::max (peakReduction, amount);
        }
        const double reduction = ballistics.update (peakReduction, count / 3000.0);
        if (display != nullptr) display->setGainReduction (reduction);
        if (study != nullptr) study->setGainReduction (reduction);
        return count;
    }
    juce::Component::SafePointer<LimiterDisplay> display, study;
    GalleryProcessor& processor;
    OutputParameterReader output;
    plugkit::dynamics::TwoStageLimiter limiter;
    plugkit::DcBlocker dc;
    plugkit::Smoother dcShare;
    plugkit::Dither dither;
    plugkit::DelayLine delay;
    LoudnessFeed* loudness = nullptr;
    bool initial = true, unity = false, delta = false;
    LevelBallistics ballistics;
    unsigned frame = 0;
    std::atomic<float> bypass { 0.0f };
};

// Use a real session with separate factory examples. No product's presets or preferences are touched.
class PreviewShell : public EditorShell
{
public:
    using EditorShell::EditorShell;

    // Mount an existing study in the production shell. The specimen owns the controls.
    void mount (juce::Component& stage, PluginFooter& footer, bool flushLeft = false)
    {
        extendToLeftEdge = flushLeft;
        const auto children = stage.getChildren();
        for (auto* child : children)
            study.addChildComponent (child);
        content().addAndMakeVisible (study);
        study.setExplicitFocusOrder (firstFocusOrder);
        footer.uiScaleMenu().onPicked = [this] (int) { applyUiScale(); };
        open (footer);
    }
    void layOutBody (juce::Rectangle<int> area) override
    {
        if (study.getWidth() == 0) return;
        if (extendToLeftEdge) area.setLeft (0);
        study.setTransform (juce::RectanglePlacement (juce::RectanglePlacement::centred)
                                .getTransformToFit (study.getLocalBounds().toFloat(), area.toFloat()));
    }
    bool extendToLeftEdge = false;
    juce::Component study;
    static void applyPalette (juce::Component& editor, juce::LookAndFeel& look)
    {
        using L = staple::LookAndFeel;
        for (int id : { L::fillId, L::accentId, L::inkId, int (juce::ComboBox::arrowColourId), int (juce::TooltipWindow::backgroundColourId),
                        int (juce::TooltipWindow::outlineColourId), int (juce::PopupMenu::backgroundColourId),
                        int (juce::PopupMenu::highlightedBackgroundColourId) })
            if (look.isColourSpecified (id))
                editor.getLookAndFeel().setColour (id, look.findColour (id));
        editor.sendLookAndFeelChange();
    }
    void takePalette (juce::LookAndFeel& look) { applyPalette (*this, look); }
};

class Editor final : public PreviewShell
{
public:
    static constexpr int width = 1060, height = 660;

    static Session::Config commonConfig (GalleryProcessor& galleryProcessor)
    {
        static constexpr char gentle[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="limiter_gain" value="2"/><PARAM id="ceiling" value="-1"/></plugkit_gallery>)";
        static constexpr char drive[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="limiter_gain" value="10"/><PARAM id="ceiling" value="-3"/></plugkit_gallery>)";
        Session::Config c;
        c.productName = "PlugKit Gallery";
        c.presetFileExtension = ".gallerypreset";
        c.isPresetSetting = [] (const juce::RangedAudioParameter& p) {
            const auto id = p.getParameterID();
            return id != "bypass" && id != "comp_view" && id != "delay_tempo" && id != "delay_channel";
        };
        // Only the bundled examples are partial. A saved preset is a complete snapshot.
        c.migrate = [&galleryProcessor, include = c.isPresetSetting] (juce::ValueTree& tree) {
            if (tree["partial"].toString() != "1") return;
            auto settings = capturePresetSettings (galleryProcessor.parameterState(), include, tree.getType());
            for (const auto& change : tree)
            {
                auto target = settings.getChildWithProperty ("id", change["id"]);
                if (target.isValid())
                    target.setProperty ("value", change["value"], nullptr);
            }
            tree = settings;
        };
        c.factoryPresets = { { "Gentle", gentle, sizeof (gentle) - 1 }, { "Driven", drive, sizeof (drive) - 1 } };
        c.window = { { width, height }, { width, height }, { width, height } };
        return c;
    }

    static PluginFooter::Config footerConfig (GalleryProcessor& p)
    {
        PluginFooter::Config c;
        c.outputGainId = "output_gain";
        c.read = [&p] {
            auto& gain = p.parameter ("output_gain");
            return PluginFooter::Reading { gain.convertFrom0to1 (gain.getValue()), p.parameter ("bypass").getValue() > 0.5f };
        };
        c.popover.emplace();
        return c;
    }

    static Session::Config configForGallery (GalleryProcessor& p)
    {
        auto c = commonConfig (p);
        c.compactWindow = { { 960, 520 }, { 960, 520 }, { 960, 520 } };
        return c;
    }
    static PluginFooter::Config limiterFooter (GalleryProcessor& p)
    {
        auto c = footerConfig (p);
        c.popover->ids = OutputParameterIds::withoutAutoGain();
        c.viewSwitch = true;
        return c;
    }
    Editor (GalleryProcessor& p, Session& session)
        : PreviewShell (p, session, { "limiter1", "bypass" }), feed (std::make_shared<LoudnessFeed> (p)), source (p), history (*this, source),
          graph (history, &PreviewPeak::output, &PreviewPeak::rightOutput, &PreviewPeak::input, &PreviewPeak::rightInput, p, source.bypass),
          display (graph, p.parameter ("ceiling"), {
              [this] { return source.unity; }, [this] { return source.delta; }, [] { return false; },
              [this] (bool on) { source.unity = on; }, [this] (bool on) { source.delta = on; } }),
          grMeter (history, { &PreviewPeak::reduction }, "Gain Reduction", { .kind = PeakMeter::Kind::reduction, .lowDb = -24, .barThickness = 10 }),
          inputMeter (history, { &PreviewPeak::input, &PreviewPeak::rightInput }, "Input",
                      { .lowDb = -48, .highDb = 0, .showsNumber = false, .barNames = { "Left", "Right" } }),
          outputMeter (history, { &PreviewPeak::output, &PreviewPeak::rightOutput }, "Output",
                       limiterOutput (p, PeakMeter::Orientation::standing)),
          standing (*feed, { .targetShortName = [this] { return feed->shortName(); } }),
          strip (parameters (p), LimiterStrip::Variant::full, chooseStyle (parameters (p), session.editHistory())),
          sessionRef (session),
          compactStrip (parameters (p), LimiterStrip::Variant::compact, chooseStyle (parameters (p), session.editHistory())),
          compactPeak (history, { &PreviewPeak::output, &PreviewPeak::rightOutput }, "Output", limiterOutput (p, PeakMeter::Orientation::lying)),
          compactReduction (history, { &PreviewPeak::reduction }, "Gain Reduction", { .orientation = PeakMeter::Orientation::lying, .kind = PeakMeter::Kind::reduction, .lowDb = -32.0 }),
          loudnessPanel (*feed, { .orientation = LoudnessPanel::Orientation::lying, .targetShortName = [this] { return feed->shortName(); } }),
          fullTargets (standing, *feed, session.editHistory()), compactTargets (loudnessPanel, *feed, session.editHistory()),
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
        showLoudness.setCompact (std::nullopt);
        showLoudness.setClickingTogglesState (true);
        staple::setHelp (showLoudness, "Show or hide the loudness meter", "Loudness");
        showLoudness.onClick = [this] { resized(); };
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

        int order = firstFocusOrder;
        for (juce::Component* child : std::initializer_list<juce::Component*> { &display, &grMeter, &grLabel, &inputMeter, &inLabel, &outputMeter, &outLabel, &showLoudness, &strip, &standing, &compactStrip, &scaleChip, &compactPeak, &compactReduction, &loudnessPanel })
        {
            content().addAndMakeVisible (*child);
            child->setExplicitFocusOrder (order++);
        }
        footer.uiScaleMenu().onPicked = [this] (int) { applyUiScale(); };
        display.attachFooter (footer, showLoudness);
        open (footer);
    }

    void layOutBody (juce::Rectangle<int> area) override
    {
        const bool compact = sessionRef.view() == Session::View::compact;
        const bool loudness = scales.at (static_cast<size_t> (scaleIndex)).loudness;
        for (auto* control : std::initializer_list<juce::Component*> { &display, &grMeter, &grLabel, &inputMeter, &inLabel, &outputMeter, &outLabel, &showLoudness, &strip })
            control->setVisible (! compact);
        display.speedChip().setVisible (! compact);
        standing.setVisible (! compact && showLoudness.getToggleState());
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
        constexpr int gap = 8, wide = 34, narrow = 20;
        auto input = area.removeFromLeft (narrow);
        inLabel.setBounds (input.removeFromBottom (MeterLabel::lineHeight));
        inputMeter.setBounds (input);
        area.removeFromLeft (12);
        const int levels = wide * 2 + gap;
        auto meters = area.removeFromRight (levels + (standing.isVisible() ? gap + LoudnessPanel::standingWidth : 0));
        auto placeMeter = [&meters] (PeakMeter& meter, MeterLabel& label, int widthPx) {
            auto column = meters.removeFromLeft (widthPx);
            label.setBounds (column.removeFromBottom (MeterLabel::lineHeight));
            meter.setBounds (column);
            meters.removeFromLeft (gap);
        };
        placeMeter (grMeter, grLabel, wide);
        placeMeter (outputMeter, outLabel, wide);
        if (standing.isVisible()) standing.setBounds (meters);
        area.removeFromRight (12);
        display.setBounds (area);
    }

    std::shared_ptr<LoudnessFeed> feed;
    PreviewHistory source;
    LevelHistory<PreviewPeak> history;
    PeakHistoryGraph graph;
    LimiterDisplay display;
    PeakMeter grMeter, inputMeter, outputMeter;
    MeterLabel grLabel { "GR" }, inLabel { "In" }, outLabel { "Out" };
    LoudnessPanel standing;
    staple::PillButton showLoudness { "Loudness" };
    LimiterStrip strip;
    Session& sessionRef;
    LimiterStrip compactStrip;
    PeakMeter compactPeak, compactReduction;
    LoudnessPanel loudnessPanel;
    LoudnessBindings fullTargets, compactTargets;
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
    static constexpr int width = 1400, height = 860, compactWidth = 680;

    static Session::Config configForGallery (GalleryProcessor& galleryProcessor)
    {
        static constexpr char light[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="comp_follow" value="0"/><PARAM id="comp_threshold" value="-14"/></plugkit_gallery>)";
        static constexpr char firm[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="comp_follow" value="0"/><PARAM id="comp_threshold" value="-28"/></plugkit_gallery>)";
        auto c = Editor::commonConfig (galleryProcessor);
        c.productName = "PlugKit Gallery Comp1";
        c.compactWindow = { { 960, 520 }, { 960, 520 }, { 1600, 1000 } };
        c.presetFileExtension = ".comp1gallerypreset";
        c.factoryPresets = { { "Light touch", light, sizeof (light) - 1 }, { "Firm control", firm, sizeof (firm) - 1 } };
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
          view (p.parameter ("comp_view"), session.editHistory(), "Mode")
    {
        content().addAndMakeVisible (body);
        body.setExplicitFocusOrder (firstFocusOrder);
        staple::setHelp (source, "Load timing and detector settings for the source while keeping Threshold.");
        staple::setHelp (style, "Choose how the compressor responds to peaks and recovers.");
        staple::setHelp (view, "Switch between the Quick fader and detailed compressor controls.");
        slot.addAndMakeVisible (source);
        slot.addAndMakeVisible (style);
        footer.addLeft (slot, [this] { return source.isVisible() ? source.getIdealWidth() : style.getIdealWidth(); });
        footer.addRight (advanced, [this] { return advanced.isVisible() ? advanced.getIdealWidth() : 0; });
        footer.addRight (view, [this] { return showsCompactView() ? 0 : view.getIdealWidth(); });
        footer.viewSwitch().onPicked = [this] { applyUiScale(); };
        footer.uiScaleMenu().onPicked = [this] (int) { applyUiScale(); };
        open (footer);
    }

    void layOutBody (juce::Rectangle<int> area) override
    {
        const bool compact = showsCompactView();
        const bool quick = ! compact && quickMode;
        source.setVisible (quick);
        style.setVisible (! quick);
        advanced.setVisible (! quick && ! compact);
        view.setVisible (! compact);
        footer.resized();
        if (showControls) showControls (quick, compact);
        const int w = compact ? compactWidth : 1000, h = compact ? 316 : 520;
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
    std::function<void (bool, bool)> showControls;
    bool quickMode = true;
    juce::Component body;
    PluginFooter footer;
    FooterAdvanced advanced;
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
