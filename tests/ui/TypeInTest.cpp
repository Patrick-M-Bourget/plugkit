// What TypeIn does: Enter commits, Escape cancels, other keys fall through, the field is titled and holds its text, and closeTypeInField returns the text and takes the field out of its parent.

#include "plugkit/ui/staple/controls/TypeIn.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>

using namespace staple;

TEST_CASE ("TypeIn: Enter calls onEnter and returns true")
{
    juce::ScopedJuceInitialiser_GUI juce;
    int commits = 0, cancels = 0;
    auto field = makeTypeInField ("Title", "1.2k", [&] { ++commits; }, [&] { ++cancels; });
    CHECK (field->keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK (commits == 1);
    CHECK (cancels == 0);
}

TEST_CASE ("TypeIn: Escape calls onCancel and returns true")
{
    juce::ScopedJuceInitialiser_GUI juce;
    int commits = 0, cancels = 0;
    auto field = makeTypeInField ("Title", "1.2k", [&] { ++commits; }, [&] { ++cancels; });
    CHECK (field->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));
    CHECK (cancels == 1);
    CHECK (commits == 0);
}

TEST_CASE ("TypeIn: another key commits and cancels nothing")
{
    juce::ScopedJuceInitialiser_GUI juce;
    int commits = 0, cancels = 0;
    auto field = makeTypeInField ("Title", "1.2k", [&] { ++commits; }, [&] { ++cancels; });
    field->keyPressed (juce::KeyPress ('a', {}, 'a'));
    CHECK (commits == 0);
    CHECK (cancels == 0);
}

TEST_CASE ("TypeIn: the field is titled and holds the text passed")
{
    juce::ScopedJuceInitialiser_GUI juce;
    auto field = makeTypeInField ("Band 1 Frequency value", "1.2k", [] {}, [] {});
    CHECK (field->getTitle() == "Band 1 Frequency value");
    CHECK (field->getText() == "1.2k");
}

TEST_CASE ("TypeIn: closing returns the text, empties the pointer and removes the field from its parent")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::Component parent;
    int cancels = 0;
    auto field = makeTypeInField ("Title", "0", [] {}, [&] { ++cancels; });
    parent.addAndMakeVisible (*field);
    field->setText ("440");
    auto text = closeTypeInField (field);
    CHECK (text == "440");
    CHECK (field == nullptr);
    CHECK (parent.getNumChildComponents() == 0);
}

TEST_CASE ("TypeIn: closing an empty pointer returns an empty string")
{
    juce::ScopedJuceInitialiser_GUI juce;
    std::unique_ptr<juce::TextEditor> field;
    CHECK (closeTypeInField (field) == "");
}
