#include "EqBands.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/eq/HoverCard.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

namespace eq = plugkit::ui::eq;

namespace
{
struct CardHost final : eq::EqHost
{
    juce::ScopedJuceInitialiser_GUI gui;
    eqtest::BandsProcessor processor;
    plugkit::ui::EditHistory history { processor };
    // Slot 3 stands in for delay's Tone, with only the frequency and resonance parameters.
    eq::BandParameters parameters { processor.state, eqtest::slots, [] (int slot, const juce::String& name) {
        if (slot == 3 && name != eq::field::frequency && name != eq::field::gain)
            return juce::String {};
        return eqtest::bandId (slot, name);
    } };
    eq::BandEditing editing { parameters, history };
    juce::Component layer;
    eq::HoverCard card { *this, editing };

    CardHost()
    {
        parameters.setFixed (1, eqtest::lowCutBand());
        parameters.setFixedName (1, "Low Cut");
        parameters.setFixed (3, { .inUse = true, .shape = plugkit::Shape::HighCut });
        parameters.setFixedName (3, "Tone");
        parameters.setGainMapping (3, { .toDb = [] (double x) { return x * 0.12; },
                                        .fromDb = [] (double x) { return x / 0.12; },
                                        .format = [] (double x) { return juce::String (x, 1) + "%"; } });
        layer.setSize (380, 160);
        layer.addChildComponent (card);
    }

    plugkit::ui::EditHistory& editHistory() override { return history; }
    double sampleRate() const override { return 48000.0; }

    eq::HoverCard::Value* visible (const juce::String& title)
    {
        for (auto* child : card.getChildren())
            if (child->isVisible() && child->getTitle() == title)
                return dynamic_cast<eq::HoverCard::Value*> (child);
        return nullptr;
    }
};
} // namespace

TEST_CASE ("Hover card follows the shape, edits the host slope and drops irrelevant controls on fixed nodes")
{
    CardHost host;
    auto& card = host.card;
    const auto show = [&] (int slot) {
        card.show (slot, { 373.0f, 81.0f }, host.layer.getLocalBounds());
        CHECK (host.layer.getLocalBounds().contains (card.body()));
    };
    REQUIRE (host.editing.add (500.0, 4.0) == 2);
    host.editing.setShape (2, plugkit::Shape::LowCut);
    show (2);
    CHECK (host.visible ("Band 2 Gain") == nullptr);
    auto* slope = host.visible ("Band 2 Slope");
    REQUIRE (slope != nullptr);
    const auto before = host.editing.band (2).eq.slope;
    REQUIRE (slope->commitTypedText ("36"));
    CHECK_THAT (host.editing.band (2).eq.slope, Catch::Matchers::WithinAbs (36.0, 0.01));
    host.history.undo();
    CHECK_THAT (slope->getValue(), Catch::Matchers::WithinAbs (before, 0.01));

    host.editing.setShape (2, plugkit::Shape::LowShelf);
    show (2);
    auto* gain = host.visible ("Band 2 Gain");
    REQUIRE (gain != nullptr);
    REQUIRE (slope->isVisible());
    CHECK_FALSE (gain->getBounds().intersects (slope->getBounds()));
    host.editing.setShape (2, plugkit::Shape::Bell);
    show (2);
    CHECK_FALSE (slope->isVisible());

    show (1);
    CHECK (card.getTitle() == "Low Cut quick controls");
    auto* cutoff = host.visible ("Low Cut");
    REQUIRE (cutoff != nullptr);
    CHECK (cutoff->isEnabled());
    CHECK_FALSE (cutoff->commitTypedText ("junk"));
    REQUIRE (cutoff->commitTypedText ("1.25 kHz"));
    CHECK_THAT (cutoff->getValue(), Catch::Matchers::WithinAbs (1250.0, 0.01));
    for (auto* child : card.getChildren())
        if (child != cutoff)
            CHECK_FALSE (child->isVisible());
}

