#include "PageBuilders.h"
#if defined (PLUGKIT_GALLERY_EDITORS)
#include "NativeEditors.h"
#endif

#include "EditorPreview.h"
#include "plugkit/ui/GainReductionMeter.h"
#include "plugkit/ui/LimiterDisplay.h"
#include "plugkit/ui/LimiterStrip.h"
#include "plugkit/ui/LoudnessPanel.h"
#include "plugkit/ui/MeterLabel.h"
#include "plugkit/ui/OutputMeter.h"
#include "plugkit/ui/OutputPopover.h"
#include "plugkit/ui/OutputReadout.h"
#include "plugkit/ui/PeakHistoryGraph.h"
#include "plugkit/ui/PeakMeter.h"
#include "plugkit/ui/QualityPopover.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/staple/controls/DisplayTray.h"
#include "plugkit/ui/staple/controls/FaderColumn.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/LinkedDrag.h"
#include "plugkit/ui/staple/controls/PillButton.h"
#include "plugkit/ui/staple/controls/TextChip.h"

#include <cmath>

namespace gallery::catalogue
{
// Meters and footer ------------------------------------------------------------------------------------------------

// A Gain Reduction that swells and recovers, for the meter.
struct Swell final : plugkit::ui::LevelReading
{
    double next (double) override
    {
        const double t = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        return std::max (0.0, 6.0 + 5.0 * std::sin (t * 1.7));
    }
};

void faderStudy (PageContext&);

void metersPage (PageContext& page)
{
    {
        auto& s = page.add ("Stereo VU", "ui/plugkit/ui/VuMeter.h  +  plugkit/VuDetector.h",
                            "Average output level on the same needles as Limiter1. Change the 0 VU reference to compare calibration. The stereo tones are simulated.", 646, 236);
        auto& vu = s.make<plugkit::ui::VuMeter>();
        s.place (vu, s.stageBounds());
        struct Tones final : juce::Timer
        {
            explicit Tones (plugkit::ui::VuMeter& target) : meter (target)
            {
                detector.prepare (12000);
                for (int i = 0; i < 12; ++i) timerCallback();
                startTimerHz (30);
            }
            ~Tones() override { stopTimer(); }
            void timerCallback() override
            {
                std::array<float, 400> left, right;
                for (size_t i = 0; i < left.size(); ++i)
                {
                    const double time = static_cast<double> (sample++) / 12000.0;
                    const auto tone = std::sin (juce::MathConstants<double>::twoPi * 440 * time);
                    left[i] = static_cast<float> (tone * (0.15 + 0.08 * std::sin (time * 3.1)));
                    right[i] = static_cast<float> (tone * (0.14 + 0.09 * std::sin (time * 3.7 + 0.6)));
                }
                const float* channels[] { left.data(), right.data() };
                detector.process (channels, 2, 400);
                meter.setLevels (detector.levels());
            }
            plugkit::ui::VuMeter& meter;
            plugkit::VuDetector detector;
            std::uint64_t sample = 0;
        };
        s.make<Tones> (vu);
    }
    for (bool output : { true, false })
    {
        auto& s = page.add (output ? "OutputMeter" : "GainReductionMeter",
                            output ? "ui/plugkit/ui/OutputMeter.h" : "ui/plugkit/ui/GainReductionMeter.h",
                            output ? "Stereo peak and RMS. Compare the scale with a held peak readout in dBFS."
                                   : "Reduction on a 24 dB scale. Compare the scale with a live dB readout.", 216, 320);
        auto& rail = s.make<Painted> ([&s] (juce::Graphics& g, juce::Rectangle<int> bounds) {
            g.setGradientFill (juce::ColourGradient::vertical (staple::LookAndFeel::surface (s, colour::refinedFaceEdge), 0, colour::bg0, 320));
            g.fillRoundedRectangle (bounds.toFloat(), t::size::r3);
            g.setColour (colour::line2);
            g.drawVerticalLine (108, 20, 300);
        });
        s.place (rail, s.stageBounds());
        for (bool numeric : { false, true })
        {
            const int width = t::layout::meterWidth;
            const int centre = numeric ? 162 : 54;
            s.place (s.make<plugkit::ui::MeterLabel> (numeric ? "Value" : "Scale"), { centre - 54, 291, 108, plugkit::ui::MeterLabel::lineHeight });
            const juce::Rectangle<int> bounds { centre - width / 2, 16, width, 260 };
            if (output)
            {
                auto& meter = s.make<plugkit::ui::OutputMeter> (page.processor);
                meter.showNumberAbove (numeric);
                s.place (meter, bounds);
            }
            else
            {
                auto& meter = s.make<plugkit::ui::GainReductionMeter> (std::make_unique<Swell>(), "Gain Reduction", 24.0);
                meter.showNumberAbove (numeric);
                s.place (meter, bounds);
            }
        }
        s.setFixed (true);
    }

    faderStudy (page);
}

std::shared_ptr<preview::Frame> editorPage (PageContext& page, std::shared_ptr<preview::Frame> frame = {})
{
    constexpr int width = preview::Editor::width, height = preview::Editor::height;
    const bool footer = frame != nullptr;
    auto& s = footer ? page.add ("Plugin footer   /   Simulated limiter", "PluginFooter.h  +  OutputReadout.h  +  ViewSwitch.h  +  UiScaleMenu.h",
                                "Open the quality summary for processing options. Drag In or Out for level. Click Out for pan, Mix and Unity. The last two icons switch views and set UI scale.", width, height)
                     : page.add ("limiter1   /   Simulated editor", "EditorShell + HeaderBar + LimiterDisplay + LimiterStrip + PluginFooter",
                        "Adjust Clip on Gain and drag Ceiling on OUT in either layout. Level, VU and Loudness share the same simulated stereo loop.", width, height);
    if (! frame) frame = std::make_shared<preview::Frame> (page.processor, 1.0f);
    auto& editor = s.keep (frame);
    s.place (editor, { 0, 0, width, height });
    s.onFit = [&s, &editor] (int available) { s.fitWindow (available, editor.editor, editor, width, height); };
    juce::Component& target = footer ? static_cast<juce::Component&> (editor.editor.footer.outputReadout())
                                     : editor.editor.strip.gain().knob();
    s.setHoverTarget (target);
    if (page.state == State::hover)
        s.setOnShown ([&editor, &target] { editor.editor.helpStrip().showHelpOf (&target); });
    editor.editor.history.tick (0);
    return frame;
}

// Both studies drive the same transient monitor controls as the assembled editor.
// The controls live in different specimens, so guard the return path during teardown.
void mirrorMonitor (juce::Button& study, juce::Button& editor)
{
    const auto sync = [copy = juce::Component::SafePointer<juce::Button> (&study), &editor] {
        if (! copy) return;
        copy->setToggleState (editor.getToggleState(), juce::dontSendNotification);
        staple::setHelp (*copy, staple::helpTextOf (editor), editor.getTitle());
    };
    sync();
    editor.onClick = [commit = std::move (editor.onClick), sync] {
        commit();
        sync();
    };
    study.onClick = [&study, &editor] { editor.setToggleState (study.getToggleState(), juce::sendNotificationSync); };
}

void footerPage (PageContext& page)
{
    using namespace plugkit::ui;
    auto frame = std::make_shared<preview::Frame> (page.processor, 1.0f);
    auto place = [] (Specimen& s, juce::Component& control, int width) {
        staple::TextChip::markFooter (s.stage());
        s.place (control, s.stageBounds().withSizeKeepingCentre (width, t::footer::itemHeight));
    };
    {
        auto& s = page.add ("Footer selector", "FooterSelector.h  +  ChoiceChip.h",
                            "Choose a limiter Style here or in the editor below. Each Style sets Attack and Release together.", 290, 56);
        auto& history = s.keep (frame).session.editHistory();
        auto& style = s.make<FooterSelector> (page.parameter ("limiter_style"), history, "Style",
            FooterSelector::presetChoice ({ .choose = preview::chooseStyle (preview::parameters (page.processor), history) }));
        limiterFooter::configureStyle (style);
        place (s, style, style.getIdealWidth());
        s.setHoverTarget (style.chip());
    }
    {
        auto& s = page.add ("Input and Output", "PluginFooter.h  +  OutputPopover.h",
                            "Open Out for gain, pan and Mix. The equals sign toggles Unity on Limiter1. Close Out to see its indicator.", 460, 284);
        auto& strip = s.make<PluginFooter> (page.processor, page.processor.parameterState(), s.keep (frame).session, preview::Editor::limiterFooter (page.processor));
        auto& unity = s.make<OutputToggle> ("Unity", std::nullopt, "=");
        strip.outputPopover().setMonitorToggle (unity);
        mirrorMonitor (unity, frame->editor.display.unityButton());
        strip.refresh();
        strip.viewSwitch().onPicked = [&editor = frame->editor] { editor.applyUiScale(); };
        strip.uiScaleMenu().onPicked = [&editor = frame->editor] (int) { editor.applyUiScale(); };
        s.place (strip, s.stageBounds().removeFromBottom (t::layout::footerHeight));
        s.setOnShown ([&strip] { if (! strip.outputReadout().isOpen()) strip.outputReadout().onClick(); });
    }
    {
        auto& s = page.add ("Delta", controls + "IconButton.h",
                            "Click Delta or press Return to switch the simulated limiter below to the difference signal. Repeat to return to the mix.", 290, 56);
        auto& editor = s.keep (frame).editor;
        auto& button = s.make<staple::IconButton> ("Delta", staple::Icon::delta);
        button.setTitle ("Delta");
        button.setClickingTogglesState (true);
        button.setIconSize (editor.display.deltaButton().getIconSide());
        place (s, button, editor.display.deltaButton().getWidth());
        mirrorMonitor (button, editor.display.deltaButton());
        s.setHoverTarget (button);
    }
    {
        auto& s = page.add ("View and UI scale", "ViewSwitch.h  +  UiScaleMenu.h",
                            "Switch the editor below between Full and Compact or change its scale. The view icon names the destination.", 290, 56);
        auto& session = s.keep (frame).session;
        auto& view = s.make<ViewSwitch> (session);
        auto& scale = s.make<UiScaleMenu> (session);
        view.onPicked = [&editor = frame->editor] { editor.applyUiScale(); };
        scale.onPicked = [&editor = frame->editor] (int) { editor.applyUiScale(); };
        constexpr int side = t::footer::itemHeight;
        auto row = s.stageBounds().withSizeKeepingCentre (side * 2 + t::footer::gap, side);
        s.place (view, row.removeFromLeft (side));
        s.place (scale, row.removeFromRight (side));
    }
    editorPage (page, frame);
}

void faderStudy (PageContext& page)
{
    using namespace plugkit::ui;
    using preview::PreviewPeak;
    auto& s = page.add ("Faders and loudness meters", "LimiterDisplay + FaderColumn + DisplayTray + LoudnessPanel",
                        "Independent stereo test signal. Set Gain and Ceiling, then open LUFS to inspect measured loudness.", 716, 326);
    auto& session = s.make<Session> (page.processor, page.processor.parameterState(), preview::Editor::configForGallery (page.processor));
    auto& feed = s.make<preview::LoudnessFeed> (page.processor);
    auto& source = s.make<preview::PreviewHistory> (page.processor);
    source.loudness = &feed;
    auto& history = s.make<LevelHistory<PreviewPeak>> (s.stage(), source);
    auto& graph = s.make<PeakHistoryGraph> (history, &PreviewPeak::output, &PreviewPeak::rightOutput,
                                            &PreviewPeak::input, &PreviewPeak::rightInput, page.processor, source.bypass, &PreviewPeak::reduction);
    auto& display = s.make<LimiterDisplay> (graph, page.parameter ("ceiling"), LimiterDisplay::Monitor {
        [&source] { return source.unity; }, [&source] { return source.delta; }, [] { return false; },
        [&source] (bool on) { source.unity = on; }, [&source] (bool on) { source.delta = on; } });
    const juce::Rectangle<int> plot { 106, 0, 515, 284 };
    s.place (display, plot);
    auto& gain = s.make<staple::FaderColumn> ("Gain", "Drive the limiter", 0, 24);
    auto& ceiling = s.make<staple::FaderColumn> ("Ceiling", "Limit the output peak", -12, 0);
    for (auto* column : { &gain, &ceiling })
    {
        auto& parameter = page.parameter (column == &gain ? "limiter_gain" : "ceiling");
        column->fader().describe (parameter);
        column->fader().setDoubleClickReturnValue (true, parameter.convertFrom0to1 (parameter.getDefaultValue()));
        s.make<juce::ParameterAttachment> (parameter, [column] (float) { column->repaint(); });
        s.make<staple::ThresholdAttachment> (column->fader(), parameter, nullptr, nullptr);
    }
    gain.setValueRides (true);
    ceiling.setTray ("LUFS");
    s.place (gain, { 0, 0, 106, 284 });
    s.place (ceiling, { 631, 0, 84, 320 });
    auto& lying = s.make<LoudnessPanel> (feed);
    s.make<LoudnessTargetBinding> (lying, feed.target, feed.custom, session.editHistory());
    auto& tray = s.make<staple::DisplayTray> ("Loudness");
    s.place (tray, plot);
    tray.setContent (&lying, { 494, 240 });
    tray.onToggled = [&ceiling] (bool open) { ceiling.setTrayOpen (open); };
    ceiling.onTrayToggled = [&tray] (bool open) { tray.setOpen (open, true); };
    const bool open = page.state == State::hover;
    tray.setOpen (open, false);
    ceiling.setTrayOpen (open);
    s.setHoverTarget (*ceiling.trayButton());
    source.display = &display;
    history.tick (0);
}

void limiterPage (PageContext& page)
{
    using namespace plugkit::ui;
    // With a product open, use its actual display, parameter objects and edit history.
    // No second limiter, meter history or hidden processing session.
    auto frame = page.liveEditor ? std::shared_ptr<preview::Frame>() : editorPage (page);
    auto* programme = frame ? &frame->editor.programme : descendant<LoudnessPanel> (*page.liveEditor);
    auto* display = frame ? &frame->editor.display : descendant<LimiterDisplay> (*page.liveEditor);
    if (! programme || ! display) { jassertfalse; return; }
    {
        auto& s = page.add ("limiter1   /   Quality", "ui/plugkit/ui/QualityPopover.h",
                            "Check latency at 48 kHz as you adjust Lookahead and oversampling. Dither and shaping undo together.", 292, 298);
        const auto parameter = [&page] (const char* id) -> juce::RangedAudioParameter& {
#if defined (PLUGKIT_GALLERY_EDITORS)
            if (page.liveStudies) return page.liveStudies->bindings.at (id).product;
#endif
            return page.parameter (id);
        };
        auto* session = frame ? &frame->session : nullptr;
        std::function<double()> rate = [] { return 48000.0; };
#if defined (PLUGKIT_GALLERY_EDITORS)
        if (auto* live = page.liveStudies)
        {
            auto* processor = live->instance.processor.get();
            session = &live->factory.session (*processor);
            rate = [processor] { return processor->getSampleRate(); };
        }
#endif
        jassert (session != nullptr);
        auto& history = session->editHistory();
        auto& study = page.add ("limiter1   /   Loudness", "LoudnessPanel.h",
                                "Integrated measures the pass. Inspect Short Term history or drag the target line to change the reference without changing Gain.", 780, 272);
        auto& loud = study.make<LoudnessPanel> (programme->loudnessSource());
        loud.setName ("Loudness study");
        study.make<LoudnessTargetBinding> (loud, parameter ("limiter_target"), parameter ("limiter_custom_target"), history);
        study.place (loud, study.stageBounds());
        struct FollowLoudness : EditorTick::Client
        {
            FollowLoudness (LoudnessPanel& from, LoudnessPanel& to) : Client (static_cast<juce::Component&> (to)), original (from), copy (to) {}
            void tick (double) override
            {
                copy.setMonitor (original.getMonitor());
                copy.setShowMomentary (original.showsMomentary());
            }
            LoudnessPanel &original, &copy;
        };
        study.make<FollowLoudness> (*programme, loud);
        QualityPopover::Parameters p { parameter ("true_peak"), parameter ("oversampling"), parameter ("dither"),
                                       parameter ("shaping"), parameter ("dc_filter"), &parameter ("lookahead"), rate };
        auto& popup = s.make<QualityPopover> (p, history);
        auto& button = popup.readout();
        s.place (button, { 80, 258, 202, 28 });
        popup.attachTo (button, s.stage());
        s.setOnShown ([&button] { if (! button.isOpen()) button.onClick(); });
        auto& undo = s.make<staple::PillButton> ("Undo");
        s.place (undo, { 8, 260, 66, 24 });
        staple::setHelp (undo, "Undo the last edit in the limiter preview or its studies.", "Undo");
        undo.onClick = [&history] { history.undo(); };
    }
    {
        const int width = t::layout::editorMediumWidth;
        const int height = 232;
        auto& s = page.add ("limiter1   /   Gain and processing controls", "ui/plugkit/ui/LimiterStrip.h",
                            "Adjust Clip on the small dial attached to Gain. The A beside Release toggles Auto. Alt/Option-drag Gain to lower Ceiling as Gain rises.",
                            width, height + 2);
        const auto params = preview::parameters (page.processor);
        auto& strip = s.make<LimiterStrip> (params, display->ceilingLine());
        auto& holder = s.make<juce::Component>();
        s.place (holder, s.stageBounds());
        holder.addAndMakeVisible (strip);
        strip.setSize (width, strip.idealHeight());
        s.onFit = [&s, &strip, &holder, width, height] (int available) {
            const int shown = std::min (width, available);
            const float scale = static_cast<float> (shown) / static_cast<float> (width);
            strip.setTransform (juce::AffineTransform::scale (scale));
            s.stage().setSize (shown, juce::roundToInt (static_cast<float> (height) * scale) + 2);
            holder.setBounds (s.stageBounds());
        };
        s.setHoverTarget (strip.gain().knob());
    }
}
} // namespace gallery::catalogue
