// Exercise the optional product build in the app, with the same page lifetime as navigation.
#include "NativeEditors.h"
#include "plugkit/ui/EditorShell.h"
#include "plugkit/ui/PluginFooter.h"
#include "plugkit/ui/OutputLevelSource.h"
#include "plugkit/ui/FooterAdvanced.h"
#include "plugkit/ui/ViewSwitch.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"
#include "plugkit/ui/staple/controls/SegmentedSwitch.h"

#include <iostream>

namespace gallery
{
namespace
{
template <typename T>
T* first (juce::Component& parent, const juce::String& name = {})
{
    for (auto* c : parent.getChildren())
    {
        if (auto* found = dynamic_cast<T*> (c); found && (name.isEmpty() || found->getName() == name)) return found;
        if (auto* found = first<T> (*c, name)) return found;
    }
    return nullptr;
}

void pump (int ms)
{
    for (int n = 0; n < ms; n += 10)
    {
        juce::Timer::callPendingTimersSynchronously();
        juce::Thread::sleep (10);
    }
}
} // namespace

bool verifyNativeEditors (GalleryProcessor& studies, const juce::File& folder)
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
        bool advanced, compact;
    };
    constexpr Test cases[] {
        { "comp1", 1400, 860, "attack", "attack", 12, true, true },
        { "delay1", 1200, 760, "feedback", "feedback", 65, true, false },
        { "eq1", 1200, 760, "gain_scale", "gain_scale", 130, false, false },
        { "gate1", 1200, 760, "gate_threshold", "threshold", -36, true, false },
        { "limiter1", 1060, 660, "gain", "limiter_gain", 8, false, true },
        { "reverb1", 1200, 760, "decay", "decay", 5, false, false }
    };
    bool ok = true;
    for (int pass = 0; pass < 2; ++pass)
        for (auto& info : pages())
        {
            const auto* product = findProduct (info.slug);
            if (! product) continue;
            auto test = std::find_if (std::begin (cases), std::end (cases), [&] (const Test& c) { return info.slug == c.slug; });
            if (test == std::end (cases)) return false;
            std::cout << "Checking " << info.slug << " pass " << pass + 1 << std::endl;
            look.setColour (Look::fillId, colour::graphite);
            look.setColour (Look::accentId, colour::text1);
            look.setColour (Look::inkId, colour::text1);
            Page page (info, studies, State::rest, pass == 0 ? 1550 : 930);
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
            auto save = [&] (const juce::String& suffix) {
                if (pass != 0) return;
                const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
                juce::MemoryOutputStream png;
                check (juce::PNGImageFormat().writeImageToStream (image, png)
                       && folder.getChildFile (info.slug + suffix + ".png").replaceWithData (png.getData(), png.getDataSize()), "snapshot");
            };
            check (editor->getWidth() == test->width, "default width");
            check (editor->getHeight() == test->height, "default height");
            auto* viewport = editor->findParentComponentOfClass<juce::Viewport>();
            check (viewport && ! viewport->getVerticalScrollBar().isVisible() && ! viewport->getHorizontalScrollBar().isVisible(), "initial fit");
            save ("");
            auto* footer = first<PluginFooter> (*editor);
            if (! footer || ! footer->outputReadout().onClick) return false;
            auto& readout = footer->outputReadout();
            readout.onClick();
            pump (160);
            auto& panel = footer->outputPopover();
            check (readout.isOpen() && panel.isShowing(), "open Output");
            auto* gain = first<staple::Knob> (panel, "Output Gain");
            check (gain != nullptr, "Output Gain");
            for (auto* dial : { gain, panel.inputGainKnob(), panel.ceilingKnob() })
                if (dial != nullptr)
                    check (dial->getLook() == staple::Knob::Look::refined && dial->paintFaceContent != nullptr, "numeric gain face");
            for (auto* ring : { panel.inputPanRing(), panel.outputPanRing() })
                if (ring != nullptr)
                    check (ring->getStyle() == staple::ParameterRing::Style::hairline, "pan ring");
            save ("-output");
            const auto slot = readout.getBounds();
            studies.set ("output_gain", -12.5f);
            pump (100);
            check (gain && std::abs (gain->getValue() + 12.5) < 0.01 && readout.getBounds() == slot
                       && ! readout.isShrunk(), "stable Output during gain edits");
            studies.set ("output_gain", 0);
            if (info.slug == "reverb1")
            {
                auto* input = panel.inputGainKnob();
                auto* balance = panel.inputPanRing();
                if (! input || ! balance) return false;
                studies.set ("input_gain", -6);
                studies.set ("input_pan", 35);
                pump (100);
                check (std::abs (input->getValue() + 6) < 0.01 && std::abs (balance->getValue() - 35) < 0.01, "input controls from study");
                save ("-input");
                input->setValue (0, juce::sendNotificationSync);
                balance->setValue (0, juce::sendNotificationSync);
                pump (100);
                for (auto id : { "input_gain", "input_pan" })
                    check (std::abs (studies.parameterState().getRawParameterValue (id)->load()) < 0.01f, "input controls from product");
            }
            readout.onClick();
            pump (160);
            check (! readout.isOpen() && ! panel.isVisible(), "dismiss Output");
            if (info.slug == "reverb1" || info.slug == "delay1")
            {
                const bool reverb = info.slug == "reverb1";
                auto* tabs = first<staple::SegmentedSwitch> (*editor, "View");
                auto* freeze = first<staple::IconButton> (*editor, "Freeze");
                if (! tabs || ! tabs->isShowing() || ! freeze) return false;
                const auto row = editor->getLocalArea (tabs, tabs->getLocalBounds());
                const auto button = editor->getLocalArea (freeze, freeze->getLocalBounds());
                check (row.getRight() < button.getX() && row.getCentreY() == button.getCentreY(), "view tabs and Freeze");
                const juce::StringArray views = reverb ? juce::StringArray { "Tail", "Room", "Field", "Frequency" }
                                                       : juce::StringArray { "Trail", "Field", "Tone" };
                for (int i = views.size() - 1; i >= 0; --i)
                {
                    auto* tab = first<juce::Button> (*tabs, views[i]);
                    if (! tab || ! tab->isShowing() || ! tab->onClick) return false;
                    tab->onClick();
                    pump (150);
                    check (tabs->chosen() == i && tab->getToggleState(), "select view");
                    if (i != 0) save ("-" + views[i].toLowerCase());
                }
            }
            if (test->advanced)
            {
                auto* advanced = first<FooterAdvanced> (*editor);
                if (! advanced) return false;
                advanced->setToggleState (true, juce::sendNotificationSync);
                pump (300);
                check (advanced->isOpen(), "Advanced");
                save ("-advanced");
                if (info.slug == "comp1")
                {
                    auto* detection = first<juce::Button> (*editor, "Detection");
                    if (! detection || ! detection->onClick) return false;
                    detection->onClick();
                    pump (360);
                    auto* frequency = first<staple::Knob> (*editor, "Detection High-Pass Frequency");
                    check (frequency && frequency->isShowing() && frequency->paintFaceContent != nullptr, "detector frequency");
                    save ("-detection");
                    detection->onClick();
                    pump (360);
                }
                advanced->setToggleState (false, juce::sendNotificationSync);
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
            auto* value = parameter (test->nativeId);
            if (! value) return false;
            studies.set (test->studyId, test->value);
            check (std::abs (value->convertFrom0to1 (value->getValue()) - test->value) < 0.01f, "study to product");
            value->setValueNotifyingHost (value->convertTo0to1 (test->value / 2));
            check (std::abs (studies.parameterState().getRawParameterValue (test->studyId)->load() - test->value / 2) < 0.01f, "product to study");
            if (info.slug == "delay1" || info.slug == "reverb1" || info.slug == "gate1")
            {
                const auto momentary = product->momentary (processor);
                const auto id = info.slug == "gate1" ? "gate_listen" : info.slug == "delay1" ? "delay_freeze" : "reverb_freeze";
                if (! momentary.read || ! momentary.write) return false;
                studies.set (id, 1);
                pump (100);
                check (momentary.read(), "momentary on");
                if (info.slug != "gate1")
                {
                    auto* button = first<staple::IconButton> (*editor, "Freeze");
                    check (button && button->getIcon() == staple::Icon::freeze && button->hasMomentaryHold()
                               && button->getTitle() == "Freeze" && button->isLit(), "active Freeze icon");
                    save ("-freeze");
                }
                momentary.write (false);
                pump (100);
                check (studies.parameter (id).getValue() < 0.5f, "momentary off");
            }
            if (info.slug == "gate1")
            {
                auto* ratio = parameter ("gate_ratio");
                auto* source = parameter ("gate_source");
                auto* trim = parameter ("gate_release_trim");
                if (! ratio || ! source || ! trim) return false;
                studies.set ("gate_source", 1);
                pump (90);
                check (juce::roundToInt (source->convertFrom0to1 (source->getValue())) == 1, "Source");
                studies.set ("gate_strength", 1);
                check (std::isinf (ratio->convertFrom0to1 (ratio->getValue())), "infinite ratio");
                ratio->setValueNotifyingHost (0.4f);
                pump (90);
                check (juce::approximatelyEqual (studies.parameter ("gate_strength").getValue(), 0.4f), "ratio travel");
                studies.set ("release", 4000);
                pump (90);
                check (trim->getValue() > 0.999f, "maximum release trim");
                const auto high = studies.parameter ("release").getValue();
                trim->setValueNotifyingHost (0);
                pump (90);
                check (studies.parameter ("release").getValue() < high && trim->getValue() < 0.001f, "minimum release trim");
            }
            if (test->compact)
            {
                // Detection can grow the full window to keep the graph readable.
                const auto fullSize = editor->getLocalBounds();
                auto* toggle = first<ViewSwitch> (*editor);
                if (! toggle || ! toggle->onClick) return false;
                toggle->onClick();
                pump (300);
                check (editor->getWidth() == 960 && editor->getHeight() == 520, "Compact");
                save ("-compact");
                toggle->onClick();
                pump (300);
                check (editor->getLocalBounds() == fullSize, "restore Full size");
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
            readout.onClick();
            pump (160);
            if (info.slug == "gate1")
            {
                auto* advanced = first<FooterAdvanced> (*editor);
                auto* ratio = first<staple::LabelledKnob> (*editor, "Gate Ratio");
                auto* knee = ratio ? first<staple::ParameterRing> (*ratio) : nullptr;
                if (! advanced || ! ratio || ! knee) return false;
                advanced->setToggleState (true, juce::sendNotificationSync);
                for (const char* id : { "gate_hp_on", "gate_lp_on", "gate_ahead_on" }) studies.set (id, 1);
                studies.set ("gate_knee", 12);
                pump (300);
                check (ratio->knob().getGlyph() == staple::Icon::transients
                           && knee->getStyle() == staple::ParameterRing::Style::hairline, "Ratio and Knee");
                save ("-advanced-theme");
                studies.set ("gate_mode", 1);
                pump (150);
                check (! ratio->knob().isEnabled() && ! knee->isEnabled(), "Duck disables Ratio and Knee");
                save ("-duck");
                studies.set ("gate_mode", 0);
                pump (150);
                check (ratio->knob().isEnabled() && knee->isEnabled(), "Gate restores Ratio and Knee");
                advanced->setToggleState (false, juce::sendNotificationSync);
            }
            auto* bypass = parameter ("global_bypass");
            if (! bypass) return false;
            studies.set ("bypass", 1);
            pump (100);
            check (bypass->getValue() > 0.5f, "global bypass");
            bypass->setValueNotifyingHost (0);
            check (studies.parameter ("bypass").getValue() < 0.5f, "resume");
            auto& session = product->session (processor);
            const auto presets = session.presetLibrary().factoryPresets();
            check (! presets.empty(), "bundled factory presets");
            if (! presets.empty())
            {
                const auto& preset = presets.back();
                check (session.loadPreset (preset.preset, preset.name), "load factory preset");
                pump (180);
                if (info.slug == "eq1") save ("-preset");
            }
            root.removeChildComponent (&page);
        }
    root.setLookAndFeel (nullptr);
    std::cout << (ok ? "Live editor checks passed" : "Live editor checks failed") << std::endl;
    return ok;
}
} // namespace gallery
