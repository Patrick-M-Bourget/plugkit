#pragma once

// plugkit's component gallery: every UI piece a plugin composes, live, on pages by category (Pages.cpp), with a state
// to show them in (rest, hovered, disabled). The app (Main.cpp) shows it in a window; `plugkit_gallery --render <dir>`
// writes each page as a PNG instead, which docs/COMPONENTS.md embeds (scripts/gallery.sh). A new component gets a
// specimen on its page in the PR that adds it (CLAUDE.md).

#include "GalleryProcessor.h"
#include "ProductPalette.h"

#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/HelpStrip.h"
#include "plugkit/ui/staple/LookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <any>
#include <functional>
#include <memory>
#include <vector>

namespace gallery
{

// What every specimen on a page is shown as: at rest, with the pointer over its main control, or disabled.
enum class State
{
    rest,
    hover,
    disabled
};
const char* nameOf (State state);
void applyGalleryPalette (juce::LookAndFeel& look, PaletteChoices choices);

// One piece on a page: a card with the piece's name, its header and a line on what it is for, over a stage where the
// piece lives. The page's builder makes the piece with make (the specimen owns it), puts it on the stage with place, and
// makes attachments with make after the controls they reference. These are destroyed in reverse order.
// Use keep only for backing data that must outlive the controls (a lambda's state, for example).
class Specimen final : public juce::Component
{
public:
    Specimen (const juce::String& name, const juce::String& header, const juce::String& note, int stageWidth, int stageHeight);
    ~Specimen() override;

    template <typename T, typename... Args>
    T& make (Args&&... args)
    {
        auto owned = std::make_shared<T> (std::forward<Args> (args)...);
        auto& made = *owned;
        pieces.push_back (std::move (owned));
        return made;
    }
    template <typename T>
    T& keep (std::shared_ptr<T> thing)
    {
        kept.push_back (thing);
        return *thing;
    }
    juce::Component& place (juce::Component& piece, juce::Rectangle<int> bounds);
    juce::Component& stage() { return stageArea; }
    juce::Rectangle<int> stageBounds() const { return stageArea.getLocalBounds(); }

    // What the hovered state hovers; the first piece placed unless set.
    void setHoverTarget (juce::Component& target, juce::Point<int> offset = {}) { hoverTarget = &target; hoverOffset = offset; }
    juce::Point<int> getHoverOffset() const { return hoverOffset; }
    juce::Component* getHoverTarget() const { return hoverTarget; }
    // A state the specimen can't show (a meter has no hover): it shows at rest then, saying so.
    void setFixed (bool fixed) { isFixed = fixed; }
    // What to do once the page is on screen, before its state is shown: open a popover, say.
    void setOnShown (std::function<void()> callback) { onShown = std::move (callback); }
    void shown()
    {
        if (onShown)
            onShown();
    }
    // Grows the stage to hold every piece placed on it (a label under a knob), so nothing is clipped.
    void fitStage();
    // Refit a large editor inside its viewport without recreating its controls.
    // Fit a linked group without a second editor. Height may include an open drawer.
    void fitControls (juce::Component& child, int width, std::function<int()> height);
    void fitWindow (int available, juce::Component& editor, juce::Component& frame, int width, int height);
    std::function<void (int)> onFit;
    std::function<void()> onPalette;
    void lookAndFeelChanged() override { if (onPalette) onPalette(); }
    bool fixed() const { return isFixed; }

