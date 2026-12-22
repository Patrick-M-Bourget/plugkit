#include "EqBands.h"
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
    REQUIRE (resonance->commitTypedText ("25"));
    CHECK (resonance->text() == "25.0%");
    CHECK_THAT (host.editing.band (3).eq.gain, Catch::Matchers::WithinAbs (3.0, 0.01));
    CHECK (host.visible ("Band 3 Slope") == nullptr);
    CHECK (host.visible ("Band 3 Q") == nullptr);
}
