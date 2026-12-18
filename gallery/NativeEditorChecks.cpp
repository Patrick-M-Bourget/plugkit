// Exercise the optional product build in the app, with the same page lifetime as navigation.
#include "NativeEditors.h"
#include "plugkit/ui/EditorShell.h"
#include "plugkit/ui/FooterAdvanced.h"
#include "plugkit/ui/ViewSwitch.h"
#include "plugkit/ui/staple/Tokens.h"

#include <iostream>

namespace gallery
{
namespace
{
template <typename T>
T* first (juce::Component& parent)
{
    for (auto* c : parent.getChildren())
    {
        if (auto* found = dynamic_cast<T*> (c)) return found;
        if (auto* found = first<T> (*c)) return found;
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
    bool ok = true;
    for (int pass = 0; pass < 2; ++pass)
        for (auto& info : pages())
        {
            const bool delay = info.slug == "delay1";
            if (! delay && info.slug != "comp1") continue;
            look.setColour (Look::fillId, colour::graphite);
            look.setColour (Look::accentId, colour::text1);
            look.setColour (Look::inkId, colour::text1);
            Page page (info, studies, State::rest, pass == 0 ? 1550 : 930);
            root.setSize (page.getWidth(), page.getHeight());
            root.addAndMakeVisible (page);
            page.applyState();
            pump (pass == 0 ? 1800 : 150);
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
            check (editor->getWidth() == (delay ? 1200 : 1400), "default width");
            check (editor->getHeight() == (delay ? 760 : 860), "default height");
            auto* viewport = editor->findParentComponentOfClass<juce::Viewport>();
            check (viewport && ! viewport->getVerticalScrollBar().isVisible() && ! viewport->getHorizontalScrollBar().isVisible(), "initial fit");
            save ("");
            auto* advanced = first<FooterAdvanced> (*editor);
            if (! advanced) return false;
            advanced->setToggleState (true, juce::sendNotificationSync);
            pump (300);
            check (advanced->isOpen(), "Advanced");
            save ("-advanced");
            advanced->setToggleState (false, juce::sendNotificationSync);
            auto& processor = *editor->getAudioProcessor();
            juce::RangedAudioParameter* value = nullptr;
            const juce::String id = delay ? "feedback" : "attack";
            for (auto* p : processor.getParameters())
                if (auto* named = dynamic_cast<juce::RangedAudioParameter*> (p); named && named->paramID == id) value = named;
            if (! value) return false;
            const float test = delay ? 65.0f : 12.0f;
            studies.set (id, test);
            check (std::abs (value->convertFrom0to1 (value->getValue()) - test) < 0.01f, "study to product");
            value->setValueNotifyingHost (value->convertTo0to1 (test / 2));
            check (std::abs (studies.parameterState().getRawParameterValue (id)->load() - test / 2) < 0.01f, "product to study");
            if (delay)
            {
                studies.set ("delay_freeze", 1);
                pump (100);
                check (delayFrozen (processor), "freeze");
                setDelayFrozen (processor, false);
                pump (100);
                check (studies.parameter ("delay_freeze").getValue() < 0.5f, "unfreeze");
            }
            else
            {
                auto* toggle = first<ViewSwitch> (*editor);
                if (! toggle || ! toggle->onClick) return false;
                toggle->onClick();
                pump (300);
                check (editor->getWidth() == 960 && editor->getHeight() == 520, "Compact");
                save ("-compact");
                toggle->onClick();
                pump (300);
                check (editor->getWidth() == 1400, "Full");
            }
            look.setColour (Look::accentId, colour::greenAccent);
            look.setColour (Look::inkId, colour::anSc);
            look.setColour (Look::fillId, colour::refinedFaceMid);
            page.sendLookAndFeelChange();
            check (editor->findColour (Look::accentId) == colour::greenAccent && editor->findColour (Look::inkId) == colour::anSc
                   && editor->findColour (Look::fillId) == colour::refinedFaceMid, "independent theme roles");
            save ("-theme");
            root.removeChildComponent (&page);
        }
    root.setLookAndFeel (nullptr);
    std::cout << (ok ? "Live editor checks passed" : "Live editor checks failed") << std::endl;
    return ok;
}
} // namespace gallery