    static constexpr int pad = 14, titleHeight = 40, noteGap = 6;
    // Wide enough for the stage and, up to 560 px, the header's line.
    int idealWidth() const;
    int idealHeight() const;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    juce::String name, header, note;
    juce::Component stageArea;
    std::vector<std::shared_ptr<void>> pieces;
    std::vector<std::shared_ptr<void>> kept;
    juce::Component* hoverTarget = nullptr;
    juce::Point<int> hoverOffset;
    bool isFixed = false;
    std::function<void()> onShown;
    int noteHeight() const;
};

// What a page's builder gets: the processor its pieces attach to, and the page to add specimens to.
struct LiveStudies;
struct PageContext
{
    GalleryProcessor& processor;
    State state;
    std::function<Specimen& (const juce::String& name, const juce::String& header, const juce::String& note, int width, int height)> add;
    bool hasLiveEditor = false;
    juce::Component* liveEditor = nullptr;
    LiveStudies* liveStudies = nullptr;
    juce::RangedAudioParameter& parameter (const juce::String& id) { return processor.parameter (id); }
};

struct PageInfo
{
    juce::String name, slug, description;
    std::function<void (PageContext&)> build;
    bool plugin = false;
};
// Every page, in the order the gallery lists them (Pages.cpp).
const std::vector<PageInfo>& pages();
inline juce::String pageSlug (const juce::String& slug)
{
    if (slug == "editor") return "footer";
    return slug == "wheel" ? "knobs" : slug;
}

struct LiveSessions;

// A page's specimens, laid out in rows at width, on the window's ground. It is the overlay layer (staple::Overlay.h), so
// a Knob Readout or a popover opens inside it, and an EditorTick::Host, so the meters and rings follow their ticks.
class Page final : public juce::Component, public plugkit::ui::EditorTick::Host
{
public:
    Page (const PageInfo& info, GalleryProcessor& processor, State state, int width, LiveSessions* sessions = nullptr);
    ~Page() override;
#if defined (PLUGKIT_GALLERY_EDITORS)
    const LiveStudies* liveStudies() const { return live.get(); }
#endif

    plugkit::ui::EditorTick& editorTick() override { return tick; }
    // Shows the state: hovers or disables each specimen's piece. Call once it is on screen (or on the desktop).
    void applyState();
    void layOut (int width);
    void setActualSize (bool actual);
    void paint (juce::Graphics& g) override;

    static constexpr int margin = 24, gap = 16, headerHeight = 64;

private:
    const PageInfo& info;
    State state;
    int layoutWidth = 0;
    bool actualSize = false;
#if defined (PLUGKIT_GALLERY_EDITORS)
    std::unique_ptr<LiveStudies> live;
    std::unique_ptr<juce::Component> signalSelector;
#endif
    GalleryProcessor& processor;
    plugkit::ui::EditorTick tick;
    std::vector<std::unique_ptr<Specimen>> specimens;
};

// The window's content: the pages listed down the left, the state switch along the top, the page in a viewport.
class GalleryView final : public juce::Component
{
public:
    explicit GalleryView (GalleryProcessor& processor, juce::PropertySet* preferences = nullptr);
    ~GalleryView() override;
    void show (int pageIndex, State state);
    void usePluginPalettes();
    juce::String manualName() const
    {
        const auto& info = pages()[static_cast<size_t> (current)];
        return info.plugin ? info.slug : juce::String ("README");
    }
    void paint (juce::Graphics& g) override;
    void resized() override;

    static constexpr int sidebarWidth = 200, topBarHeight = 52;

private:
    GalleryProcessor& processor;
    staple::LookAndFeel lookAndFeel;
    std::vector<std::unique_ptr<juce::Button>> pageButtons;
    std::unique_ptr<juce::Component> stateSwitch, sizeSwitch;
    bool actualSize = false;
    bool perPlugin = false;
    PaletteChoices sharedChoices;
    std::vector<PaletteChoices> experiments;
    PaletteChoices& currentChoices();
    void refreshPalette();
    juce::ComboBox accents;
    juce::ComboBox fillChoice, inkChoice;
    juce::Viewport viewport;
#if defined (PLUGKIT_GALLERY_EDITORS)
    std::unique_ptr<LiveSessions> sessions;
    std::unique_ptr<juce::Component> inputFormat;
#endif
    std::unique_ptr<Page> page;
    int current = 0;
    State state = State::rest;
};

// Writes every page in every state as <dir>/<slug>.png (rest) and <slug>-<state>.png, at scale (only at rest with
// restOnly, as docs/gallery/ keeps them); returns how many.
int renderAll (GalleryProcessor& processor, const juce::File& folder, float scale, const juce::String& onlySlug = {}, bool restOnly = false);

} // namespace gallery