TEST_CASE ("A mapped high cut exposes editable resonance in native units instead of a gain or slope readout")
{
    CardHost host;
    host.card.show (3, { 5.0f, 10.0f }, host.layer.getLocalBounds());
    CHECK (host.card.getTitle() == "Tone quick controls");
    auto* resonance = host.visible ("Band 3 Gain");
    REQUIRE (resonance != nullptr);
    CHECK_FALSE (resonance->commitTypedText ("25 dB"));
    REQUIRE (resonance->commitTypedText ("25"));
    CHECK (resonance->text() == "25.0%");
    CHECK_THAT (host.editing.band (3).eq.gain, Catch::Matchers::WithinAbs (3.0, 0.01));
    CHECK (host.visible ("Band 3 Slope") == nullptr);
    CHECK (host.visible ("Band 3 Q") == nullptr);
}

TEST_CASE ("Detector cards wake only on a real edit and a single undo restores power and value")
{
    CardHost host;
    auto* power = host.processor.state.getParameter ("band2_in_use");
    auto* cutoff = host.processor.state.getParameter ("low_cut");
    host.parameters.setDetector (1, *power);
    host.card.show (1, { 6.0f, 78.0f }, host.layer.getLocalBounds());
    auto* value = host.visible ("Low Cut");
    REQUIRE (value != nullptr);
    CHECK (value->isEnabled());
    CHECK_FALSE (value->commitTypedText ("invalid"));
    cutoff->setValueNotifyingHost (0.0f);
    REQUIRE (value->commitTypedText ("10 Hz"));
    CHECK (host.editing.band (1).eq.bypass);
    CHECK (host.history.undoSteps() == 0);
    REQUIRE (value->commitTypedText ("1.25k"));
    CHECK_FALSE (host.editing.band (1).eq.bypass);
    CHECK_THAT (host.editing.band (1).eq.frequency, Catch::Matchers::WithinAbs (1250.0, 0.01));
    CHECK (host.history.undoSteps() == 1);
    host.history.undo();
    CHECK (host.editing.band (1).eq.bypass);
    CHECK_THAT (host.editing.band (1).eq.frequency, Catch::Matchers::WithinAbs (10.0, 0.01));
    host.history.redo();
    CHECK_FALSE (host.editing.band (1).eq.bypass);
    CHECK_THAT (host.editing.band (1).eq.frequency, Catch::Matchers::WithinAbs (1250.0, 0.01));
}

TEST_CASE ("Detector cards ignore secondary drags and double clicks without activating the filter")
{
    CardHost host;
    host.parameters.setDetector (1, *host.processor.state.getParameter ("band2_in_use"));
    host.card.show (1, { 6.0f, 78.0f }, host.layer.getLocalBounds());
    auto* value = host.visible ("Low Cut");
    REQUIRE (value);
    const auto start = value->getLocalBounds().getCentre().toFloat();
    const auto end = start.translated (0, -40);
    const auto before = value->getValue();
    const auto drag = [&] (juce::ModifierKeys button) {
        value->mouseDown (harness::mouseEvent (*value, start, button));
        value->mouseDrag (harness::mouseEvent (*value, end, button, start));
        value->mouseUp (harness::mouseEvent (*value, end, {}, start));
    };
    for (const auto button : { juce::ModifierKeys::rightButtonModifier, juce::ModifierKeys::middleButtonModifier })
    {
        drag (button);
        CHECK (host.editing.band (1).eq.bypass);
        CHECK (juce::approximatelyEqual (value->getValue(), before));
        CHECK (host.history.undoSteps() == 0);
        value->mouseDoubleClick (harness::mouseEvent (*value, start, button, start, 2));
        CHECK_FALSE (value->isTypingIn());
    }
    drag (juce::ModifierKeys::leftButtonModifier);
    CHECK_FALSE (host.editing.band (1).eq.bypass);
    CHECK (value->getValue() > before);
    REQUIRE (host.history.undoSteps() == 1);
    host.history.undo();
    CHECK (host.editing.band (1).eq.bypass);
    CHECK (juce::approximatelyEqual (value->getValue(), before));
}

