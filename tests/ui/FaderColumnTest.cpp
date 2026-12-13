// staple::FaderColumn, the Full view's edge fader with its tray's pill (FaderColumn.h), and staple::compactRow, the
// Compact view's row of main controls (CompactRow.h).

#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/controls/CompactRow.h"
#include "plugkit/ui/staple/controls/FaderColumn.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

TEST_CASE ("The edge fader: its value over the fader, its name under it and the tray's pill at its foot, none overlapping")
{
    juce::ScopedJuceInitialiser_GUI juce;
    staple::FaderColumn column ("Gain", "How much louder", 0.0, 24.0);
    column.fader().setRange (0.0, 24.0, 0.1);
    column.fader().textFromValueFunction = [] (double db) { return juce::String (db, 1) + " dB"; };
    column.fader().setValue (6.0, juce::dontSendNotification);
    CHECK (column.valueText() == "6.0 dB");
    CHECK (column.name() == "Gain");
    CHECK (staple::helpTextOf (column) == "How much louder");
    CHECK_FALSE (column.hasTray());

    column.setTray ("Limiter");
    REQUIRE (column.trayButton() != nullptr);
    column.setBounds (0, 0, staple::FaderColumn::width, 500);

    const auto value = column.valueArea(), name = column.nameArea();
    const auto fader = column.fader().getBounds(), tray = column.trayButton()->getBounds();
    CHECK (value.getY() == 0);
    CHECK (fader.getY() >= value.getBottom());
    CHECK (name.getY() >= fader.getBottom());
    CHECK (tray.getY() >= name.getBottom());
    CHECK (tray.getBottom() == column.getHeight());
    CHECK (fader.getWidth() == staple::FaderColumn::faderWidth);
    CHECK (std::abs (fader.getCentreX() - column.getWidth() / 2) <= 1);
    CHECK (std::abs (tray.getCentreX() - column.getWidth() / 2) <= 1);
    // The fader takes what the rows leave.
    CHECK (fader.getHeight() > 300);
}

TEST_CASE ("The edge fader's pill opens and closes the tray, lit while open; setTrayOpen shows a state without calling")
{
    juce::ScopedJuceInitialiser_GUI juce;
    staple::FaderColumn column ("Gain", "How much louder", 0.0, 24.0);
    column.setTray ("Limiter");
    int calls = 0;
    bool told = false;
    column.onTrayToggled = [&] (bool open) {
        ++calls;
        told = open;
    };
    // As a click does: the pill toggles, then calls its onClick.
    column.trayButton()->setToggleState (true, juce::dontSendNotification);
    column.trayButton()->onClick();
    CHECK (calls == 1);
    CHECK (told);
    CHECK (column.isTrayOpen());
    column.setTrayOpen (false);
    CHECK_FALSE (column.isTrayOpen());
    CHECK (calls == 1);
}

TEST_CASE ("The Compact view's row: the controls on a slab centred in the room the meters leave, the meters at the right")
{
    namespace compactRow = staple::compactRow;
    const juce::Rectangle<int> body { 14, 80, 732, 300 };
    const int metersWidth = 140, controlHeight = 142;
    const auto row = compactRow::layOut (body, 3, controlHeight, metersWidth);

    CHECK (row.meters == body.withTrimmedLeft (body.getWidth() - metersWidth));
    REQUIRE (row.controls.size() == 3);
    CHECK (row.slab.getWidth() == compactRow::slabWidth (3));
    CHECK (row.slab.getHeight() == compactRow::slabHeight (controlHeight));
    CHECK (row.slab.getRight() <= row.meters.getX() - compactRow::metersGap);
    // Centred in what the meters leave, within a pixel.
    const auto room = body.withWidth (body.getWidth() - metersWidth - compactRow::metersGap);
    CHECK (std::abs (row.slab.getCentreX() - room.getCentreX()) <= 1);
    CHECK (std::abs (row.slab.getCentreY() - room.getCentreY()) <= 1);
    for (size_t i = 0; i < row.controls.size(); ++i)
    {
        CHECK (row.controls[i].getWidth() == compactRow::column);
        CHECK (row.controls[i].getHeight() == controlHeight);
        CHECK (row.slab.contains (row.controls[i]));
        if (i > 0)
            CHECK (row.controls[i].getX() == row.controls[i - 1].getRight() + compactRow::gap);
    }
    CHECK (row.controls.front().getY() == staple::ControlSlab::contentArea (row.slab).getY());
}

TEST_CASE ("The edge fader's riding tag: its value sits beside the thumb and follows it, with no value line over the fader")
{
    juce::ScopedJuceInitialiser_GUI juce;
    staple::FaderColumn column ("Gain", "How much louder", 0.0, 24.0);
    column.fader().setRange (0.0, 24.0, 0.1);
    column.fader().textFromValueFunction = [] (double db) { return juce::String (db, 1) + " dB"; };
    column.fader().setValue (0.0, juce::dontSendNotification);
    CHECK (column.tagArea().isEmpty());
    column.setValueRides (true);
    CHECK (column.valueRides());
    column.setBounds (0, 0, staple::FaderColumn::width, 400);

    CHECK (column.valueArea().isEmpty());
    const auto fader = column.fader().getBounds().toFloat();
    auto low = column.tagArea();
    CHECK (low.getX() >= fader.getRight());
    CHECK (low.getRight() <= static_cast<float> (column.getWidth()) + 1.0f);
    column.fader().setValue (24.0, juce::dontSendNotification);
    auto high = column.tagArea();
    // Louder is higher up, and the tag follows the thumb.
    CHECK (high.getCentreY() < low.getCentreY());
    CHECK (std::abs (high.getCentreY() - (fader.getY() + column.fader().thumbCentreY (24.0))) < 0.5f);
    CHECK (high.getBottom() <= static_cast<float> (column.nameArea().getY()) + staple::FaderColumn::tagHeight);

    harness::paintImage (column.getWidth(), column.getHeight(), [&] (juce::Graphics& g) { column.paintEntireComponent (g, false); });
    column.setValueRides (false);
    CHECK_FALSE (column.valueArea().isEmpty());
    CHECK (column.tagArea().isEmpty());
}
