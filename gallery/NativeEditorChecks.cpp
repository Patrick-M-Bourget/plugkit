#include "plugkit/ui/staple/Help.h"
#include "ProductPalette.h"
// Exercise the optional product build in the app, with the same page lifetime as navigation.
#include "NativeEditors.h"
#if JUCE_MAC
#include <CoreFoundation/CoreFoundation.h>
#endif
#if defined (PLUGKIT_GALLERY_NOISE1)
#include "noise1/plugin/Body.h"
#include "noise1/plugin/PluginEditor.h"
#endif
#include "plugkit/ui/EditorShell.h"
#include "plugkit/ui/AnalyzerPopover.h"
#include "plugkit/ui/ReverbVisualizer.h"
#include "plugkit/ui/eq/EqDisplay.h"
#include "plugkit/ui/PluginFooter.h"
#include "plugkit/ui/PresetBar.h"
#include "plugkit/ui/OutputLevelSource.h"
#include "plugkit/ui/OutputMeter.h"
#include "plugkit/ui/MeterLabel.h"
#include "plugkit/ui/PeakMeter.h"
#include "plugkit/ui/GainReductionMeter.h"
#include "plugkit/ui/LimiterStrip.h"
#include "plugkit/ui/QualityPopover.h"
#include "plugkit/ui/LimiterDisplay.h"
#include "plugkit/ui/LoudnessPanel.h"
#include "plugkit/ui/FooterAdvanced.h"
#include "plugkit/ui/FooterSelector.h"
#include "plugkit/ui/WetGateBinding.h"
#include "plugkit/ui/ViewSwitch.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/HeroControl.h"
#include "plugkit/ui/staple/controls/SectionTab.h"
#include "plugkit/ui/staple/controls/SlideOutPanel.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"
#include "plugkit/ui/FooterReadout.h"
#include "plugkit/ui/staple/controls/KnobTooltip.h"
#include "plugkit/ui/staple/controls/Wheel.h"
#include "plugkit/ui/staple/controls/ChoiceChip.h"
#include "plugkit/ui/staple/controls/SegmentedSwitch.h"

#include <iostream>
#include <limits>

namespace gallery
{
namespace
{
template <typename T>
T* first (juce::Component& parent, const juce::String& name = {}, bool showingOnly = false)
{
    for (auto* c : parent.getChildren())
    {
        if (showingOnly && ! c->isShowing()) continue;
        if (auto* found = dynamic_cast<T*> (c); found && (name.isEmpty() || found->getName() == name)) return found;
        if (auto* found = first<T> (*c, name, showingOnly)) return found;
    }
    return nullptr;
}

// Report the host surface from the same processor and bindings we test.
// A factory default is not necessarily a neutral setting. Momentary editor
// actions have no host parameter and are covered by the interaction checks.
bool writeParameterInventory (const LiveStudies& live, const juce::File& file)
{
    juce::Array<juce::var> rows;
    for (auto* parameter : live.instance.processor->getParameters())
    {
        auto* named = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
        if (! named || named->paramID.isEmpty()) return false;
        auto row = juce::DynamicObject::Ptr (new juce::DynamicObject());
        row->setProperty ("product", live.factory.name);
        row->setProperty ("id", named->paramID);
        row->setProperty ("name", named->getName (128));
        row->setProperty ("unit", named->getLabel());
        row->setProperty ("defaultText", named->getText (named->getDefaultValue(), 128));
        row->setProperty ("automatable", named->isAutomatable());
        juce::Array<juce::var> studies;
        for (const auto& [id, binding] : live.bindings)
            if (&binding.product == named)
            {
                auto study = juce::DynamicObject::Ptr (new juce::DynamicObject());
                study->setProperty ("id", id);
                study->setProperty ("inverted", binding.inverted);
                studies.add (study.get());
            }
        row->setProperty ("studies", studies);
        rows.add (row.get());
    }
    return ! rows.isEmpty() && file.replaceWithText (juce::JSON::toString (rows));
}

// Check the actual parameters after APVTS construction, including controls
// which already use shared definitions (such as the Output section).
bool checkStudies (const LiveStudies& live)
{
    bool ok = live.complete && ! live.bindings.empty();
    for (const auto& [id, binding] : live.bindings)
    {
        auto& source = binding.product;
        auto* example = live.studies->parameterState().getParameter (id);
        if (! example)
        {
            std::cerr << live.factory.name << " missing study " << id << std::endl;
            ok = false;
            continue;
        }
        const auto expected = [&] (float value) { return binding.inverted ? 1.0f - value : value; };
        bool same = juce::approximatelyEqual (source.getNormalisableRange().interval, example->getNormalisableRange().interval)
                    && std::abs (expected (source.getDefaultValue()) - example->getDefaultValue()) < 1.0e-5f;
        if (dynamic_cast<juce::AudioParameterFloat*> (example))
            same = same && example->getLabel() == source.getLabel();
        for (int n = 0; n <= 16; ++n)
        {
            const auto position = static_cast<float> (n) / 16;
            // For an inverted switch either side resolves its own halfway tie.
            if (binding.inverted && n == 8) continue;
            same = same && juce::approximatelyEqual (expected (source.convertFrom0to1 (position)), example->convertFrom0to1 (expected (position)));
        }
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (&source))
        {
            auto* menu = dynamic_cast<juce::AudioParameterChoice*> (example);
            same = same && menu && menu->choices == choice->choices;
        }
        if (! same)
        {
            std::cerr << live.factory.name << " study differs for " << id << std::endl;
            ok = false;
        }
    }
    std::cout << live.factory.name << " checked " << live.bindings.size() << " linked parameters" << std::endl;
    return ok;
}

juce::MouseEvent pointerAt (juce::Component& target, juce::Point<float> point, juce::ModifierKeys mods, int clicks = 0,
                            std::optional<juce::Point<float>> downAt = std::nullopt)
{
    using Source = juce::MouseInputSource;
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), point, mods,
             Source::defaultPressure, Source::defaultOrientation, Source::defaultRotation, Source::defaultTiltX,
             Source::defaultTiltY, &target, &target, now, downAt.value_or (point), now, clicks, downAt.has_value() && *downAt != point };
}

void wheelStep (juce::Component& target, juce::Point<float> point, bool fine, bool down = false)
{
    juce::MouseWheelDetails wheel {};
    wheel.deltaY = down ? -0.1f : 0.1f;
    target.mouseWheelMove (pointerAt (target, point, fine ? juce::ModifierKeys::shiftModifier : 0), wheel);
}

staple::Knob* firstEditableRing (juce::Component& parent)
{
    for (auto* c : parent.getChildren())
    {
        if (! c->isShowing() || ! c->isEnabled()) continue;
        if (auto* knob = dynamic_cast<staple::Knob*> (c))
            if (knob->isOnRing (knob->getFaceCentre().translated (0, -knob->getFaceRadius() - 5))) return knob;
        if (auto* found = firstEditableRing (*c)) return found;
    }
    return nullptr;
}

void clickReadout (juce::Component& readout, int clicks)
{
    const auto point = readout.getLocalBounds().toFloat().getCentre();
    const auto event = [&] (juce::ModifierKeys mods) { return pointerAt (readout, point, mods, clicks); };
    readout.mouseDown (event (juce::ModifierKeys::leftButtonModifier));
    readout.mouseUp (event ({}));
    if (clicks > 1) readout.mouseDoubleClick (event ({}));
}

void pump (int ms)
{
    for (int n = 0; n < ms; n += 10)
    {
        juce::Timer::callPendingTimersSynchronously();
        juce::Thread::sleep (10);
    }
}

// Return posts a JUCE command. The timer-only pump above cannot deliver it.
bool activateMonitor (juce::Button& button)
{
    if (! button.isShowing() || ! button.isEnabled()) return false;
   #if JUCE_MAC
    if (! static_cast<juce::Component&> (button).keyPressed (juce::KeyPress (juce::KeyPress::returnKey)))
        return false;
    CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.08, false);
   #else
    button.setToggleState (! button.getToggleState(), juce::sendNotificationSync);
   #endif
    return true;
}

// Wait for an actual short-term window, including on slower rendering machines.
bool hasShortTermWindow (const plugkit::ui::LoudnessPanel& panel)
{
    for (int n = 0; n < 110 && panel.reading().seconds < 3.2; ++n) pump (50);
    const auto& reading = panel.reading();
    return reading.seconds >= 3.0 && std::isfinite (reading.integrated) && std::isfinite (reading.shortTerm);
}
} // namespace

