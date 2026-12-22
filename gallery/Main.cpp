// plugkit Gallery: a window showing every plugkit UI piece live (Gallery.h). Run with no arguments for the window, or
//   plugkit_gallery --render <dir> [--scale 2] [--page <slug>] [--rest-only]
// to write each page, in each state, as a PNG and quit (what scripts/gallery.sh render runs for docs/gallery/).

#include "Gallery.h"
#if defined (PLUGKIT_GALLERY_EDITORS)
#include "NativeEditors.h"
#endif

#include "plugkit/ui/staple/Tokens.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_data_structures/juce_data_structures.h>

#include <iostream>

namespace
{

class Window final : public juce::DocumentWindow
{
public:
    Window (gallery::GalleryProcessor& processor, juce::PropertySet* preferences)
        : DocumentWindow ("plugkit Gallery", staple::tokens::colour::bg0, DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new gallery::GalleryView (processor, preferences), true);
        setResizable (true, true);
        setResizeLimits (960, 600, 4000, 3000);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key != juce::KeyPress (juce::KeyPress::F1Key))
            return DocumentWindow::keyPressed (key);
        auto folder = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
       #if JUCE_MAC
        folder = folder.getParentDirectory().getChildFile ("Resources");
       #endif
        folder = folder.getChildFile ("manuals");
        const auto name = dynamic_cast<gallery::GalleryView&> (*getContentComponent()).manualName();
        for (const auto& file : { name + ".html", name + ".md", juce::String ("README.md") })
        {
            const auto manual = folder.getChildFile (file);
            if (manual.existsAsFile() && manual.startAsProcess()) return true;
        }
        folder.revealToUser();
        return true;
    }

    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
};

class GalleryApp final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "plugkit Gallery"; }
    const juce::String getApplicationVersion() override { return "1.0"; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const juce::String&) override
    {
        const auto args = getCommandLineParameterArray();
#if defined (PLUGKIT_GALLERY_EDITORS)
        if (const int at = args.indexOf ("--verify-editors"); at >= 0)
        {
            const bool ok = at + 1 < args.size() && gallery::verifyNativeEditors (
                processor, juce::File::getCurrentWorkingDirectory().getChildFile (args[at + 1]));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return;
        }
#endif
        if (const int at = args.indexOf ("--render"); at >= 0)
        {
            const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile (args[at + 1]);
            const int scaleAt = args.indexOf ("--scale");
            const float scale = scaleAt >= 0 ? args[scaleAt + 1].getFloatValue() : 2.0f;
            const int pageAt = args.indexOf ("--page");
            const int written = gallery::renderAll (processor, folder, scale > 0.0f ? scale : 2.0f, pageAt >= 0 ? args[pageAt + 1] : juce::String(), args.contains ("--rest-only"));
            std::cout << "Wrote " << written << " pages to " << folder.getFullPathName() << std::endl;
            setApplicationReturnValue (written > 0 ? 0 : 1);
            quit();
            return;
        }
        juce::PropertiesFile::Options options;
        options.applicationName = "plugkit Gallery";
        options.filenameSuffix = "settings";
        options.osxLibrarySubFolder = "Application Support";
        settings.setStorageParameters (options);
        window = std::make_unique<Window> (processor, settings.getUserSettings());
        if (args.contains ("--plugin-palettes"))
            dynamic_cast<gallery::GalleryView&> (*window->getContentComponent()).usePluginPalettes();
        if (const int at = args.indexOf ("--page"); at >= 0 && at + 1 < args.size())
        {
            auto& view = dynamic_cast<gallery::GalleryView&> (*window->getContentComponent());
            const auto& pages = gallery::pages();
            for (size_t i = 0; i < pages.size(); ++i)
                if (pages[i].slug == (args[at + 1] == "wheel" ? "knobs" : args[at + 1]))
                    view.show (static_cast<int> (i), gallery::State::rest);
        }
    }

    void shutdown() override { window.reset(); }
    void systemRequestedQuit() override { quit(); }
    void anotherInstanceStarted (const juce::String&) override {}

private:
    gallery::GalleryProcessor processor;
    juce::ApplicationProperties settings;
    std::unique_ptr<Window> window;
};

} // namespace

START_JUCE_APPLICATION (GalleryApp)
