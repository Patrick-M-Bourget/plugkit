#include "plugkit/ui/AnalyzerPopover.h"
#include <catch2/catch_test_macros.hpp>

TEST_CASE ("Analyzer settings round trip through keyboard edits and session restore")
{
    using namespace plugkit::ui;
    juce::ScopedJuceInitialiser_GUI gui;
    AnalyzerSettings settings;
    int writes = 0;
    juce::Component root;
    root.setSize (600, 480);
    AnalyzerButton button;
    root.addAndMakeVisible (button);
    button.setBounds (80, 400, 120, 28);
    {
        AnalyzerPopover popover ([&] { return settings; }, [&] (AnalyzerSettings next) {
            ++writes;
            settings = next;
        });
        popover.openFrom (button, button);
        REQUIRE (popover.isOpen());
        staple::CyclingRow* tilt = nullptr;
        int rows = 0;
        for (auto* child : popover.getChildren())
            if (auto* row = dynamic_cast<staple::CyclingRow*> (child))
            {
                ++rows;
                CHECK (row->getTitle().isNotEmpty());
                if (row->getName() == "Analyzer Tilt")
                    tilt = row;
            }
        REQUIRE (rows == 4);
        REQUIRE (tilt != nullptr);
        CHECK (writes == 0);
        CHECK (tilt->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
        CHECK (settings.tiltDbPerOctave == 6.0);
        CHECK (tilt->keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
        CHECK (settings.tiltDbPerOctave == 0.0);
        popover.close();
        settings.tiltDbPerOctave = 2.5;
        popover.openFrom (button, button);
        CHECK (writes == 2);
        tilt->cycle();
        CHECK (settings.tiltDbPerOctave == 3.0);
        CHECK (writes == 3);
    }
    CHECK (root.getNumChildComponents() == 1);
    CHECK (analyzerButtonText ({}) == "Pre + Post");
    CHECK (analyzerButtonText ({ .showPreEq = false, .showPostEq = false, .showSidechain = true }) == "Off");
}