bool verifyNativeEditors (GalleryProcessor& fallback, const juce::File& folder)
{
    using namespace plugkit::ui;
    using Look = staple::LookAndFeel;
    namespace colour = staple::tokens::colour;
    if (folder.createDirectory().failed()) return false;
    Look look;
    look.setRefinedSurfaces (true);
    juce::Component root;
    root.setLookAndFeel (&look);
    root.addToDesktop (0);
    root.setVisible (true);
    // The IDs differ where the shared Gallery hosts more than one example
    // of the same control. Exercise a primary control in each direction.
    struct Test
    {
        const char* slug;
        int width, height;
        const char* nativeId;
        const char* studyId;
        float value;
        bool compact;
    };
    namespace sizes = staple::tokens::layout;
    constexpr Test cases[] {
        { "comp1", sizes::editorMediumWidth, sizes::editorMediumHeight, "attack", "comp_attack", 12, true },
        { "delay1", sizes::editorLargeWidth, sizes::editorLargeHeight, "feedback", "feedback", 65, false },
        { "eq1", sizes::editorLargeWidth, sizes::editorLargeHeight, "gain_scale", "gain_scale", 130, false },
        { "gate1", sizes::editorSmallWidth, sizes::editorSmallHeight, "gate_threshold", "threshold", -36, false },
        { "limiter1", sizes::editorMediumWidth, sizes::editorMediumHeight, "gain", "limiter_gain", 8, true },
        { "reverb1", sizes::editorLargeWidth, sizes::editorLargeHeight, "decay", "decay", 5, false },
        { "noise1", sizes::editorLargeWidth, sizes::editorLargeHeight, "mix", "mix", 67, false }
    };
    // Distinct gain offsets expose cross-talk between product sessions.
    const auto outputFor = [&cases] (const Test& test) { return -static_cast<float> (&test - cases + 1); };
    bool ok = true;
    LiveSessions sessions;
    const auto args = juce::JUCEApplication::getCommandLineParameterArray();
    const int pageAt = args.indexOf ("--page");
    const auto only = pageAt >= 0 ? args[pageAt + 1] : juce::String();
    if (pageSlug (only) == "footer")
    {
        auto failed = [] (int line) { std::cerr << "Footer comparison failed at line " << line << std::endl; return false; };
        GalleryView view (fallback);
        root.addAndMakeVisible (view);
        root.setSize (1440, 1024);
        view.setBounds (root.getLocalBounds());
        const auto show = [&] (const juce::String& slug) {
            const auto it = std::find_if (pages().begin(), pages().end(), [&] (const PageInfo& item) { return item.slug == slug; });
            if (it == pages().end()) return false;
            view.show (static_cast<int> (it - pages().begin()), State::rest);
            return true;
        };
        if (! show ("footer")) return failed (__LINE__);
        const auto rowFor = [&] (const Test& test) {
            auto* row = first<juce::Component> (view, juce::String (test.slug) + " footer comparison");
            return row ? first<PluginFooter> (*row) : nullptr;
        };
        const auto edit = [] (PluginFooter& footer, double db) {
            auto& gain = footer.outputReadout().outputGain();
            juce::Slider::ScopedDragNotification gesture (gain);
            gain.setValue (db, juce::sendNotificationSync);
        };
        const auto read = [] (PluginFooter& footer) { return footer.outputReadout().outputGain().getValue(); };
        auto save = [&] (const juce::String& name) {
            juce::MemoryOutputStream png;
            if (! juce::PNGImageFormat().writeImageToStream (view.createComponentSnapshot (view.getLocalBounds()), png)
                || ! folder.getChildFile (name + ".png").replaceWithData (png.getData(), png.getDataSize())) ok = false;
        };
        pump (180);
        save ("footer");
        std::map<juce::String, juce::AudioProcessor*> processors;
        for (const auto& test : cases)
        {
            auto* bar = rowFor (test);
            if (! findProduct (test.slug)) { if (bar) return failed (__LINE__); continue; }
            if (! bar || ! bar->isShowing() || ! bar->hasInput()) return failed (__LINE__);
            auto* editor = bar->findParentComponentOfClass<EditorShell>();
            if (! editor || editor->getAudioProcessor()->getActiveEditor() != editor) return failed (__LINE__);
            processors[test.slug] = editor->getAudioProcessor();
            edit (*bar, outputFor (test));
            bar->outputReadout().onClick();
            pump (185);
            auto& panel = bar->outputPopover();
            if (! panel.isShowing() || ! panel.getParentComponent()->getLocalBounds().contains (panel.getCardBounds() + panel.getPosition()))
                return failed (__LINE__);
            editor->helpStrip().showHelpOf (panel.mixKnob());
            pump (220);
            if (editor->helpStrip().shown().title != "Mix") return failed (__LINE__);
            if (juce::String (test.slug) == "limiter1") save ("footer-output");
            if (! panel.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) || panel.isShowing()
                || editor->helpStrip().shown().title == "Mix") return failed (__LINE__);
            if (juce::String (test.slug) == "limiter1")
            {
                auto* quality = first<FooterReadout> (*bar, "Quality", true);
                if (! quality) return failed (__LINE__);
                quality->onClick();
                editor->helpStrip().showHelpOf (quality);
                pump (250);
                auto* tray = first<QualityPopover> (view, {}, true);
                if (! tray || ! tray->getParentComponent()->getLocalBounds().contains (tray->getCardBounds() + tray->getPosition()))
                    return failed (__LINE__);
                save ("footer-quality");
                tray->close();
            }
            if (test.compact)
            {
                const auto width = editor->getWidth();
                bar->viewSwitch().onClick();
                if (! editor->showsCompactView() || editor->getWidth() >= width) return failed (__LINE__);
                bar->viewSwitch().onClick();
                if (editor->showsCompactView() || editor->getWidth() != width) return failed (__LINE__);
            }
            bar->uiScaleMenu().pick (125);
            const auto crop = editor->getParentComponent();
            if (crop->getWidth() != editor->getWidth() || ! crop->getLocalBounds().contains (crop->getLocalArea (bar, bar->getLocalBounds())))
                return failed (__LINE__);
            bar->uiScaleMenu().pick (100);
        }
        if (processors.empty()) return failed (__LINE__);
        for (const auto& test : cases)
        {
            if (! findProduct (test.slug)) continue;
            std::cout << "Checking footer " << test.slug << std::endl;
            auto* row = rowFor (test);
            if (! row) return failed (__LINE__);
            row->inputReadout().onClick(); // Navigate with an open tray.
            if (! show (test.slug)) return failed (__LINE__);
            auto* editor = first<EditorShell> (view);
            if (! editor || processors[test.slug] != editor->getAudioProcessor()) return failed (__LINE__);
            auto* bar = first<PluginFooter> (*editor);
            if (! bar || std::abs (read (*bar) - outputFor (test)) > 0.01) return failed (__LINE__);
            const juce::KeyPress undo ('z', juce::ModifierKeys::commandModifier, 0);
            if (! editor->keyPressed (undo) || std::abs (read (*bar)) > 0.01) return failed (__LINE__);
            edit (*bar, -outputFor (test));
            if (! show ("footer")) return failed (__LINE__);
            row = rowFor (test);
            if (! row || std::abs (read (*row) + outputFor (test)) > 0.01) return failed (__LINE__);
            auto* owner = row->findParentComponentOfClass<EditorShell>();
            if (! owner || ! owner->keyPressed (undo) || std::abs (read (*row)) > 0.01) return failed (__LINE__);
            edit (*row, outputFor (test));
            for (const auto& other : cases)
                if (findProduct (other.slug))
                {
                    auto* neighbour = rowFor (other);
                    if (! neighbour || std::abs (read (*neighbour) - outputFor (other)) > 0.01) return failed (__LINE__);
                }
        }
        auto* format = first<staple::SegmentedSwitch> (view, "Input format");
        if (! format || ! format->isShowing()) return failed (__LINE__);
        for (int mono : { 1, 0 })
        {
            clickReadout (format->segment (mono), 1);
            pump (180);
            for (const auto& test : cases)
                if (findProduct (test.slug))
                {
                    auto* bar = rowFor (test);
                    if (! bar || std::abs (read (*bar) - outputFor (test)) > 0.01
                        || processors[test.slug]->getMainBusNumInputChannels() != (mono ? 1 : 2)) return failed (__LINE__);
                }
        }
        view.usePluginPalettes();
        view.setSize (980, 700);
        auto* page = first<Page> (view);
        if (! page) return failed (__LINE__);
        save ("footer-fit");
        auto* size = first<staple::SegmentedSwitch> (view, "Preview size");
        if (! size) return failed (__LINE__);
        clickReadout (size->segment (1), 1);
        pump (140);
        if (page->getWidth() < sizes::editorLargeWidth) return failed (__LINE__);
        save ("footer-actual");
        return ok;
    }
    if (pageAt >= 0 && ! findProduct (only)) return false;
    // Use the real Gallery selector, including editor teardown, processor
    // reuse and stereo restoration. Run independently from stereo fixtures.
    if (args.contains ("--mono"))
    {
        auto failed = [] (int line) { std::cerr << "Mono check failed at line " << line << std::endl; return false; };
        GalleryView view (fallback);
        root.addAndMakeVisible (view);
        root.setSize (1440, 1024);
        view.setBounds (root.getLocalBounds());
        auto* format = first<staple::SegmentedSwitch> (view, "Input format");
        auto* accents = first<juce::ComboBox> (view, "Accent");
        if (! format || ! accents) return failed (__LINE__);
        for (const auto& test : cases)
        {
            const juce::String slug (test.slug);
            if (! findProduct (slug) || (only.isNotEmpty() && only != slug)) continue;
            const auto found = std::find_if (pages().begin(), pages().end(), [&] (const PageInfo& item) { return item.slug == slug; });
            if (found == pages().end()) return failed (__LINE__);
            std::cout << "Checking mono " << slug << std::endl;
            view.show (static_cast<int> (found - pages().begin()), State::rest);
            if (! format->isShowing()) return failed (__LINE__);
            auto* page = first<Page> (view);
            if (! page || ! page->liveStudies()) return failed (__LINE__);
            auto* processor = page->liveStudies()->instance.processor.get();
            const bool hasKey = processor->getBus (true, 1) != nullptr;
            auto* send = first<FooterSelector> (*page, "Sidechain", true);
            if (hasKey != (send != nullptr)) return failed (__LINE__);
            if (send)
            {
                if (send->chip().getButtonText() != "Offbeat") return failed (__LINE__);
                send->chip().pick (1);
            }
            page->liveStudies()->studies->set ("input_pan", -20);
            page->liveStudies()->studies->set ("output_pan", 30);
            pump (100);
            clickReadout (format->segment (1), 1);
            pump (1350);
            page = first<Page> (view);
            auto* editor = first<EditorShell> (view);
            auto* footer = first<PluginFooter> (view);
            const bool expanded = slug == "reverb1";
            if (! page || ! editor || ! footer || ! footer->hasInput() || processor != editor->getAudioProcessor()
                || processor->getMainBusNumInputChannels() != 1 || processor->getMainBusNumOutputChannels() != (expanded ? 2 : 1))
                return failed (__LINE__);
            if (hasKey)
            {
                send = first<FooterSelector> (*page, "Sidechain", true);
                if (! send || send->chip().getButtonText() != "Silent"
                    || processor->getChannelCountOfBus (true, 1) == 0) return failed (__LINE__);
            }
            auto save = [&] (const juce::String& suffix, juce::Component& target) {
                juce::MemoryOutputStream png;
                if (! juce::PNGImageFormat().writeImageToStream (target.createComponentSnapshot (target.getLocalBounds()), png)
                    || ! folder.getChildFile (slug + "-mono" + suffix + ".png").replaceWithData (png.getData(), png.getDataSize())) ok = false;
            };
            if (slug == "limiter1")
            {
                auto* drive = first<PeakMeter> (*editor, "Drive", true);
                auto* out = first<PeakMeter> (*editor, "Output", true);
                auto* strip = first<LimiterStrip> (*editor);
                if (! drive || ! out || ! strip || drive->bars() != 1 || out->bars() != 1
                    || strip->releaseLinkRing().isEnabled()) return failed (__LINE__);
            }
            save ("", *editor);
            if (slug == "delay1")
            {
                auto* graph = first<DelayVisualizer> (*editor);
                if (! graph || first<FooterSelector> (*editor, "Mode", true)
                    || first<staple::SegmentedSwitch> (*editor, "Time Channel", true)) return failed (__LINE__);
                graph->viewSwitch().segment (1).onClick();
                pump (200);
                if (graph->view() != DelayVisualizer::View::field || graph->widthControl (true).isShowing() || graph->widthControl (false).isShowing()) return failed (__LINE__);
                save ("-field", *editor);
                graph->viewSwitch().segment (0).onClick();
            }
            footer->inputReadout().onClick();
            pump (180);
            auto* input = footer->inputPopover().inputPanRing();
            if (! input || input->isShowing() != expanded || input->isInteractive() != expanded) return failed (__LINE__);
            save ("-input", *editor);
            footer->outputReadout().onClick();
            pump (180);
            auto* output = footer->outputPopover().outputPanRing();
            if (! output || output->isShowing() != expanded || output->isInteractive() != expanded) return failed (__LINE__);
            save ("-output", *editor);
            footer->outputReadout().onClick();
            view.setSize (960, 600);
            if (format->getRight() + 60 > accents->getX() || accents->getWidth() < 90) return failed (__LINE__);
            pump (80);
            if (slug == "delay1") save ("-gallery", view);
            if (hasKey) send->chip().pick (2);
            clickReadout (format->segment (0), 1);
            pump (220);
            editor = first<EditorShell> (view);
            footer = first<PluginFooter> (view);
            if (! editor || ! footer || processor != editor->getAudioProcessor() || processor->getMainBusNumInputChannels() != 2)
                return failed (__LINE__);
            if (hasKey)
            {
                send = first<FooterSelector> (view, "Sidechain", true);
                if (! send || send->chip().getButtonText() != "No bus"
                    || processor->getChannelCountOfBus (true, 1) != 0) return failed (__LINE__);
                send->chip().pick (0);
                if (processor->getChannelCountOfBus (true, 1) == 0) return failed (__LINE__);
            }
            footer->inputReadout().onClick();
            pump (100);
            input = footer->inputPopover().inputPanRing();
            if (! input || ! input->isInteractive() || std::abs (input->getValue() + 20) > 0.01) return failed (__LINE__);
            footer->outputReadout().onClick();
            pump (100);
            output = footer->outputPopover().outputPanRing();
            if (! output || ! output->isInteractive() || std::abs (output->getValue() - 30) > 0.01) return failed (__LINE__);
            view.setBounds (root.getLocalBounds());
            std::cout << slug << " mono and stereo recall passed" << std::endl;
        }
        return ok;
    }
    const auto fillHistory = [&args] (const LoudnessPanel& panel) {
        if (! args.contains ("--history")) return;
        // For documentation, run real audio through the same editor for a full plot.
        for (int n = 0; n < 700 && panel.reading().seconds < 33.1; ++n) pump (100);
    };
    const bool ioOnly = args.contains ("--io");
    const bool menusOnly = args.contains ("--menus") || ioOnly;
    for (int pass = 0; pass < (menusOnly ? 1 : 2); ++pass)
        for (auto& info : pages())
        {
            if (pass == 0 && info.slug == "meters" && ! menusOnly && (only.isEmpty() || only == "limiter1"))
            {
                Page meters (info, fallback, State::rest, 1080);
                root.addAndMakeVisible (meters);
                meters.applyState();
                pump (150);
                auto* vu = first<VuMeter> (meters);
                if (! vu || ! vu->isShowing() || vu->readingDb (0) <= -60 || vu->readingDb (1) <= -60) return false;
                auto* specimen = vu->findParentComponentOfClass<Specimen>();
                if (! specimen) return false;
                const auto study = meters.createComponentSnapshot (meters.getLocalArea (specimen, specimen->getLocalBounds()));
                juce::MemoryOutputStream png;
                if (! juce::PNGImageFormat().writeImageToStream (study, png)
                    || ! folder.getChildFile ("stereo-vu.png").replaceWithData (png.getData(), png.getDataSize())) return false;
            }
            const auto* product = findProduct (info.slug);
            if (! product || (only.isNotEmpty() && info.slug != only)) continue;
            auto test = std::find_if (std::begin (cases), std::end (cases), [&] (const Test& c) { return info.slug == c.slug; });
            if (test == std::end (cases)) return false;
            std::cout << "Checking " << info.slug << " pass " << pass + 1 << std::endl;
            look.setColour (Look::fillId, colour::graphite);
            look.setColour (Look::accentId, colour::text1);
            look.setColour (Look::inkId, colour::text1);
            Page page (info, fallback, State::rest, pass == 0 ? 1550 : 930, pass == 0 ? nullptr : &sessions);
            if (! page.liveStudies()) return false;
            auto& studies = *page.liveStudies()->studies;
            if (pass == 0)
            {
                if (! checkStudies (*page.liveStudies())) ok = false;
                if (! writeParameterInventory (*page.liveStudies(), folder.getChildFile (info.slug + "-parameters.json")))
                {
                    std::cerr << info.slug << " failed to write parameter inventory" << std::endl;
                    ok = false;
                }
            }
            root.setSize (page.getWidth(), page.getHeight());
            root.addAndMakeVisible (page);
            page.applyState();
            pump (pass == 0 ? 1900 : 450);
            auto* editor = first<EditorShell> (page);
            if (! editor || editor->getAudioProcessor()->getName() != info.slug) return false;
            const auto check = [&] (bool good, const char* label) {
                if (! good) std::cerr << info.slug << " failed " << label << std::endl;
                ok = ok && good;
            };
            auto save = [&] (const juce::String& suffix, juce::Component* container = nullptr) {
                if (pass != 0 && suffix != "-fit" && suffix != "-compact-narrow" && suffix != "-controls-narrow" && suffix != "-loudness-narrow") return;
                auto* target = container ? container : editor;
                const auto image = dynamic_cast<Specimen*> (target)
                    ? page.createComponentSnapshot (page.getLocalArea (target, target->getLocalBounds()))
                    : target->createComponentSnapshot (target->getLocalBounds());
                juce::MemoryOutputStream png;
                check (juce::PNGImageFormat().writeImageToStream (image, png)
                       && folder.getChildFile (info.slug + suffix + ".png").replaceWithData (png.getData(), png.getDataSize()), "snapshot");
            };
            check (editor->getWidth() == test->width, "default width");
            check (editor->getHeight() == test->height, "default height");
            auto* viewport = editor->findParentComponentOfClass<juce::Viewport>();
            if (! viewport) return false;
            auto checkFit = [&] (const char* label) {
                const auto actual = viewport->getLocalArea (editor, editor->getLocalBounds());
                check (! viewport->getVerticalScrollBar().isVisible() && ! viewport->getHorizontalScrollBar().isVisible()
                       && viewport->getLocalBounds().contains (actual)
                       && viewport->getWidth() - actual.getWidth() <= 1 && viewport->getHeight() - actual.getHeight() <= 1, label);
            };
            checkFit ("initial fit");
            Specimen* linkedStudy = nullptr;
            if (info.slug == "delay1" || info.slug == "reverb1" || info.slug == "gate1")
            {
                int shells = 0;
                for (auto* card : page.getChildren())
                    if (first<EditorShell> (*card)) ++shells;
                    else if (! linkedStudy) linkedStudy = dynamic_cast<Specimen*> (card);
                check (shells == 1 && linkedStudy, "one live shell and a separate linked exercise");
                if (! linkedStudy) return false;
                auto& stage = linkedStudy->stage();
                auto* frame = stage.getChildComponent (0);
                auto* content = frame ? frame->getChildComponent (0) : nullptr;
                check (content && stage.getLocalBounds().contains (content->getBoundsInParent())
                       && stage.getWidth() - content->getBoundsInParent().getWidth() <= 1, "linked study fits");
                save ("-linked", linkedStudy);
            }
            // Compare actual editor coordinates, including scaled or nested displays.
            const auto liesLeftOf = [editor] (juce::Component* meter, juce::Component* display) {
                return meter && display && editor->getLocalArea (meter, meter->getLocalBounds()).getRight()
                                          <= editor->getLocalArea (display, display->getLocalBounds()).getX();
            };
            const auto checkCompressorRow = [&] (bool compact) {
                const auto hero = [editor] (const char* title) { return first<staple::HeroControl> (*editor, title, true); };
                auto* ratio = hero ("Ratio");
                auto* threshold = hero ("Threshold");
                auto* release = hero ("Release");
                check (liesLeftOf (ratio, threshold) && liesLeftOf (threshold, release), "Ratio, Threshold and Release order");
                check (compact ? ! hero ("Attack") && ! hero ("Colour")
                               : liesLeftOf (hero ("Attack"), ratio) && liesLeftOf (release, hero ("Colour")),
                       "Attack and Colour flank the Full row only");
                check (ratio && first<staple::ParameterRing> (*ratio, "Knee", true)
                       && release && first<staple::ParameterRing> (*release, "Hold", true)
                       && first<staple::IconButton> (*release, "Auto Release", true), "Knee, Hold and Auto Release ownership");
            };
            if (info.slug == "comp1") checkCompressorRow (false);
            if (info.slug == "limiter1")
                check (liesLeftOf (first<PeakMeter> (*editor, "Drive", true), first<LimiterDisplay> (*editor, {}, true)),
                       "Drive on left of limiter display");
            if (info.slug == "comp1")
            {
                auto* input = first<PeakMeter> (*editor, "Input", true);
                if (! input) input = first<PeakMeter> (*editor, "Detector Level", true);
                check (liesLeftOf (input, first<juce::Component> (*editor, "Display", true)), "IN or KEY on left of compressor display");
            }
#if defined (PLUGKIT_GALLERY_NOISE1)
            if (info.slug == "noise1")
            {
                auto* plot = first<NoiseView> (*editor, {}, true);
                check (liesLeftOf (first<PeakMeter> (*editor, "Input dBFS", true), plot)
                       && liesLeftOf (plot, first<PeakMeter> (*editor, "Output dBFS", true)), "IN and OUT flank spectrum");
            }
#endif
            if (info.slug == "comp1" || info.slug == "gate1" || info.slug == "reverb1" || info.slug == "delay1")
            {
                auto* bar = first<PluginFooter> (*editor);
                auto* key = bar ? first<FooterSelector> (*bar, "Key", true) : nullptr;
                check (key && bar->inputReadout().getScreenBounds().getRight() <= key->getScreenBounds().getX(),
                       "Key follows Input in the footer");
            }
            if (ioOnly)
            {
                auto* footer = first<PluginFooter> (*editor);
                if (! footer || ! footer->hasInput()) return false;
                auto& in = footer->inputReadout();
                auto& out = footer->outputReadout();
                auto& output = footer->outputPopover();
                auto& input = footer->inputPopover();
                auto* mix = output.mixKnob();
                const bool limiter = info.slug == "limiter1";
                if (! mix || ! output.outputPanRing() || output.hasAutoGainToggle() == limiter) return false;
                check (in.getRight() < out.getX() && ! in.isShrunk() && ! out.isShrunk(), "readout placement");
                editor->helpStrip().showHelpOf (&out);
                pump (280);
                check (out.getHelpText().contains ("Mix") && editor->helpStrip().shown().text.contains ("Return for Mix"),
                       "Out names Mix in accessible and visible help");
                save ("-help");
                editor->helpStrip().showHelpOf (nullptr);
                in.onClick();
                studies.set ("input_gain", -6);
                studies.set ("input_pan", -20);
                pump (200);
                check (input.isShowing() && std::abs (input.inputGainKnob()->getValue() + 6) < 0.01
                       && std::abs (input.inputPanRing()->getValue() + 20) < 0.01, "input binding");
                save ("-input");
                in.keyPressed (juce::KeyPress (juce::KeyPress::homeKey));
                check (std::abs (input.inputGainKnob()->getValue()) < 0.01, "input reset");
                studies.set ("input_pan", 0);
                const juce::KeyPress enter (juce::KeyPress::returnKey);
                // JUCE Return dispatches the button asynchronously. This snapshot
                // loop runs timers only, so invoke the same click handler directly.
                out.onClick();
                pump (200);
                check (! input.isShowing() && output.isShowing() && mix->isShowing(), "exclusive output tray");
                save ("-output");
                auto* autoGain = studies.parameterState().getRawParameterValue ("auto_gain");
                if (! limiter && ! autoGain) return false;
                const auto wasAuto = limiter ? 0.0f : autoGain->load();
                auto* unity = output.monitorToggle();
                if (limiter)
                {
                    if (! unity || ! unity->isShowing()) return false;
                    check (unity->getButtonText() == "=" && ! out.monitorActive(), "Unity replaces Auto Gain in Out");
                    unity->setToggleState (true, juce::sendNotificationSync);
                }
                else
                {
                    check (unity == nullptr, "Unity belongs only to the limiter");
                    studies.set ("auto_gain", 1);
                }
                studies.set ("output_gain", -3);
                pump (150);
                check (out.getButtonText().endsWith (outputReadoutText (-3.0)), "manual trim is independent of compensation");
                if (limiter)
                {
                    check (out.monitorActive(), "Unity is visible on Out");
                    save ("-unity");
                }
                out.keyPressed (juce::KeyPress (juce::KeyPress::homeKey));
                pump (100);
                check (out.getButtonText().endsWith (outputReadoutText (0.0))
                       && std::abs (out.outputGain().getValue()) < 0.01, "trim reset while compensated");
                if (limiter) unity->setToggleState (false, juce::sendNotificationSync);
                else studies.set ("auto_gain", wasAuto);
                studies.set ("mix", 45);
                pump (80);
                check (std::abs (mix->getValue() - 45) < 0.01, "mix from study");
                auto& history = product->session (*editor->getAudioProcessor()).editHistory();
                auto* gain = first<staple::Knob> (output, "Output Gain");
                auto* pan = output.outputPanRing();
                if (! gain || ! pan) return false;
                check (mix->getHelpText().contains ("100% wet"), "Mix explains wet returns");
                const auto oldMix = mix->getValue();
                const auto mixSteps = history.undoSteps();
                const auto trimBeforeMix = gain->getValue();
                const auto panBeforeMix = pan->getValue();
                if (! mix->keyPressed (enter)) return false;
                auto* mixTip = mix->getKnobTooltip();
                if (! mixTip || ! mixTip->getEditor()) return false;
                mixTip->getEditor()->setText ("100%");
                mixTip->getEditor()->keyPressed (enter);
                pump (120);
                check (! mixTip->isEditing() && std::abs (mix->getValue() - 100) < 0.01
                       && std::abs (studies.parameterState().getRawParameterValue ("mix")->load() - 100) < 0.01
                       && juce::approximatelyEqual (gain->getValue(), trimBeforeMix)
                       && juce::approximatelyEqual (pan->getValue(), panBeforeMix), "wet return leaves trim and pan intact");
                editor->helpStrip().showHelpOf (mix);
                pump (200);
                save ("-wet");
                editor->helpStrip().showHelpOf (nullptr);
                const bool changedMix = std::abs (oldMix - 100) > 0.01;
                check (history.undoSteps() == mixSteps + (changedMix ? 1 : 0), "only a changed Mix creates an edit");
                if (history.undoSteps() > mixSteps) history.undo();
                pump (100);
                check (std::abs (mix->getValue() - oldMix) < 0.01, "restore Mix");
                mix->setValue (67, juce::sendNotificationSync);
                check (std::abs (studies.parameterState().getRawParameterValue ("mix")->load() - 67) < 0.01, "mix from editor");
                if (auto* strip = first<LimiterStrip> (*editor))
                {
                    out.onClick();
                    editor->setSize (960, 640);
                    pump (380);
                    check (strip->gain().satellite() && strip->gain().satellite()->isShowing()
                           && strip->autoReleaseButton().isShowing(), "Clip and Auto fit the narrow panel");
                    save ("-narrow");
                    editor->setSize (test->width, test->height);
                    pump (380);
                    out.onClick();
                }
                if (test->compact)
                {
                    out.onClick();
                    footer->viewSwitch().onClick();
                    pump (250);
                    out.onClick();
                    pump (180);
                    save ("-compact-output");
                }
                output.close();
                root.removeChildComponent (&page);
                continue;
            }
            if (pass == 1)
            {
                const auto fitted = editor->getTransform();
                const auto originalSize = editor->getLocalBounds();
                constexpr int available = 930 - 2 * (Page::margin + Specimen::pad);
                const float shared = static_cast<float> (available - 1) / sizes::editorLargeWidth;
                check (fitted == juce::AffineTransform::scale (shared), "all editor tiers use the same Fit scale");
                save ("-fit", viewport);
                page.setActualSize (true);
                check (editor->getTransform().isIdentity() && page.getWidth() >= editor->getWidth(), "100% native size");
                checkFit ("actual size viewport");
                page.setActualSize (false);
                check (editor->getLocalBounds() == originalSize && editor->getTransform() == fitted, "Fit restores preview without resizing editor");
                checkFit ("restored fit");
            }
            save ("");
            auto savePalette = [&] (const juce::String& suffix = "-palette") {
                if (pass != 0) return;
                const auto oldFill = look.findColour (Look::fillId);
                const auto oldAccent = look.findColour (Look::accentId);
                const auto oldInk = look.findColour (Look::inkId);
                const auto palette = productPalette (info.slug);
                look.setColour (Look::fillId, palette.fill);
                look.setColour (Look::accentId, palette.accent);
                look.setColour (Look::inkId, palette.ink);
                page.sendLookAndFeelChange();
                save (suffix);
                look.setColour (Look::fillId, oldFill);
                look.setColour (Look::accentId, oldAccent);
                look.setColour (Look::inkId, oldInk);
                page.sendLookAndFeelChange();
            };
            if ((info.slug == "reverb1" || info.slug == "delay1") && pass == 0)
            {
                auto* view = first<TimeEffectView> (*editor, {}, true);
                if (! view) return false;
                const auto pointer = view->pointerOnScreen;
                view->pointerOnScreen = [view] { return view->getScreenBounds().getCentre(); };
                auto& history = product->session (*editor->getAudioProcessor()).editHistory();
                const auto steps = history.undoSteps();
                const auto inspect = [&] (juce::Point<float> pt, const char* name, const char* suffix)
                {
                    auto* node = view->handleAt (pt);
                    check (node && node->getTitle() == name, suffix);
                    if (! node) return;
                    const auto centre = node->getLocalPoint (view, pt);
                    const auto hover = pointerAt (*node, centre, {});
                    node->mouseEnter (hover);
                    pump (180);
                    check (node->isHovered(), "time effect hover");
                    save (suffix);
                    if (juce::String (suffix) == "-field-width") savePalette ("-field-width-palette");
                    if (node->alsoDragged())
                    {
                        node->mouseDown (pointerAt (*node, centre, juce::ModifierKeys::leftButtonModifier, 1));
                        pump (100);
                        check (node->isDragged() && node->alsoDragged()->isDragged(), "Time and Feedback share a press");
                        save ("-trail-pair");
                        node->mouseUp (pointerAt (*node, centre, {}, 1));
                    }
                    node->mouseExit (hover);
                    check (! node->isHovered() && ! node->isDragged(), "release time effect handle");
                };
                pump (240);
                if (auto* tail = dynamic_cast<ReverbVisualizer*> (view))
                {
                    save ("-tail-names");
                    const auto gate = studies.parameterState().getRawParameterValue ("reverb_gate")->load();
                    studies.set ("reverb_gate", 1);
                    pump (800);
                    check (tail->tonePoint().getDistanceFrom (tail->onsetPoint()) >= 26, "separate gated Tail handles");
                    inspect (tail->tonePoint(), "Brightness", "-tail-gated");
                    studies.set ("reverb_gate", gate);
                    pump (600);
                    view->viewSwitch().segment (1).onClick();
                    pump (300);
                    save ("-room-names");
                    inspect (tail->listenerPoint(), "Distance", "-room-distance");
                    view->viewSwitch().segment (2).onClick();
                    pump (300);
                    save ("-field-names");
                    inspect (tail->widthArrow (true), "Width", "-field-width");
                }
                else if (auto* trail = dynamic_cast<DelayVisualizer*> (view))
                {
                    inspect (trail->firstEchoHandle(), "Time", "-trail-time");
                    inspect (trail->tailHandle(), "Feedback", "-trail-feedback");
                    view->viewSwitch().segment (1).onClick();
                    pump (300);
                    inspect (trail->widthArrow (true), "Width", "-field-width");
                    inspect (trail->widthArrow (false), "Width", "-field-width-left");
                    inspect (trail->firstEchoHandle(), "Time", "-field-time");
                    inspect (trail->tailHandle(), "Feedback", "-field-feedback");
                }
                else return false;
                view->pointerOnScreen = pointer;
                view->viewSwitch().segment (0).onClick();
                pump (300);
                if (info.slug == "delay1") check (history.undoSteps() == steps, "inspecting readouts preserves Undo");
            }
            if (info.slug != "eq1" && info.slug != "noise1") savePalette();
            auto checkChoice = [&] (const juce::String& title) {
                auto* control = first<staple::ChoiceChip> (*editor, title);
                auto* study = first<staple::ChoiceChip> (page, title + " study");
                check (control && study, "display menu and study");
                if (! control || ! study) return;
                const auto original = control->choiceConfig().shown();
                const int next = (original + 1) % control->choiceNames().size();
                study->pick (next);
                pump (100);
                check (control->choiceConfig().shown() == next && study->getButtonText() == control->getButtonText(), "study to live display");
                control->pick (original);
                pump (100);
                check (study->choiceConfig().shown() == original && study->getButtonText() == control->getButtonText(), "live display to study");
            };
            if (info.slug == "eq1")
            {
                checkChoice ("Display Range");
                auto* button = first<AnalyzerButton> (*editor);
                auto* study = first<AnalyzerButton> (page, "Analyzer study");
                auto* popup = first<AnalyzerPopover> (page, "Analyzer study settings");
                auto* native = first<AnalyzerPopover> (*editor);
                if (! popup && study)
                {
                    study->onClick();
                    popup = first<AnalyzerPopover> (page, "Analyzer study settings");
                }
                check (button && study && popup && native, "Analyzer controls");
                if (! button || ! study || ! popup || ! native) return false;
                auto& history = product->session (*editor->getAudioProcessor()).editHistory();
                const int steps = history.undoSteps();
                if (! popup->isOpen()) study->onClick();
                auto* toggle = first<juce::Button> (*popup, "Analyzer Pre-EQ");
                auto* liveToggle = first<juce::Button> (*native, "Analyzer Pre-EQ");
                check (toggle && liveToggle, "Analyzer pre-EQ controls");
                if (! toggle || ! liveToggle) return false;
                const bool pre = toggle->getToggleState();
                toggle->setToggleState (! pre, juce::sendNotificationSync);
                pump (200);
                check (studies.analyzer.showPreEq != pre && study->getButtonText() == button->getButtonText(),
                       "Analyzer study updates the production footer");
                popup->close();
                button->onClick();
                pump (240);
                check (native->isOpen() && liveToggle->getToggleState() != pre, "production Analyzer reads study choice");
                save ("-analyzer-linked");
                auto* post = first<juce::Button> (*native, "Analyzer Post-EQ");
                auto* side = first<juce::Button> (*native, "Analyzer Sidechain");
                if (! post || ! side) return false;
                const bool wasPost = post->getToggleState(), wasSide = side->getToggleState();
                liveToggle->setToggleState (false, juce::sendNotificationSync);
                post->setToggleState (false, juce::sendNotificationSync);
                side->setToggleState (true, juce::sendNotificationSync);
                pump (200);
                check (button->getButtonText() == "Sidechain" && study->getButtonText() == "Sidechain",
                       "Sidechain alone stays visible in both Analyzer readouts");
                save ("-analyzer-sidechain");
                side->setToggleState (wasSide, juce::sendNotificationSync);
                post->setToggleState (wasPost, juce::sendNotificationSync);
                liveToggle->setToggleState (pre, juce::sendNotificationSync);
                pump (200);
                check (studies.analyzer.showPreEq == pre && button->getButtonText() == study->getButtonText(),
                       "production Analyzer updates the study");
                native->close();
                check (history.undoSteps() == steps, "Analyzer display changes preserve Undo");
            }
            if (info.slug == "limiter1")
            {
                auto* screen = first<LimiterDisplay> (*editor);
                if (! screen) return false;
                auto& vu = screen->vuMeter();
                auto& tab = screen->views().segment (1);
                check (screen->getComponentAt (screen->getLocalPoint (&tab, tab.getLocalBounds().getCentre())) == &tab, "VU tab hit area");
                tab.onClick();
                pump (380);
                check (vu.isShowing() && ! screen->graph().isShowing(), "VU replaces history");
                check (vu.readingDb (0) > -60 && vu.readingDb (1) > -60, "stereo VU follows audio");
                save ("-vu");
                vu.calibration().chip().pick (1);
                check (juce::approximatelyEqual (vu.referenceDb(), -18.0f), "VU calibration");
                vu.calibration().chip().pick (2);
                screen->views().segment (0).onClick();
                pump (260);
                check (! vu.isShowing() && screen->graph().isShowing(), "return to Level");
                auto& trace = screen->graph();
                const auto probe = pointerAt (trace, { 0.85f * static_cast<float> (trace.getWidth()), 0.6f * static_cast<float> (trace.getHeight()) }, {});
                trace.mouseMove (probe);
                check (trace.inspectionText().contains ("GR"), "Level history inspection");
                save ("-inspect");
                trace.mouseExit (probe);
                auto& loudnessTab = screen->views().segment (2);
                check (screen->getComponentAt (screen->getLocalPoint (&loudnessTab, loudnessTab.getLocalBounds().getCentre())) == &loudnessTab,
                       "Loudness tab hit area");
                const auto original = screen->getBounds();
                loudnessTab.onClick();
                pump (160);
                auto* panel = first<LoudnessPanel> (*editor, {}, true);
                if (! panel) return false;
                check (screen->getBounds() == original && ! vu.isShowing() && ! screen->graph().isShowing()
                       && screen->getLocalBounds().contains (screen->getLocalArea (panel, panel->getLocalBounds())),
                       "Loudness replaces history inside the same display");
                if (pass == 0) panel->restartButton().onClick();
                pump (120);
                check (hasShortTermWindow (*panel), "Loudness follows the generated programme");
                if (pass == 0)
                {
                    check (first<juce::Button> (*editor, "Match") == nullptr, "Loudness is measurement only");
                    check (panel->reading().history.size() > 0 && juce::exactlyEqual (panel->shownLufs(), panel->reading().integrated),
                           "Integrated remains primary while the history advances");
                    fillHistory (*panel);
                    save ("-loudness");
                    auto* study = first<LoudnessPanel> (page, "Loudness study");
                    if (! study) return false;
                    const auto gain = studies.parameter ("limiter_gain").getValue();
                    const auto duration = panel->reading().seconds;
                    const auto originalTarget = studies.parameter ("limiter_target").getValue();
                    const auto originalCustom = studies.parameter ("limiter_custom_target").getValue();
                    studies.set ("limiter_custom_target", -18.5f);
                    studies.set ("limiter_target", 6);
                    pump (240);
                    check (std::abs (panel->target() + 18.5) < 0.01 && juce::exactlyEqual (panel->target(), study->target()),
                           "Custom target shared with Loudness study");
                    check (panel->reading().seconds >= duration && juce::exactlyEqual (gain, studies.parameter ("limiter_gain").getValue()),
                           "A reference never edits Gain or restarts measurement");
                    check (! panel->loudnessSource().settingsChangedDuringPass(), "Target changes preserve a consistent pass");
                    panel->setShowMomentary (true);
                    pump (160);
                    save ("-custom-target");
                    panel->setShowMomentary (false);
                    studies.set ("limiter_target", studies.parameter ("limiter_target").convertFrom0to1 (originalTarget));
                    studies.set ("limiter_custom_target", studies.parameter ("limiter_custom_target").convertFrom0to1 (originalCustom));
                    pump (160);
                }
                else save ("-loudness-narrow", viewport);
                if (! menusOnly)
                {
                    auto& pause = panel->pauseButton();
                    pause.setToggleState (true, juce::sendNotificationSync);
                    pump (180);
                    const auto held = panel->reading().seconds;
                    pump (250);
                    check (pause.getToggleState() && juce::exactlyEqual (panel->reading().seconds, held), "Pause holds programme time");
                    pause.setToggleState (false, juce::sendNotificationSync);
                    pump (360);
                    check (panel->reading().seconds > held, "Resume continues the same measurement");
                    if (pass == 0)
                    {
                        auto& drive = studies.parameter ("limiter_gain");
                        const auto before = drive.convertFrom0to1 (drive.getValue());
                        studies.set ("limiter_gain", before < 6 ? 8 : 0);
                        pump (300);
                        check (screen->views().getDescription().isEmpty()
                               && staple::helpTextOf (*panel).contains ("Restart"), "Explain mixed measurements in help only");
                        studies.set ("limiter_gain", before);
                        panel->restartButton().onClick();
                        pump (250);
                        check (! panel->loudnessSource().settingsChangedDuringPass(), "Restart clears mixed measurement");
                    }
                    screen->views().segment (0).onClick();
                    pump (120);
                    check (screen->graph().isShowing() && ! panel->isShowing(), "Level returns after Loudness");
                }
            }
            if (menusOnly)
            {
                auto* footer = first<PluginFooter> (*editor);
                if (! footer) return false;
                const auto captureMenu = [&] (const juce::String& suffix) {
                    auto* window = juce::Component::getCurrentlyModalComponent();
                    if (! window) return false;
                    check (! window->isOpaque() || ! juce::Desktop::canUseSemiTransparentWindows(), "transparent popup corners");
                    save (suffix, window);
                    window->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
                    save (suffix + "-hover", window);
                    juce::PopupMenu::dismissAllActiveMenus();
                    return true;
                };
                if (info.slug == "eq1")
                {
                    auto* range = first<staple::ChoiceChip> (*editor, "Display Range");
                    if (! range) return false;
                    clickReadout (*range, 1);
                    if (! captureMenu ("-range")) return false;
                }
                if (info.slug == "limiter1")
                {
                    auto* reading = first<staple::ChoiceChip> (*editor, "Target");
                    if (! reading) return false;
                    clickReadout (*reading, 1);
                    if (! captureMenu ("-target")) return false;
                    look.setColour (Look::accentId, colour::greenAccent);
                    look.setColour (Look::fillId, colour::refinedFaceMid);
                    page.sendLookAndFeelChange();
                    clickReadout (*reading, 1);
                    if (! captureMenu ("-target-theme")) return false;
                }
                footer->uiScaleMenu().onClick();
                if (! captureMenu ("-scale")) return false;
                root.removeChildComponent (&page);
                continue;
            }

            auto* presetButton = first<PresetNameButton> (*editor);
            auto* browser = first<PresetBrowser> (*editor);
            if (! presetButton || ! browser) return false;
            auto* list = first<juce::ListBox> (*browser);
            auto* search = first<juce::TextEditor> (*browser);
            if (! list || ! search || search->getTitle() != "Search Presets") return false;
            const auto openLibrary = [&] (const juce::String& suffix) {
                presetButton->onClick();
                pump (320);
                check (browser->isShowing() && list->isShowing()
                       && browser->getLocalBounds().reduced (PresetBrowser::margin).contains (browser->getPanelBounds()),
                       "preset browser fits editor");
                check (list->getHeight() >= list->getRowHeight() && list->getHeight() % list->getRowHeight() == 0,
                       "whole preset rows above footer");
                save (suffix);
            };
            const auto dismissLibrary = [&] {
                search->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
                pump (80);
                check (! browser->isVisible(), "Escape dismisses preset browser");
            };
            openLibrary ("-library");
            auto& session = product->session (*editor->getAudioProcessor());
            const auto presets = session.presetLibrary().factoryPresets();
            auto& model = *list->getListBoxModel();
            std::cout << info.slug << " factory rows " << model.getNumRows() << " of " << presets.size() << std::endl;
            check (model.getNumRows() == static_cast<int> (presets.size()), "complete Factory overview");
            if (info.slug == "eq1" || info.slug == "gate1")
            {
                browser->selectFolder ("Factory/Drums");
                check (model.getNumRows() > 1 && model.getNameForRow (0).startsWith ("Drums"), "category filter");
                save ("-library-drums");
            }
            dismissLibrary();
#if defined (PLUGKIT_GALLERY_NOISE1)
            if (info.slug == "noise1")
            {
                auto& processor = static_cast<noise1::PluginProcessor&> (*editor->getAudioProcessor());
                auto* quality = first<staple::ChoiceChip> (*editor, "Quality");
                auto* learn = first<juce::Button> (*editor, "Learn");
                auto* clear = first<juce::Button> (*editor, "Clear Profile");
                auto* listen = first<staple::IconButton> (*editor, "Listen Removed");
                auto* plot = first<NoiseView> (*editor);
                auto* footer = first<PluginFooter> (*editor);
                auto* detection = first<staple::SectionTab> (*editor, "Detection");
                auto* timing = first<staple::SectionTab> (*editor, "Timing");
                auto* algorithm = footer ? first<staple::ChoiceChip> (*footer, "Algorithm") : nullptr;
                check (! first<FooterAdvanced> (*editor), "no Advanced panel");
                if (! quality || ! learn || ! clear || ! listen || ! plot || ! footer || ! detection || ! timing || ! algorithm) return false;
                const auto waitFor = [] (const auto& ready, int attempts = 50) {
                    while (! ready() && attempts-- > 0) pump (40);
                    return ready();
                };
                auto set = [&] (const char* id, float value) {
                    auto* p = processor.parameterState().getParameter (id);
                    p->setValueNotifyingHost (p->convertTo0to1 (value));
                };
                auto* amount = first<staple::Wheel> (*editor, "Amount", true);
                if (! amount) return false;
                check (presets.size() == 4 && learn->isEnabled() && ! clear->isVisible() && algorithm->isEnabled()
                       && processor.getLatencySamples() == 1024 && amount->knob().isPowerOn()
                       && ! amount->powerBounds().isEmpty() && std::abs (amount->knob().getValue() - 50) < 0.01,
                       "Monitor opens with Amount editable at 50% before Learn");
                page.layOut (800);
                checkFit ("narrow fit");
                save ("-narrow", viewport);
                page.layOut (pass == 0 ? 1550 : 930);
                auto& output = footer->outputReadout();
                studies.set ("output_gain", -6);
                check (output.keyPressed (juce::KeyPress (juce::KeyPress::homeKey))
                       && std::abs (processor.heldSettings().outputGainDb) < 0.01, "Output reset without a pan panel");
                if (pass == 0)
                {
                    noise1::Controls* panelStudy = nullptr;
                    // With the default chain and no profile, nothing is removed.
                    // Switching monitors must not move the old mix maximum under REMOVED.
                    auto* outMeter = first<PeakMeter> (*editor, "Output dBFS", true);
                    auto* inMeter = first<PeakMeter> (*editor, "Input dBFS", true);
                    if (! outMeter || ! inMeter) return false;
                    check (waitFor ([&] { return outMeter->heldDb() > -65; }), "mix has a peak before Listen Removed");
                    listen->setToggleState (true, juce::sendNotificationSync);
                    pump (250);
                    check (outMeter->getTitle() == "Removed dBFS" && outMeter->heldDb() < -80 && inMeter->heldDb() > -65,
                           "unprocessed signal gives a silent difference, input peak stays visible");
                    save ("-removed-silent");
                    listen->setToggleState (false, juce::sendNotificationSync);
                    check (waitFor ([&] { return outMeter->heldDb() > -65; }), "return to mix reopens metering");
                    noise1::Footer* footerStudy = nullptr;
                    for (auto* c : page.getChildren())
                    {
                        if (first<EditorShell> (*c)) continue;
                        if (auto* panel = first<noise1::Controls> (*c)) panelStudy = panel;
                        if (auto* strip = first<noise1::Footer> (*c)) footerStudy = strip;
                    }
                    if (! panelStudy || ! footerStudy) return false;
                    auto* studyQuality = first<staple::ChoiceChip> (*footerStudy, "Quality");
                    auto* studyMode = first<staple::ChoiceChip> (*panelStudy, "Hum mode");
                    auto* mode = first<staple::ChoiceChip> (*editor, "Hum mode");
                    auto* studyAlgorithm = first<staple::ChoiceChip> (*footerStudy, "Algorithm");
                    auto* studyTiming = first<staple::SectionTab> (*panelStudy, "Timing");
                    if (! studyQuality || ! studyMode || ! mode || ! studyTiming || ! studyAlgorithm) return false;
                    auto* studyAmount = first<staple::Wheel> (*panelStudy, "Amount");
                    if (! studyAmount) return false;
                    studyAmount->knob().setValue (61, juce::sendNotificationSync);
                    check (waitFor ([&] { return std::abs (amount->knob().getValue() - 61) < 0.01; }), "pre-Learn Amount linked");
                    // The host can change power while a click on the glyph is still pending.
                    auto& amountDial = amount->knob();
                    const auto glyph = amountDial.getLocalPoint (amount, amount->powerBounds().getCentre());
                    juce::Component& target = amountDial;
                    const auto popup = juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::rightButtonModifier;
                    target.mouseDown (pointerAt (target, glyph, popup, 1));
                    target.mouseUp (pointerAt (target, glyph, {}, 1));
                    check (amountDial.isPowerOn(), "popup click leaves Amount on");
                    target.mouseDown (pointerAt (target, glyph, juce::ModifierKeys::leftButtonModifier, 1));
                    set ("denoise_enabled", 0);
                    pump (100);
                    target.mouseUp (pointerAt (target, glyph, {}, 1));
                    check (waitFor ([&] { return ! amount->knob().isPowerOn() && ! algorithm->isEnabled(); }), "Denoise off");
                    save ("-off");
                    set ("denoise_amount", 50);
                    studyQuality->pick (0);
                    check (waitFor ([&] { return processor.getLatencySamples() == 0 && ! learn->isEnabled(); }), "Live preparation");
                    auto* frequency = first<staple::Knob> (*panelStudy, "Frequency");
                    auto* depth = first<staple::Knob> (*editor, "Depth", true);
                    if (! frequency || ! depth) return false;
                    auto& edits = processor.session().editHistory();
                    const int beforeHum = edits.undoSteps();
                    juce::Component& freqTarget = *frequency;
                    const auto freqPoint = frequency->getFaceCentre();
                    const auto press = pointerAt (freqTarget, freqPoint, juce::ModifierKeys::leftButtonModifier, 1);
                    freqTarget.mouseDown (press);
                    set ("hum_frequency", 50);
                    pump (100);
                    freqTarget.mouseDrag (press);
                    freqTarget.mouseUp (pointerAt (freqTarget, freqPoint, {}, 1));
                    check (! depth->isPowerOn() && std::abs (frequency->getValue() - 50) < 0.01 && edits.undoSteps() == beforeHum,
                           "stationary press preserves the host Hum value without activation");
                    pump (160);
                    save ("-hum-automated");
                    set ("hum_frequency", 60);
                    pump (100);
                    check (! depth->isPowerOn() && frequency->commitTypedText ("50"), "edit Hum from the powered-off study");
                    check (waitFor ([&] { return depth->isPowerOn() && edits.undoSteps() == beforeHum + 1; }),
                           "first Hum edit enables both panels in one step");
                    edits.undo();
                    check (waitFor ([&] { return ! depth->isPowerOn() && std::abs (frequency->getValue() - 60) < 0.01; }),
                           "Undo restores Hum power and frequency");
                    edits.redo();
                    check (waitFor ([&] { return std::abs (plot->fundamentalHz() - 50) < 0.01; })
                           && processor.getLatencySamples() == 0, "Live tunes Hum at zero latency");
                    pump (220);
                    save ("-hum-edit");
                    studyQuality->pick (1);
                    set ("denoise_enabled", 1);
                    set ("expand_enabled", 1);
                    check (waitFor ([&] { return studyMode->isEnabled(); }), "Hum power enables mode");
                    studyMode->pick (1);
                    check (waitFor ([&] { return processor.getLatencySamples() == 1024 && learn->isEnabled()
                        && std::abs (plot->fundamentalHz() - 50) < 0.01; }), "Monitor preparation retains Hum");
                    check (mode->getButtonText() == "Gated" && quality->getButtonText() == "Monitor", "linked Hum and Quality studies");
                    for (const auto* name : { "Harmonics", "Range" })
                    {
                        auto* ring = first<staple::ParameterRing> (*panelStudy, name);
                        auto* linked = first<staple::ParameterRing> (*editor, name);
                        if (! ring || ! linked) return false;
                        const auto previous = ring->getValue();
                        ring->setValue (previous + 1.0, juce::sendNotificationSync);
                        check (waitFor ([&] { return juce::approximatelyEqual (linked->getValue(), previous + 1.0); }),
                               "Noise1 ring edit reaches the editor");
                        ring->setValue (previous, juce::sendNotificationSync);
                    }
                    set ("hum_frequency", 60);
                    check (waitFor ([&] { return std::abs (plot->fundamentalHz() - 60) < 0.01 && learn->isEnabled(); }), "60 Hz");
                    editor->helpStrip().showHelpOf (learn);
                    pump (180);
                    check (editor->helpStrip().shown().text.contains ("3 seconds of noise alone"), "guide first Learn");
                    save ("-learn-start");
                    editor->helpStrip().showHelpOf (nullptr);
                    learn->onClick();
                    pump (1100);
                    check (plot->isCapturing() && ! clear->isVisible(), "Learn in progress");
                    check (! quality->isEnabled() && ! studyQuality->isEnabled() && algorithm->isEnabled(),
                           "both Quality selectors wait during capture");
                    quality->pick (2);
                    studyQuality->pick (2);
                    pump (100);
                    check (plot->isCapturing() && processor.getLatencySamples() == 1024
                           && quality->getButtonText() == "Monitor" && learn->isEnabled(), "late menu picks cannot cancel Learn");
                    editor->helpStrip().showHelpOf (quality);
                    save ("-quality-capture");
                    editor->helpStrip().showHelpOf (nullptr);
                    save ("-learn");
                    check (waitFor ([&] { return processor.display().activated && ! plot->isCapturing(); }, 150)
                           && plot->hasOverlay(), "Learn accepts generated noise");
                    check (clear->isVisible() && clear->getButtonText() == "Clear Profile", "stored profile action");
                    check (waitFor ([&] { return algorithm->isEnabled(); }), "Denoise controls reflect the learned profile");
                    save ("-profile");
                    savePalette(); // Review colour with active controls and a learned profile.
                    const auto previousProfile = processor.display().profile;
                    if (! previousProfile) return false;
                    editor->helpStrip().showHelpOf (learn);
                    pump (160);
                    check (editor->helpStrip().shown().text.contains ("replaces"), "explain replacing a profile");
                    save ("-replace");
                    learn->onClick();
                    check (waitFor ([&] { return editor->helpStrip().shown().text.contains ("keep"); }), "explain cancelling a replacement");
                    pump (180);
                    save ("-cancel");
                    editor->helpStrip().showHelpOf (nullptr);
                    learn->onClick();
                    pump (180);
                    check (plot->hasOverlay() && ! plot->isCapturing(), "cancel retains profile");
                    check (quality->isEnabled() && studyQuality->isEnabled(), "cancel restores Quality on both surfaces");
                    auto* source = first<FooterSelector> (page, "Source", true);
                    if (! source) return false;
                    const auto undoBeforeDismiss = edits.undoSteps();
                    source->chip().pick (1);
                    pump (600);
                    learn->onClick();
                    if (! waitFor ([&] { return clear->getButtonText() == "Dismiss" && clear->isVisible(); }, 220))
                    {
                        std::cerr << "Noise capture failed to reach Dismiss, state " << int (processor.display().capture.state)
                                  << " error " << int (processor.display().capture.error) << std::endl;
                        return false;
                    }
                    editor->helpStrip().showHelpOf (clear);
                    pump (160);
                    save ("-dismiss");
                    save ("-source", &page);
                    clear->onClick();
                    editor->helpStrip().showHelpOf (nullptr);
                    check (waitFor ([&] { return clear->getButtonText() == "Clear Profile" && plot->hasOverlay(); }),
                           "dismissal returns to the saved profile");
                    source->chip().pick (0);
                    pump (400);
                    const auto retained = processor.display().profile;
                    check (retained && retained->profileDb == previousProfile->profileDb && edits.undoSteps() == undoBeforeDismiss,
                           "Dismiss preserves the entire measured profile and history");
                    auto* caption = first<MeterLabel> (*editor, "OUT", true);
                    auto* inputCaption = first<MeterLabel> (*editor, "IN", true);
                    if (! caption || ! inputCaption) return false;
                    const auto original = caption->getBounds();
                    check (activateMonitor (*listen), "Activate Listen Removed");
                    pump (240);
                    check (processor.listeningRemoved() && listen->isLit() && listen->getTitle() == "Stop Listening", "Listen Removed");
                    check (caption->getName() == "REMOVED" && caption->getBounds() == original
                           && caption->textWidth() <= caption->getWidth() && inputCaption->getRight() <= caption->getX(),
                           "audition caption stays aligned and fits");
                    editor->helpStrip().showHelpOf (listen);
                    pump (180);
                    check (editor->helpStrip().shown().text == listen->getDescription()
                           && listen->getDescription().contains ("Return"), "Listen Removed explains how to return");
                    save ("-removed");
                    editor->helpStrip().showHelpOf (nullptr);
                    // A Gallery restart would clear the audition. Exercise a burst of
                    // edits and wait beyond the simulated host's Quality debounce.
                    const auto originalHum = processor.heldSettings().hum;
                    auto tune = [&] (const noise1::Hum& h) {
                        set ("hum_frequency", float (h.frequencyHz));
                        set ("hum_depth", float (h.depthDb));
                        set ("hum_harmonics", float (h.harmonics));
                        set ("hum_q", float (h.q));
                        set ("hum_gate_floor", float (h.gateFloorDb));
                        set ("hum_hysteresis", float (h.hysteresisDb));
                    };
                    auto edited = originalHum;
                    edited.frequencyHz = 50;
                    edited.depthDb = 36;
                    edited.harmonics = 5;
                    edited.q = 18;
                    edited.gateFloorDb = -55;
                    edited.hysteresisDb = 5;
                    tune (edited);
                    pump (540);
                    check (waitFor ([&] {
                        const auto d = processor.display();
                        return d.hum == processor.heldSettings().hum && ! d.pending && ! d.settling && d.activated
                            && d.status == noise1::ProfileStatus::staleHum && std::abs (plot->fundamentalHz() - 50) < 0.01;
                    }) && processor.listeningRemoved() && processor.getLatencySamples() == 1024,
                           "live Hum changes keep audition, profile and latency");
                    auto* body = first<noise1::Body> (*editor);
                    check (body && waitFor ([&] { return body->statusText().contains ("Restore or relearn"); }), "recovery after retuning Hum");
                    save ("-live-hum");
                    tune (originalHum);
                    check (waitFor ([&] { return processor.display().status == noise1::ProfileStatus::ready
                        && std::abs (plot->fundamentalHz() - 60) < 0.01; }) && processor.listeningRemoved(),
                           "original Hum restores the measured profile");
                    studies.set ("bypass", 1);
                    pump (520);
                    check (! processor.listeningRemoved() && plot->hasOverlay() && ! learn->isEnabled()
                           && EditorShell::signalActivity (*plot) <= 0, "quiet bypass retains profile");
                    check (caption->getName() == "OUT" && ! listen->isLit() && listen->getTitle() == "Listen Removed", "bypass restores output caption and action");
                    save ("-bypass");
                    studies.set ("bypass", 0);
                    pump (480);
                    check (waitFor ([&] { return studyAlgorithm->isEnabled() && algorithm->isEnabled(); }), "usable profile enables Algorithm");
                    studyAlgorithm->pick (1);
                    check (waitFor ([&] { return algorithm->getButtonText() == "Subtraction"; }), "linked denoise algorithm");
                    algorithm->pick (0);
                    check (waitFor ([&] { return studyAlgorithm->getButtonText() == "Wiener"; }), "algorithm recalls in study");
                    check (detection->isEnabled(), "Gated enables Detection");
                    for (auto name : { "Q", "Hysteresis" })
                        check (first<staple::ParameterRing> (*editor, name, true)
                               && first<staple::ParameterRing> (*panelStudy, name), "ring in editor and study");
                    const auto plotBounds = plot->getBounds();
                    for (auto* tab : { detection, timing })
                    {
                        tab->setOpen (true);
                        pump (380);
                        auto* drawer = first<staple::SlideOutPanel> (*editor, {}, true);
                        check (tab->isOpen() && drawer && plot->getBounds() == plotBounds, "drawer preserves spectrum geometry");
                        const juce::String suffix = tab == detection ? "-detection" : "-timing";
                        save (suffix);
                        page.layOut (800);
                        checkFit ("drawer in narrow viewport");
                        save (suffix + "-narrow", viewport);
                        page.layOut (1550);
                        tab->setOpen (false);
                        pump (350);
                    }
                    // Adaptive follows Hum drift, so only the hysteresis dial takes edits.
                    mode->pick (2);
                    check (waitFor ([&] { return studyMode->getButtonText() == "Adaptive"; }), "Adaptive recalls in study");
                    detection->setOpen (true);
                    pump (350);
                    auto* adaptive = first<staple::SlideOutPanel> (*editor, {}, true);
                    check (adaptive && ! adaptive->firstKnob().isEnabled()
                           && adaptive->firstEditableControl() == &adaptive->secondKnob(), "Adaptive skips Gate floor");
                    save ("-adaptive");
                    detection->setOpen (false);
                    studyTiming->setOpen (true);
                    pump (380);
                    auto* hold = first<staple::ParameterRing> (*panelStudy, "Hold");
                    check (panelStudy->drawerOpen() && panelStudy->getHeight() == noise1::Controls::stripHeight + noise1::Controls::cardSpace && hold, "Timing study includes Hold");
                    save ("-studies", &page);
                    studyTiming->setOpen (false);
                    pump (350);
                    check (panelStudy->getHeight() == noise1::Controls::stripHeight, "Timing study folds back to one row");
                    look.setColour (Look::accentId, colour::greenAccent);
                    look.setColour (Look::inkId, colour::anSc);
                    look.setColour (Look::fillId, colour::refinedFaceMid);
                    page.sendLookAndFeelChange();
                    pump (180);
                    save ("-theme");
                    clear->onClick();
                    pump (200);
                    check (! plot->hasOverlay() && ! clear->isVisible(), "clear profile");
                    quality->pick (2);
                    check (waitFor ([&] { return processor.getLatencySamples() == 4096 && studyQuality->getButtonText() == "Studio"; }),
                           "Studio latency and linked selection");
                }
                else
                {
                    studies.set ("mix", test->value);
                    studies.set ("output_gain", outputFor (*test));
                    pump (120);
                }
                root.removeChildComponent (&page);
                continue;
            }
#endif
            auto& strip = editor->helpStrip();
            if (info.slug == "limiter1")
            {
                for (const auto& name : { "Drive", "Output", "Gain Reduction" })
                {
                    auto* peak = first<PeakMeter> (*editor, name);
                    if (! peak || ! peak->isShowing()) return false;
                    const auto captionName = juce::String (name) == "Drive" ? "DRIVE" : juce::String (name) == "Output" ? "OUT" : "GR";
                    auto* label = first<MeterLabel> (*editor, captionName, true);
                    check (label && label->getParentComponent() == peak->getParentComponent()
                           && label->getY() == peak->getBottom() && label->getBounds().getCentreX() == peak->getBounds().getCentreX() + (juce::String (captionName) == "DRIVE" ? 0 : 11)
                           && label->textWidth() <= label->getWidth(), "Full meter caption fits below its own bar");
                    strip.showHelpOf (peak);
                    pump (160);
                    check (strip.shown().title == name && strip.shown().text.contains ("Space")
                           && strip.shown().text.endsWith (" " + peak->unit()),
                           "held peak in meter help");
                    save ("-meter-" + juce::String (name).toLowerCase().replace (" ", "-"));
                }
            }
            else
            {
                auto* meter = first<OutputMeter> (*editor);
                if (! meter || ! meter->isShowing()) return false;
                const auto bar = pointerAt (*meter, { 3.0f, 80.0f }, {});
                meter->mouseMove (bar);
                strip.showHelpOf (meter);
                pump (280);
                check (strip.shown().text.contains ("L ") && strip.shown().text.contains ("R ")
                       && strip.shown().text.endsWith ("dBFS"), "stereo peak help");
                save ("-meter-output");
                meter->mouseMove (pointerAt (*meter, { 3.0f, 12.0f }, {}));
                check (meter->getMouseCursor() == juce::MouseCursor::PointingHandCursor, "clip reset target");
                save ("-meter-reset");
                meter->mouseExit (bar);
            }
            auto* footer = first<PluginFooter> (*editor);
            if (! footer || ! footer->outputReadout().onClick) return false;
            auto& readout = footer->outputReadout();
            // Snapshot windows do not take system focus. The keyboard harness
            // tests Tab and arrow delivery. Check each product's actual copy here.
            editor->helpStrip().showHelpOf (&readout);
            pump (290);
            const auto& help = editor->helpStrip().shown();
            check (help.title == "Output" && help.text.contains ("Double-click") && help.text.contains ("Return for Mix")
                   && readout.getHelpText().contains ("Mix"),
                   "shared Output help");
            save ("-help");
            editor->helpStrip().showHelpOf (nullptr);
            readout.onClick();
            pump (160);
            auto& panel = footer->outputPopover();
            check (readout.isOpen() && panel.isShowing(), "open Output");
            const int initialWidth = page.getWidth();
            page.layOut (800);
            checkFit ("narrow fit");
            check (readout.isOpen() && panel.isShowing(), "Output stays open on resize");
            save ("-narrow", viewport);
            page.layOut (initialWidth);
            checkFit ("return to initial width");
            auto* gain = first<staple::Knob> (panel, "Output Gain");
            check (gain != nullptr, "Output Gain");
            for (auto* dial : { gain, footer->inputPopover().inputGainKnob(), panel.ceilingKnob() })
                if (dial != nullptr)
                    check (dial->getLook() == staple::Knob::Look::refined && dial->paintFaceContent != nullptr, "numeric gain face");
            for (auto* ring : { footer->inputPopover().inputPanRing(), panel.outputPanRing() })
                if (ring != nullptr)
                    check (ring->getStyle() == staple::ParameterRing::Style::hairline, "pan ring");
            auto* pan = panel.outputPanRing();
            if (! gain || ! pan) return false;
            check (pan->isShowing() && pan->getExplicitFocusOrder() == gain->getExplicitFocusOrder() + 1, "pan follows gain");
            save ("-output");
            studies.set ("output_pan", 40);
            pump (100);
            check (pan->ringValue() == "40 R", "pan from study");
            save ("-pan");
            check (pan->keyPressed (juce::KeyPress (juce::KeyPress::leftKey)), "pan key");
            pan->keyStateChanged (false);
            check (std::abs (studies.parameterState().getRawParameterValue ("output_pan")->load() - 35) < 0.001f,
                   "pan from production ring");
            editor->helpStrip().showHelpOf (pan);
            pump (180);
            check (gain->isTooltipShown() && gain->isRingLit() && gain->tooltipValue() == "35 R", "keyboard pan feedback");
            check (editor->helpStrip().shown().title == "Output Pan", "keyboard pan help");
            save ("-key-pan");
            auto* tip = gain->getKnobTooltip();
            if (! tip) return false;
            check (editor->getLocalArea (tip, tip->getLocalBounds()).getBottom() < editor->getLocalArea (&panel, panel.getCardBounds()).getY(),
                   "pan feedback clears output controls");
            const juce::KeyPress enter (juce::KeyPress::returnKey);
            if (! pan->keyPressed (enter) || ! tip->getEditor()) return false;
            tip->getEditor()->setText ("40 M");
            tip->getEditor()->keyPressed (enter);
            if (! tip->getEditor()) return false;
            check (tip->getEditor()->getHighlightedText() == "40 M" && pan->ringValue() == "35 R"
                   && gain->isRingLit(), "invalid pan stays on the original ring");
            pump (120);
            save ("-pan-retry");
            tip->getEditor()->insertTextAtCaret ("40 L");
            pump (100);
            save ("-pan-entry");
            tip->getEditor()->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
            check (pan->ringTextToType() == "40 L" && std::abs (studies.parameterState().getRawParameterValue ("output_pan")->load() + 40) < 0.001f,
                   "directional pan from editor to study");
            check (pan->keyPressed (juce::KeyPress (juce::KeyPress::homeKey)) && std::abs (pan->getValue()) < 0.01
                   && std::abs (gain->getValue()) < 0.001, "Home resets the focused ring");
            session.editHistory().undo();
            pan->ringCommitTypedText ("20 M");
            check (pan->ringValue() == "40 L", "ignore a direction from the other pan mode");
            pump (120);
            save ("-left");
            gain->endRingKeyFeedback();
            editor->helpStrip().showHelpOf (nullptr);
            studies.set ("output_pan", 0);
            check (std::abs (gain->getValue()) < 0.001, "pan preserves gain");
            const auto slot = readout.getBounds();
            auto& history = product->session (*editor->getAudioProcessor()).editHistory();
            // Include hidden and linked settings, not just the selected menu item.
            const auto snapshot = [&] {
                std::vector<float> state;
                for (auto* p : editor->getAudioProcessor()->getParameters())
                    state.push_back (p->getValue());
                return state;
            };
            const auto groupedChoice = [&] (auto choose) {
                const auto before = snapshot();
                const int count = history.undoSteps();
                choose();
                pump (160);
                const auto after = snapshot();
                check (before != after && history.undoSteps() == count + 1, "one grouped choice");
                if (history.undoSteps() != count + 1) return;
                history.undo();
                pump (160);
                check (snapshot() == before, "Undo restores every parameter");
                history.redo();
                pump (160);
                check (snapshot() == after, "Redo restores every parameter");
            };
            const auto wheelSteps = history.undoSteps();
            const auto reselect = [&] (auto pick) {
                const auto before = snapshot();
                const auto count = history.undoSteps();
                const bool redo = history.canRedo();
                pick();
                pump (100);
                check (snapshot() == before && history.undoSteps() == count && history.canRedo() == redo,
                       "current choice preserves custom settings and history");
            };
            const auto centre = gain->getFaceCentre();
            const auto outer = centre.translated (0, -gain->getFaceRadius() - 5);
            const auto linkedPan = [&] { return studies.parameterState().getRawParameterValue ("output_pan")->load(); };
            wheelStep (*gain, outer, false);
            check (std::abs (linkedPan() - 5) < 0.001f && history.undoSteps() == wheelSteps + 1, "wheel targets pan");
            wheelStep (*gain, outer, true, true);
            check (std::abs (linkedPan() - 4) < 0.001f && std::abs (gain->getValue()) < 0.001
                   && gain->isRingLit() && gain->tooltipValue() == "4 R", "fine pan leaves gain alone");
            editor->helpStrip().showHelpOf (pan);
            pump (120);
            save ("-wheel-pan");
            wheelStep (*gain, centre, true, true);
            check (std::abs (gain->getValue() + 0.1) < 0.001 && ! gain->isRingLit() && std::abs (linkedPan() - 4) < 0.001f,
                   "fine wheel on gain leaves pan alone");
            editor->helpStrip().showHelpOf (gain);
            pump (120);
            save ("-wheel-gain");
            gain->endRingKeyFeedback();
            editor->helpStrip().showHelpOf (nullptr);
            check (history.undoSteps() == wheelSteps + 3, "wheel ticks are separate edits");
            for (int n = 0; n < 3 && history.undoSteps() > wheelSteps; ++n) history.undo();
            check (std::abs (linkedPan()) < 0.001f && std::abs (gain->getValue()) < 0.001, "undo wheel edits in both views");
            const auto typeGain = [&] (const juce::String& text, const juce::KeyPress& finish) {
                if (! gain->keyPressed (enter) || ! tip->getEditor()) return false;
                check (tip->titleText() == gain->getTitle(), "gain edit target");
                if (text.isNotEmpty()) tip->getEditor()->setText (text);
                if (text == "-3.25 dB")
                {
                    editor->helpStrip().showHelpOf (gain);
                    pump (180);
                    save ("-gain-entry");
                }
                tip->getEditor()->keyPressed (finish);
                if (text == "3 kHz")
                {
                    if (! tip->getEditor()) return false;
                    check (tip->getEditor()->getHighlightedText() == text, "gain correction keeps rejected units selected");
                    pump (100);
                    save ("-gain-retry");
                    tip->getEditor()->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
                }
                return panel.isShowing() && ! tip->isEditing();
            };
            const auto originalSteps = history.undoSteps();
            studies.set ("output_gain", -6.253f);
            if (! typeGain ("", enter) || ! typeGain ("3 kHz", enter)
                || ! typeGain ("9", juce::KeyPress (juce::KeyPress::escapeKey))) return false;
            check (std::abs (gain->getValue() + 6.253) < 0.0001 && history.undoSteps() == originalSteps, "unchanged, invalid and cancelled gain");
            studies.set ("output_gain", 0);
            if (! typeGain ("-3.25 dB", enter)) return false;
            check (std::abs (studies.parameterState().getRawParameterValue ("output_gain")->load() + 3.25) < 0.001
                       && history.undoSteps() == originalSteps + 1, "typed gain reaches study as one edit");
            history.undo();
            check (std::abs (gain->getValue()) < 0.001, "undo typed gain");
            editor->helpStrip().showHelpOf (nullptr);
            const int before = history.undoSteps();
            auto& studyGain = studies.parameter ("output_gain");
            studyGain.beginChangeGesture();
            studies.set ("output_gain", -3);
            studies.set ("output_gain", -7);
            studies.set ("output_gain", -12.5f);
            studyGain.endChangeGesture();
            pump (100);
            check (gain && std::abs (gain->getValue() + 12.5) < 0.01 && readout.getBounds() == slot
                       && ! readout.isShrunk(), "stable Output during gain edits");
            check (history.undoSteps() == before + 1, "one live undo step for a study drag");
            const auto linkedGain = [&] (double expected) {
                return gain && std::abs (gain->getValue() - expected) < 0.01
                       && std::abs (studyGain.convertFrom0to1 (studyGain.getValue()) - expected) < 0.01;
            };
            history.undo();
            check (linkedGain (0), "undo study drag in both views");
            history.redo();
            check (linkedGain (-12.5), "redo study drag in both views");
            pump (100);
            save ("-edit");
            history.undo();
            check (history.undoSteps() == before, "study feedback creates no edits");
            check (panel.mixKnob() && panel.mixKnob()->isShowing(), "Output Mix");
            if (footer->hasInput())
            {
                footer->inputReadout().onClick();
                pump (160);
                check (footer->inputPopover().isShowing() && ! panel.isShowing(), "exclusive Input");
                auto* input = footer->inputPopover().inputGainKnob();
                auto* balance = footer->inputPopover().inputPanRing();
                if (! input || ! balance) return false;
                studies.set ("input_gain", -6);
                studies.set ("input_pan", 35);
                pump (100);
                check (std::abs (input->getValue() + 6) < 0.01 && std::abs (balance->getValue() - 35) < 0.01, "input controls from study");
                save ("-input");
                check (input->keyPressed (juce::KeyPress (juce::KeyPress::upKey, juce::ModifierKeys::shiftModifier, 0)), "adjust input gain");
                input->keyStateChanged (false);
                check (std::abs (studies.parameterState().getRawParameterValue ("input_gain")->load() + 5.9f) < 0.001f, "fine input step");
                input->setValue (0, juce::sendNotificationSync);
                balance->setValue (0, juce::sendNotificationSync);
                pump (100);
                for (auto id : { "input_gain", "input_pan" })
                    check (std::abs (studies.parameterState().getRawParameterValue (id)->load()) < 0.01f, "input controls from product");
            }
            if (footer->inputReadout().isOpen()) footer->inputReadout().onClick();
            else readout.onClick();
            pump (160);
            check (! readout.isOpen() && ! panel.isVisible(), "dismiss Output");
            studies.set ("output_gain", -6);
            clickReadout (readout, 1);
            check (readout.isOpen() && panel.isShowing(), "immediate Output click");
            clickReadout (readout, 2);
            pump (120);
            check (! readout.isOpen() && ! panel.isShowing() && linkedGain (0), "reset without leaving Output open");
            save ("-reset");
            history.undo();
            check (linkedGain (-6), "undo Output reset");
            history.redo();
            check (linkedGain (0), "redo Output reset");
            history.undo();
            check (readout.keyPressed (juce::KeyPress (juce::KeyPress::homeKey)) && linkedGain (0)
                   && ! readout.isOpen(), "Home resets Output with the panel closed");
            const auto stepGain = [&] (juce::Component& control, int key, bool fine, double expected) {
                const auto mods = fine ? juce::ModifierKeys::shiftModifier : 0;
                check (control.keyPressed (juce::KeyPress (key, mods, 0)), "accept gain key");
                control.keyStateChanged (false);
                check (linkedGain (expected), "same dB step in both views");
            };
            wheelStep (readout, readout.getLocalBounds().toFloat().getCentre(), true, true);
            check (! readout.isOpen() && linkedGain (-0.1), "footer wheel matches face with panel closed");
            history.undo();
            check (linkedGain (0), "undo footer wheel step");
            stepGain (readout, juce::KeyPress::downKey, false, -1);
            stepGain (readout, juce::KeyPress::upKey, true, -0.9);
            check (! readout.isOpen(), "adjust gain with panel closed");
            readout.onClick();
            pump (160);
            stepGain (*gain, juce::KeyPress::downKey, true, -1);
            stepGain (*gain, juce::KeyPress::upKey, false, 0);
            stepGain (*gain, juce::KeyPress::downKey, true, -0.1);
            pump (120);
            save ("-fine");
            history.undo();
            check (linkedGain (0), "undo fine gain adjustment");
            readout.onClick();
            pump (160);
            if (info.slug == "reverb1" && pass == 0)
            {
                auto* liveDots = first<staple::WheelDots> (*editor, {}, true);
                auto* linkedDots = first<staple::WheelDots> (*linkedStudy);
                if (! liveDots || ! linkedDots) return false;
                const auto initialSpace = studies.parameter ("reverb_space").getValue();
                studies.set ("reverb_space", 0.25f);
                pump (120);
                for (auto* dots : { liveDots, linkedDots })
                {
                    const auto hall = dots->centreOf (2);
                    const auto blend = hall + (dots->centreOf (3) - hall) * 0.6f;
                    groupedChoice ([&] {
                        const auto press = pointerAt (*dots, hall, juce::ModifierKeys::leftButtonModifier, 1);
                        dots->mouseDown (press);
                        dots->mouseDrag (pointerAt (*dots, blend, juce::ModifierKeys::leftButtonModifier, 1, hall));
                        dots->mouseUp (pointerAt (*dots, blend, {}, 1, hall));
                    });
                    check (std::abs (liveDots->position() - 2.6f) < 0.01f && linkedDots->currentName() == liveDots->currentName()
                           && liveDots->currentName().contains ("60%"), "Space blend matches across wheel and study");
                    editor->helpStrip().showHelpOf (liveDots);
                    save ("-space-blend");
                    editor->helpStrip().showHelpOf (nullptr);
                    history.undo();
                    pump (120);
                    check (std::abs (liveDots->position() - 0.25f) < 0.01f, "one undo restores fractional starting space");
                }
                studies.parameter ("reverb_space").setValueNotifyingHost (initialSpace);
                pump (100);
                auto* tone = first<staple::LabelledKnob> (*editor, "Tone");
                if (! tone) return false;
                auto& face = tone->knob();
                const auto centre = face.getFaceCentre();
                const auto edge = centre.translated (0, -face.getFaceRadius() - 7);
                check (tone->labelText() == "Tone" && face.getTitle() == "Brightness" && face.isOnRing (edge), "Tone face and ring");
                const double brightness = face.getValue();
                auto* character = first<staple::LabelledKnob> (*editor, "Character");
                auto* widthControl = first<staple::LabelledKnob> (*editor, "Width");
                check (character && widthControl && tone->getRight() <= character->getX()
                       && character->getRight() <= widthControl->getX(), "Character between Tone and Width");
                const auto low = studies.parameterState().getRawParameterValue ("reverb_lowcut");
                const auto high = studies.parameterState().getRawParameterValue ("reverb_tone");
                const auto original = low->load();
                for (bool ring : { false, true })
                {
                    wheelStep (face, ring ? edge : centre, true);
                    pump (120);
                    editor->helpStrip().showHelpOf (face.pointerHelpTarget());
                    check (face.isRingLit() == ring && face.tooltipTitle() == (ring ? "Low Cut" : "Brightness")
                           && (ring ? low->load() > original && juce::approximatelyEqual (face.getValue(), brightness)
                                    : high->load() > brightness && juce::approximatelyEqual (low->load(), original)),
                           "Tone updates only the selected parameter");
                    save (ring ? "-tone-low-cut" : "-tone-brightness");
                    face.endRingKeyFeedback();
                    editor->helpStrip().showHelpOf (nullptr);
                    history.undo();
                    pump (120);
                    check (std::abs (low->load() - original) < 0.01f && std::abs (high->load() - brightness) < 0.1,
                           "undo Tone in study");
                }
            }
            // Check a real processing control away from the shared footer.
            // EQ needs a band selected, so exercise it after loading the preset.
            const auto checkPanelRing = [&] (const char* control = nullptr) {
                auto* time = (info.slug == "delay1" || info.slug == "gate1") ? first<staple::Wheel> (*editor, {}, true) : nullptr;
                auto* knob = control ? first<staple::Knob> (*editor, control, true)
                                     : time ? &time->knob() : firstEditableRing (*editor);
                const bool ratio = control && juce::String (control) == "Ratio";
                check (knob && ! footer->isParentOf (knob), "visible processing ring");
                if (! knob) return;
                const auto start = history.undoSteps();
                const double face = knob->getValue();
                const auto lane = knob->getFaceCentre().translated (0, -knob->getFaceRadius() - 5);
                wheelStep (*knob, lane, true);
                if (history.undoSteps() == start) wheelStep (*knob, lane, true, true);
                editor->helpStrip().showHelpOf (knob->pointerHelpTarget());
                pump (140);
                std::cout << info.slug << " wheel on " << knob->getTitle() << " / " << knob->tooltipTitle() << std::endl;
                check (knob->isRingLit() && knob->isTooltipShown() && ! knob->tooltipValue().isEmpty()
                       && juce::approximatelyEqual (face, knob->getValue()), "processing ring feedback without a face change");
                if (info.slug == "eq1")
                {
                    auto* label = knob->getLabel();
                    auto* card = knob->getKnobTooltip();
                    check (card && label && card->titleText() == "Dynamic Range"
                           && card->getWidth() <= label->getWidth() + 2 * staple::tokens::bandPanel::knobGap, "range readout clears adjacent columns");
                }
                const auto* outer = dynamic_cast<const plugkit::ui::KeyboardSlider*> (knob->pointerHelpTarget());
                save (ratio ? "-ratio-knee" : "-processing-ring");
                knob->endRingKeyFeedback();
                editor->helpStrip().showHelpOf (nullptr);
                check (history.undoSteps() == start + 1, "processing ring gesture");
                if (history.undoSteps() > start) history.undo();

                // The processor must see no gesture on a rejected unit. Verify
                // the visible editor and the correction, then undo one edit.
                const auto correct = [&] (staple::Knob& owner, const plugkit::ui::KeyboardSlider& target,
                                         const juce::String& wrong, const juce::String& right,
                                         double expected = 0, const char* linked = nullptr) {
                    const bool ring = &owner != &target;
                    const auto* study = linked ? studies.parameterState().getRawParameterValue (linked) : nullptr;
                    if (linked) check (study != nullptr, "linked processing ring");
                    if (! target.parseTypedValue || ! owner.editFromKeyboard (ring))
                    {
                        std::cerr << "Missing editor for " << target.getTitle() << std::endl;
                        check (false, "processing edit");
                        return;
                    }
                    editor->helpStrip().showHelpOf (&target);
                    const auto original = target.getValue();
                    const auto before = history.undoSteps();
                    auto* card = owner.getKnobTooltip();
                    auto* field = card ? card->getEditor() : nullptr;
                    if (! field) { check (false, "processing field"); return; }
                    field->setText (wrong);
                    field->keyPressed (enter);
                    pump (180);
                    if (! card->getEditor()) { check (false, "rejected unit should stay editable"); return; }
                    check (field->getHighlightedText() == wrong && history.undoSteps() == before
                           && juce::approximatelyEqual (original, target.getValue()), "unit rejection preserves value and history");
                    save (ring ? "-ring-retry" : "-unit-retry");
                    field->insertTextAtCaret (right);
                    pump (100);
                    save (ring ? "-ring-entry" : "-unit-entry");
                    field->keyPressed (enter);
                    pump (100);
                    check (! card->isEditing() && history.undoSteps() == before + 1
                           && ! juce::approximatelyEqual (original, target.getValue()), "corrected parameter is one edit");
                    if (ring)
                    {
                        check (std::abs (target.getValue() - expected) < 0.001 && juce::approximatelyEqual (face, owner.getValue()),
                               "interval or amount applied to the outer ring only");
                        if (study) check (std::abs (study->load() - expected) < 0.001, "study follows processing ring");
                        check (owner.isRingLit() && owner.isTooltipShown() && owner.isTooltipOnRing()
                               && card->valueText() == owner.tooltipValue(), "brief confirmation on the edited ring");
                        save ("-ring-applied");
                        owner.endRingKeyFeedback();
                    }
                    editor->helpStrip().showHelpOf (nullptr);
                    if (history.undoSteps() > before) history.undo();
                    pump (100);
                    check (std::abs (original - target.getValue()) < 0.001, "undo corrected parameter");
                    if (study) check (std::abs (study->load() - original) < 0.001, "study follows ring undo");
                };
                if (! outer || outer == knob) { check (false, "independent ring target"); return; }
                if (info.slug == "reverb1") correct (*knob, *outer, "+9 st", "+7 st", 1, "shimmer_pitch");
                if (info.slug == "delay1") correct (*knob, *outer, "1/8", "8 ms", 8, "delay_spread");
                if (info.slug == "limiter1") correct (*knob, *outer, "3 dB", "62%", 62, "release_link");
                if (ratio)
                {
                    correct (*knob, *outer, "3 ms", "7 dB", 7, "knee");
                    correct (*knob, *knob, "4 ms", "2.5:1");
                    return;
                }
                if (info.slug == "comp1") correct (*knob, *outer, "3 dB", "0.08 s", 80, "comp_hold");
                if (info.slug == "gate1") correct (*knob, *outer, "3 ms", "4 dB", 4, "hysteresis");
                if (info.slug == "eq1") correct (*knob, *outer, "3 ms", "-4.5 dB", -4.5);

                auto* dial = knob;
                if (info.slug == "limiter1" || info.slug == "reverb1")
                {
                    auto* wheel = first<staple::Wheel> (*editor, info.slug == "limiter1" ? "Gain" : "Decay");
                    if (! wheel) { check (false, "main wheel"); return; }
                    dial = &wheel->knob();
                }
                const juce::String wrong = info.slug == "delay1" ? "250 ms" : "2 kHz";
                const juce::String right = info.slug == "comp1" ? "0.22 s" : info.slug == "gate1" ? "-32 dB"
                                         : info.slug == "limiter1" ? "3 dB" : info.slug == "reverb1" ? "1650 ms"
                                         : info.slug == "delay1" ? "1/4t" : "2 dB";
                correct (*dial, *dial, wrong, right);
            };
            const auto checkAudition = [&] (const char* name) {
                auto* listen = first<staple::IconButton> (*editor, name, true);
                if (! listen || ! listen->isEnabled()) return false;
                const bool keyListen = juce::String (name) == "Key Listen";
                auto* out = keyListen ? first<MeterLabel> (*editor, "OUT", true) : nullptr;
                if (keyListen && ! out) return false;
                strip.showHelpOf (listen);
                const auto idleHelp = strip.shown().text;
                const bool accepted = listen->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey));
                pump (100);
                check (accepted && listen->isLit(), "audition on while Space held");
                pump (240);
                check (strip.shown().text != idleHelp && strip.shown().text == listen->getDescription(),
                       "audition help follows the held control without pointer movement");
                if (out)
                {
                    check (out->getName() == "KEY", "output identifies the held key");
                    if (info.slug == "gate1" || info.slug == "comp1") save ("-listening");
                }
                if (info.slug == "gate1")
                    check (studies.parameter ("gate_listen").getValue() > 0.5f, "Key Listen reaches study");
                const bool wetKey = info.slug == "delay1" || info.slug == "reverb1";
                if (wetKey)
                {
                    check (studies.wetListen.get(), "Key Listen reaches wet study");
                    save ("-key-listen");
                }
                listen->keyStateChanged (false);
                pump (100);
                check (! listen->isLit(), "audition off on release");
                const juce::KeyPress space (juce::KeyPress::spaceKey);
                check (listen->keyPressed (space) && listen->isLit(), "a fresh press starts another audition");
                check (listen->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)), "Escape cancels a Space audition");
                listen->keyPressed (space);
                pump (310);
                check (! listen->isLit() && strip.shown().text == idleHelp, "held Space cannot rearm a cancelled audition");
                listen->keyStateChanged (false);
                if (out) check (out->getName() == "OUT", "output caption recovers on release");
                if (wetKey) check (! studies.wetListen.get(), "wet Key Listen ends on release");
                if (info.slug == "gate1")
                    check (studies.parameter ("gate_listen").getValue() < 0.5f, "Key Listen ends in study");
                return true;
            };
            const auto checkSlideOut = [&] (std::optional<staple::Icon> primary, std::optional<staple::Icon> secondary = {}) {
                auto* slide = first<staple::SlideOutPanel> (*editor);
                if (! slide || ! slide->isShowing()) return false;
                const auto matches = [] (staple::Knob& dial, staple::Icon icon) {
                    return dial.isShowing() && dial.getLook() == staple::Knob::Look::refined && dial.getGlyph() == icon;
                };
                if (primary) check (matches (slide->firstKnob(), *primary), "refined slide-out face");
                else check (slide->firstKnob().isShowing() && slide->firstKnob().paintFaceContent != nullptr, "numeric ratio");
                if (secondary)
                    check (matches (slide->secondKnob(), *secondary), "refined second slide-out face");
                else
                    check (! slide->secondKnob().isShowing(), "single slide-out face");
                save (pass == 0 ? "-slide" : "-controls-narrow", pass == 0 ? nullptr : viewport);
                if (info.slug == "delay1" || info.slug == "reverb1")
                {
                    const bool reverb = info.slug == "reverb1";
                    const auto* gate = reverb ? "reverb_gate" : "gate_on";
                    const bool wasOn = studies.parameter (gate).getValue() > 0.5f;
                    auto& release = slide->firstKnob();
                    auto* duck = first<staple::ParameterRing> (*editor, "Duck", true);
                    auto* width = first<staple::LabelledKnob> (*editor, "Width", true);
                    auto* key = first<FooterSelector> (*editor, "Key", true);
                    if (! duck || ! width || ! key) return false;
                    check (width->labelText() == WetGateBinding::widthCaption, "Width and Duck caption");
                    check (duck->getBounds() == width->knob().getBounds() + width->getPosition(), "Duck surrounds Width");
                    check (! first<staple::LabelledKnob> (*editor, "Mix", true), "Mix only in Out");
                    juce::StringArray keyNames;
                    const auto menu = key->chip().menu();
                    for (juce::PopupMenu::MenuItemIterator item (menu); item.next();)
                        keyNames.add (item.getItem().text);
                    check (keyNames == juce::StringArray { "Internal", "External" }, "Key follows Gate1");
                    if (! reverb)
                    {
                        auto* wow = first<staple::ParameterRing> (*editor, "Wow", true);
                        auto* drive = first<staple::LabelledKnob> (*editor, "Drive", true);
                        check (drive && wow && wow->getBounds() == drive->knob().getBounds() + drive->getPosition(), "Wow surrounds Drive");
                    }
                    auto* sync = first<staple::IconButton> (*slide, "Gate Hold Sync", true);
                    studies.set (gate, 0);
                    pump (100);
                    check (! slide->threshold().isEnabled() && ! release.isEnabled(), "gate off");
                    save ("-gate-off");
                    check (sync && ! sync->isEnabled(), "gate off disables Hold Sync");
                    check (duck->isEnabled() && width->isEnabled() && key->isEnabled(), "Duck stays independent");
                    const auto* duckId = reverb ? "reverb_duck" : "delay_duck";
                    const auto beforeDuck = duck->getValue();
                    const auto beforeWidth = width->knob().getValue();
                    duck->setValue (42, juce::sendNotificationSync);
                    pump (100);
                    check (std::abs (studies.parameter (duckId).getValue() - 0.42f) < 0.001f
                           && juce::approximatelyEqual (beforeWidth, width->knob().getValue()), "independent Duck ring reaches study");
                    editor->helpStrip().showHelpOf (duck);
                    pump (150);
                    save ("-duck-amount");
                    editor->helpStrip().showHelpOf (nullptr);
                    duck->setValue (beforeDuck, juce::sendNotificationSync);
                    studies.set (gate, 1);
                    pump (100);
                    const auto* autoId = reverb ? "reverb_gate_auto" : "delay_gate_auto";
                    const auto* syncId = reverb ? "reverb_hold_sync" : "delay_hold_sync";
                    const bool wasAuto = studies.parameter (autoId).getValue() > 0.5f;
                    const bool wasSync = studies.parameter (syncId).getValue() > 0.5f;
                    studies.set (autoId, 1);
                    pump (100);
                    check (sync && sync->isEnabled() && ! release.isEnabled() && ! slide->threshold().isEnabled(), "Auto keeps Hold Sync available");
                    if (! sync) return false;
                    sync->setToggleState (! wasSync, juce::sendNotificationSync);
                    pump (100);
                    check ((studies.parameter (syncId).getValue() > 0.5f) != wasSync, "Hold Sync reaches study");
                    save ("-slide-auto");
                    studies.set (syncId, wasSync ? 1 : 0);
                    studies.set (autoId, 0);
                    pump (100);
                    check (release.isEnabled() && slide->threshold().isEnabled(), "manual Release");
                    save ("-slide-on");
                    if (reverb)
                    {
                        studies.set ("reverb_gate_bypass", 1);
                        pump (150);
                        auto* restore = first<staple::IconButton> (*slide, "Restore Duck and Gate", true);
                        check (! duck->isEnabled() && width->isEnabled() && restore && restore->isEnabled(), "legacy bypass leaves a way back");
                        save ("-section-off");
                        studies.set ("reverb_gate_bypass", 0);
                        pump (150);
                        check (slide->isEnabled() && duck && duck->isEnabled() && release.isEnabled(), "restore wet section");
                    }
                    studies.set (autoId, wasAuto ? 1 : 0);
                    studies.set (gate, wasOn ? 1 : 0);
                    pump (100);
                }
                return true;
            };
            if (info.slug == "comp1")
            {
                checkPanelRing ("Ratio");
                checkPanelRing ("Release");
            }
            else if (info.slug != "eq1") checkPanelRing();
            if (info.slug == "reverb1" || info.slug == "delay1")
            {
                const bool reverb = info.slug == "reverb1";
                auto* gateTab = first<staple::SectionTab> (*editor, "Gate", true);
                if (! gateTab) return false;
                const auto open = gateTab->isOpen();
                gateTab->setOpen (true);
                pump (350);
                if (! checkSlideOut (staple::Icon::release)) return false;
                gateTab->setOpen (open);
                pump (350);
                auto* tabs = first<staple::SegmentedSwitch> (*editor, "View");
                auto* freeze = first<staple::IconButton> (*editor, "Freeze");
                auto* listen = first<staple::IconButton> (*editor, "Key Listen", true);
                if (! tabs || ! tabs->isShowing() || ! freeze || ! listen) return false;
                if (! checkAudition ("Key Listen")) return false;
                const auto phones = editor->getLocalArea (listen, listen->getLocalBounds());
                const auto row = editor->getLocalArea (tabs, tabs->getLocalBounds());
                const auto button = editor->getLocalArea (freeze, freeze->getLocalBounds());
                check (button.getRight() < phones.getX() && button.getCentreY() == phones.getCentreY(), "Key Listen beside Freeze");
                check (row.getRight() < button.getX() && row.getCentreY() == button.getCentreY(), "view tabs and Freeze");
                const juce::StringArray views = reverb ? juce::StringArray { "Tail", "Room", "Field", "Frequency" }
                                                       : juce::StringArray { "Trail", "Field", "Frequency" };
                for (int i = views.size() - 1; i >= 0; --i)
                {
                    auto* tab = first<juce::Button> (*tabs, views[i]);
                    if (! tab || ! tab->isShowing() || ! tab->onClick) return false;
                    tab->onClick();
                    pump (150);
                    check (tabs->chosen() == i && tab->getToggleState(), "select view");
                    if (i != 0) save ("-" + views[i].toLowerCase());
                    if (views[i] == "Frequency")
                    {
                        const auto hoverNode = [&] (int slot, const char* suffix) {
                            auto* display = first<eq::EqDisplay> (*editor, {}, true);
                            if (! display) return false;
                            auto* node = first<juce::Component> (*display, "Band " + juce::String (slot), true);
                            if (! node) return false;
                            const auto centre = node->getLocalBounds().getCentre();
                            auto* hit = editor->getComponentAt (editor->getLocalPoint (node, centre));
                            if (hit != display) return false;
                            hit->mouseMove (pointerAt (*hit, hit->getLocalPoint (node, centre).toFloat(), {}));
                            pump (staple::tokens::bandHoverCard::restMs + 140);
                            auto* card = first<eq::HoverCard> (*editor, {}, true);
                            if (! card || card->shownSlot() != slot) return false;
                            auto* field = first<eq::HoverCard::Value> (*card, {}, true);
                            if (! field || ! field->isEnabled()) return false;
                            const auto point = editor->getLocalPoint (field, field->getLocalBounds().getCentre());
                            auto* target = editor->getComponentAt (point);
                            if (target != field) return false;
                            const auto event = pointerAt (*target, target->getLocalPoint (editor, point).toFloat(), {});
                            display->mouseExit (event.getEventRelativeTo (display));
                            card->mouseEnter (event.getEventRelativeTo (card));
                            target->mouseEnter (event);
                            pump (staple::tokens::motion::hoverFadeMs + 100);
                            check (card->isShowing() && card->shownSlot() == slot, "pointer can cross to EQ card");
                            save (suffix);
                            return true;
                        };
                        if (reverb)
                        {
                            auto* layer = first<staple::SegmentedSwitch> (*editor, "Layer", true);
                            if (! layer) return false;
                            const auto clickLayer = [&] (int index) {
                                auto& segment = layer->segment (index);
                                const auto centre = segment.getLocalBounds().getCentre();
                                auto* hit = editor->getComponentAt (editor->getLocalPoint (&segment, centre));
                                if (hit != &segment) return false;
                                hit->mouseDown (pointerAt (*hit, centre.toFloat(), juce::ModifierKeys::leftButtonModifier, 1));
                                hit->mouseUp (pointerAt (*hit, centre.toFloat(), {}, 1));
                                pump (180);
                                return layer->chosen() == index && segment.getToggleState()
                                    && juce::roundToInt (studies.parameter ("eq_layer").getValue()) == index;
                            };
                            auto* post = first<eq::EqDisplay> (*editor, {}, true);
                            check (hoverNode (1, "-post-card"), "Tone & EQ node and card hit targets");
                            check (clickLayer (1), "Decay EQ pointer and linked study");
                            check (post && ! post->isVisible() && ! first<eq::HoverCard> (*editor, {}, true), "old layer closes");
                            check (hoverNode (1, "-decay-card"), "Decay EQ node and card hit targets");
                            check (clickLayer (0) && post && post->isShowing(), "Tone & EQ pointer and linked study");
                            studies.set ("eq_layer", 1);
                            pump (100);
                            check (layer->chosen() == 1, "study selects Decay EQ");
                            studies.set ("eq_layer", 0);
                        }
                        else
                        {
                            check (hoverNode (1, "-lowcut-card"), "Low Cut node and card hit targets");
                            check (hoverNode (2, "-tone-card"), "Tone node and card hit targets");
                        }
                    }
                    else
                        check (! first<eq::HoverCard> (*editor, {}, true), "frequency cards close when changing view");
                }
            }
            check (! first<FooterAdvanced> (*editor), "no Advanced footer");
            if (info.slug == "delay1")
            {
                using Wheel = staple::Wheel;
                auto* time = first<Wheel> (*editor, {}, true);
                check (! first<FooterSelector> (*editor, "Style"), "Style lives on Time only");
                if (! time || ! time->satellite() || ! time->choiceDots()) return false;
                check (time->labelText().equalsIgnoreCase ("Time") && time->satellite()->isShowing()
                       && time->satellite()->getName() == "Feedback", "Time wheel with Feedback satellite");
                const auto corner = [&] (Wheel::Corner location, const char* name) {
                    auto* icon = time->cornerIcon (location);
                    return icon && icon->isShowing() && icon->getName() == name;
                };
                check (corner (Wheel::Corner::lowerLeft, "Tap") && corner (Wheel::Corner::lowerRight, "Sync"),
                       "Tap and Sync at the lower corners of Time");
                auto* dots = time->choiceDots();
                const auto beforeStyle = history.undoSteps();
                const int originalStyle = dots->chosen();
                const int targetStyle = originalStyle == 1 ? 0 : 1;
                auto* studyDots = first<staple::WheelDots> (*linkedStudy);
                if (! studyDots) return false;
                const auto originalTone = studies.parameter ("delay_tone").getValue();
                const auto originalCut = studies.parameter ("lowcut").getValue();
                studies.set ("delay_tone", 8750);
                studies.set ("lowcut", 155);
                pump (100);
                reselect ([&] { dots->pick (originalStyle); studyDots->pick (originalStyle); });
                editor->helpStrip().showHelpOf (dots);
                save ("-style-choice");
                editor->helpStrip().showHelpOf (nullptr);
                groupedChoice ([&] { (pass == 0 ? dots : studyDots)->pick (targetStyle); });
                pump (160);
                const auto voice = studies.delayBindings().read();
                check (dots->chosen() == targetStyle && static_cast<int> (voice.style) == targetStyle
                       && std::abs (voice.lowCutHz - 155) < 0.1
                       && std::abs (voice.toneHz - 8750) < 0.1
                       && history.undoSteps() == beforeStyle + 1, "dot switches Style in one edit and keeps custom filters");
                if (history.undoSteps() > beforeStyle) history.undo();
                pump (160);
                check (dots->chosen() == originalStyle && static_cast<int> (studies.delayBindings().read().style) == originalStyle, "undo restores Style");
                reselect ([&] { studyDots->pick (originalStyle); });
                studies.parameter ("delay_tone").setValueNotifyingHost (originalTone);
                studies.parameter ("lowcut").setValueNotifyingHost (originalCut);
                const auto activeRing = [&] (const char* name, bool enabled) {
                    auto* ring = first<staple::ParameterRing> (*time, name, true);
                    return ring && ring->isEnabled() == enabled;
                };
                check (activeRing ("Spread", true), "Single enables Spread on Time");
                for (const juce::String name : { "Feel", "Pitch", "Drive", "Width" })
                {
                    auto* knob = first<staple::Knob> (*editor, name);
                    check (knob && knob->isShowing() && (name != "Pitch" || knob->paintFaceContent), "inline delay control");
                }
                auto* stereo = first<FooterSelector> (*editor, "Mode");
                auto* start = first<FooterSelector> (*editor, "Start");
                auto* change = first<FooterSelector> (*editor, "Time Change");
                if (! stereo || ! start || ! change) return false;
                const auto initial = history.undoSteps();
                check (! start->isShowing() && change->isShowing(), "Single hides Ping-Pong start");
                stereo->chip().pick (2);
                pump (160);
                check (start->isShowing() && liesLeftOf (start, stereo) && liesLeftOf (stereo, change), "Ping-Pong exposes first side");
                check (activeRing ("Cross", true), "Ping-Pong enables Cross on Time");
                start->chip().pick (1);
                change->chip().pick (2);
                pump (180);
                check (history.undoSteps() == initial + 3 && studies.parameter ("delay_mode").getValue() == 1.0f
                       && studies.parameter ("delay_start").getValue() == 1.0f && studies.parameter ("delay_change").getValue() == 1.0f,
                       "mode and timing selectors update studies");
                save ("-ping-pong");
                for (int i = 0; i < 3 && history.undoSteps() > initial; ++i) history.undo();
                pump (140);
                check (! start->isShowing() && history.undoSteps() == initial && studies.parameter ("delay_mode").getValue() == 0.0f,
                       "undo timing and stereo choices");
                stereo->chip().pick (1);
                pump (160);
                check (! start->isShowing(), "Dual hides Ping-Pong start");
                check (activeRing ("Spread", false), "Dual disables Spread on Time");
                save ("-dual");
                auto* liveChannel = first<staple::SegmentedSwitch> (*editor, "Time Channel", true);
                auto* studyChannel = first<staple::SegmentedSwitch> (*linkedStudy, "Time Channel", true);
                auto* trail = first<DelayVisualizer> (*editor);
                auto* studyTrail = first<DelayVisualizer> (*linkedStudy);
                if (! liveChannel || ! studyChannel || ! trail || ! studyTrail) return false;
                const int beforeChannel = history.undoSteps();
                clickReadout (liveChannel->segment (1), 1);
                pump (160);
                const bool synced = studies.delayBindings().read().sync;
                check (studyChannel->chosen() == 1 && trail->timeReadout().startsWith ("R ")
                       && studyTrail->timeReadout() == trail->timeReadout()
                       && &studyTrail->timeControl().parameter() == &studies.parameter (synced ? "echo_right" : "echo_right_ms"),
                       "Dual Right links the wheel and Trail in both views");
                auto& handle = trail->timeControl();
                const auto hover = pointerAt (handle, handle.getLocalBounds().toFloat().getCentre(), {});
                handle.mouseEnter (hover);
                pump (100);
                save ("-dual-right");
                handle.mouseExit (hover);
                const auto& left = studies.parameter (synced ? "echo_note" : "echo_ms");
                const float originalLeft = left.getValue();
                const float originalRight = handle.parameter().getValue();
                auto& studyHandle = studyTrail->timeControl();
                studyHandle.keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
                studyHandle.keyStateChanged (false);
                pump (100);
                check (juce::approximatelyEqual (left.getValue(), originalLeft)
                       && ! juce::approximatelyEqual (handle.parameter().getValue(), originalRight)
                       && history.undoSteps() == beforeChannel + 1, "study edit changes only Right in one gesture");
                if (history.undoSteps() > beforeChannel) history.undo();
                pump (120);
                check (juce::approximatelyEqual (handle.parameter().getValue(), originalRight)
                       && studyTrail->timeReadout() == trail->timeReadout(), "Undo restores Dual Right in the study");
                clickReadout (studyChannel->segment (0), 1);
                pump (160);
                check (liveChannel->chosen() == 0 && trail->timeReadout().startsWith ("L ")
                       && studyTrail->timeReadout() == trail->timeReadout() && history.undoSteps() == beforeChannel,
                       "study returns both views to Dual Left without editing sound");
                history.undo();
                pump (140);
            }
            if (info.slug == "comp1")
            {
                auto* colour = first<staple::Knob> (*editor, "Colour", true);
                if (! colour || ! colour->hasPowerToggle()) return false;
                const auto initial = history.undoSteps();
                const bool wasOn = colour->isPowerOn();
                colour->togglePower();
                pump (140);
                check (colour->isPowerOn() != wasOn && history.undoSteps() == initial + 1
                       && (studies.parameter ("comp_colour_enabled").getValue() > 0.5f) != wasOn, "Colour power and Undo");
                save ("-colour-off");
                if (! colour->isPowerOn())
                {
                    const auto original = colour->getValue();
                    const auto previousSteps = history.undoSteps();
                    const auto edit = juce::KeyPress (juce::KeyPress::F2Key);
                    if (! colour->keyPressed (edit)) return false;
                    auto* colourTip = colour->getKnobTooltip();
                    if (! colourTip || ! colourTip->getEditor()) return false;
                    colourTip->getEditor()->setText ("36 dB");
                    colourTip->getEditor()->keyPressed (enter);
                    if (! colourTip->getEditor()) return false;
                    check (colourTip->getEditor()->getHighlightedText() == "36 dB", "wrong Colour units stay selected");
                    pump (160);
                    save ("-colour-retry");
                    colourTip->getEditor()->setText ("36%");
                    colourTip->getEditor()->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
                    check (! colour->isPowerOn() && history.undoSteps() == previousSteps
                           && std::abs (colour->getValue() - original) < 0.01, "Escape leaves Colour dormant");
                    if (! colour->keyPressed (edit) || ! colourTip->getEditor()) return false;
                    colourTip->getEditor()->setText ("36%");
                    colourTip->getEditor()->keyPressed (enter);
                    pump (160);
                    check (colour->isPowerOn() && std::abs (colour->getValue() - 36) < 0.01
                           && history.undoSteps() == previousSteps + 1
                           && studies.parameter ("comp_colour_enabled").getValue() > 0.5f, "first Colour edit activates and links");
                    save ("-colour-edit");
                    history.undo();
                    pump (100);
                    check (! colour->isPowerOn() && std::abs (colour->getValue() - original) < 0.01, "Undo restores Colour power and value");
                }
                history.undo();
                pump (100);
                check (colour->isPowerOn() == wasOn, "Colour restored");
                auto* spectrum = first<juce::Button> (*editor, "Detector", true);
                auto* level = first<juce::Button> (*editor, "Level", true);
                auto* wheel = first<staple::Knob> (*editor, "Threshold", true);
                if (! spectrum || ! level || ! wheel || ! spectrum->onClick || ! level->onClick) return false;
                const auto before = wheel->getScreenBounds();
                if (! checkAudition ("Key Listen")) return false;
                auto* curveTab = first<juce::Button> (*editor, "Curve", true);
                if (! curveTab || ! curveTab->onClick) return false;
                curveTab->onClick();
                pump (200);
                if (! checkAudition ("Key Listen")) return false;
                save ("-curve");
                spectrum->onClick();
                pump (360);
                auto* eqView = first<eq::EqDisplay> (*editor, {}, true);
                if (! eqView) return false;
                check (! first<staple::SectionTab> (*editor, "Low Cut", true), "detector is edited on the graph");
                const auto initialHz = studies.parameterState().getRawParameterValue ("comp_hp_frequency")->load();
                const auto initialPower = studies.parameter ("comp_hp_on").getValue();
                studies.set ("comp_hp_on", 0);
                pump (150);
                auto nodeCentre = [&] (int slot) {
                    auto* node = first<juce::Component> (*eqView, "Band " + juce::String (slot), true);
                    return node ? eqView->getLocalPoint (node, node->getLocalBounds().getCentre()).toFloat() : juce::Point<float>();
                };
                const auto down = pointerAt (*eqView, nodeCentre (1), juce::ModifierKeys::leftButtonModifier, 1);
                const auto stepsBeforeDetector = history.undoSteps();
                eqView->mouseDown (down);
                check (eqView->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)), "escape pending low cut press");
                const auto drag = down.withNewPosition (down.position.translated (145, 0));
                eqView->mouseDrag (drag);
                eqView->mouseUp (pointerAt (*eqView, drag.position, {}, 1));
                pump (120);
                check (studies.parameter ("comp_hp_on").getValue() < 0.5f && history.undoSteps() == stepsBeforeDetector
                       && std::abs (studies.parameterState().getRawParameterValue ("comp_hp_frequency")->load() - initialHz) < 0.01,
                       "late drag after Escape leaves detector dormant");
                save ("-detection-cancel");
                eqView->mouseDown (down);
                eqView->mouseDrag (drag);
                eqView->mouseUp (pointerAt (*eqView, drag.position, {}, 1));
                pump (240);
                check (studies.parameter ("comp_hp_on").getValue() > 0.5f && history.undoSteps() == stepsBeforeDetector + 1,
                       "drag activates low cut in one edit");
                check (wheel->getScreenBounds() == before, "Detector keeps the row in place");
                checkFit ("detection fit");
                save ("-detection");
                auto showCard = [&] (int slot, const char* suffix) {
                    eqView->mouseMove (pointerAt (*eqView, nodeCentre (slot), {}));
                    pump (staple::tokens::bandHoverCard::restMs + 140);
                    auto* hover = first<eq::HoverCard> (*editor, {}, true);
                    auto* value = hover ? first<eq::HoverCard::Value> (*hover, {}, true) : nullptr;
                    check (hover && hover->shownSlot() == slot && value && value->isEnabled(), "editable detector card");
                    save (suffix);
                    eqView->pressedInEditor (level);
                };
                showCard (1, "-detection-card");
                if (pass == 0)
                {
                    editor->setSize (1060, 680);
                    studies.set ("comp_band_on", 1);
                    studies.set ("comp_band_shape", 2);
                    pump (200);
                    showCard (2, "-detection-narrow");
                    studies.set ("comp_band_shape", 0);
                    studies.set ("comp_band_on", 0);
                    editor->setSize (test->width, test->height);
                }
                studies.set ("comp_hp_on", initialPower);
                studies.set ("comp_hp_frequency", initialHz);
                pump (180);
                if (! checkAudition ("Key Listen")) return false;
                level->onClick();
                pump (360);
            }
            auto& processor = *editor->getAudioProcessor();
            auto* output = dynamic_cast<OutputLevelSource*> (&processor);
            if (! output || output->outputLevelChannels() != 2) return false;
            for (int ch = 0; ch < 2; ++ch)
            {
                const auto rms = output->readOutputLevel (ch).rmsDb;
                check (std::isfinite (rms) && rms > plugkit::levelFloorDb, "live stereo output");
            }
            const auto parameter = [&processor] (const char* id) -> juce::RangedAudioParameter* {
                for (auto* p : processor.getParameters())
                    if (auto* named = dynamic_cast<juce::RangedAudioParameter*> (p); named && named->paramID == id) return named;
                return nullptr;
            };
            if (info.slug == "delay1" || info.slug == "reverb1")
            {
                const bool reverb = info.slug == "reverb1";
                auto* sync = first<staple::IconButton> (*editor, "Sync", true);
                auto* productSync = parameter (reverb ? "pre_delay_sync" : "sync");
                if (! sync || ! productSync) return false;
                const auto* syncId = reverb ? "reverb_sync" : "delay_sync";
                const auto* msId = reverb ? "pre_delay_ms" : "echo_ms";
                const auto* noteId = reverb ? "pre_delay_note" : "echo_note";
                const bool original = sync->getToggleState();
                const float ms = studies.parameter (msId).getValue();
                const float beat = studies.parameter (noteId).getValue();
                check (sync->getIcon() == staple::Icon::note && ! sync->hasMomentaryHold(), "Sync is a latching note");
                sync->setToggleState (! original, juce::sendNotificationSync);
                pump (120);
                check ((studies.parameter (syncId).getValue() > 0.5f) != original, "Sync from editor to study");
                for (bool on : { false, true })
                {
                    studies.set (syncId, on ? 1 : 0);
                    pump (120);
                    check (sync->getToggleState() == on && (productSync->getValue() > 0.5f) == on, "Sync from study to editor");
                    const auto* time = parameter (reverb ? (on ? "pre_delay_note" : "pre_delay")
                                                         : (on ? "note_left" : "time_left"));
                    check (time && first<staple::Knob> (*editor, time->getName (64), true), "time knob targets visible unit");
                    save (on ? "-sync" : "-free");
                }
                auto* note = parameter (reverb ? "pre_delay_note" : "note_left");
                if (! note) return false;
                auto* dial = first<staple::Knob> (*editor, note->getName (64), true);
                if (! dial) return false;
                // Dotted half (Reverb) or dotted two bars (Delay). Both fit at 120 BPM.
                const float requested = reverb ? 16.0f : 22.0f;
                const auto startTempo = studies.parameterState().getRawParameterValue ("delay_tempo")->load();
                studies.set (noteId, requested);
                for (int bpm : { 60, 120 })
                {
                    studies.set ("delay_tempo", static_cast<float> (bpm));
                    pump (320);
                    check (note->convertFrom0to1 (note->getValue()) == requested, "tempo keeps requested note");
                    check (staple::helpAt (dial).text.contains ("Limited to") == (bpm == 60), "host tempo limit follows transport");
                    if (bpm == 60)
                        check (staple::helpAt (dial).text.contains (reverb ? "3.00 s" : "12.0 s"), "helper explains the requested note length");
                    editor->helpStrip().showHelpOf (dial);
                    pump (100);
                    save (bpm == 60 ? "-tempo60" : "-tempo120");
                }
                studies.set ("delay_tempo", startTempo);
                studies.set (noteId, studies.parameter (noteId).convertFrom0to1 (beat));
                studies.set (syncId, original ? 1 : 0);
                pump (110);
                check (juce::approximatelyEqual (studies.parameter (msId).getValue(), ms)
                           && juce::approximatelyEqual (studies.parameter (noteId).getValue(), beat),
                       "switching units preserves both settings");
            }
            auto* value = parameter (test->nativeId);
            if (! value) return false;
            const int priorSteps = history.undoSteps();
            value->setValueNotifyingHost (value->convertTo0to1 (test->value / 2));
            check (std::abs (studies.parameterState().getRawParameterValue (test->studyId)->load() - test->value / 2) < 0.01f, "product to study");
            check (history.undoSteps() == priorSteps, "parameter refresh skips history");
            auto& example = studies.parameter (test->studyId);
            example.beginChangeGesture();
            studies.set (test->studyId, test->value);
            example.endChangeGesture();
            check (std::abs (value->convertFrom0to1 (value->getValue()) - test->value) < 0.01f, "study to product");
            check (history.undoSteps() == priorSteps + 1, "product control history");
            history.undo();
            check (std::abs (value->convertFrom0to1 (value->getValue()) - test->value / 2) < 0.01f, "undo primary study control");
            if (info.slug == "delay1")
            {
                auto* time = parameter ("time_left");
                if (! time) return false;
                auto& dial = studies.parameter ("echo_ms");
                const auto sync = studies.parameter ("delay_sync").getValue();
                studies.set ("delay_sync", 0);
                dial.beginChangeGesture();
                dial.setValueNotifyingHost (0.5f);
                dial.endChangeGesture();
                pump (140);
                check (std::abs (time->getValue() - 0.5f) < 0.0001f && dial.getCurrentValueAsText() == time->getCurrentValueAsText(),
                       "same delay time and readout at half travel");
                save ("-time");
                history.undo();
                check (std::abs (dial.getValue() - dial.getDefaultValue()) < 0.0001f, "restore default delay time");
                studies.set ("delay_sync", sync);
            }
            if (info.slug == "comp1")
            {
                const auto read = [&studies] (const char* id) { return studies.parameterState().getRawParameterValue (id)->load(); };
                const auto edit = [&studies] (const char* id, float next) {
                    auto& p = studies.parameter (id);
                    p.beginChangeGesture();
                    studies.set (id, next);
                    p.endChangeGesture();
                    pump (120);
                };
                for (const auto* id : { "attack", "hold", "release", "knee" })
                {
                    const auto key = juce::String (id) == "knee" ? juce::String (id) : "comp_" + juce::String (id);
                    const auto& study = studies.parameter (key);
                    auto* native = parameter (id);
                    if (! native) return false;
                    for (const float travel : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
                        check (juce::approximatelyEqual (study.convertFrom0to1 (travel), native->convertFrom0to1 (travel)), id);
                    check (juce::approximatelyEqual (study.getDefaultValue(), native->getDefaultValue()), "compressor reset point");
                }
                if (pass == 0)
                {
                    auto* learn = first<staple::IconButton> (*editor, "Learn Threshold", true);
                    if (! learn || ! learn->onClick) return false;
                    const auto before = snapshot();
                    const auto steps = history.undoSteps();
                    editor->helpStrip().showHelpOf (learn);
                    pump (160);
                    check (editor->helpStrip().shown().text.contains ("loud phrase"), "guide threshold Learn");
                    save ("-learn-start");
                    learn->onClick();
                    pump (900);
                    check (learn->getToggleState(), "Learn starts");
                    editor->helpStrip().showHelpOf (learn);
                    save ("-learning");
                    for (int n = 0; n < 120 && learn->getToggleState(); ++n) pump (80);
                    pump (200);
                    check (! learn->getToggleState() && history.undoSteps() == steps + 1, "Learn commits once");
                    check (std::abs (read ("comp_threshold")
                           - parameter ("threshold")->convertFrom0to1 (parameter ("threshold")->getValue())) < 0.01f,
                           "study mirrors learned threshold");
                    check (editor->helpStrip().shown().text.startsWith ("Threshold set"), "Learn completion replaces cancel help");
                    save ("-learned");
                    if (history.undoSteps() > steps) history.undo();
                    pump (200);
                    check (before == snapshot(), "undo restores pre-Learn settings");

                    auto* automatic = first<staple::IconButton> (*editor, "Auto Threshold", true);
                    auto* mode = parameter ("auto_threshold");
                    if (! automatic || ! mode) return false;
                    check (! automatic->getToggleState() && mode->getValue() < 0.5f, "Auto starts off");
                    const auto stored = parameter ("threshold")->getValue();
                    automatic->setToggleState (true, juce::sendNotificationSync);
                    pump (200);
                    check (mode->getValue() > 0.5f, "Auto owns Threshold");
                    const auto autoState = snapshot();
                    const float initialDb = read ("comp_threshold");
                    for (int n = 0; n < 100 && std::abs (read ("comp_threshold") - initialDb) < 2; ++n)
                        pump (100);
                    check (std::abs (read ("comp_threshold") - initialDb) >= 2, "study tracks detector-driven movement");
                    check (autoState == snapshot() && history.undoSteps() == steps + 1
                           && parameter ("threshold")->getValue() == stored, "Auto leaves host values and undo history still");
                    editor->helpStrip().showHelpOf (automatic);
                    save ("-auto");
                    const float moving = read ("comp_threshold");
                    automatic->setToggleState (false, juce::sendNotificationSync);
                    pump (250);
                    check (mode->getValue() < 0.5f && std::abs (read ("comp_threshold") - moving) < 1.0f
                           && history.undoSteps() == steps + 2, "Auto off retains the moving threshold");
                    history.undo();
                    pump (180);
                    check (automatic->getToggleState(), "undo restores Auto");
                    edit ("comp_threshold", -29);
                    check (! automatic->getToggleState() && std::abs (read ("comp_threshold") + 29) < 0.01f
                           && history.undoSteps() == steps + 2, "manual study grab leaves Auto in one edit");
                    for (int n = history.undoSteps() - steps; n > 0; --n) history.undo();
                    pump (180);
                    check (before == snapshot(), "undo restores pre-Auto settings");
                }
                auto* modeReadout = first<FooterReadout> (*footer, "Processing Mode", true);
                check (modeReadout && first<staple::ChoiceChip> (*footer, "Character", true)
                       && first<staple::ChoiceChip> (*footer, "Stereo Placement", true), "processing controls in the footer");
                if (modeReadout && modeReadout->onClick)
                {
                    modeReadout->onClick();
                    pump (200);
                    auto* latency = first<juce::Label> (*editor, "Host latency", true);
                    check (latency && latency->getText().contains ("samples"), "reported host latency");
                    save ("-processing-mode");
                    modeReadout->onClick();
                    pump (180);
                }
                auto* ratioDial = first<staple::Knob> (*editor, "Ratio", true);
                check (ratioDial && ratioDial->paintFaceContent && first<staple::ParameterRing> (*editor, "Knee", true)
                       && ! first<staple::ParameterRing> (*editor, "Max GR", true), "main ratio and dynamics rings");
                check (! first<staple::IconButton> (*editor, "Compressor Panel"), "no Comp drawer");
                save (pass == 0 ? "-controls" : "-controls-narrow", pass == 0 ? nullptr : viewport);
                const auto start = history.undoSteps();
                const auto threshold = read ("comp_threshold"), ratio = read ("ratio");
                edit ("comp_character", 2);
                auto* characterChip = first<staple::ChoiceChip> (*editor, "Character", true);
                if (! characterChip) return false;
                reselect ([&] { characterChip->pick (2); });
                editor->helpStrip().showHelpOf (characterChip);
                save ("-character-choice");
                editor->helpStrip().showHelpOf (nullptr);
                check (parameter ("character")->getCurrentValueAsText() == "FET"
                       && juce::approximatelyEqual (read ("comp_threshold"), threshold)
                       && juce::approximatelyEqual (read ("ratio"), ratio), "Character preserves settings");
                edit ("comp_colour", 65);
                save ("-colour");
                for (int mode : { 1, 2, 3, 0 })
                {
                    edit ("comp_placement", mode);
                    const auto name = juce::StringArray { "Stereo", "Mid", "Side", "Dual Mono" }[mode];
                    check (parameter ("stereo_placement")->getCurrentValueAsText() == name, "Compressor placement follows Gallery");
                    if (mode == 1) save ("-mid");
                    if (mode == 3) save ("-dual-mono");
                }
                edit ("ratio", std::numeric_limits<float>::infinity());
                check (std::isinf (read ("ratio")) && juce::approximatelyEqual (parameter ("ratio")->getValue(), 1.0f),
                       "infinite compressor ratio");
                edit ("comp_hp_slope", 36);
                edit ("comp_lp_slope", 48);
                for (auto [id, expected] : { std::pair { "detection_high_pass_slope", 36 }, { "detection_low_pass_slope", 48 } })
                {
                    auto* slope = parameter (id);
                    check (slope && juce::roundToInt (slope->convertFrom0to1 (slope->getValue())) == expected, "detector slope");
                }
                for (int n = history.undoSteps() - start; n > 0; --n) history.undo();
            }
            if (info.slug == "delay1" || info.slug == "reverb1" || info.slug == "gate1")
            {
                const auto momentary = product->momentary (processor);
                const auto id = info.slug == "gate1" ? "gate_listen" : info.slug == "delay1" ? "delay_freeze" : "reverb_freeze";
                if (! momentary.read || ! momentary.write) return false;
                studies.set (id, 1);
                check (momentary.read(), "study press reaches processor before next playback tick");
                studies.set (id, 0);
                check (! momentary.read(), "short study release reaches processor before next playback tick");
                studies.set (id, 1);
                pump (100);
                check (momentary.read(), "momentary on");
                if (info.slug != "gate1")
                {
                    auto* button = first<staple::IconButton> (*editor, "Freeze");
                    check (button && button->getIcon() == staple::Icon::freeze && button->hasMomentaryHold()
                               && button->getTitle() == "Freeze" && button->isLit(), "active Freeze icon");
                    strip.showHelpOf (button);
                    pump (180);
                    check (strip.shown().text.contains ("Latched"), "Freeze explains the active latch");
                    save ("-freeze");
                    if (button)
                    {
                        button->setToggleState (false, juce::sendNotificationSync);
                        pump (120);
                        check (! momentary.read() && studies.parameter (id).getValue() < 0.5f, "release Freeze from editor");
                        const auto space = juce::KeyPress (juce::KeyPress::spaceKey);
                        check (button->keyPressed (space), "Space starts Freeze");
                        pump (380);
                        check (strip.shown().text.contains ("Holding"), "Freeze help tracks a temporary hold");
                        strip.showHelpOf (nullptr);
                        check (momentary.read() && button->isLit() && studies.parameter (id).getValue() > 0.5f, "held Freeze reaches both views");
                        button->keyStateChanged (false);
                        pump (120);
                        check (! momentary.read() && ! button->isLit(), "long Space releases Freeze");
                        button->keyPressed (space);
                        button->keyStateChanged (false);
                        pump (120);
                        check (momentary.read() && button->isLit(), "short Space latches Freeze");
                        button->keyPressed (space);
                        button->keyStateChanged (false);
                        pump (120);
                        check (! momentary.read() && ! button->isLit(), "second Space releases Freeze");
                        button->keyPressed (space);
                        pump (80);
                        button->setVisible (false);
                        button->setVisible (true);
                        button->keyStateChanged (false);
                        pump (120);
                        check (! momentary.read() && studies.parameter (id).getValue() < 0.5f, "hide cancels temporary Freeze");
                        button->setToggleState (true, juce::sendNotificationSync);
                        pump (120);
                        check (momentary.read() && studies.parameter (id).getValue() > 0.5f, "latch Freeze from editor");
                    }
                }
                momentary.write (false);
                pump (100);
                check (studies.parameter (id).getValue() < 0.5f, "momentary off");
                if (info.slug == "reverb1" && pass == 0)
                {
                    auto* dial = first<staple::Knob> (*editor, "Decay", true);
                    auto* snow = first<staple::IconButton> (*editor, "Freeze", true);
                    if (! dial || ! snow) return false;
                    auto& decay = studies.parameter ("decay");
                    const auto storedDecay = decay.getValue();
                    studies.set ("decay", 20);
                    pump (300);
                    editor->helpStrip().showHelpOf (dial);
                    pump (160);
                    check (editor->helpStrip().shown().text.contains ("Infinite") && ! momentary.read(),
                           "Infinite keeps accepting new sound without Freeze");
                    save ("-infinite");
                    studies.set (id, 1);
                    pump (250);
                    editor->helpStrip().showHelpOf (snow);
                    pump (160);
                    check (snow->isLit() && editor->helpStrip().shown().text.contains ("block new input"),
                           "Freeze blocks new input even at Infinite");
                    save ("-infinite-frozen");
                    studies.set (id, 0);
                    pump (160);
                    editor->helpStrip().showHelpOf (nullptr);
                    check (! momentary.read() && decay.getValue() > 0.999f, "unfreezing preserves Infinite");
                    decay.setValueNotifyingHost (storedDecay);
                }
            }
            if (info.slug == "gate1")
            {
                auto* ratio = parameter ("gate_ratio");
                auto* release = parameter ("gate_release");
                if (! ratio || ! release) return false;
                check (! first<FooterSelector> (*editor, "Setup"), "no secondary setup menu");
                studies.set ("gate_strength", 1);
                check (std::isinf (ratio->convertFrom0to1 (ratio->getValue())), "infinite ratio");
                ratio->setValueNotifyingHost (0.4f);
                pump (90);
                check (juce::approximatelyEqual (studies.parameter ("gate_strength").getValue(), 0.4f), "ratio travel");
                const auto previousRelease = release->getValue();
                const int releaseSteps = history.undoSteps();
                studies.parameter ("release").beginChangeGesture();
                studies.set ("release", 4000);
                studies.parameter ("release").endChangeGesture();
                pump (90);
                check (release->getValue() > 0.999f, "maximum release time");
                check (history.undoSteps() == releaseSteps + 1, "one release edit");
                history.undo();
                check (juce::approximatelyEqual (release->getValue(), previousRelease), "undo release in native units");
                history.redo();
                pump (90);
                const auto high = studies.parameter ("release").getValue();
                release->setValueNotifyingHost (0);
                pump (90);
                check (studies.parameter ("release").getValue() < high && release->getValue() < 0.001f, "minimum release time");
            }
            if (info.slug == "limiter1")
            {
                // Start a new metering pass after exercising bypass, trim and pan.
                auto* screen = first<LimiterDisplay> (*editor);
                if (! screen) return false;
                screen->views().segment (2).onClick();
                pump (160);
                auto* panel = first<LoudnessPanel> (*editor, {}, true);
                if (! panel) return false;
                panel->restartButton().onClick();
                auto* out = first<PeakMeter> (*editor, "Output", true);
                if (! out) return false;
                out->reset();
                pump (240);
                check (panel->reading().seconds < 1.0, "Restart clears elapsed loudness time");
                check (hasShortTermWindow (*panel), "fresh short-term window after restart");
                const auto previous = studies.parameter ("limiter_target").getValue();
                studies.set ("limiter_target", 5);
                pump (180);
                check (! std::isfinite (panel->target()) && panel->differenceText().isEmpty(), "Target Off clears the comparison");
                save ("-target-off");
                studies.set ("limiter_target", 0);
                pump (180);
                check (std::isfinite (panel->target()), "Target restores the reference");
                studies.set ("limiter_target", studies.parameter ("limiter_target").convertFrom0to1 (previous));
            }
            if (info.slug == "limiter1")
            {
                auto* controls = first<LimiterStrip> (*editor);
                auto* style = first<FooterSelector> (*editor, "Style", true);
                if (! controls || ! style) return false;
                auto* quality = first<FooterReadout> (*editor, "Quality", true);
                if (! quality) return false;
                quality->onClick();
                pump (240);
                auto* card = first<QualityPopover> (*editor, {}, true);
                if (! card) return false;
                check (card->latencyText().contains ("samples") && card->summary() == quality->getButtonText(),
                       "Quality shows the selected processing latency and matches the footer");
                save ("-quality");
                const auto verifyEdit = [&] (KeyboardSlider& control, const char* id, const char* text, double expectedPlain) {
                    const auto initialValue = control.getValue();
                    const auto count = history.undoSteps();
                    auto* linked = studies.parameterState().getRawParameterValue (id);
                    check (control.isShowing() && control.commitTypedText (text), "editable limiter control");
                    pump (120);
                    check (linked && std::abs (linked->load() - expectedPlain) < 0.001 && history.undoSteps() == count + 1,
                           "typed edit reaches study as one gesture");
                    if (history.undoSteps() > count) history.undo();
                    pump (120);
                    check (std::abs (control.getValue() - initialValue) < 0.001, "undo restores limiter control");
                };
                verifyEdit (card->lookaheadSlider(), "lookahead", "4 ms", 4.0);
                card->close();
                pump (150);
                auto* clip = controls->gain().satellite();
                if (! clip) return false;
                const auto clipPoint = editor->getLocalPoint (clip, clip->getFaceCentre().roundToInt());
                check (editor->getComponentAt (clipPoint) == clip, "Clip satellite hit area");
                const auto gainBefore = controls->gain().knob().getValue();
                verifyEdit (*clip, "clip", "2 dB", 2.0);
                check (juce::approximatelyEqual (controls->gain().knob().getValue(), gainBefore), "Clip edits leave Gain alone");
                const int target = parameter ("style")->getValue() == 0 ? 1 : 0;
                const auto original = staple::choiceOf (*parameter ("style"));
                auto* attackParam = parameter ("attack");
                const float attackBefore = attackParam->getValue();
                attackParam->setValueNotifyingHost (0.36f);
                pump (100);
                reselect ([&] { style->chip().pick (original); });
                editor->helpStrip().showHelpOf (&style->chip());
                save ("-style-choice");
                editor->helpStrip().showHelpOf (nullptr);
                groupedChoice ([&] { style->chip().pick (target); });
                history.undo();
                pump (160);
                reselect ([&] { style->chip().pick (original); });
                attackParam->setValueNotifyingHost (attackBefore);

                auto* display = first<LimiterDisplay> (*editor);
                if (! display) return false;
                auto& unity = display->unityButton();
                auto& delta = display->deltaButton();
                auto* monitorFooter = first<PluginFooter> (*editor);
                if (! monitorFooter) return false;
                check (unity.getParentComponent() == &monitorFooter->outputPopover()
                       && delta.getParentComponent() == monitorFooter && delta.getIcon() == staple::Icon::delta,
                       "Unity in Out, Delta in the footer");
                const auto bounds = delta.getBounds();
                const auto steps = history.undoSteps();
                for (bool active : { true, false })
                {
                    monitorFooter->outputReadout().onClick();
                    pump (180);
                    check (activateMonitor (unity),
                           "Activate Unity inside Out");
                    pump (180);
                    monitorFooter->outputReadout().onClick();
                    check (activateMonitor (delta), "Activate Delta in the footer");
                    pump (180);
                    check (unity.getToggleState() == active && delta.isLit() == active
                           && monitorFooter->outputReadout().monitorActive() == active
                           && bounds == delta.getBounds() && history.undoSteps() == steps, "monitor indicators and stable targets");
                    if (active)
                    {
                        auto* panel = first<LoudnessPanel> (*editor, {}, true);
                        if (! panel) return false;
                        const auto held = panel->reading().seconds;
                        pump (250);
                        check (! panel->pauseButton().isEnabled()
                               && juce::exactlyEqual (panel->reading().seconds, held), "monitoring holds measurements");
                        check (panel->getMonitor() == LoudnessPanel::Monitor::both, "Identifies both monitoring holds");
                        strip.showHelpOf (&delta);
                        pump (180);
                        check (strip.shown().text == delta.getDescription() && delta.getDescription().contains ("Return")
                               && unity.getDescription().contains ("Return"), "both monitors explain how to exit");
                        save ("-monitoring");
                        strip.showHelpOf (nullptr);
                    }
                }
                display->views().segment (0).onClick();
                auto* out = first<PeakMeter> (*editor, "Output", true);
                if (! out) return false;
                out->reset();
                pump (800);
            }
            if (info.slug == "comp1" || info.slug == "limiter1")
            {
                auto* button = first<staple::IconButton> (*editor, "Auto Release", true);
                auto* dial = first<staple::Knob> (*editor, "Release", true);
                auto* automatic = parameter ("auto_release");
                auto* release = parameter ("release");
                if (! button || ! dial || ! automatic || ! release) return false;
                const auto centre = editor->getLocalPoint (button, button->getLocalBounds().getCentre());
                const auto face = editor->getLocalPoint (dial, dial->getFaceCentre().roundToInt());
                check (centre.x > face.x && centre.y < face.y && editor->getComponentAt (centre) == button, "Auto Release corner target");
                const auto before = release->getValue();
                const auto on = button->getToggleState();
                const int steps = history.undoSteps();
                button->setToggleState (! on, juce::sendNotificationSync);
                pump (180);
                check (button->getToggleState() != on && (automatic->getValue() >= 0.5f) != on
                       && (studies.parameter ("auto_release").getValue() >= 0.5f) != on, "Auto Release linked toggle");
                check (dial->isEnabled() && juce::approximatelyEqual (release->getValue(), before), "Auto Release retains the editable base time");
                check (history.undoSteps() == steps + 1, "Auto Release single edit");
                if (history.undoSteps() > steps) history.undo();
                pump (180);
                check (button->getToggleState() == on && (studies.parameter ("auto_release").getValue() >= 0.5f) == on,
                       "Auto Release undo reaches study");
            }
            if (test->compact)
            {
                const auto fullSize = editor->getLocalBounds();
                auto* limiter = first<LimiterStrip> (*editor, {}, true);
                auto* display = first<LimiterDisplay> (*editor, {}, true);
                if (info.slug == "limiter1" && (! limiter || ! display)) return false;
                const auto originalParameters = snapshot();
                auto* toggle = first<ViewSwitch> (*editor);
                if (! toggle || ! toggle->onClick) return false;
                toggle->onClick();
                pump (300);
                check (info.slug == "comp1" ? editor->getWidth() < fullSize.getWidth() && editor->getHeight() < fullSize.getHeight()
                                               : editor->getWidth() == 960 && editor->getHeight() == 520, "Compact");
                checkFit ("compact fit");
                if (pass == 0) save ("-compact");
                else save ("-compact-narrow", viewport);
                if (limiter && display)
                {
                    auto* drive = first<PeakMeter> (*editor, "Drive", true);
                    auto* gr = first<PeakMeter> (*editor, "Gain Reduction", true);
                    auto* out = first<PeakMeter> (*editor, "Output", true);
                    if (! drive || ! gr || ! out) return false;
                    int strips = 0, meters = 0, displays = 0;
                    for (auto* child : drive->getParentComponent()->getChildren())
                    {
                        if (dynamic_cast<LimiterStrip*> (child)) ++strips;
                        if (dynamic_cast<PeakMeter*> (child)) ++meters;
                        if (dynamic_cast<LimiterDisplay*> (child)) ++displays;
                    }
                    check (strips == 1 && displays == 1 && meters == 3 && limiter->isShowing() && display->isShowing(),
                           "Compact reuses the Full controls and three meters");
                    auto& dial = limiter->gain().knob();
                    check (dial.isShowing() && limiter->gain().satellite()->isShowing() && ! limiter->autoReleaseButton().isShowing() && ! limiter->releaseLinkRing().isShowing()
                           && ! limiter->curveRing().isShowing() && ! first<staple::LabelledKnob> (*limiter, {}, true),
                           "Compact focuses on Gain and Clip");
                    check (drive->getRight() <= limiter->getX() && limiter->getRight() <= display->getX()
                           && display->getRight() <= gr->getX() && gr->getRight() <= out->getX()
                           && out->getHeight() > out->getWidth(), "Compact meter positions");
                    const auto facePoint = editor->getLocalPoint (&dial, dial.getFaceCentre().roundToInt());
                    auto& limit = display->ceilingLine();
                    const auto limitPoint = editor->getLocalPoint (&limit, limit.pillBounds().getCentre().roundToInt());
                    check (editor->getComponentAt (facePoint) == &dial && editor->getComponentAt (limitPoint) == &limit,
                           "Compact Gain and Ceiling hit areas");
                    const auto choose = [&] (int index) {
                        auto& item = display->views().segment (index);
                        check (editor->getComponentAt (editor->getLocalPoint (&item, item.getLocalBounds().getCentre())) == &item,
                               "Compact display choice is reachable");
                        item.onClick();
                        pump (200);
                    };
                    check (display->graph().isShowing() && display->displayButton().isShowing(), "Compact keeps Level and its footer");
                    choose (1);
                    check (display->vuMeter().isShowing() && ! display->graph().isShowing(), "Compact VU");
                    save ("-compact-vu");
                    auto& unity = display->unityButton();
                    auto& delta = display->deltaButton();
                    unity.setToggleState (true, juce::sendNotificationSync);
                    delta.setToggleState (true, juce::sendNotificationSync);
                    pump (200);
                    check (display->displayButton().getWidth() >= display->displayButton().getIdealWidth(), "Compact Display fits");
                    save ("-compact-held");
                    delta.setToggleState (false, juce::sendNotificationSync);
                    unity.setToggleState (false, juce::sendNotificationSync);
                    pump (200);
                    choose (2);
                    auto* loudness = first<LoudnessPanel> (*editor, {}, true);
                    if (! loudness) return false;
                    check (loudness->reading().seconds >= 3.0 && display->getLocalBounds().contains (loudness->getBounds())
                           && loudness->barsArea().getWidth() > 0, "Compact keeps the ongoing measurement");
                    if (args.contains ("--history")) { loudness->restartButton().onClick(); pump (150); }
                    fillHistory (*loudness);
                    save ("-compact-loudness");
                    display->setOutputScale (2);
                    check (out->config().lowDb == -16.0, "Compact OUT zoom");
                    check (editor->getComponentAt (editor->getLocalPoint (&limit, limit.meterHandleCentre().roundToInt())) == &limit,
                           "Ceiling remains editable on the zoomed OUT meter in Loudness");
                    check (snapshot() == originalParameters, "Compact navigation preserves audio settings");
                }
                if (info.slug == "comp1")
                {
                    check (first<juce::Component> (*editor, "Level", true) != nullptr
                           && first<juce::Component> (*editor, "Gain Reduction", true) != nullptr
                           && first<juce::Component> (*editor, "Detector", true) == nullptr, "Compact level and metering");
                    checkCompressorRow (true);
                    auto* compactGR = first<juce::Component> (*editor, "Gain Reduction", true);
                    auto* compactPlot = first<juce::Component> (*editor, "Display", true);
                    check (compactGR && compactGR->getHeight() >= 64 && compactPlot && compactPlot->getHeight() >= 160,
                           "Compact leaves room for GR and level history above the centre panel");
                    auto* learn = first<staple::IconButton> (*editor, "Learn Threshold", true);
                    if (! learn || ! learn->onClick) return false;
                    const auto before = snapshot();
                    learn->onClick();
                    pump (400);
                    check (learn->getToggleState(), "Compact Learn starts");
                    save ("-compact-learning");
                    learn->onClick();
                    pump (140);
                    check (! learn->getToggleState() && before == snapshot(), "Compact cancellation");
                    auto* automatic = first<staple::IconButton> (*editor, "Auto Threshold", true);
                    if (! automatic) return false;
                    automatic->setToggleState (true, juce::sendNotificationSync);
                    pump (250);
                    check (automatic->getToggleState(), "Compact Auto");
                    save ("-compact-auto");
                    history.undo();
                    pump (200);
                    check (before == snapshot(), "undo Compact Auto");
                }
                openLibrary ("-compact-library");
                dismissLibrary();
                toggle->onClick();
                pump (300);
                check (editor->getLocalBounds() == fullSize, "restore Full size");
                checkFit ("restored fit");
                if (limiter && display)
                {
                    check (limiter->autoReleaseButton().isShowing() && display->views().chosen() == 2
                           && first<LoudnessPanel> (*editor, {}, true) && display->outputScale() == 2,
                           "Full restores processing controls and retains the Compact tab and OUT range");
                    check (snapshot() == originalParameters, "Full round trip preserves audio settings");
                    display->setOutputScale (0);
                    display->views().segment (0).onClick();
                    pump (100);
                }
            }
            look.setColour (Look::accentId, colour::greenAccent);
            look.setColour (Look::inkId, colour::anSc);
            look.setColour (Look::fillId, colour::refinedFaceMid);
            page.sendLookAndFeelChange();
            check (editor->findColour (Look::accentId) == colour::greenAccent && editor->findColour (Look::inkId) == colour::anSc
                   && editor->findColour (Look::fillId) == colour::refinedFaceMid, "independent theme roles");
            save ("-theme");
            readout.onClick();
            pump (160);
            check (gain && gain->findColour (Look::inkId) == colour::anSc && gain->findColour (Look::accentId) == colour::greenAccent,
                   "Output theme");
            save ("-output-theme");
            studies.set ("output_pan", -25);
            gain->showRingKeyFeedback();
            pump (180);
            save ("-pan-theme");
            gain->endRingKeyFeedback();
            studies.set ("output_pan", 0);
            readout.onClick();
            pump (160);
            if (info.slug == "gate1")
            {
                auto* character = first<FooterReadout> (*editor, "Gate Character", true);
                auto* views = first<staple::SegmentedSwitch> (*editor, "Display", true);
                if (first<FooterAdvanced> (*editor) || character || ! views) return false;
                studies.set ("gate_mode", 0);
                studies.set ("gate_knee", 12);
                pump (300);
                auto* ratio = first<staple::Knob> (*editor, "Gate Ratio", true);
                auto* knee = ratio ? first<staple::ParameterRing> (*ratio->getParentComponent()) : nullptr;
                if (! ratio || ! knee) return false;
                check (ratio->paintFaceContent != nullptr && knee->getStyle() == staple::ParameterRing::Style::hairline, "Ratio and Knee");
                save ("-ratio-theme");
                studies.set ("gate_mode", 1);
                pump (300);
                check (! ratio->isEnabled() && ratio->isShowing() && ! knee->isEnabled(), "Duck dims Ratio and Knee");
                save ("-duck");
                studies.set ("gate_mode", 0);
                views->segment (1).onClick();
                for (const char* id : { "gate_hp_on", "gate_lp_on", "gate_ahead_on" }) studies.set (id, 0);
                pump (150);
                auto* slope = first<staple::SegmentedSwitch> (*editor, "Key Filter Slope", true);
                auto* ahead = first<FooterReadout> (*editor, "Gate Lookahead", true);
                check (slope && ! slope->isEnabled() && ahead && ahead->isEnabled() && ahead->getButtonText() == "Off", "lookahead remains accessible while off");
                save ("-detector-off");
                if (! checkAudition ("Key Listen")) return false;
                for (const char* id : { "gate_hp_on", "gate_lp_on", "gate_ahead_on" }) studies.set (id, 1);
                pump (150);
                check (slope && slope->isEnabled() && ahead && ahead->isEnabled(), "detector controls restored");
                check (ratio->isEnabled() && knee->isEnabled(), "Gate restores Ratio and Knee");
                if (! ahead) return false;
                ahead->onClick();
                pump (120);
                auto* power = first<juce::Button> (*editor, "Gate Lookahead On", true);
                check (power && power->isEnabled() && power->getToggleState(), "Lookahead power in popover");
                save ("-lookahead");
                ahead->onClick();
                check (first<eq::EqDisplay> (*editor, "EQ Display", true) != nullptr, "shared detector EQ");
                auto* graph = first<eq::EqDisplay> (*editor, {}, true);
                auto* low = graph ? first<juce::Component> (*graph, "Band 1", true) : nullptr;
                if (! low) return false;
                graph->mouseMove (pointerAt (*graph, graph->getLocalPoint (low, low->getLocalBounds().getCentre()).toFloat(), {}));
                pump (staple::tokens::bandHoverCard::restMs + 140);
                check (first<eq::HoverCard> (*editor, {}, true) != nullptr, "Gate filter card");
                save ("-detector-card");
                graph->pressedInEditor (views);
                save ("-detector-theme");
                views->segment (0).onClick();
            }
            auto* bypass = parameter ("global_bypass");
            if (! bypass) return false;
            studies.set ("bypass", 1);
            pump (100);
            check (bypass->getValue() > 0.5f, "global bypass");
            bypass->setValueNotifyingHost (0);
            check (studies.parameter ("bypass").getValue() < 0.5f, "resume");

            check (! presets.empty(), "bundled factory presets");
            if (! presets.empty())
            {
                const auto& preset = presets.back();
                openLibrary ("-library-theme");
                const auto beforeSearch = history.undoSteps();
                const auto beforeName = session.loadedPresetName();
                const juce::KeyPress down (juce::KeyPress::downKey);
                search->keyPressed (down);
                search->keyPressed (down);
                pump (90);
                check (list->getSelectedRow() == 1 && session.loadedPresetName() == beforeName
                       && history.undoSteps() == beforeSearch, "arrow navigation leaves sound unchanged");
                save ("-library-selection");
                search->setText ("Underwater banjo");
                search->keyPressed (enter);
                pump (120);
                check (model.getNumRows() == 0 && history.undoSteps() == beforeSearch, "empty search cannot load");
                save ("-library-empty");
                // The offscreen harness pumps timers, not JUCE's message
                // queue. Deliver the pasted query notification explicitly.
                search->setText (preset.name, false);
                search->onTextChange();
                pump (160);
                if (model.getNumRows() < 1 || ! model.getNameForRow (0).startsWith (preset.name)) return false;
                check (list->getSelectedRow() == 0, "first preset result ready");
                save ("-library-search");
                search->keyPressed (enter);
                pump (180);
                const auto path = preset.group.isEmpty() ? juce::String ("Factory") : "Factory/" + preset.group;
                check (browser->isShowing() && session.loadedPresetName() == preset.name
                       && session.loadedPresetFolder() == path && history.undoSteps() == beforeSearch + 1,
                       "load highlighted factory preset once without closing");
                save ("-library-loaded");
                dismissLibrary();
                openLibrary ("-library-reopen");
                check (browser->getSelectedFolder() == path && search->isEmpty() && list->getSelectedRow() >= 0
                       && model.getNameForRow (list->getSelectedRow()).contains ("Loaded Preset"), "reopen at loaded preset");
                dismissLibrary();
                if (info.slug == "eq1")
                {
                    save ("-preset");
                    auto* display = first<eq::EqDisplay> (*editor);
                    if (! display) return false;
                    display->selectBand (1);
                    pump (350);
                    savePalette();
                    auto* bandPower = first<staple::IconButton> (*editor, "Bypass", true);
                    auto* frequency = first<staple::Knob> (*editor, "Frequency", true);
                    if (! bandPower || ! frequency) return false;
                    bandPower->setToggleState (true, juce::sendNotificationSync);
                    pump (250);
                    check (! frequency->isEnabled() && bandPower->isEnabled(), "band bypass leaves power available");
                    save ("-band-off");
                    if (! checkAudition ("Solo")) return false;
                    bandPower->setToggleState (false, juce::sendNotificationSync);
                    pump (250);
                    check (frequency->isEnabled(), "band power restores frequency");
                    auto* node = first<juce::Component> (*display, "Band 1", true);
                    if (! node) return false;
                    const auto centre = display->getLocalPoint (node, node->getLocalBounds().getCentre()).toFloat();
                    const auto hold = pointerAt (*display, centre, juce::ModifierKeys::leftButtonModifier, 1);
                    display->mouseDown (hold);
                    pump (500);
                    check (display->soloCueSlot() == 1, "holding a band isolates it");
                    save ("-solo");
                    display->setVisible (false);
                    display->setVisible (true);
                    pump (120);
                    check (display->soloCueSlot() == 0, "hidden graph ends node Solo");
                    display->mouseUp (pointerAt (*display, centre, {}, 1));
                    if (! checkSlideOut (staple::Icon::attack, staple::Icon::release)) return false;
                    checkPanelRing();
                    if (! checkAudition ("Detection Audition")) return false;
                    // Reuse the first slot after an external, free-range band. A new
                    // correction must listen to the mix, even without a key bus.
                    auto* source = parameter ("band1_detection_source");
                    auto* range = parameter ("band1_detection_range");
                    if (! source || ! range) return false;
                    auto* send = first<FooterSelector> (page, "Sidechain", true);
                    auto* listen = first<staple::IconButton> (*editor, "Detection Audition", true);
                    auto* route = first<staple::IconButton> (*editor, "Detection Source", true);
                    if (! send || ! listen || ! route) return false;
                    source->setValueNotifyingHost (1);
                    send->chip().pick (1);
                    pump (200);
                    check (route->isLit() && listen->isEnabled(), "silent external detector remains available");
                    listen->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey));
                    pump (100);
                    check (listen->isLit(), "can audition silent send");
                    send->chip().pick (2);
                    pump (250);
                    check (! listen->isLit() && ! listen->isEnabled() && route->isEnabled() && route->isLit()
                           && route->getDescription().contains ("no sidechain bus"), "missing detector stops audition and explains recovery");
                    save ("-no-bus");
                    listen->keyStateChanged (false);
                    source->setValueNotifyingHost (0);
                    pump (100);
                    check (listen->isEnabled() && ! listen->isLit(), "Internal detector restores audition availability");
                    source->setValueNotifyingHost (1);
                    send->chip().pick (0);
                    pump (150);
                    check (listen->isEnabled() && ! listen->isLit(), "reconnected detector stays released");
                    range->setValueNotifyingHost (1);
                    display->selectBand (1);
                    pump (120);
                    check (display->keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)), "delete external-key band");
                    pump (120);
                    display->mouseDoubleClick (pointerAt (*display, { 0.32f * float (display->getWidth()), 0.23f * float (display->getHeight()) }, {}, 2));
                    pump (300);
                    check (display->selection() == std::set<int> { 1 } && source->getValue() < 0.5f && range->getValue() < 0.5f,
                           "fresh band in recycled slot uses Internal and Band");
                    history.undo();
                    pump (100);
                    history.undo();
                    pump (140);
                    check (source->getValue() > 0.5f && range->getValue() > 0.5f, "Undo restores original external detector");
                }
            }
            if (pass == 1)
            {
                studies.set (test->studyId, test->value);
                studies.set ("output_gain", outputFor (*test));
                if (info.slug == "delay1" || info.slug == "reverb1") studies.set ("delay_tempo", 95);
                if (info.slug == "gate1") studies.set ("gate_listen", 1);
                pump (120);
            }
            root.removeChildComponent (&page);
        }
    if (menusOnly)
    {
        root.setLookAndFeel (nullptr);
        return ok;
    }
    // Prepare a separate session without a sidechain, just as a host can do
    // before opening an editor. Leave the normal playback session untouched.
    for (const auto& info : pages())
    {
        const auto& slug = info.slug;
        if (! findProduct (slug) || (only.isNotEmpty() && only != slug)) continue;
        if (slug != "delay1" && slug != "reverb1" && slug != "gate1" && slug != "comp1") continue;
        LiveSessions noKey;
        {
            auto fixture = makeLiveStudies (slug, &noKey);
            auto* bus = fixture->instance.processor->getBus (true, 1);
            if (! bus || ! bus->enable (false)) return false;
        }
        Page page (info, fallback, State::rest, 1100, &noKey);
        root.addAndMakeVisible (page);
        page.applyState();
        pump (120);
        auto* editor = first<EditorShell> (page);
        auto* key = editor ? first<FooterSelector> (*editor, "Key", true) : nullptr;
        auto* listen = editor ? first<staple::IconButton> (*editor, "Key Listen", true) : nullptr;
        if (! key || ! listen || ! listen->isEnabled()) return false;
        listen->setState (juce::Button::buttonDown);
        pump (80);
        if (! listen->getToggleState()) return false;
        auto* learn = slug == "comp1" ? first<staple::IconButton> (*editor, "Learn Threshold", true) : nullptr;
        if (slug == "comp1" && (! learn || ! learn->isEnabled())) return false;
        const auto width = key->getWidth();
        key->chip().pick (1);
        pump (180);
        if (key->chip().getButtonText() != "No bus" || key->getWidth() != width
            || listen->isEnabled() || listen->getToggleState() || (learn && learn->isEnabled()))
        {
            std::cerr << slug << " failed unavailable sidechain indication" << std::endl;
            ok = false;
        }
        juce::MemoryOutputStream png;
        if (! juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), png)
            || ! folder.getChildFile (slug + "-no-bus.png").replaceWithData (png.getData(), png.getDataSize())) return false;
        auto* send = first<FooterSelector> (page, "Sidechain", true);
        auto* output = first<MeterLabel> (*editor, "OUT", true);
        auto* card = editor->findParentComponentOfClass<Specimen>();
        if (! send || ! output || ! card || send->chip().getButtonText() != "No bus") return false;
        const auto& instance = page.liveStudies()->instance;
        auto& history = page.liveStudies()->factory.session (*instance.processor).editHistory();
        const auto steps = history.undoSteps();
        auto verify = [&] (bool success, const char* scenario) {
            if (! success) std::cerr << slug << " failed " << scenario << std::endl;
            ok = ok && success;
        };
        listen->setState (juce::Button::buttonNormal);
        send->chip().pick (1);
        pump (240);
        verify (key->chip().getButtonText() == "External" && listen->isEnabled() && ! listen->isLit()
                && (! learn || learn->isEnabled()) && instance.processor->getChannelCountOfBus (true, 1) > 0,
                "silent key can be auditioned");
        listen->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey));
        pump (550);
        verify (listen->isLit() && output->getName() == "KEY", "silent key caption");
        auto* meter = first<OutputMeter> (*editor, {}, true);
        verify (meter && meter->numberText().endsWith ("inf"), "silent key does not inherit the mix peak");
        auto capture = [&] (const char* suffix) {
            juce::MemoryOutputStream frame;
            auto bounds = page.getLocalBounds().withBottom (card->getBottom() + Page::margin);
            return juce::PNGImageFormat().writeImageToStream (page.createComponentSnapshot (bounds), frame)
                   && folder.getChildFile (slug + suffix).replaceWithData (frame.getData(), frame.getDataSize());
        };
        if (! capture ("-sidechain.png")) return false;
        if (slug == "gate1")
        {
            auto* gr = first<GainReductionMeter> (*editor, {}, true);
            if (! gr) return false;
            listen->keyStateChanged (false);
            auto& host = *page.liveStudies()->studies;
            // Send silence through an enabled bus. The two modes respond in
            // opposite directions even though the same key and amount are used.
            host.set ("range", 24);
            host.set ("gate_mode", 0);
            // Wait out the earlier depth before capturing the new meter reading.
            for (int n = 0; n < 100 && std::abs (gr->shownDb() - 24.0) > 0.5; ++n) pump (50);
            // The Gallery sends audio at 30 Hz while the meter can tick at 60 Hz.
            // Between sends it falls at 20 dB/s. Measure a fresh peak after
            // settling, so checking between two sends cannot hide the depth.
            pump (200);
            double depth = 0.0;
            for (int n = 0; n < 6; ++n)
            {
                pump (10);
                depth = std::max (depth, gr->shownDb());
            }
            verify (std::abs (depth - 24.0) <= 0.5, "silent key closes the gate to the selected depth");
            if (! capture ("-silent-gate.png")) return false;
            host.set ("gate_mode", 1);
            for (int n = 0; n < 100 && gr->shownDb() > 1; ++n) pump (50);
            pump (200);
            verify (gr->shownDb() < 1 && output->getName() == "OUT", "silent key releases ducking");
            if (! capture ("-silent-duck.png")) return false;
            listen->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey));
            pump (160);
            verify (listen->isLit(), "hold the silent duck key before disconnect");
        }
        if (learn)
        {
            listen->keyStateChanged (false);
            pump (100);
            learn->onClick();
            editor->helpStrip().showHelpOf (learn);
            for (int n = 0; n < 50 && ! learn->getDescription().contains ("Waiting for sidechain audio"); ++n) pump (50);
            pump (160);
            verify (learn->getToggleState() && editor->helpStrip().shown().text.contains ("Waiting for sidechain audio"),
                    "silent sidechain pauses threshold Learn");
            if (! capture ("-learn-waiting.png")) return false;
            send->chip().pick (0);
            for (int n = 0; n < 30 && ! learn->getDescription().contains ("Measuring"); ++n) pump (50);
            pump (240);
            verify (learn->getToggleState() && learn->getDescription().contains ("Measuring"),
                    "returning sidechain resumes the current Learn");
            if (! capture ("-learn-resumed.png")) return false;
            learn->onClick();
            send->chip().pick (1);
            pump (120);
            editor->helpStrip().showHelpOf (nullptr);
            verify (! learn->getToggleState() && history.undoSteps() == steps, "cancel waiting Learn without an edit");
            listen->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey));
            pump (180);
            verify (listen->isLit(), "resume held audition before disconnect");
        }
        send->chip().pick (2);
        pump (250);
        verify (key->chip().getButtonText() == "No bus" && ! listen->isEnabled() && ! listen->isLit()
                && output->getName() == "OUT" && (! learn || ! learn->isEnabled())
                && instance.processor->getChannelCountOfBus (true, 1) == 0, "disconnect during held audition");
        listen->keyStateChanged (false);
        if (! capture ("-disconnected.png")) return false;
        send->chip().pick (0);
        pump (180);
        verify (listen->isEnabled() && ! listen->isLit() && output->getName() == "OUT"
                && key->chip().getButtonText() == "External" && history.undoSteps() == steps,
                "restore offbeat send without editing the sound or restarting audition");
        send->chip().pick (2);
        pump (120);
        key->chip().pick (0);
        pump (120);
        if (key->chip().getButtonText() != "Internal" || ! listen->isEnabled() || listen->getToggleState()
            || (learn && ! learn->isEnabled())) return false;
        root.removeChildComponent (&page);
    }
    // Return after visiting every other editor. Recreate the UI at a new
    // width and make sure the studies read from the right live processor.
    for (const auto& test : cases)
    {
        if (! findProduct (test.slug) || (only.isNotEmpty() && only != test.slug)) continue;
        auto found = std::find_if (pages().begin(), pages().end(), [&] (const PageInfo& info) { return info.slug == test.slug; });
        if (found == pages().end()) return false;
        auto& instance = sessions.products.at (test.slug);
        std::cout << "Reopening " << test.slug << std::endl;
        if (instance.processor->getActiveEditor() != nullptr || instance.processor->getPlayHead() != nullptr)
        {
            std::cerr << test.slug << " still has an editor or playhead" << std::endl;
            return false;
        }
        Page page (*found, fallback, State::rest, 1100, &sessions);
        if (! page.liveStudies()) return false;
        auto& studies = *page.liveStudies()->studies;
        root.addAndMakeVisible (page);
        page.applyState();
        pump (150);
        auto* editor = first<EditorShell> (page);
        const auto value = [&] (const char* id) { return studies.parameterState().getRawParameterValue (id)->load(); };
        if (! editor || editor->getAudioProcessor() != instance.processor.get()
            || std::abs (value (test.studyId) - test.value) > 0.01f
            || std::abs (value ("output_gain") - outputFor (test)) > 0.01f
            || (found->slug == "gate1" && value ("gate_listen") > 0.5f)
            || ((found->slug == "delay1" || found->slug == "reverb1") && std::abs (value ("delay_tempo") - 95.0f) > 0.01f))
        {
            std::cerr << test.slug << " failed to restore session" << std::endl;
            ok = false;
        }
        root.removeChildComponent (&page);
    }
    root.setLookAndFeel (nullptr);
    std::cout << (ok ? "Live editor checks passed" : "Live editor checks failed") << std::endl;
    return ok;
}
} // namespace gallery
