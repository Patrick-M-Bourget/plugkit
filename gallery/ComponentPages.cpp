#include "PageBuilders.h"

#include "plugkit/ui/DetectorActions.h"
#include "plugkit/ui/EditHistory.h"
#include "plugkit/ui/FooterSelector.h"
#include "plugkit/ui/OutputReadout.h"
#include "plugkit/ui/TimeEffectActions.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Icons.h"
#include "plugkit/ui/staple/controls/ArcSlider.h"
#include "plugkit/ui/staple/controls/HeroControl.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/KnobSideButtons.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"
#include "plugkit/ui/staple/controls/PillButton.h"
#include "plugkit/ui/staple/controls/PowerToggle.h"
#include "plugkit/ui/staple/controls/RangeRing.h"
#include "plugkit/ui/staple/controls/SectionIcons.h"
#include "plugkit/ui/staple/controls/SectionTab.h"
#include "plugkit/ui/staple/controls/SegmentedSwitch.h"
#include "plugkit/ui/staple/controls/SplitReadout.h"
#include "plugkit/ui/staple/controls/TapLabel.h"
#include "plugkit/ui/staple/controls/ViewSelector.h"
#include "plugkit/ui/staple/controls/Wheel.h"

#include <cmath>

namespace gallery::catalogue
{
juce::String milliseconds (double v) { return juce::String (juce::roundToInt (v)) + " ms"; }

// Tokens -----------------------------------------------------------------------------------------------------------

struct Swatch
{
    const char* name;
    juce::Colour colour;
};

void swatches (PageContext& page, const juce::String& title, const juce::String& note, std::vector<Swatch> list)
{
    constexpr int columns = 4, cellWidth = 118, cellHeight = 58;
    const int rows = (static_cast<int> (list.size()) + columns - 1) / columns;
    auto& s = page.add (title, "ui/plugkit/ui/staple/Tokens.h  staple::tokens::colour", note, columns * cellWidth, rows * cellHeight);
    auto& painted = s.make<Painted> ([list] (juce::Graphics& g, juce::Rectangle<int>) {
        for (size_t i = 0; i < list.size(); ++i)
        {
            const auto cell = juce::Rectangle<int> (static_cast<int> (i % columns) * cellWidth, static_cast<int> (i / columns) * cellHeight, cellWidth, cellHeight)
                                  .reduced (3)
                                  .toFloat();
            auto chip = cell.withHeight (28.0f);
            // A checkerboard under translucent colours, so their alpha shows.
            if (! list[i].colour.isOpaque())
            {
                g.setColour (juce::Colour (0xFF2A2C31));
                g.fillRoundedRectangle (chip, t::size::r1);
                g.saveState();
                g.reduceClipRegion (chip.toNearestInt());
                g.setColour (juce::Colour (0xFF15161A));
                for (int y = 0; y < 4; ++y)
                    for (int x = 0; x < 16; ++x)
                        if ((x + y) % 2 == 0)
                            g.fillRect (chip.getX() + x * 7.0f, chip.getY() + y * 7.0f, 7.0f, 7.0f);
                g.restoreState();
            }
            g.setColour (list[i].colour);
            g.fillRoundedRectangle (chip, t::size::r1);
            g.setColour (colour::line2);
            g.drawRoundedRectangle (chip.reduced (0.5f), t::size::r1, 1.0f);
            g.setColour (colour::text2);
            g.setFont (staple::font (t::size::fs2, staple::Weight::medium));
            g.drawText (list[i].name, cell.withTrimmedTop (30.0f).withHeight (13.0f), juce::Justification::centredLeft);
            g.setColour (colour::text4);
            g.setFont (staple::font (t::size::fs1));
            g.drawText ("#" + list[i].colour.toDisplayString (true), cell.withTrimmedTop (43.0f).withHeight (12.0f), juce::Justification::centredLeft);
        }
    });
    s.place (painted, s.stageBounds());
    s.setFixed (true);
}

void tokensPage (PageContext& page)
{
    swatches (page, "Ground, surfaces and fills", "The window's ground and what sits on it; fills are white at low alpha.",
              { { "bg0", colour::bg0 }, { "surface1", colour::surface1 }, { "raised", colour::raised }, { "menu", colour::menu },
                { "fill1", colour::fill1 }, { "fill2", colour::fill2 }, { "fill3", colour::fill3 }, { "tabFill", colour::tabFill } });
    swatches (page, "Text and lines", "text1 for values and names, down to text4 for captions; lines for edges and hairlines.",
              { { "text1", colour::text1 }, { "text2", colour::text2 }, { "text3", colour::text3 }, { "text4", colour::text4 },
                { "line1", colour::line1 }, { "line2", colour::line2 }, { "line3", colour::line3 }, { "focus", colour::focus } });
    swatches (page, "Accents and states", "curveMain is the suite's amber; the others mark a meaning (sidechain, range, live, off, freeze).",
              { { "curveMain", colour::curveMain }, { "curveMainDeep", colour::curveMainDeep }, { "anSc", colour::anSc }, { "dynRange", colour::dynRange },
                { "dynLive", colour::dynLive }, { "stateOff", colour::stateOff }, { "freeze", colour::freeze }, { "loudnessLine", colour::loudnessLine } });
    swatches (page, "Meters and Stereo Placement", "Meter bars run meter1 to meter3, then meterClip; each Placement has its colour.",
              { { "meter1", colour::meter1 }, { "meter2", colour::meter2 }, { "meter3", colour::meter3 }, { "meterClip", colour::meterClip },
                { "placeStereo", colour::placeStereo }, { "placeLeft", colour::placeLeft }, { "placeRight", colour::placeRight }, { "placeMid", colour::placeMid },
                { "placeSide", colour::placeSide } });
    swatches (page, "Refined look", "The face and readout share a surface. Change the accent for the rim and the ink for the value.",
              { { "structure", colour::structure }, { "structureLit", colour::structureLit }, { "structureLine", colour::structureLine },
                { "refinedFaceTop", colour::refinedFaceTop }, { "refinedLabel", colour::refinedLabel }, { "refinedRing", colour::refinedRing },
                { "refinedFaceMid", colour::refinedFaceMid }, { "refinedFaceEdge", colour::refinedFaceEdge } });

    {
        auto& s = page.add ("Type", "ui/plugkit/ui/staple/Fonts.h  staple::font, tokens::size::fs1..fs5",
                            "Manrope only, bundled; tabular figures so numbers keep their width.", 472, 236);
        auto& painted = s.make<Painted> ([] (juce::Graphics& g, juce::Rectangle<int> area) {
            struct Row
            {
                const char* name;
                juce::Font font;
                juce::String sample;
                juce::Colour colour;
            };
            const std::vector<Row> rows {
                { "fs5 16 bold", staple::font (t::size::fs5, staple::Weight::bold), "Decay 2.40 s", colour::text1 },
                { "fs4 13 semibold", staple::font (t::size::fs4, staple::Weight::semiBold), "Threshold -32.0 dB", colour::text1 },
                { "fs3 12 medium", staple::font (t::size::fs3, staple::Weight::medium), "Output Gain +3.0 dB", colour::text2 },
                { "fs2 11 regular", staple::font (t::size::fs2), "Drag the ring for Hysteresis", colour::text2 },
                { "fs1 10 regular", staple::font (t::size::fs1), "20  50  100  200  500  1k  2k  5k  10k", colour::text3 },
                { "sectionTitleFont", staple::sectionTitleFont(), "DUCK & GATE", colour::text2 },
                { "captionFont", staple::captionFont(), "TONE", colour::curveMain },
                { "readoutHeroValueFont", staple::readoutHeroValueFont(), "379.1 ms", colour::text1 },
            };
            auto r = area;
            for (const auto& row : rows)
            {
                auto line = r.removeFromTop (29);
                g.setColour (colour::text4);
                g.setFont (staple::font (t::size::fs1));
                g.drawText (row.name, line.removeFromLeft (150), juce::Justification::centredLeft);
                g.setColour (row.colour);
                g.setFont (row.font);
                g.drawText (row.sample, line, juce::Justification::centredLeft);
            }
        });
        s.place (painted, s.stageBounds());
        s.setFixed (true);
    }
    {
        auto& s = page.add ("Radii and spacing", "ui/plugkit/ui/staple/Tokens.h  tokens::size, tokens::layout",
                            "r1 4, r2 6, r3 10; padding 14, gap 12; header 52, footer 44, meter 40 px.", 472, 120);
        auto& painted = s.make<Painted> ([] (juce::Graphics& g, juce::Rectangle<int> area) {
            int x = area.getX();
            for (const auto& [name, radius] : { std::pair { "r1", t::size::r1 }, std::pair { "r2", t::size::r2 }, std::pair { "r3", t::size::r3 } })
            {
                const juce::Rectangle<float> box (static_cast<float> (x), 4.0f, 64.0f, 64.0f);
                g.setColour (colour::fill2);
                g.fillRoundedRectangle (box, radius);
                g.setColour (colour::line3);
                g.drawRoundedRectangle (box.reduced (0.5f), radius, 1.0f);
                g.setColour (colour::text2);
                g.setFont (staple::font (t::size::fs2, staple::Weight::medium));
                g.drawText (juce::String (name) + "  " + juce::String (juce::roundToInt (radius)) + " px", juce::Rectangle<int> (x, 76, 80, 14),
                            juce::Justification::centredLeft);
                x += 90;
            }
            for (const auto& [name, size] : { std::pair { "padding", t::layout::outerPadding }, std::pair { "gap", t::layout::gap },
                                             std::pair { "groupGap", t::layout::groupGap } })
            {
                g.setColour (colour::curveMain.withAlpha (0.5f));
                g.fillRect (x, 30, size, 12);
                g.setColour (colour::text2);
                g.setFont (staple::font (t::size::fs2, staple::Weight::medium));
                g.drawText (juce::String (name), juce::Rectangle<int> (x, 76, 70, 14), juce::Justification::centredLeft);
                g.setColour (colour::text4);
                g.drawText (juce::String (size) + " px", juce::Rectangle<int> (x, 92, 70, 14), juce::Justification::centredLeft);
                x += 56;
            }
        });
        s.place (painted, s.stageBounds());
        s.setFixed (true);
    }
}

void configureIconExample (staple::IconButton& button, staple::Icon icon)
{
    if (icon == staple::Icon::freeze)
        plugkit::ui::TimeEffectView::configureFreeze (button, "Holds the current sound.");
    else if (icon == staple::Icon::note)
        plugkit::ui::timeEffect::configureSync (button);
    else
    {
        button.setClickingTogglesState (true);
        button.setLitColour (colour::curveMain);
    }
}

void iconsPage (PageContext& page)
{
    constexpr int columns = 8, cellWidth = 118, cellHeight = 62;
    const int rows = (staple::numIcons + columns - 1) / columns;
    auto& s = page.add ("Every icon", "ui/plugkit/ui/staple/Icons.h  staple::Icon, drawIcon",
                        "16 px grid, 1.5 px round strokes. Toggles over a knob are icons, never text pills (Pat, Dec 2026).",
                        columns * cellWidth, rows * cellHeight);
    auto& painted = s.make<Painted> ([] (juce::Graphics& g, juce::Rectangle<int>) {
        for (int i = 0; i < staple::numIcons; ++i)
        {
            const auto icon = static_cast<staple::Icon> (i);
            const auto cell = juce::Rectangle<int> ((i % columns) * cellWidth, (i / columns) * cellHeight, cellWidth, cellHeight).reduced (3);
            g.setColour (colour::fill1);
            g.fillRoundedRectangle (cell.toFloat(), t::size::r2);
            const auto glyph = cell.withHeight (36).withSizeKeepingCentre (20, 20).translated (0, 4).toFloat();
            if (icon == staple::Icon::star || icon == staple::Icon::dynamicRangeHandleUp || icon == staple::Icon::dynamicRangeHandleDown)
                staple::fillIcon (g, icon, glyph, colour::text1);
            else
                staple::drawIcon (g, icon, glyph, colour::text1);
            g.setColour (colour::text3);
            g.setFont (staple::font (t::size::fs1));
            g.drawText (staple::nameOf (icon), cell.withTrimmedTop (38), juce::Justification::centred);
        }
    });
    s.place (painted, s.stageBounds());
    s.setFixed (true);

    auto& buttons = page.add ("Icon button states", controls + "IconButton.h",
                              "Click Delta to latch. Hold Key Listen with the mouse or Space. Tap Freeze to latch or hold for a temporary freeze. Restart resets the row. Silent study.", 480, 60);
    using staple::Icon;
    constexpr int cell = 80, side = 24;
    auto& labels = buttons.make<Painted> ([] (juce::Graphics& g, juce::Rectangle<int> bounds) {
        g.setColour (colour::text3);
        g.setFont (staple::font (t::size::fs1));
        for (const auto* name : { "Delta", "Key Listen", "Freeze", "Restart", "Power", "Disabled" })
            g.drawText (name, bounds.removeFromLeft (cell), juce::Justification::centred);
    });
    buttons.place (labels, buttons.stageBounds().removeFromBottom (20));
    const auto reset = [&buttons] {
        for (auto* component : buttons.stage().getChildren())
            if (auto* item = dynamic_cast<staple::IconButton*> (component))
                item->setToggleState (item->getIcon() == Icon::power, juce::dontSendNotification);
    };
    int x = (cell - side) / 2;
    for (auto icon : { Icon::delta, Icon::headphones, Icon::freeze, Icon::restart, Icon::power, Icon::note })
    {
        auto& button = buttons.make<staple::IconButton> (staple::nameOf (icon), icon);
        if (icon == Icon::headphones) button.setName ("Key Listen");
        if (icon == Icon::note) button.setName ("Sync");
        button.setTitle (button.getName());
        if (icon == Icon::headphones)
            plugkit::ui::detector::configureAudition (button, [] (bool) {}, "Hold with the mouse or Space to preview the listening state.");
        else if (icon == Icon::restart)
            button.onClick = reset;
        else
            configureIconExample (button, icon);
        button.setOffLook (icon == Icon::power);
        button.setEnabled (icon != Icon::note);
        buttons.place (button, { x, 8, side, side });
        if (icon == Icon::delta) buttons.setHoverTarget (button);
        x += cell;
    }
    reset();
}

// Knobs ------------------------------------------------------------------------------------------------------------

void knobsPage (PageContext& page)
{
    {
        auto& s = page.add ("Knob sizes", controls + "Knob.h  staple::Knob",
                            "The one rotary under every control: small 30, Q 50, Gain 66, hero 120 px.", 420, 150);
        int x = 0;
        for (const float d : { t::knob::small, t::knob::q, t::knob::gain, t::knob::hero })
        {
            auto& k = s.make<staple::Knob> (d, "Knob");
            refine (k, staple::Icon::duck);
            k.setRange (0.0, 1.0);
            k.setValue (0.7, juce::dontSendNotification);
            const int size = k.getIdealSize();
            s.place (k, { x, 75 - size / 2, size, size });
            x += size + 10;
        }
    }
    {
        auto& s = page.add ("Bipolar and origin", controls + "Knob.h  setBipolar, setArcOrigin",
                            "Gain fills from 12 o'clock; Output Gain fills from 0 dB on a skewed range.", 220, 150);
        auto& gain = s.make<staple::Knob> (t::knob::gain, "Gain");
        refine (gain, staple::Icon::inflate);
        gain.setRange (-30.0, 30.0);
        gain.setValue (-11.4, juce::dontSendNotification);
        gain.setBipolar (true);
        auto& output = s.make<staple::Knob> (refined::small, "Output Gain");
        auto& trim = page.parameter ("output_gain");
        s.make<Attachment> (trim, output);
        output.setLook (staple::Knob::Look::refined);
        output.setNumericFace ([] (double db) { return plugkit::ui::outputReadoutText (db, plugkit::ui::outputGainSilentDb); });
        output.setArrowSteps (1.0, 0.1);
        output.describe (trim);
        output.setArcOrigin (0.0);
        s.place (gain, juce::Rectangle<int> (gain.getIdealSize(), gain.getIdealSize()).withCentre ({ 55, 75 }));
        s.place (output, juce::Rectangle<int> (output.getIdealSize(), output.getIdealSize()).withCentre ({ 160, 75 }));
    }
    {
        auto& s = page.add ("LabelledKnob", controls + "LabelledKnob.h",
                            "A small knob on a parameter, its name under it; the value shows in the Knob Readout on hover.", 260, 110);
        int x = 0;
        for (auto [id, name, icon] : { std::tuple { "attack", "Attack", staple::Icon::attack },
                                       std::tuple { "release", "Release", staple::Icon::release },
                                       std::tuple { "range", "Range", staple::Icon::distance } })
        {
            auto& k = s.make<staple::LabelledKnob> (page.parameter (id), name, refined::small);
            k.setLook (staple::Knob::Look::refined, icon);
            s.place (k, { x, 10, 80, k.idealHeight() });
            x += 86;
        }
    }
    {
        auto& s = page.add ("Refined look", controls + "Knob.h  setLook (Knob::Look::refined, glyph)",
                            "Refined proportions: accent rim, end dots, a glyph in the face, UPPERCASE name. Small 56, medium 92.", 330, 150);
        int x = 0;
        for (auto [id, name, icon, d] : { std::tuple { "predelay", "Pre-delay", staple::Icon::predelay, refined::small },
                                          std::tuple { "tone", "Tone", staple::Icon::tone, refined::small },
                                          std::tuple { "drive", "Character", staple::Icon::character, refined::medium } })
        {
            auto& k = s.make<staple::LabelledKnob> (page.parameter (id), name, d);
            k.setLook (staple::Knob::Look::refined, icon);
            const int w = std::max (k.knob().getIdealSize(), 76);
            s.place (k, { x, 140 - k.idealHeight(), w, k.idealHeight() });
            x += w + 14;
        }
    }
    {
        auto& s = page.add ("HeroControl with a ring and top icons", controls + "HeroControl.h  setTopIcons, addRing, setEnds",
                            "The multi-function knob: Threshold in the centre, Hysteresis on its ring, Tap and Sync at the upper corners.", 220, 240);
        auto& hero = s.make<staple::HeroControl> ("Threshold", "When it opens", t::knob::hero);
        s.make<Attachment> (page.parameter ("threshold"), hero.knob());
        refine (hero.knob(), staple::Icon::duck);
        hero.setValueText ("-32.0 dB");
        hero.setEnds ("Tight", "Natural");
        auto& sync = s.make<staple::IconButton> ("Sync", staple::Icon::note);
        auto& tap = s.make<staple::IconButton> ("Tap", staple::Icon::tap);
        plugkit::ui::timeEffect::configureSync (sync);
        sync.setToggleState (true, juce::dontSendNotification);
        hero.setTopIcons ({ &tap, &sync });
        auto& ring = s.make<staple::ParameterRing> (hero.knob(), page.parameter ("hysteresis"), staple::ParameterRing::Fill::fromStart);
        ring.setStyle (staple::ParameterRing::Style::hairline);
        hero.addRing (ring);
        s.place (hero, { 10, 0, 200, hero.idealHeight() });
        s.setHoverTarget (hero.knob());
    }
    {
        auto& s = page.add ("ParameterRing fills", controls + "ParameterRing.h  Fill, setStyle",
                            "Width starts at the left end of the arc. Pitch starts at the centre and moves either way.", 280, 140);
        int x = 0;
        // Show the bipolar arc at rest instead of only its centre dot.
        auto& pitch = page.parameter ("pitch");
        pitch.setValueNotifyingHost (pitch.convertTo0to1 (-5.0f));
        using Fill = staple::ParameterRing::Fill;
        for (auto [id, name, outer, fill, icon] : {
                 std::tuple { "mix", "Mix", "width", Fill::fromStart, staple::Icon::mix },
                 std::tuple { "feedback", "Feedback", "pitch", Fill::fromCentre, staple::Icon::restart } })
        {
            auto& k = s.make<staple::LabelledKnob> (page.parameter (id), name, refined::small);
            k.setLook (staple::Knob::Look::refined, icon);
            auto& ring = s.make<staple::ParameterRing> (k.knob(), page.parameter (outer), fill);
            ring.setStyle (staple::ParameterRing::Style::hairline);
            if (x == 0)
                s.setHoverTarget (k.knob(), { 0, -juce::roundToInt (k.knob().getFaceRadius() + refined::ringOffset) });
            constexpr int w = 140;
            s.place (k, { x, 125 - k.idealHeight(), w, k.idealHeight() });
            s.place (ring, k.getBounds().withSize (k.knob().getWidth(), k.knob().getHeight()) + k.knob().getPosition());
            x += w;
        }
    }
    {
        auto& s = page.add ("RangeRing placements (generic)", controls + "RangeRing.h  setPlacement",
                            "See eq1 for signed ranges and comp1 for meter rings. Here the face moves a threshold. Drag the outer ring to change the span. Each example starts at -40 dB with a 12 dB span.", 510, 178);
        int x = 0;
        for (auto placement : { staple::RangeRing::Placement::fromValue, staple::RangeRing::Placement::belowValue,
                                staple::RangeRing::Placement::centredOnValue })
        {
            auto& k = s.make<staple::Knob> (t::knob::gain, "Threshold");
            refine (k, staple::Icon::duck);
            k.setRange (-80.0, 0.0);
            k.setValue (-40.0, juce::dontSendNotification);
            auto& ring = s.make<staple::RangeRing> (k, "Range");
            ring.setRange (0.0, 24.0, 0.5);
            ring.setValue (12.0, juce::dontSendNotification);
            ring.setPlacement (placement);
            ring.setActive (true);
            const int size = k.getIdealSize();
            s.place (k, { x + 85 - size / 2, 56 - size / 2, size, size });
            s.place (ring, k.getBounds());
            if (x == 0)
                s.setHoverTarget (k, { 0, -juce::roundToInt (k.getFaceRadius() + t::knob::ringOffset) });
            using Placement = staple::RangeRing::Placement;
            auto& values = s.make<Painted> ([&k, &ring, placement] (juce::Graphics& g, juce::Rectangle<int> area) {
                const auto name = placement == Placement::fromValue ? "ABOVE" : placement == Placement::belowValue ? "BELOW" : "CENTRED";
                g.setFont (staple::font (staple::tokens::size::fs1, staple::Weight::medium).withExtraKerningFactor (refined::labelTracking));
                g.setColour (colour::refinedLabel);
                g.drawText (name, area.removeFromTop (18), juce::Justification::centred);
                g.setFont (staple::readoutLabelFont());
                g.setColour (staple::LookAndFeel::ink (k, colour::curveMain));
                g.drawText ("Threshold  " + juce::String (k.getValue(), 1) + " dB", area.removeFromTop (18), juce::Justification::centred);
                g.setColour (staple::LookAndFeel::accent (k, colour::dynRange).interpolatedWith (colour::text1, 0.35f));
                g.drawText ("Span  " + juce::String (ring.getValue(), 1) + " dB", area.removeFromTop (18), juce::Justification::centred);
            });
            s.place (values, { x, 115, 170, 58 });
            k.onValueChange = ring.onValueChange = [target = juce::Component::SafePointer<Painted> (&values)] {
                if (target != nullptr)
                    target->repaint();
            };
            x += 170;
        }
    }
}

// Wheel ------------------------------------------------------------------------------------------------------------

void wheelExamples (PageContext& page)
{
    {
        auto& s = page.add ("Wheel   /   Value in the face", controls + "Wheel.h", "A Wheel wraps a Knob with a value and label. Add a satellite or dots only when another setting belongs here.", 220, 240);
        auto& wheel = s.make<staple::Wheel> (page.parameter ("feedback"), "Feedback", refined::wheel, percent);
        wheel.setLook (staple::Knob::Look::refined);
        s.place (wheel, juce::Rectangle<int> (wheel.idealWidth(), wheel.idealHeight()).withCentre ({ 110, 120 }));
        s.setHoverTarget (wheel.knob());
    }
    {
        auto& s = page.add ("Wheel   /   Face power", controls + "Wheel.h + PowerToggle.h",
                            "Click the power symbol or press Space to switch Denoise. Drag the value to adjust Amount. Switching off keeps your setting.", 250, 240);
        auto& wheel = s.make<staple::Wheel> (page.parameter ("wheel_amount"), "Amount", refined::wheelCompact, percent);
        wheel.setLook (staple::Knob::Look::refined);
        s.make<staple::PowerToggleAttachment> (wheel.knob(), page.parameter ("wheel_power"));
        s.place (wheel, juce::Rectangle<int> (wheel.idealWidth(), wheel.idealHeight()).withCentre ({ 125, 120 }));
        s.setHoverTarget (wheel.knob());
    }
    {
        auto& s = page.add ("Wheel   /   Satellite and dots", controls + "Wheel.h  setSatellite, setChoiceDots, setLook (refined)",
                            "Turn the main Knob for Decay, the smaller one for Size, or click a dot for Space. Reverb1 also lets you drag between spaces.", 300, 270);
        auto& wheel = s.make<staple::Wheel> (page.parameter ("decay"), "Decay", refined::wheel, [] (double v) { return plugkit::ui::valueText::decay (v, 20.0); });
        wheel.setSatellite (page.parameter ("size"), "Size", percent);
        wheel.setChoiceDots (page.parameter ("space"));
        wheel.setLook (staple::Knob::Look::refined);
        s.place (wheel, juce::Rectangle<int> (wheel.idealWidth(), wheel.idealHeight()).withCentre ({ 150, 135 }));
        s.setHoverTarget (wheel.knob());
    }
    {
        auto& s = page.add ("Wheel   /   Corner actions", controls + "Wheel.h  setCornerIcon, setNameComponent; SplitReadout.h",
                            "Four optional positions around one Knob. Delay1 uses the lower two for Tap tempo and Sync. Try the split values below.", 280, 260);
        auto& wheel = s.make<staple::Wheel> (page.parameter ("predelay"), "Delay", refined::wheel);
        wheel.setLook (staple::Knob::Look::refined);
        int corner = 0;
        for (auto [name, icon] : { std::pair { "Freeze", staple::Icon::freeze }, std::pair { "Sync", staple::Icon::note },
                                   std::pair { "Ping-Pong", staple::Icon::next }, std::pair { "Mode", staple::Icon::restart } })
        {
            auto& b = s.make<staple::IconButton> (name, icon);
            configureIconExample (b, icon);
            const staple::Wheel::Corner corners[] { staple::Wheel::Corner::upperLeft, staple::Wheel::Corner::upperRight,
                                                     staple::Wheel::Corner::lowerLeft, staple::Wheel::Corner::lowerRight };
            wheel.setCornerIcon (corners[corner++], &b);
        }
        auto& split = s.make<staple::SplitReadout> ("Delay");
        split.setSide (true, &page.parameter ("predelay"), milliseconds);
        split.setSide (false, &page.parameter ("hold"), milliseconds);
        wheel.setNameComponent (&split, 18);
        s.place (wheel, juce::Rectangle<int> (wheel.idealWidth(), wheel.idealHeight()).withCentre ({ 140, 130 }));
        s.setHoverTarget (wheel.knob());
    }
    {
        auto& s = page.add ("ArcSlider beside a knob", controls + "ArcSlider.h  Width",
                            "A thin arc round part of a knob, for a second setting (Width beside Wet), with words at its ends.", 220, 180);
        auto& wet = s.make<staple::LabelledKnob> (page.parameter ("mix"), "Wet", refined::small);
        wet.setLook (staple::Knob::Look::refined, staple::Icon::mix);
        wet.knob().setEndDotsVisible (false);
        wet.setLabelGap (10);
        s.place (wet, juce::Rectangle<int> (wet.knob().getIdealSize(), wet.idealHeight()).withCentre ({ 110, 96 }));
        auto& width = s.make<staple::ArcSlider> (43.0f, 239.0f, 301.0f, "Width");
        auto& marks = s.make<Painted> ([] (juce::Graphics& g, juce::Rectangle<int> bounds) {
            g.setColour (colour::refinedLabel);
            g.setFont (staple::font (staple::tokens::size::fs1, staple::Weight::medium).withExtraKerningFactor (0.05f));
            g.drawText ("STEREO", bounds.removeFromTop (16), juce::Justification::centredRight);
            g.drawText ("MONO", bounds.removeFromBottom (16), juce::Justification::centredRight);
        });
        const auto hub = wet.getPosition() + wet.knob().getBounds().getCentre();
        s.place (marks, { hub.x - 100, hub.y - 36, 54, 72 });
        s.make<Attachment> (page.parameter ("width"), width);
        s.place (width, juce::Rectangle<int> (width.idealSize(), width.idealSize()).withCentre (wet.getPosition() + wet.knob().getBounds().getCentre()));
        s.setHoverTarget (width);
    }
    {
        auto& s = page.add ("Power in the face, and end labels", controls + "Knob.h  setPowerToggle, setEndLabels",
                            "A section's power drawn in its knob's face (on, off), and words or icons at the sweep's ends.", 300, 160);
        int x = 20;
        for (auto [id, name, on, low, high] : { std::tuple { "drive", "Drive", true, "0%", "100" }, std::tuple { "pitch", "Pitch", false, "-12", "+12" } })
        {
            auto& k = s.make<staple::LabelledKnob> (page.parameter (id), name, refined::small);
            k.setLook (staple::Knob::Look::refined);
            k.knob().setEndLabels ({ low }, { high });
            auto& state = s.keep (std::make_shared<bool> (on));
            k.knob().setPowerToggle ([&state] { return state; }, [&state] (bool b) { state = b; });
            s.place (k, { x, 20, k.knob().getIdealSize(), k.idealHeight() });
            x += 140;
        }
    }
    {
        auto& s = page.add ("KnobSideButtons", controls + "KnobSideButtons.h  attach, place",
                            "Two optional icon toggles at the base of a knob.", 180, 120);
        auto& feedback = s.make<staple::LabelledKnob> (page.parameter ("feedback"), "Feedback", refined::small);
        feedback.setLook (staple::Knob::Look::refined, staple::Icon::restart);
        s.place (feedback, { 40, 10, feedback.knob().getIdealSize() + 40, feedback.idealHeight() });
        auto& sides = s.make<staple::KnobSideButtons> ("Invert Left", "Invert Right");
        sides.attach (page.parameter ("invert_left"), page.parameter ("invert_right"));
        feedback.addAndMakeVisible (sides.left());
        feedback.addAndMakeVisible (sides.right());
        sides.place (feedback.knob());
        s.setHoverTarget (feedback.knob());
    }
    {
        auto& s = page.add ("TapLabel", controls + "TapLabel.h  tapAt",
                            "A name that taps a tempo: click it in time and it sets the time, flashing on each tap.", 160, 60);
        auto& label = s.make<staple::TapLabel> ("Delay");
        s.place (label, { 30, 18, 100, 24 });
    }
}

// Switches and tabs ------------------------------------------------------------------------------------------------

void switchesPage (PageContext& page)
{
    {
        auto& s = page.add ("View navigation", controls + "SegmentedSwitch.h  +  ViewSelector.h",
                            "Choose a view with the tabs, then step through the same views with the arrows or menu below. These choices leave the sound alone.", 390, 100);
        auto& selector = s.make<staple::ViewSelector> ("Display view");
        selector.setChoices ({ "Tail", "Room", "Field", "Frequency" });
        selector.setNavigationEnabled (true);
        auto& tabs = s.make<staple::SegmentedSwitch> ("Display tabs", selector.getChoices(),
                                                      [&selector] (int index) { selector.setCurrent (index); });
        selector.onChange = [&tabs] (int index) { tabs.setChosen (index); };
        s.place (tabs, { (390 - tabs.idealWidth()) / 2, 8, tabs.idealWidth(), tabs.height });
        s.place (selector, { 71, 52, 248, 36 });
        s.setHoverTarget (tabs.segment (1));
    }
    {
        auto& s = page.add ("Parameter choices", controls + "SegmentedSwitch.h  +  ChoiceChip.h",
                            "Change Space with the switch or dropdown. Both edit the same parameter. Use the menu or press Up and Down on the value.", 390, 100);
        auto& space = page.parameter ("space");
        auto& sw = s.make<staple::SegmentedSwitch> (space);
        sw.setRefined (true);
        auto& history = s.make<plugkit::ui::EditHistory> (page.processor);
        auto& menu = s.make<plugkit::ui::FooterSelector> (space, history, "Space");
        s.place (sw, { (390 - sw.idealWidth()) / 2, 8, sw.idealWidth(), sw.height });
        s.place (menu, { (390 - menu.getIdealWidth()) / 2, 56, menu.getIdealWidth(), sw.height });
        s.setHoverTarget (menu.chip());
    }
    {
        auto& s = page.add ("SectionTab", controls + "SectionTab.h  setToggle, setIcon, setOpener",
                            "Sync toggles directly. Gate opens a drawer. Its power switch lives inside.", 470, 44);
        auto& syncOff = s.make<staple::SectionTab> ("Sync");
        auto& syncOn = s.make<staple::SectionTab> ("Sync");
        syncOff.setIcon (staple::Icon::note);
        syncOn.setIcon (staple::Icon::note);
        syncOff.face().setClickingTogglesState (true);
        syncOn.face().setClickingTogglesState (true);
        syncOn.face().setToggleState (true, juce::dontSendNotification);
        auto& closed = s.make<staple::SectionTab> ("Gate");
        auto& open = s.make<staple::SectionTab> ("Gate");
        for (auto* tab : { &closed, &open })
        {
            tab->setOpener ([] (bool) {});
        }
        open.setOpen (true);
        int x = 0;
        for (auto* tab : { &syncOff, &syncOn, &closed, &open })
        {
            s.place (*tab, { x, 10, tab->idealWidth(), staple::SectionTab::idealHeight() });
            x += tab->idealWidth() + 14;
        }
    }
    {
        auto& s = page.add ("PillButton", controls + "PillButton.h  setCompact (Icon)",
                            "Two text toggles and a compact toggle with an icon beside its label.", 300, 44);
        auto& off = s.make<staple::PillButton> ("Analyzer");
        auto& on = s.make<staple::PillButton> ("Follow");
        on.setToggleState (true, juce::dontSendNotification);
        auto& compact = s.make<staple::PillButton> ("Peak Hold");
        compact.setCompact (staple::Icon::peakHold);
        for (auto* pill : { &off, &on, &compact })
            pill->setClickingTogglesState (true);
        s.place (off, { 0, 10, off.idealWidth(), 24 });
        s.place (on, { off.idealWidth() + 12, 10, on.idealWidth(), 24 });
        s.place (compact, { off.idealWidth() + on.idealWidth() + 24, 10, compact.idealWidth(), 24 });
    }
    {
        auto& s = page.add ("SectionIcons over a knob", controls + "SectionIcons.h  attachBypass, setCard",
                            "X, power and the open arrow over the knob heading a section, shown while the section does something.", 200, 130);
        auto& icons = s.make<staple::SectionIcons> ("Dynamics");
        icons.isOn = [] { return true; };
        icons.attachBypass (page.parameter ("bypass"));
        auto& knob = s.make<staple::LabelledKnob> (page.parameter ("threshold"), "Duck", refined::small);
        knob.setLook (staple::Knob::Look::refined, staple::Icon::duck);
        s.place (icons, juce::Rectangle<int> (staple::SectionIcons::idealWidth(), staple::SectionIcons::height).withCentre ({ 100, 18 }));
        s.place (knob, juce::Rectangle<int> (80, knob.idealHeight()).withCentre ({ 100, 32 + knob.idealHeight() / 2 }));
        icons.refresh();
        s.setHoverTarget (icons.powerButton());
    }
}

void tooltipsPage (PageContext& page)
{
    {
        auto& s = page.add ("Knob readouts and help", "KnobTooltip.h  +  HelpStrip.h",
                            "Hover a knob for its value and read the explanation below. Double-click the value to type. Use the chevron to hide or show help.", 528, 174);
        auto& bar = s.make<plugkit::ui::HelpStrip> (s.stage());
        int x = 64;
        for (auto [id, name, icon, hint] : {
                 std::tuple { "mix", "Mix", staple::Icon::mix, "Blend the dry and processed signals." },
                 std::tuple { "pre_delay_ms", "Pre-delay", staple::Icon::predelay, "Set the delay before the reverb begins." },
                 std::tuple { "distance", "Distance", staple::Icon::distance, "Move the source nearer or farther away." } })
        {
            auto& dial = s.make<staple::LabelledKnob> (page.parameter (id), name, refined::small);
            dial.setLook (staple::Knob::Look::refined, icon);
            dial.setHint (hint);
            s.place (dial, { x, 18, 100, dial.idealHeight() });
            if (x == 64)
            {
                bar.showHelpOf (&dial.knob());
                s.setHoverTarget (dial.knob());
            }
            x += 150;
        }
        s.place (bar, s.stageBounds().removeFromBottom (bar.idealHeight()));
        bar.onToggle = [&bar, &s] (bool) { bar.setBounds (s.stageBounds().removeFromBottom (bar.idealHeight())); };
    }
}
} // namespace gallery::catalogue
