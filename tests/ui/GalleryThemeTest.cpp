#include "../../gallery/Gallery.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/controls/Knob.h"
#include "plugkit/ui/staple/Tokens.h"
#include <catch2/catch_test_macros.hpp>

namespace
{
using Look = staple::LookAndFeel;
namespace colour = staple::tokens::colour;

// Take all comparisons in the same message-loop turn. Preview timers must not move the trace
// between two images or the test could mistake a moving signal for a palette change.
juce::Image capture (gallery::Page& page)
{
    page.sendLookAndFeelChange();
    return page.createComponentSnapshot (page.getLocalBounds());
}

int changedPixels (const juce::Image& before, const juce::Image& after)
{
    const juce::Image::BitmapData a (before, juce::Image::BitmapData::readOnly);
    const juce::Image::BitmapData b (after, juce::Image::BitmapData::readOnly);
    int changed = 0;
    for (int y = 0; y < a.height; ++y)
        for (int x = 0; x < a.width; ++x)
            if (a.getPixelColour (x, y) != b.getPixelColour (x, y))
                ++changed;
    return changed;
}

void checkFallbacks (const juce::Image& image)
{
    const juce::Image::BitmapData bitmap (image, juce::Image::BitmapData::readOnly);
    // Only default decorative colours. Band identity, reduction, bypass, Freeze and signal
    // indicators have distinct meanings and must remain legible under any palette.
    for (int y = 0; y < bitmap.height; ++y)
        for (int x = 0; x < bitmap.width; ++x)
        {
            const auto pixel = bitmap.getPixelColour (x, y);
            if (pixel == colour::curveMain || pixel == colour::structureLit || pixel == colour::refinedRing)
                FAIL ("Unresolved default " << pixel.toDisplayString (false).toStdString() << " at " << x << ", " << y);
        }
}
}

TEST_CASE ("Gallery composites respond to independent palette changes without default accent leaks")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    Look look;
    look.setRefinedSurfaces (true);
    for (const auto& info : gallery::pages())
    {
        if (! info.plugin)
            continue;
        for (auto state : { gallery::State::rest, gallery::State::hover, gallery::State::disabled })
            DYNAMIC_SECTION (info.name.toStdString() << " / " << gallery::nameOf (state))
            {
                look.setColour (Look::fillId, colour::graphite);
                look.setColour (Look::accentId, colour::greenAccent);
                look.setColour (Look::inkId, colour::text1);
                gallery::Page page (info, processor, state, 1080);
                page.setLookAndFeel (&look);
                page.applyState();
                auto base = capture (page);
                checkFallbacks (base);
                const auto probe = [&] (int id, juce::Colour replacement) {
                    const auto original = look.findColour (id);
                    look.setColour (id, replacement);
                    auto next = capture (page);
                    look.setColour (id, original);
                    return changedPixels (base, next);
                };
                CHECK (probe (Look::accentId, colour::anSc) > 20);
                // Disabled knobs may replace the value arc with a neutral track.
                if (state != gallery::State::disabled)
                    CHECK (probe (Look::inkId, colour::greenAccent) > 20);
                CHECK (probe (Look::fillId, colour::refinedFaceMid) > 100);
                page.setLookAndFeel (nullptr);
            }
    }
}

TEST_CASE ("Gallery tooltips share control help with a collapsible bar outside the viewport")
{
    juce::ScopedJuceInitialiser_GUI gui;
    gallery::GalleryProcessor processor;
    gallery::GalleryView view (processor);
    const auto& pages = gallery::pages();
    const auto example = std::find_if (pages.begin(), pages.end(), [] (const auto& p) { return p.slug == "tooltips"; });
    REQUIRE (example != pages.end());
    view.show (static_cast<int> (example - pages.begin()), gallery::State::hover);
    auto* bar = harness::findChild<plugkit::ui::HelpStrip> (view, [&view] (auto& c) { return c.getParentComponent() == &view; });
    auto* port = harness::findChild<juce::Viewport> (view);
    auto* window = harness::findChild<staple::TooltipWindow> (view);
    REQUIRE (bar != nullptr);
    REQUIRE (port != nullptr);
    REQUIRE (window != nullptr);
    CHECK (bar->getBottom() == view.getHeight());
    CHECK (port->getBottom() == bar->getY());
    CHECK (window->placeWithin().getBottom() == bar->getY());
    auto* icon = harness::findChild<juce::Button> (*port, [] (auto& b) { return b.getTooltip() == "Freeze"; });
    REQUIRE (icon != nullptr);
    bar->showHelpOf (icon);
    CHECK (bar->shown().title == "Freeze");
    CHECK (bar->shown().text == "Hold the current reverb tail.");
    auto* knob = harness::findChild<staple::Knob> (*port);
    REQUIRE (knob != nullptr);
    bar->showHelpOf (knob);
    CHECK (bar->shown().title == "Mix");
    CHECK (bar->shown().text == "Blend the dry and processed signals.");
    bar->toggleButton().onClick();
    CHECK (bar->getHeight() == plugkit::ui::HelpStrip::closedHeight);
    CHECK (port->getBottom() == bar->getY());
    view.show (0, gallery::State::rest);
    CHECK (bar->shown().isEmpty());
    CHECK_FALSE (bar->isOpen());
    bar->toggleButton().onClick();
    CHECK (bar->getHeight() == plugkit::ui::HelpStrip::openHeight);
}
