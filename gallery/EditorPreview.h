#pragma once

#include "LoudnessPreview.h"

#include "GalleryProcessor.h"
#include "plugkit/TwoStageLimiter.h"
#include "plugkit/ui/EditorShell.h"
#include "plugkit/ui/LimiterDisplay.h"
#include "plugkit/ui/LimiterStrip.h"
#include "plugkit/ui/OutputMeter.h"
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
    double output, input;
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
            dest[i] = { output, input };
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
class Editor final : public EditorShell
{
public:
    static constexpr int width = 1000, height = 618;

    static Session::Config configForGallery()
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

    Editor (GalleryProcessor& p, Session& session)
        : EditorShell (p, session, { "limiter1", "bypass" }), source (p), history (*this, source),
          graph (history, &PreviewPeak::output, &PreviewPeak::output, &PreviewPeak::input, &PreviewPeak::input, p, source.bypass),
          display (graph, p.parameter ("ceiling"), {
              [this] { return source.unity; }, [this] { return source.delta; }, [] { return false; },
              [this] (bool on) { source.unity = on; }, [this] (bool on) { source.delta = on; } }),
          meter (p), strip (parameters (p), LimiterStrip::Variant::full, chooseStyle (parameters (p), session.editHistory())),
          footer (p, p.parameterState(), session, footerConfig (p)),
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
        history.tick (0);
        int order = firstFocusOrder;
        for (juce::Component* child : std::initializer_list<juce::Component*> { &display, &meter, &strip })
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
        strip.setBounds (area.removeFromBottom (strip.idealHeight()));
        area.removeFromBottom (12);
        meter.setBounds (area.removeFromRight (staple::tokens::layout::meterWidth));
        area.removeFromRight (12);
        display.setBounds (area);
    }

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

    PreviewHistory source;
    LevelHistory<PreviewPeak> history;
    PeakHistoryGraph graph;
    LimiterDisplay display;
    OutputMeter meter;
    LimiterStrip strip;
    PluginFooter footer;
    QualityPopover::Parameters qualityParameters;
    FooterReadout quality { "Quality", "Quality", "Set True Peak, oversampling, dither and DC filtering." };
    QualityPopover qualityCard;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> readings;
    juce::ParameterAttachment followBypass;
};

// Fit 100% in the card. Larger host scale settings scroll inside it instead of clipping the footer.
class Frame final : public juce::Component
{
public:
    Frame (GalleryProcessor& p, float scale)
        : session (p, p.parameterState(), Editor::configForGallery()), editor (p, session)
    {
        editor.setTransform (juce::AffineTransform::scale (scale));
        canvas.addAndMakeVisible (editor);
        canvas.childBoundsChanged (&editor);
        viewport.setViewedComponent (&canvas, false);
        addAndMakeVisible (viewport);
    }
    ~Frame() override { viewport.setViewedComponent (nullptr, false); }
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
    Editor editor;
    juce::Viewport viewport;
};
} // namespace gallery::preview