TEST_CASE ("A stationary detector card press leaves host automation out of Undo and a cancelled press stays inactive")
{
    CardHost host;
    auto& state = host.processor.state;
    host.parameters.setDetector (1, *state.getParameter ("band2_in_use"));
    host.card.show (1, { 6.0f, 78.0f }, host.layer.getLocalBounds());
    auto* value = host.visible ("Low Cut");
    REQUIRE (value);
    auto* cutoff = state.getParameter ("low_cut");
    const auto start = value->getLocalBounds().getCentre().toFloat();
    const auto end = start.translated (0, -40);
    const auto left = juce::ModifierKeys::leftButtonModifier;
    value->mouseDown (harness::mouseEvent (*value, start, left));
    CHECK (value->isBusy());
    cutoff->setValueNotifyingHost (cutoff->convertTo0to1 (220.0f));
    SECTION ("Release without moving") {}
    SECTION ("Drag events after cancellation")
    {
        value->stop();
        value->mouseDrag (harness::mouseEvent (*value, end, left, start));
    }
    value->mouseUp (harness::mouseEvent (*value, start, {}, start));
    CHECK_FALSE (value->isBusy());
    CHECK (host.editing.band (1).eq.bypass);
    CHECK_THAT (host.editing.band (1).eq.frequency, Catch::Matchers::WithinAbs (220.0, 0.01));
    CHECK (host.history.undoSteps() == 0);
}

TEST_CASE ("The free detector card offers only Bell and the two shelves with power and no delete")
{
    CardHost host;
    auto& state = host.processor.state;
    host.parameters.setFixed (2, { .shape = plugkit::Shape::Bell });
    host.parameters.setFixedName (2, "Free Band");
    host.parameters.setDetector (2, *state.getParameter ("band2_in_use"), state.getParameter ("band2_shape"));
    host.layer.setSize (380, 216);
    const juce::Point<int> node { 190, 108 };
    host.card.show (2, node.toFloat(), host.layer.getLocalBounds());
    juce::Button* shape = nullptr;
    juce::Button* power = nullptr;
    for (auto* c : host.card.getChildren())
        if (auto* b = dynamic_cast<juce::Button*> (c); b && b->isVisible())
        {
            if (b->getName() == "Hover Card Shape") shape = b;
            else if (b->getName() == "Hover Card Bypass") power = b;
            else FAIL ("Unexpected action on detector card");
        }
    REQUIRE (power != nullptr);
    CHECK (power->isEnabled());
    REQUIRE (shape != nullptr);
    CHECK (shape->isEnabled());
    shape->onClick();
    auto* strip = host.card.shapeStrip();
    REQUIRE (strip != nullptr);
    REQUIRE (strip->getNumChildComponents() == 3);
    CHECK (host.layer.getLocalBounds().contains (strip->getBounds()));
    CHECK_FALSE (strip->getBounds().intersects (host.card.body()));
    CHECK_FALSE (strip->getBounds().contains (node));
    CHECK (strip->getChildComponent (0)->getName() == "Bell");
    CHECK (strip->getChildComponent (1)->getName() == "Low Shelf");
    auto* high = dynamic_cast<juce::Button*> (strip->getChildComponent (2));
    REQUIRE (high != nullptr);
    REQUIRE (high->getName() == "High Shelf");
    high->onClick();
    CHECK (host.card.shapeStrip() == nullptr);
    CHECK_FALSE (host.editing.band (2).eq.bypass);
    CHECK (host.editing.band (2).eq.shape == plugkit::Shape::HighShelf);
    host.history.undo();
    CHECK (host.editing.band (2).eq.bypass);
    CHECK (host.editing.band (2).eq.shape == plugkit::Shape::Bell);
}
