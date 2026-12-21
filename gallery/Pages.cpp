#include "plugkit/ui/CompressorControls.h"
#include "plugkit/ui/DelayControls.h"
#include "plugkit/ui/WetGateBinding.h"
#include "plugkit/ui/staple/controls/Popover.h"
#include "plugkit/ui/staple/controls/ChoiceChip.h"
#include "ReverbPreview.h"
#include "plugkit/Gate.h"
#include "plugkit/ui/staple/controls/ControlStrip.h"
#include "plugkit/ui/MeterLabel.h"
#include "DelayPreview.h"
#include "plugkit/ui/SetTogether.h"
#include "EqPreview.h"
#include "plugkit/GateSource.h"
#include "plugkit/ui/PeakMeter.h"
#include "CompressorPreview.h"
#include "plugkit/ui/staple/controls/CompactRow.h"
#include "plugkit/ui/LoudnessPanel.h"
#include "plugkit/ui/staple/controls/HeroRow.h"
#include "plugkit/ui/staple/controls/FaderColumn.h"
#include "plugkit/ui/staple/controls/DisplayTray.h"
#include "plugkit/ui/TimingResponseInset.h"
// The gallery's pages (Gallery.h): one builder per category, each adding a specimen per piece. A new UI piece gets a
// specimen here in the PR that adds it, on the page of its kind (CLAUDE.md): make it as a plugin would, with the opt-in
// look on, and name its header and what it is for.

#include "Gallery.h"
#if defined (PLUGKIT_GALLERY_EDITORS)
#include "NativeEditors.h"
#endif
#include "EditorPreview.h"
#include "GatePreview.h"
#include "plugkit/ui/staple/controls/DisplayRangeChip.h"
#include "plugkit/ui/staple/controls/Overlay.h"
#include "plugkit/ui/PluginFooter.h"
#include "plugkit/ui/staple/controls/KnobTooltip.h"
#include "plugkit/ui/TransferCurveGraph.h"
#include "plugkit/TwoStageLimiter.h"
#include "plugkit/ui/LimiterDisplay.h"
#include "plugkit/ui/LimiterStrip.h"
#include "plugkit/ui/ReverbVisualizer.h"
#include "plugkit/ui/QualityPopover.h"
#include "plugkit/ui/eq/DetectionRangeBar.h"
#include "plugkit/ui/eq/DynamicsSection.h"
#include "plugkit/ui/AnalyzerPopover.h"
#include "plugkit/ui/NoiseView.h"
#include "plugkit/ui/staple/controls/ParseValue.h"
#include "plugkit/ui/FieldFloor.h"
#include "plugkit/ui/DecayResponse.h"
#include "plugkit/ui/PeakHistoryGraph.h"
#include "plugkit/ui/eq/HoverCard.h"

#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/staple/controls/CyclingRow.h"
#include "plugkit/ui/staple/controls/LinkedDrag.h"
#include "plugkit/ui/staple/controls/RangeBar.h"

#include "plugkit/ui/GainReductionMeter.h"
#include "plugkit/ui/LoopFilterResponse.h"
#include "plugkit/ui/OutputMeter.h"
#include "plugkit/ui/OutputPopover.h"
#include "plugkit/ui/OutputReadout.h"
#include "plugkit/ui/display/GridLayer.h"
#include "plugkit/ui/eq/BandPanel.h"
#include "plugkit/ui/eq/CurvesLayer.h"
#include "plugkit/ui/eq/EqDisplay.h"
#include "plugkit/ui/eq/GhostLayer.h"
#include "plugkit/ui/eq/HandlesLayer.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Icons.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/ArcSlider.h"
#include "plugkit/ui/staple/controls/EnvelopeInset.h"
#include "plugkit/ui/staple/controls/HeroControl.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/Knob.h"
#include "plugkit/ui/staple/controls/KnobSideButtons.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"
#include "plugkit/ui/staple/controls/PillButton.h"
#include "plugkit/ui/staple/controls/RangeRing.h"
#include "plugkit/ui/GateControls.h"
#include "plugkit/ui/TimeEffectActions.h"
#include "plugkit/ui/eq/ShapeIcon.h"
#include "plugkit/ui/staple/controls/LevelRing.h"
#include "plugkit/ui/staple/controls/SectionIcons.h"
#include "plugkit/ui/staple/controls/SectionTab.h"
#include "plugkit/ui/staple/controls/SegmentedSwitch.h"
#include "plugkit/ui/staple/controls/SplitReadout.h"
#include "plugkit/ui/staple/controls/TapLabel.h"
#include "plugkit/ui/staple/controls/TextChip.h"
#include "plugkit/ui/staple/controls/ViewSelector.h"
#include "plugkit/ui/staple/controls/Wheel.h"

#include <cmath>
#include <set>

namespace gallery
{
#if defined (PLUGKIT_GALLERY_COMP1)
void bindCompLearn (juce::Component&, Specimen&, staple::HeroControl&);
#endif

namespace
{

namespace t = staple::tokens;
namespace colour = staple::tokens::colour;
namespace refined = staple::tokens::knob::refined;
using Attachment = juce::SliderParameterAttachment;

const juce::String controls = "ui/plugkit/ui/staple/controls/";

juce::String percent (double v) { return juce::String (juce::roundToInt (v)) + "%"; }
juce::String milliseconds (double v) { return juce::String (juce::roundToInt (v)) + " ms"; }

// A component that paints with a function: swatches, type samples, a painter (LoopFilterResponse).
class Painted final : public juce::Component
{
public:
    explicit Painted (std::function<void (juce::Graphics&, juce::Rectangle<int>)> p) : painter (std::move (p)) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override { painter (g, getLocalBounds()); }

private:
    std::function<void (juce::Graphics&, juce::Rectangle<int>)> painter;
};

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
    swatches (page, "Refined look", "Knob::Look::refined (Pro-R 2 proportions): navy structure, light readout, paler ring value.",
              { { "structure", colour::structure }, { "structureLit", colour::structureLit }, { "structureLine", colour::structureLine },
                { "refinedFaceTop", colour::refinedFaceTop }, { "refinedLabel", colour::refinedLabel }, { "refinedRing", colour::refinedRing },
                { "readoutLight", colour::readoutLight }, { "readoutLightValue", colour::readoutLightValue } });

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

    auto& buttons = page.add ("IconButton", controls + "IconButton.h",
                              "Click to toggle an icon. Hold the snowflake to freeze only while pressed.", 330, 44);
    int x = 0;
    for (auto [icon, lit, off] : { std::tuple { staple::Icon::headphones, false, false }, std::tuple { staple::Icon::note, true, false },
                                   std::tuple { staple::Icon::tap, false, false }, std::tuple { staple::Icon::automatic, true, false },
                                   std::tuple { staple::Icon::freeze, false, false }, std::tuple { staple::Icon::power, false, true },
                                   std::tuple { staple::Icon::mirror, false, false } })
    {
        auto& b = buttons.make<staple::IconButton> (staple::nameOf (icon), icon);
        configureIconExample (b, icon);
        b.setOffLook (off);
        b.setToggleState (lit || off, juce::dontSendNotification);
        buttons.place (b, { x, 9, 26, 26 });
        x += 44;
    }
}

// Knobs ------------------------------------------------------------------------------------------------------------

void refine (staple::Knob& knob, staple::Icon icon)
{
    knob.setLook (staple::Knob::Look::refined);
    knob.setGlyph (icon);
    knob.setArcColour (colour::curveMain);
}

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
        auto& output = s.make<staple::Knob> (64.0f, "Output Gain");
        refine (output, staple::Icon::meter);
        output.setRange (-80.0, 36.0);
        output.setSkewFactorFromMidPoint (0.0);
        output.setArcOrigin (0.0);
        output.setValue (6.0, juce::dontSendNotification);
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

}

// Timeless set -----------------------------------------------------------------------------------------------------

// The simulated product studies share the production header, footer, help and scaling.
constexpr int shellWidth (int width) { return width + 2 * staple::tokens::layout::outerPadding; }
constexpr int shellHeight (int height)
{
    namespace layout = staple::tokens::layout;
    return height + 2 * (layout::outerPadding + layout::gap) + layout::headerHeight + layout::footerHeight
           + plugkit::ui::EditorShell::helpGap + plugkit::ui::HelpStrip::openHeight;
}

using StudyFrame = preview::EditorFrame<preview::PreviewShell>;
StudyFrame& studyFrame (PageContext& page, Specimen& s, const juce::String& name)
{
    auto config = preview::Editor::commonConfig (page.processor);
    config.productName = "PlugKit Gallery " + name;
    if (name == "delay1" || name == "reverb1")
    {
        config.mixParameterId = "mix";
        // Neither plugin restores frozen audio when a preset or session loads.
        config.migrate = [migrate = config.migrate, id = name == "delay1" ? "delay_freeze" : "reverb_freeze"] (juce::ValueTree& state) {
            migrate (state);
            auto freeze = state.getChildWithProperty ("id", id);
            if (freeze.isValid()) freeze.setProperty ("value", 0, nullptr);
        };
    }
    config.window = { { t::layout::editorLargeWidth, t::layout::editorLargeHeight }, { 960, 600 }, { 2560, 1600 } };
    if (name == "gate1")
        config.window.defaultSize = { plugkit::ui::gate::windowWidth, plugkit::ui::gate::windowHeight };
    static constexpr char shortTail[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="decay" value="0.7"/><PARAM id="reverb_sync" value="0"/><PARAM id="pre_delay_ms" value="12"/></plugkit_gallery>)";
    static constexpr char longTail[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="decay" value="5.2"/><PARAM id="reverb_sync" value="0"/><PARAM id="pre_delay_ms" value="95"/></plugkit_gallery>)";
    static constexpr char slap[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="delay_sync" value="1"/><PARAM id="echo_note" value="6"/><PARAM id="feedback" value="15"/></plugkit_gallery>)";
    static constexpr char repeats[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="delay_sync" value="1"/><PARAM id="echo_note" value="10"/><PARAM id="feedback" value="76"/></plugkit_gallery>)";
    static constexpr char gentle[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="gain_scale" value="50"/></plugkit_gallery>)";
    static constexpr char strong[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="gain_scale" value="150"/></plugkit_gallery>)";
    static constexpr char tight[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="threshold" value="-26"/><PARAM id="range" value="48"/></plugkit_gallery>)";
    static constexpr char soft[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="threshold" value="-44"/><PARAM id="range" value="14"/></plugkit_gallery>)";
    if (name == "reverb1")
        config.factoryPresets = { { "Short room", shortTail, sizeof (shortTail) - 1 }, { "Long tail", longTail, sizeof (longTail) - 1 } };
    else if (name == "delay1")
        config.factoryPresets = { { "Slap", slap, sizeof (slap) - 1 }, { "Repeats", repeats, sizeof (repeats) - 1 } };
    else if (name == "eq1")
        config.factoryPresets = { { "Subtle", gentle, sizeof (gentle) - 1 }, { "Strong", strong, sizeof (strong) - 1 } };
    else
        config.factoryPresets = { { "Tight", tight, sizeof (tight) - 1 }, { "Soft", soft, sizeof (soft) - 1 } };
    return s.make<StudyFrame> (page.processor, std::move (config), name);
}

StudyFrame& mountStudy (PageContext& page, Specimen& s, const juce::String& name, preview::StereoOutput* levels = nullptr,
                        staple::WheelDots* styleDots = nullptr)
{
    using namespace plugkit::ui;
    auto& frame = studyFrame (page, s, name);
    auto& p = page.processor;
    OutputPopover::Options outputOptions;
    if (name == "reverb1")
        outputOptions.input = { "input_gain", "input_pan", "Adjust the signal entering the reverb." };
    auto config = PluginFooter::Config::standardOutput (p.parameterState(), "bypass", outputOptions,
                                                       [levels] { return levels ? levels->autoGainDb() : 0.0; });
    auto& footer = s.make<PluginFooter> (p, p.parameterState(), frame.session, std::move (config));
    auto choice = [&] (const char* id, const char* label, const char* help, staple::ChoiceChip::Config options = {}) -> FooterSelector& {
        auto& item = s.make<FooterSelector> (p.parameter (id), frame.session.editHistory(), label, options);
        staple::setHelp (item, help, label);
        footer.addLeft (item);
        return item;
    };
    if (name == "gate1")
    {
        choice ("gate_source", "Source", "Resets timing, Ratio, Knee, Hysteresis and filters. Turns Lookahead off. Keeps Threshold and Depth.", FooterSelector::presetChoice());
        s.make<gate::Character> (p.parameter ("gate_character")).mount (footer);
        choice ("gate_mode", "Mode", "Gate cuts the gaps. Duck turns the sound down while the key plays.");
        choice ("gate_key", "Key", "Trigger from this track or a simulated external sidechain.");
        s.make<gate::Lookahead> (p.parameter ("gate_ahead_on"), p.parameter ("gate_ahead")).mount (footer);
    }
    if (name == "delay1")
    {
        auto& history = frame.session.editHistory();
        auto options = FooterSelector::presetChoice();
        options.choose = [&p, &history] (int index) {
            // Delay1's Style voicings, with the end stops representing disabled filters.
            constexpr float cuts[] { 20, 80, 120, 300 }, tones[] { 20000, 6000, 3500, 3000 };
            auto value = [&p] (const char* id, float plain) {
                auto& parameter = p.parameter (id);
                return NewValue { &parameter, parameter.convertTo0to1 (plain) };
            };
            history.beginTransaction();
            setTogether ({ value ("delay_style", static_cast<float> (index)), value ("lowcut", cuts[index]), value ("delay_tone", tones[index]) });
            history.endTransaction();
        };
        if (styleDots) styleDots->onPick = options.choose;
        auto& style = s.make<FooterSelector> (p.parameter ("delay_style"), history, "Style", options);
        staple::setHelp (style, "Choose the echo character and set Low Cut and Tone together.", "Style");
        footer.addLeft (style);
        choice ("delay_mode", "Stereo", "Use one time, split left and right times or alternate echoes between sides.");
        choice ("delay_change", "Time Change", "Glide to a new time, jump immediately or follow the selected style.");
        auto& start = choice ("delay_start", "Start", "Choose which side plays the first Ping-Pong repeat.");
        s.make<juce::ParameterAttachment> (p.parameter ("delay_mode"), [&start] (float mode) {
            start.setVisible (juce::roundToInt (mode) == 2);
        }).sendInitialUpdate();
    }

    frame.editor.mount (s.stage(), footer);
    s.place (frame, s.stageBounds());
    return frame;
}

staple::HeroControl& heroDial (PageContext& page, Specimen& s, const char* id, const char* name, staple::Icon icon, float diameter = t::knob::gain)
{
    auto& hero = s.make<staple::HeroControl> (name, name, diameter);
    refine (hero.knob(), icon);
    hero.knob().setTitle (name);
    s.make<Attachment> (page.parameter (id), hero.knob());
    return hero;
}

void fitStudy (Specimen& s, StudyFrame& frame, int width, int height)
{
    frame.editor.study.setSize (width, height);
    frame.editor.resized();
    const auto size = frame.session.windowFor (plugkit::ui::Session::View::full).defaultSize;
    s.onFit = [&s, &frame, size] (int available) { s.fitWindow (available, frame.editor, frame, size.x, size.y); };
}

void studyMeter (Specimen& s, int width, int bottom, preview::StereoOutput& levels)
{
    auto& label = s.make<plugkit::ui::MeterLabel> ("Out");
    auto& meter = s.make<plugkit::ui::OutputMeter> (levels);
    s.place (label, {});
    s.place (meter, {});
    label.place (meter, { width - t::layout::meterWidth, 0, t::layout::meterWidth, bottom });
}

// The same production controls are used in the floating panel and the isolated study.
constexpr int timingHeight = 98;
juce::Component& delayTimingRow (PageContext& page, Specimen& s)
{
    using Icon = staple::Icon;
    auto& row = s.make<juce::Component>();
    row.setName ("Delay timing and pitch");
    row.setSize (592, timingHeight);
    auto label = [&] (juce::String name, int x, int y, int width) {
        auto& text = s.make<juce::Label>();
        text.setText (name, juce::dontSendNotification);
        text.setFont (staple::font (staple::tokens::size::fs1, staple::Weight::medium));
        text.setColour (juce::Label::textColourId, colour::refinedLabel);
        text.setJustificationType (juce::Justification::centred);
        text.setInterceptsMouseClicks (false, false);
        row.addAndMakeVisible (text);
        text.setBounds (x, y, width, 16);
    };
    auto button = [&] (int x, int y, const char* id, Icon icon, const char* help) {
        const auto name = page.parameter (id).getName (64);
        auto& b = s.make<staple::IconButton> (name, icon);
        b.setTitle (name);
        b.setClickingTogglesState (true);
        b.setIconSize (14);
        b.setLitColour (colour::curveMain);
        staple::setHelp (b, help, name);
        s.make<juce::ButtonParameterAttachment> (page.parameter (id), b);
        row.addAndMakeVisible (b);
        b.setBounds (x - 11, y - 11, 22, 22);
    };
    auto dial = [&] (int x, const char* id, const char* name, std::optional<Icon> icon, const char* hint,
                     staple::LabelledKnob::Reading format = {}) -> staple::LabelledKnob& {
        auto& k = s.make<staple::LabelledKnob> (page.parameter (id), name, 36.0f, format);
        k.setLook (staple::Knob::Look::refined, icon);
        k.setHint (hint);
        k.setInterceptsMouseClicks (false, true);
        row.addAndMakeVisible (k);
        const int side = k.knob().getIdealSize();
        k.setLabelGap (32 - side / 2);
        k.setBounds (x - 42, 44 - side / 2, 84, k.idealHeight());
        return k;
    };
    auto choice = [&] (int centre, int width, const char* id, const char* name, const char* hint) -> staple::SegmentedSwitch& {
        auto& control = s.make<staple::SegmentedSwitch> (page.parameter (id));
        control.setRefined (true);
        staple::setHelp (control, hint, name);
        row.addAndMakeVisible (control);
        control.setBounds (juce::Rectangle<int> (std::min (width, control.idealWidth()), control.height).withCentre ({ centre, 44 }));
        label (name, centre - width / 2, 73, width);
        return control;
    };
    label ("Motion", 0, 0, 366);
    dial (40, "delay_feel", "Feel", Icon::lookahead, "Push echoes earlier or later by up to 20 ms.").knob().setBipolar (true);
    choice (163, 180, "delay_change", "TIME CHANGE", "Glide toward a new time or jump immediately.");
    auto& start = choice (315, 112, "delay_start", "START", "Choose the first side in Ping-pong.");
    s.make<juce::ParameterAttachment> (page.parameter ("delay_mode"), [&start] (float mode) {
        start.setEnabled (juce::roundToInt (mode) == 2);
    }).sendInitialUpdate();
    label ("Pitch", 382, 0, 48);
    button (444, 9, "delay_mirror", Icon::mirror, "Shift the right echo in the opposite direction.");
    button (469, 9, "delay_loop", Icon::restart, "Apply pitch again on every pass through the loop.");
    auto& pitch = dial (432, "delay_pitch", "Pitch", {}, "Shift the repeats in semitones.",
                        [] (double v) { return plugkit::ui::valueText::semitones (juce::roundToInt (v)); });
    pitch.knob().setBipolar (true);
    pitch.knob().setNumericFace ([&pitch] (double) { return pitch.valueText(); });
    label ("Tone", 498, 0, 94);
    auto& resonance = dial (545, "delay_resonance", "Resonance", Icon::tone, "Lower Tone to emphasise frequencies near its cutoff on each pass.");
    resonance.knob().setNumericFace ([] (double v) { return plugkit::ui::valueText::percent (v); });
    s.make<juce::ParameterAttachment> (page.parameter ("delay_tone"), [&resonance] (float hz) {
        resonance.setEnabled (hz < 20000);
    }).sendInitialUpdate();
    return row;
}

void delayTimingStudy (PageContext& page)
{
    auto& s = page.add ("delay1   /   Timing and pitch", "LabelledKnob + SegmentedSwitch",
                       "Start follows Ping-pong. Lower Tone to enable Resonance. Pitch is simulated through the loop filter.",
                       592, timingHeight);
    auto& row = delayTimingRow (page, s);
    s.place (row, row.getBounds());
}

void keySelector (PageContext& page, Specimen& s, const char* id, staple::SlideOutPanel& panel,
                  plugkit::ui::EditHistory& history, std::function<double()> readLevel)
{
    using Binding = plugkit::ui::WetGateBinding;
    auto& key = s.make<staple::ChoiceChip> (page.parameter (id), history, staple::ChoiceChip::Config {});
    Binding::configureKey (panel, key, std::move (readLevel), Binding::KeyFeed::simulated);
}

// A 120 BPM offbeat key, independent of both the input and the effect tail.
double sidechainLevel (int tick)
{
    return std::max (-90.0, -5.0 - ((tick + 8) % 15) * 8.0);
}

std::pair<staple::SlideOutPanel&, staple::Wheel&> delayDials (PageContext& page, Specimen& s, int width, int height,
                                   staple::IconButton& tap, staple::IconButton& sync,
                                   plugkit::ui::DelayVisualizer& view, preview::StereoOutput& levels)
{
    using Icon = staple::Icon;
    auto reading = [] (juce::String id) -> staple::LabelledKnob::Reading {
        namespace text = plugkit::ui::valueText;
        if (id == "delay_feel") return [] (double value) { return text::signedTime (value); };
        if (id == "delay_pitch") return [] (double value) { return text::semitones (juce::roundToInt (value)); };
        if (id == "delay_drive")
            return [] (double db) { return juce::String (db, 1) + " dB"; };
        if (id == "delay_tone")
            return [] (double hz) { return hz >= 20000 ? juce::String ("Off") : text::frequency (hz); };
        if (id == "lowcut")
            return [] (double hz) { return hz <= 20 ? juce::String ("Off") : text::frequency (hz); };
        if (id == "delay_spread")
            return [] (double ms) { return text::time (ms); };
        return [] (double value) { return text::percent (value); };
    };
    using Ring = staple::ParameterRing;
    namespace controls = plugkit::ui::delay;
    auto& strip = s.make<staple::ControlStrip>();
    auto& time = s.make<staple::Wheel> (page.parameter ("echo_ms"), "Time", refined::wheelCompact);
    controls::configureWheel (time, page.parameter ("feedback"), page.parameter ("delay_style"), tap, sync);
    auto& channels = s.make<staple::SegmentedSwitch> (page.parameter ("delay_channel"));
    channels.setRefined (true);
    staple::setHelp (channels, "Choose the side that Time adjusts in Dual mode.", "Time Channel");
    auto outer = [&] (auto& control, const char* id, const char* help, Ring::Fill fill = Ring::Fill::fromStart) -> Ring& {
        auto& ring = s.make<Ring> (control.knob(), page.parameter (id), fill);
        ring.setStyle (Ring::Style::hairline);
        ring.spokenValue = reading (id);
        staple::setHelp (ring, help, page.parameter (id).getName (64));
        return ring;
    };
    auto& spread = outer (time, "delay_spread", "Offset the left and right echoes in Single mode.");
    auto& cross = outer (time, "delay_cross", "Set how much of each repeat crosses to the other side in Ping-pong mode.");
    std::array<staple::LabelledKnob*, 8> effects {};
    auto dial = [&] (int index, const char* id, const char* label, Icon icon) -> staple::LabelledKnob& {
        auto& knob = s.make<staple::LabelledKnob> (page.parameter (id), label, index == 3 || index == 4 ? refined::medium : refined::small, reading (id));
        knob.setLook (staple::Knob::Look::refined, icon);
        effects[static_cast<size_t> (index)] = &knob;
        return knob;
    };
    auto& feel = dial (3, "delay_feel", "Feel", Icon::lookahead);
    feel.knob().setBipolar (true);
    feel.setHint ("Push echoes earlier or later.");
    auto& tone = dial (4, "delay_tone", "Tone", Icon::tone);
    tone.setHint ("Darken each repeat with Tone. Turn the outer ring to remove bass.");
    auto& low = outer (tone, "lowcut", "Remove bass from each repeat. Turn fully left for Off.", Ring::Fill::band);
    low.setBandScale ({ 20.0, 20000.0,
                        [] (double a, double b, double x) { return a * std::pow (b / a, x); },
                        [] (double a, double b, double x) { return std::log (x / a) / std::log (b / a); } });
    auto& resonance = dial (5, "delay_resonance", "Resonance", Icon::tone);
    resonance.setHint ("Emphasise the cutoff on each pass.");
    auto& pitch = dial (0, "delay_pitch", "Pitch", Icon::shimmer);
    pitch.setHint ("Shift repeats in semitones.");
    pitch.knob().setBipolar (true);
    for (auto* dialToRead : { &pitch, &resonance })
        dialToRead->knob().setNumericFace ([dialToRead] (double) { return dialToRead->valueText(); });
    dial (6, "delay_drive", "Drive", Icon::clip).setHint ("Add grit to the repeats.");
    dial (1, "delay_wow", "Wow", Icon::character).setHint ("Add tape wobble.");
    dial (2, "delay_diffuse", "Diffuse", Icon::shimmer).setHint ("Smear the repeats into a wash.");
    auto& mix = dial (7, "mix", "Mix", Icon::mix);
    mix.setHint ("Balance dry and delayed sound. The outer ring adjusts stereo width.");
    staple::useUnitEntry (mix.knob(), "%");
    auto& widthRing = outer (mix, "width", "Set the stereo width of the echoes. At 0% they meet in the centre.");
    s.place (strip, {});
    s.place (time, {});
    for (auto* k : effects) s.place (*k, {});
    s.place (low, {});
    s.place (widthRing, {});
    s.place (channels, {});
    auto& panel = s.make<staple::SlideOutPanel> (-60, 0, "Duck", "Duck", "Gate Release", "Release");
    s.stage().addChildComponent (panel);
    auto& tab = s.make<staple::SectionTab> ("Duck & Gate");
    tab.isOn = [&p = page.processor] {
        return p.parameter ("delay_duck").getValue() > 0 || p.parameter ("gate_on").getValue() > 0.5f;
    };
    for (auto id : { "delay_duck", "gate_on" })
        s.make<juce::ParameterAttachment> (page.parameter (id), [&tab] (float) { tab.repaint(); });
    plugkit::ui::WetGateBinding::attachTab (tab, panel, view);
    s.place (tab, {});
    const auto pitchSwitch = [&] (const char* id, Icon icon, const char* hint) -> staple::IconButton& {
        const auto title = page.parameter (id).getName (64);
        auto& button = s.make<staple::IconButton> (title, icon);
        button.setTitle (title);
        button.setIconSize (14);
        button.setLitColour (colour::curveMain);
        button.setClickingTogglesState (true);
        staple::setHelp (button, hint, title);
        s.make<juce::ButtonParameterAttachment> (page.parameter (id), button);
        s.place (button, {});
        return button;
    };
    auto& mirror = pitchSwitch ("delay_mirror", Icon::mirror, "Shift the right echo in the opposite direction.");
    auto& loop = pitchSwitch ("delay_loop", Icon::restart, "Apply pitch again on every pass through the loop.");
    auto timeHint = [&p = page.processor, &time, read = page.processor.delayBindings().read] (float) {
        const auto settings = read();
        const int mode = staple::choiceOf (p.parameter ("delay_mode"));
        const bool right = mode == 1 && staple::choiceOf (p.parameter ("delay_channel")) == 1;
        const auto note = right ? settings.noteRight : settings.noteLeft;
        constexpr double limit = 8.0;
        plugkit::ui::timeEffect::showTimeHelp (time.knob(), controls::timeHint (mode == 1, right, mode == 2), settings.sync && plugkit::noteSeconds (note, settings.tempo) > limit, limit);
    };
    for (auto id : { "delay_tempo", "echo_note", "echo_right" })
        s.make<juce::ParameterAttachment> (page.parameter (id), timeHint);
    auto update = [&p = page.processor, &time, &spread, &cross, &channels, timeHint] (float) {
        const bool synced = p.parameter ("delay_sync").getValue() > 0.5f;
        const int mode = staple::choiceOf (p.parameter ("delay_mode"));
        const bool right = mode == 1 && staple::choiceOf (p.parameter ("delay_channel")) == 1;
        const auto* id = right ? (synced ? "echo_right" : "echo_right_ms") : (synced ? "echo_note" : "echo_ms");
        auto& param = p.parameter (id);
        controls::attachTime (time, param, synced);
        timeHint (0);
        channels.setVisible (mode == 1);
        controls::selectRing (time, spread, cross, mode == 0, mode == 2);
    };
    for (auto id : { "delay_sync", "delay_mode", "delay_channel" })
        s.make<juce::ParameterAttachment> (page.parameter (id), update);
    update (0);
    view.setBounds (controls::layOut ({ 0, 0, width, height }, strip, time, effects, low, widthRing, channels, mirror, loop, tab));
    view.setCoveredBottom (staple::ControlStrip::coveredDisplay (refined::wheelCompact));
    studyMeter (s, width, strip.getY(), levels);
    if (page.state == State::hover) s.setOnShown ([&tab] { tab.setOpen (true); });
    return { panel, time };
}

staple::IconButton& freezeButton (PageContext& page, Specimen& s, const char* id, juce::Rectangle<int> bounds, const char* help)
{
    auto& button = s.make<staple::IconButton> ("Freeze", staple::Icon::freeze);
    auto& state = page.parameter (id);
    plugkit::ui::timeEffect::bindFreeze (button, help, state.getValue() > 0.5f, [&p = page.processor, id] (bool on) {
        p.set (id, on ? 1 : 0);
    });
    s.make<juce::ParameterAttachment> (state, [&button] (float on) { plugkit::ui::timeEffect::showFreeze (button, on > 0.5f); });
    s.place (button, bounds);
    return button;
}

// Each live session retains its own simulated playhead. This never edits a plugin parameter.
plugkit::ui::FooterReadout& hostTempo (PageContext& page, Specimen& s, juce::Component& view, juce::Rectangle<int> freeze)
{
    using namespace plugkit::ui;
    auto& tempo = s.make<FooterReadout> ("Tempo", "BPM", "");
    tempo.makeDraggable ("Tempo", "Drag to change the simulated host tempo. Double-click for 120 BPM.");
    s.make<Attachment> (page.parameter ("delay_tempo"), tempo.setting());
    tempo.setting().onValueChange = [&tempo] { tempo.setButtonText (juce::String (juce::roundToInt (tempo.setting().getValue())) + " BPM"); };
    tempo.setting().onValueChange();
    s.place (tempo, { view.getRight() - TimeEffectView::cornerRight - 82, freeze.getY(), 82, freeze.getHeight() });
    return tempo;
}

void delayPage (PageContext& page)
{
    {
        using namespace plugkit::ui;
        auto& s = page.add ("delay1   /   Visualizer study", "ui/plugkit/ui/DelayVisualizer.h + DelayControls.h",
                            "Drag the first echo for time and the tail for feedback. In Frequency, drag either filter sideways or Tone up for resonance. The study uses a simulated tempo and shows the curves alone. The live editor adds input and wet spectra.", shellWidth (930), shellHeight (510));
        page.processor.set ("feedback", 72);
        page.processor.set ("lowcut", 20);
        page.processor.set ("delay_tone", 20000);
        auto& view = s.make<DelayVisualizer> (page.processor.delayBindings());
        s.place (view, { 0, 0, 930 - t::layout::meterWidth - t::layout::gap, 368 });
        auto& audio = s.make<preview::DelayOutput> (page.processor);
        using Icon = staple::Icon;
        const auto freeze = view.freezeTarget();
        view.setFrozenCaption ("FROZEN");
        freezeButton (page, s, "delay_freeze", freeze, "Holds the echoes playing now.");
        auto& taps = s.make<staple::IconButton> ("Taps", Icon::predelay);
        plugkit::ui::delay::configureTaps (taps);
        s.make<juce::ButtonParameterAttachment> (page.parameter ("delay_taps"), taps);
        s.place (taps, view.tapsTarget());
        // The BPM readout stands in for the host. Tap and Sync belong to Time.
        auto& sync = s.make<staple::IconButton> ("Sync", Icon::note);
        s.make<std::unique_ptr<juce::ButtonParameterAttachment>> (timeEffect::bindSync (sync, page.parameter ("delay_sync"), timeEffect::Target::delay));
        auto& tempo = hostTempo (page, s, view, freeze);
        auto& tap = s.make<staple::IconButton> ("Tap", Icon::tap);
        s.make<juce::ParameterAttachment> (page.parameter ("delay_sync"), [&tempo] (float on) { tempo.setEnabled (on > 0.5f); }).sendInitialUpdate();
        for (auto id : { "delay_mode", "delay_style", "delay_sync", "delay_freeze", "delay_taps", "gate_on", "delay_gate_threshold", "delay_duck",
                         "delay_start", "delay_cross", "delay_spread", "delay_wow", "delay_feel", "delay_resonance", "lowcut", "delay_tone", "delay_tempo", "echo_note", "echo_right", "echo_ms", "echo_right_ms" })
            s.make<juce::ParameterAttachment> (page.parameter (id), [&view] (float) { view.refresh(); });
        struct History final : juce::Timer
        {
            History (DelayVisualizer& target, GalleryProcessor& processor, preview::DelayOutput& out)
                : output (out), p (processor), view (target), bindings (processor.delayBindings()), bypass (*processor.parameterState().getRawParameterValue ("bypass"))
            {
                for (int i = 0; i < 120; ++i) timerCallback();
                startTimerHz (preview::DelayPreview::rate);
            }
            ~History() override { stopTimer(); }
            void timerCallback() override
            {
                const double input = std::max (-85.0, -4.0 - (step % 15) * 5.5 - (step % 60) / 15 * 6);
                const bool off = bypass.load() > 0.5f;
                auto read = [this] (const char* id) {
                    auto& param = p.parameter (id);
                    return param.convertFrom0to1 (param.getValue());
                };
                signal.change = juce::roundToInt (read ("delay_change"));
                signal.pitch = read ("delay_pitch");
                signal.mirror = read ("delay_mirror") > 0.5f;
                signal.inLoop = read ("delay_loop") > 0.5f;
                const double key = read ("delay_key") > 0.5f ? sidechainLevel (step) : input;
                const auto levels = signal.advance (bindings, input, off, read ("delay_drive"),
                                                    read ("delay_diffuse") / 100.0, key);
                keyDb = levels.keyDb;
                view.update (levels, 1.0 / preview::DelayPreview::rate);
                output.render (signal, bindings, input, keyDb, read ("mix") / 100.0, read ("delay_release"), off);
                step = (step + 1) % 120;
            }
            preview::DelayOutput& output;
            GalleryProcessor& p;
            DelayVisualizer& view;
            DelayVisualizer::Bindings bindings;
            std::atomic<float>& bypass;
            preview::DelayPreview signal;
            double keyDb = -90;
            int step = 0;
        };
        auto& feed = s.make<History> (view, page.processor, audio);
        if (page.state == State::hover)
            view.setView (DelayVisualizer::View::field);
        s.setHoverTarget (view.timeControl());
        auto [panel, time] = delayDials (page, s, 930, 510, tap, sync, view, audio.output);
        auto& frame = mountStudy (page, s, "delay1", &audio.output, time.choiceDots());
        auto& power = s.make<staple::IconButton> ("Gate", Icon::power);
        s.make<WetGateBinding> (panel, power, WetGateBinding::Parameters { page.parameter ("gate_on"), page.parameter ("delay_gate_threshold"),
                                                                         page.parameter ("delay_release"), &page.parameter ("delay_duck") },
                                frame.session.editHistory());
        keySelector (page, s, "delay_key", panel, frame.session.editHistory(), [&feed] { return feed.keyDb; });
        fitStudy (s, frame, 930, 510);
        tap.onClick = [&p = page.processor, &frame, counter = preview::DelayTapTempo {}] () mutable {
            counter.tap (juce::Time::getMillisecondCounterHiRes() / 1000.0, p.delayBindings(), frame.session.editHistory(),
                         p.parameter ("echo_right"), p.parameter ("echo_right_ms"));
        };
    }
    delayTimingStudy (page);
    {
        auto& s = page.add ("LoopFilterResponse", "ui/plugkit/ui/LoopFilterResponse.h  (a painter)",
                            "This isolated response plot shows four trips through the feedback filters. Drag Low Cut or Tone in Frequency to compare the passes here.",
                            460, 200);
        auto& response = s.keep (std::make_shared<plugkit::ui::LoopFilterResponse>());
        response.setResponse (page.processor.delayBindings().loopGain, 4);
        response.setSize (460, 200);
        auto& painted = s.make<Painted> ([&response, &s] (juce::Graphics& g, juce::Rectangle<int> area) {
            g.setGradientFill (juce::ColourGradient::vertical (staple::LookAndFeel::surface (s, colour::refinedFaceEdge), 0, colour::bg0, static_cast<float> (area.getHeight())));
            g.fillRoundedRectangle (area.toFloat(), t::size::r3);
            g.setColour (colour::line1);
            for (int x = 46; x < area.getWidth(); x += 46)
                g.drawVerticalLine (x, 6, static_cast<float> (area.getHeight() - 6));
            response.paint (g, staple::LookAndFeel::accent (s, colour::curveMain));
        });
        for (auto id : { "lowcut", "delay_tone", "delay_resonance" })
            s.make<juce::ParameterAttachment> (page.parameter (id), [&painted] (float) { painted.repaint(); });
        s.place (painted, s.stageBounds());
        s.setFixed (true);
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
                            "Two icon toggles at a knob's base (delay1's Invert Left and Right on Feedback).", 180, 120);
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
        auto& s = page.add ("SectionTab", controls + "SectionTab.h  setToggle, setIcon, setPower, setOpener",
                            "Refined look's tab over a group: a toggle (Sync with a note), and a section with power and its open arrow (closed, open).", 470, 44);
        auto& syncOff = s.make<staple::SectionTab> ("Sync");
        auto& syncOn = s.make<staple::SectionTab> ("Sync");
        syncOff.setIcon (staple::Icon::note);
        syncOn.setIcon (staple::Icon::note);
        syncOff.face().setClickingTogglesState (true);
        syncOn.face().setClickingTogglesState (true);
        syncOn.face().setToggleState (true, juce::dontSendNotification);
        auto& closed = s.make<staple::SectionTab> ("Duck & Gate");
        auto& open = s.make<staple::SectionTab> ("Duck & Gate");
        for (auto* tab : { &closed, &open })
        {
            tab->setPower (page.parameter ("reverb_gate_bypass"));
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
        auto& s = page.add ("ViewSelector", controls + "ViewSelector.h  setChoices, setCurrent",
                            "Step through views with the arrows or open the centre menu. Left and right keys also change views.", 300, 68);
        auto& selector = s.make<staple::ViewSelector>();
        selector.setChoices ({ "Tail", "Room", "Field", "Frequency" });
        selector.setNavigationEnabled (true);
        s.place (selector, { 26, 16, 248, 36 });
    }
    {
        auto& s = page.add ("SegmentedSwitch", controls + "SegmentedSwitch.h",
                            "Choose a space. The accent follows the selected label. Hover another choice to preview its feedback.", 300, 44);
        auto& sw = s.make<staple::SegmentedSwitch> (page.parameter ("space"));
        sw.setRefined (true);
        s.place (sw, { 0, 10, sw.idealWidth(), staple::SegmentedSwitch::height });
        s.setHoverTarget (sw.segment (sw.chosen() == 1 ? 0 : 1));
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
        auto& s = page.add ("TextChip", controls + "TextChip.h  Look::filled, Look::plain, setChevron",
                            "Small text buttons: filled with a chevron for a menu (12 dB), plain for a word (A/B).", 200, 44);
        auto& filled = s.make<staple::TextChip> ("12 dB", staple::TextChip::Look::filled);
        filled.setChevron (true);
        auto& plain = s.make<staple::TextChip> ("A/B", staple::TextChip::Look::plain);
        s.place (filled, { 0, 10, filled.getIdealWidth(), 22 });
        s.place (plain, { filled.getIdealWidth() + 16, 10, plain.getIdealWidth(), 22 });
    }
    {
        auto& s = page.add ("SectionIcons over a knob", controls + "SectionIcons.h  attachBypass, setCard",
                            "X, power and the open arrow over the knob heading a section, shown while the section does something.", 200, 130);
        auto& icons = s.make<staple::SectionIcons> ("Duck & Gate");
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

// Meters and footer ------------------------------------------------------------------------------------------------

// A Gain Reduction that swells and recovers, for the meter.
struct Swell final : plugkit::ui::LevelReading
{
    double next (double) override
    {
        const double t = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        return std::max (0.0, 6.0 + 5.0 * std::sin (t * 1.7));
    }
};

void metersPage (PageContext& page)
{
    for (bool output : { true, false })
    {
        auto& s = page.add (output ? "OutputMeter" : "GainReductionMeter",
                            output ? "ui/plugkit/ui/OutputMeter.h" : "ui/plugkit/ui/GainReductionMeter.h",
                            output ? "Stereo peak and RMS. Compare the scale with a held peak readout in dBFS."
                                   : "Reduction on a 24 dB scale. Compare the scale with a live dB readout.", 216, 320);
        auto& rail = s.make<Painted> ([&s] (juce::Graphics& g, juce::Rectangle<int> bounds) {
            g.setGradientFill (juce::ColourGradient::vertical (staple::LookAndFeel::surface (s, colour::refinedFaceEdge), 0, colour::bg0, 320));
            g.fillRoundedRectangle (bounds.toFloat(), t::size::r3);
            g.setColour (colour::line2);
            g.drawVerticalLine (108, 20, 300);
        });
        s.place (rail, s.stageBounds());
        for (bool numeric : { false, true })
        {
            const int width = t::layout::meterWidth;
            const int centre = numeric ? 162 : 54;
            s.place (s.make<plugkit::ui::MeterLabel> (numeric ? "Value" : "Scale"), { centre - 54, 291, 108, plugkit::ui::MeterLabel::lineHeight });
            const juce::Rectangle<int> bounds { centre - width / 2, 16, width, 260 };
            if (output)
            {
                auto& meter = s.make<plugkit::ui::OutputMeter> (page.processor);
                meter.showNumberAbove (numeric);
                s.place (meter, bounds);
            }
            else
            {
                auto& meter = s.make<plugkit::ui::GainReductionMeter> (std::make_unique<Swell>(), "Gain Reduction", 24.0);
                meter.showNumberAbove (numeric);
                s.place (meter, bounds);
            }
        }
        s.setFixed (true);
    }
    {
        auto& s = page.add ("OutputReadout and OutputPopover", "ui/plugkit/ui/OutputReadout.h, OutputPopover.h  OutputPopoverOptions::panRing",
                            "The footer's Output readout (drag for Output Gain) opening its popover; here with Output Pan as the knob's ring.", 460, 320);
        auto& footer = s.make<Painted> ([&s] (juce::Graphics& g, juce::Rectangle<int> area) {
            plugkit::ui::EditorShell::paintFooterBackground (g, s, area);
        });
        footer.setInterceptsMouseClicks (false, true);
        s.place (footer, { 0, 320 - t::layout::footerHeight, 460, t::layout::footerHeight });
        auto& readout = s.make<plugkit::ui::OutputReadout>();
        readout.makeDraggable();
        s.make<Attachment> (page.parameter ("output_gain"), readout.outputGain());
        footer.addAndMakeVisible (readout);
        plugkit::ui::OutputPopover::Options options;
        options.panRing = true;
        auto& popover = s.make<plugkit::ui::OutputPopover> (page.processor, page.processor.parameterState(), std::move (options));
        popover.attachTo (readout, footer);
        readout.setBounds (footer.getLocalBounds().reduced (t::footer::inset, 0).removeFromRight (readout.preferredWidth())
                               .withSizeKeepingCentre (readout.preferredWidth(), t::footer::itemHeight));
        s.make<juce::ParameterAttachment> (page.parameter ("output_gain"), [&readout] (float db) {
            readout.setButtonText (plugkit::ui::outputReadoutText (db, plugkit::ui::outputGainSilentDb));
        }).sendInitialUpdate();
        // Opened once the page is on screen, where the popover finds its overlay layer.
        s.setOnShown ([&readout] { if (! readout.isOpen()) readout.onClick(); });
        s.setHoverTarget (readout);
    }
}

// Views and painters -----------------------------------------------------------------------------------------------

using preview::LiveEq;

const plugkit::ui::AnalyzerSettings& analyzerControl (Specimen& s, juce::Rectangle<int> bounds, plugkit::ui::PluginFooter* footer = nullptr)
{
    using namespace plugkit::ui;
    auto& state = s.keep (std::make_shared<AnalyzerSettings>());
    auto& button = s.make<AnalyzerButton>();
    button.setButtonText (analyzerButtonText (state));
    auto& popover = s.make<AnalyzerPopover> ([&state] { return state; }, [&state, &button, footer] (AnalyzerSettings next) {
        state = next;
        button.setButtonText (analyzerButtonText (state));
        if (footer) footer->resized();
    });
    if (footer)
        popover.attachTo (*footer, button, s.make<juce::Label>());
    else
    {
        s.place (button, bounds);
        s.setOnShown ([&button, &popover] { popover.openFrom (button, button); });
        button.onClick = [&button, &popover] {
            if (popover.isOpen()) popover.close();
            else popover.openFrom (button, button);
        };
    }
    return state;
}

plugkit::ui::GainScaleReadout& gainScaleControl (Specimen& s, GalleryProcessor& processor)
{
    auto& scale = s.make<plugkit::ui::GainScaleReadout>();
    auto& parameter = processor.parameter ("gain_scale");
    s.make<Attachment> (parameter, scale);
    scale.describe (parameter);
    s.make<juce::ParameterAttachment> (processor.parameter ("bypass"), [&scale] (float bypass) {
        scale.setNotApplied (bypass > 0.5f);
    }).sendInitialUpdate();
    return scale;
}

plugkit::ui::PluginFooter& eqFooter (PageContext& page, Specimen& s, LiveEq& live, preview::EqOutput& output, plugkit::ui::Session& session)
{
    using namespace plugkit::ui;
    auto& processor = page.processor;
    auto& state = processor.parameterState();
    live.bypass = state.getRawParameterValue ("bypass");
    live.parameters.gainScale = [scale = state.getRawParameterValue ("gain_scale")] { return scale->load() * 0.01; };
    auto config = preview::Editor::footerConfig (processor);
    config.popover->panRing = true;
    config.popover->isMeterShown = [&output] { return output.shown; };
    config.popover->setMeterShown = [&output] (bool shown) { output.shown = shown; };
    config.read = [&output, &live] {
        return PluginFooter::Reading { output.parameters.read().gainDb + output.compensation, live.bypassed() };
    };
    auto& strip = s.make<PluginFooter> (processor, state, session, config);
    live.analyzer = &analyzerControl (s, {}, &strip);
    strip.addRight (gainScaleControl (s, processor));
    return strip;
}

// Display preferences live on the editor, outside APVTS. Reuse each menu's own callbacks so that
// selecting here updates the actual display, including its target labels and automatic range changes.
staple::ChoiceChip* displayChoice (juce::Component& parent, const juce::String& title)
{
    if (auto* chip = dynamic_cast<staple::ChoiceChip*> (&parent); chip && chip->getTitle() == title)
        return chip;
    for (auto* child : parent.getChildren())
        if (auto* found = displayChoice (*child, title))
            return found;
    return nullptr;
}

void choiceStudy (PageContext& page, staple::ChoiceChip& fallback, const juce::String& title,
                  const juce::String& header, const juce::String& note)
{
    auto* source = page.liveEditor ? displayChoice (*page.liveEditor, fallback.getTitle()) : &fallback;
    if (! source) source = &fallback;
    auto& s = page.add (title, header, note, 292, 52);
    auto& chip = s.make<staple::ChoiceChip> (source->getTitle(), source->choiceNames(), source->choiceConfig());
    chip.setName (source->getTitle() + " study");
    s.place (chip, s.stageBounds().withSizeKeepingCentre (chip.widestIdealWidth(), 26));
    s.setHoverTarget (chip);
}

void dynamicPage (PageContext& page)
{
    namespace eq = plugkit::ui::eq;
    // EQ1 extends its display through the shell's left padding.
    constexpr int width = t::layout::editorLargeWidth - t::layout::outerPadding, height = t::layout::editorLargeHeight - shellHeight (0);
    constexpr int plotWidth = width - t::layout::gap - t::layout::meterWidth;
    auto& s = page.add ("eq1   /   Gain and Dynamic Range study", "eq/BandPanel.h   +   eq/DynamicRangeRing.h",
                        "Drag Gain for the resting value. Drag its outer ring or Option-drag the face for signed range. "
                        "Band 3 cuts, Band 5 boosts. Switch Band/Free for detection limits. Hold headphones to simulate audition. Drag the percentage to scale gain and range together. Show or hide the meter in Output. Signals are simulated.", t::layout::editorLargeWidth, shellHeight (height));
    auto& live = s.keep (std::make_shared<LiveEq>());
    staple::markOverlayLayer (s.stage());
    auto& frame = studyFrame (page, s, "eq1");
    auto& output = s.make<preview::EqOutput> (live, page.processor);
    auto& footer = eqFooter (page, s, live, output, frame.session);
    for (int slot : { 3, 5 })
    {
        auto& p = *live.parameters.find (slot, eq::field::dynamicRange);
        p.setValueNotifyingHost (p.convertTo0to1 (slot == 3 ? -8.0f : 7.0f));
    }
    auto& display = s.make<eq::EqDisplay> (live, live.editing);
    s.place (display, { 0, 0, plotWidth, height });
    auto& zoom = s.make<staple::DisplayRangeChip> ([&live] { return live.rangeDb; }, [&live] (int db) { live.rangeDb = db; });
    s.place (zoom, {});
    choiceStudy (page, zoom, "eq1   /   Display range", "DisplayRangeChip.h  +  ChoiceChip.h",
                 juce::String::fromUTF8 ("Choose ±6, ±12 or ±30 dB. The display zooms out if you drag a band beyond the selected range."));
    auto& panel = s.make<eq::BandPanel> (live, live.editing);
    s.stage().addChildComponent (panel);
    eq::DynamicsSection::Detector detector {
        [&live] (int slot) { return slot > 0 && slot <= live.editing.slots() ? live.envelopes[static_cast<size_t> (slot)].level : -80.0; },
        [&live] (int slot) { live.auditionSlot = slot; }
    };
    panel.setDynamicsSection (std::make_unique<eq::DynamicsSection> (live.parameters, live.history, std::move (detector)));
    auto& range = s.make<eq::DetectionRangeBar> (live.parameters, panel);
    s.stage().addChildComponent (range);
    eq::connectBandControls (display, panel, range, zoom);
    eq::layOutBandControls (display, panel, range, zoom);
    display.selectBand (3);
    auto& meter = s.make<plugkit::ui::OutputMeter> (output);
    s.place (meter, { width - t::layout::meterWidth, 0, t::layout::meterWidth, height });
    footer.outputPopover().onMeterToggled = [&output, &meter, &display, &zoom, &panel, &range] {
        meter.setVisible (output.shown);
        const int right = output.shown ? meter.getX() - t::layout::gap : meter.getRight();
        display.setSize (right, display.getHeight());
        eq::layOutBandControls (display, panel, range, zoom);
    };
    output.startPreview();
    for (auto* child : panel.getChildren())
        if (auto* knob = dynamic_cast<staple::Knob*> (child); knob != nullptr && knob->getName() == "Gain")
            s.setHoverTarget (*knob, { 0, -juce::roundToInt (knob->getFaceRadius() + t::knob::ringOffset) });

    frame.editor.mount (s.stage(), footer, true);
    s.place (frame, s.stageBounds());
    fitStudy (s, frame, width, height);
}

std::shared_ptr<preview::Frame> editorPage (PageContext& page, bool withStudy = false, std::shared_ptr<preview::Frame> frame = {})
{
    constexpr int width = preview::Editor::width, height = preview::Editor::height;
    const bool footer = frame != nullptr;
    auto& s = footer ? page.add ("Plugin footer in context", "PluginFooter.h  +  OutputReadout.h  +  ViewSwitch.h  +  UiScaleMenu.h",
                                "Open the quality summary at left for processing options. Drag Output or click for pan. The last two icons switch views and set UI scale.", width, height)
                     : page.add (withStudy ? "limiter1   /   Metering study" : "Limiter editor", "EditorShell + HeaderBar + LimiterDisplay + LimiterStrip + PluginFooter",
                        "Drive Gain, then change Style or Release to see how quickly the limiter recovers. Delta isolates what it removes. The real limiter processes a generated stereo loop silently.", width, height);
    if (! frame) frame = std::make_shared<preview::Frame> (page.processor, 1.0f);
    auto& editor = s.keep (frame);
    s.place (editor, { 0, 0, width, height });
    s.onFit = [&s, &editor] (int available) { s.fitWindow (available, editor.editor, editor, width, height); };
    s.setHoverTarget (editor.editor.strip.gain().knob());
    if (page.state == State::hover)
        s.setOnShown ([&editor] { editor.editor.helpStrip().showHelpOf (&editor.editor.strip.gain().knob()); });
    if (! withStudy) editor.editor.history.tick (0);
    return frame;
}

void footerPage (PageContext& page)
{
    using namespace plugkit::ui;
    auto frame = std::make_shared<preview::Frame> (page.processor, 1.0f);
    auto place = [] (Specimen& s, juce::Component& control, int width) {
        staple::TextChip::markFooter (s.stage());
        s.place (control, s.stageBounds().withSizeKeepingCentre (width, t::footer::itemHeight));
    };
    {
        auto& s = page.add ("Footer selector", "FooterSelector.h  +  ChoiceChip.h",
                            "Change the history speed below with the menu or arrow keys. Noise1 Quality and Gate1 Source use this same selector.", 290, 56);
        auto& graph = s.keep (frame).editor.graph;
        auto& speed = s.make<FooterSelector> ("Display", PeakHistoryGraph::speedNames(),
            [&graph] { return static_cast<int> (graph.speed()); },
            [&graph] (int index) { graph.setSpeed (static_cast<PeakHistoryGraph::Speed> (index)); }, nullptr, "Display Speed");
        place (s, speed, speed.getIdealWidth());
        s.setHoverTarget (speed.chip());
    }
    {
        auto& s = page.add ("Draggable value", "FooterReadout.h  /  makeDraggable",
                            "Drag Mix or use the arrow keys. Hold Shift for fine control. Double-click to reset.", 290, 56);
        auto& mix = s.make<FooterReadout> ("Mix", "Mix", "");
        mix.makeDraggable ("Mix", "Balance dry and processed sound.");
        s.make<Attachment> (page.parameter ("mix"), mix.setting());
        mix.setting().onValueChange = [&mix] { mix.setButtonText ("Mix    " + percent (mix.setting().getValue())); };
        mix.setting().onValueChange();
        place (s, mix, 105);
    }
    {
        auto& s = page.add ("Inline toggle", "PillButton.h  /  setCompact",
                            "Show or hide the loudness meter in the full editor below. Unity and Delta use the same control.", 290, 56);
        auto& editor = s.keep (frame).editor;
        auto& button = s.make<staple::PillButton> ("Loudness");
        button.setCompact (std::nullopt);
        button.setClickingTogglesState (true);
        button.getToggleStateValue().referTo (editor.showLoudness.getToggleStateValue());
        button.onClick = [&editor] { editor.resized(); };
        place (s, button, button.idealWidth());
    }
    {
        auto& s = page.add ("Output gain", "OutputReadout.h",
                            "Drag to trim the editor output. Double-click for 0 dB. In the editor, click the chevron for pan.", 290, 56);
        auto& output = s.make<OutputReadout>();
        output.makeDraggable();
        s.make<Attachment> (page.parameter ("output_gain"), output.outputGain());
        output.outputGain().onValueChange = [&output] { output.setButtonText (outputReadoutText (output.outputGain().getValue())); };
        output.outputGain().onValueChange();
        place (s, output, t::footer::outputWidth);
    }
    {
        auto& s = page.add ("View and UI scale", "ViewSwitch.h  +  UiScaleMenu.h",
                            "Switch the editor below between Full and Compact or change its scale. The view icon names the destination.", 290, 56);
        auto& session = s.keep (frame).session;
        auto& view = s.make<ViewSwitch> (session);
        auto& scale = s.make<UiScaleMenu> (session);
        view.onPicked = [&editor = frame->editor] { editor.applyUiScale(); };
        scale.onPicked = [&editor = frame->editor] (int) { editor.applyUiScale(); };
        constexpr int side = t::footer::itemHeight;
        auto row = s.stageBounds().withSizeKeepingCentre (side * 2 + t::footer::gap, side);
        s.place (view, row.removeFromLeft (side));
        s.place (scale, row.removeFromRight (side));
    }
    editorPage (page, false, frame);
}

using preview::PreviewPeak;

void limiterPage (PageContext& page)
{
    auto frame = editorPage (page, true);
    choiceStudy (page, frame->editor.standing.readingChip(), "limiter1   /   Loudness reading", "LoudnessPanel.h  +  ChoiceChip.h",
                 "Choose the main loudness reading. Momentary covers 400 ms, Short Term covers 3 seconds and Integrated measures since reset.");
    choiceStudy (page, frame->editor.standing.scaleChip(), "limiter1   /   Loudness scale", "LoudnessPanel.h  +  ChoiceChip.h",
                 "Choose +9 or +18 for headroom above the target. Absolute uses a fixed scale. Changing the scale leaves the target alone.");
    using namespace plugkit::ui;

    {
        auto& s = page.add ("limiter1   /   History, ceiling and loudness", "LimiterDisplay + FaderColumn + DisplayTray + LoudnessPanel",
                            "Drag Gain and Ceiling here or in the editor. Open LUFS for a horizontal meter. Choose a target and click Match to adjust Gain from the loudest short-term reading.", 846, 326);
        auto& editor = s.keep (frame).editor;
        auto& feed = *editor.feed;
        auto& source = editor.source;
        auto& history = editor.history;
        auto& graph = s.make<PeakHistoryGraph> (history, &PreviewPeak::output, &PreviewPeak::rightOutput,
                                                &PreviewPeak::input, &PreviewPeak::rightInput, page.processor, source.bypass);
        graph.setLoudnessLine ([&feed] { return feed.readLoudness().shortTerm; });
        auto& display = s.make<LimiterDisplay> (graph, page.parameter ("ceiling"), LimiterDisplay::Monitor {
            [&source] { return source.unity; }, [&source] { return source.delta; }, [] { return false; },
            [&source] (bool on) { source.unity = on; }, [&source] (bool on) { source.delta = on; } });
        const juce::Rectangle<int> plot { 106, 0, 515, 284 };
        s.place (display, plot);
        auto& gain = s.make<staple::FaderColumn> ("Gain", "Drive the limiter", 0, 24);
        auto& ceiling = s.make<staple::FaderColumn> ("Ceiling", "Limit the output peak", -12, 0);
        for (auto* column : { &gain, &ceiling })
        {
            auto& parameter = page.parameter (column == &gain ? "limiter_gain" : "ceiling");
            column->fader().describe (parameter);
            column->fader().setDoubleClickReturnValue (true, parameter.convertFrom0to1 (parameter.getDefaultValue()));
            s.make<juce::ParameterAttachment> (parameter, [column] (float) { column->repaint(); });
            s.make<staple::ThresholdAttachment> (column->fader(), parameter, nullptr, nullptr);
        }
        gain.setValueRides (true);
        ceiling.setTray ("LUFS");
        s.place (gain, { 0, 0, 106, 284 });
        s.place (ceiling, { 631, 0, 84, 320 });
        auto& standing = s.make<LoudnessPanel> (feed, LoudnessPanel::Config { .targetShortName = [&feed] { return feed.shortName(); } });
        auto& lying = s.make<LoudnessPanel> (feed, LoudnessPanel::Config { .orientation = LoudnessPanel::Orientation::lying,
                                                                                               .targetShortName = [&feed] { return feed.shortName(); } });
        for (auto* panel : { &standing, &lying })
            s.make<preview::LoudnessBindings> (*panel, feed, editor.sessionRef.editHistory());
        s.place (standing, { 733, 0, LoudnessPanel::standingWidth, 320 });
        auto& tray = s.make<staple::DisplayTray> ("Horizontal loudness");
        s.place (tray, plot);
        tray.setContent (&lying, { 452, LoudnessPanel::lyingHeight });
        tray.onToggled = [&ceiling] (bool open) { ceiling.setTrayOpen (open); };
        ceiling.onTrayToggled = [&tray] (bool open) { tray.setOpen (open, true); };
        const bool open = page.state == State::hover;
        tray.setOpen (open, false);
        ceiling.setTrayOpen (open);
        s.setHoverTarget (*ceiling.trayButton());
        auto& bypass = s.make<staple::PillButton> ("Bypass");
        bypass.setClickingTogglesState (true);
        s.make<juce::ButtonParameterAttachment> (page.parameter ("bypass"), bypass);
        s.place (bypass, { 116, 296, bypass.idealWidth(), 24 });
        source.study = &display;
        history.tick (0);
    }
    {
        auto& s = page.add ("limiter1   /   Quality", "ui/plugkit/ui/QualityPopover.h",
                            "Choose bit depth and shaping together. Off preserves shaping. Undo shares the editor history.", 292, 256);
        QualityPopover::Parameters p { page.parameter ("true_peak"), page.parameter ("oversampling"), page.parameter ("dither"),
                                       page.parameter ("shaping"), page.parameter ("dc_filter") };
        auto& history = s.keep (frame).session.editHistory();
        auto& button = s.make<FooterReadout> ("Quality", "Quality", "Open limiter quality settings");
        button.setButtonText (qualityText (p));
        s.place (button, { 80, 216, 202, 28 });
        auto& popup = s.make<QualityPopover> (p, history);
        popup.attachTo (button, s.stage());
        s.setOnShown ([&button] { if (! button.isOpen()) button.onClick(); });
        auto& undo = s.make<staple::PillButton> ("Undo");
        s.place (undo, { 8, 218, 66, 24 });
        staple::setHelp (undo, "Undo the last edit in the limiter preview or its studies.", "Undo");
        undo.onClick = [&history] { history.undo(); };
        for (auto* param : { &p.peak, &p.oversampling, &p.depth, &p.dc })
            s.make<juce::ParameterAttachment> (*param, [p, &button] (float) { button.setButtonText (qualityText (p)); });
    }
    {
        auto& s = page.add ("limiter1   /   Gain and Ceiling", controls + "LinkedDrag.h + Wheel.h",
                            "Option-drag Gain to move Ceiling in the opposite direction. True Peak switches the ceiling unit.", 414, 220);
        auto& peak = s.make<staple::PillButton> ("True Peak");
        peak.setClickingTogglesState (true);
        peak.setToggleState (true, juce::dontSendNotification);
        auto& gain = s.make<staple::Wheel> (page.parameter ("limiter_gain"), "Gain", refined::large,
                                            [] (double db) { return valueText::signedDb (db); });
        auto& ceiling = s.make<staple::Wheel> (page.parameter ("ceiling"), "Ceiling", refined::large,
                                               [&peak] (double db) { return valueText::ceiling (db, peak.getToggleState()); });
        for (auto* wheel : { &gain, &ceiling })
        {
            wheel->setLook (staple::Knob::Look::refined);
            s.place (*wheel, juce::Rectangle<int> (wheel->idealWidth(), wheel->idealHeight()).withCentre ({ wheel == &gain ? 100 : 314, 88 }));
        }
        s.make<staple::LinkedDrag> (gain.knob(), ceiling.knob(), page.parameter ("ceiling"));
        peak.onClick = [&ceiling] { ceiling.repaint(); };
        s.place (peak, juce::Rectangle<int> (peak.idealWidth(), 24).withCentre ({ 314, 196 }));
        auto& style = s.make<staple::ViewSelector> ("Style");
        style.setChoices ({ "Transparent", "Punchy", "Dynamic", "Loud", "Safe" });
        s.place (style, { 26, 181, 148, 30 });
    }
    for (auto variant : { LimiterStrip::Variant::full, LimiterStrip::Variant::compact })
    {
        const bool compact = variant == LimiterStrip::Variant::compact;
        const int width = compact ? 960 : t::layout::editorMediumWidth;
        const int height = compact ? 232 : 184;
        auto& s = page.add (compact ? "Compact strip" : "Full strip", "ui/plugkit/ui/LimiterStrip.h",
                            "Both layouts share parameters. Style sets Attack and Release together. Option-drag Gain to move Ceiling inversely.",
                            width, height + 2);
        auto& history = s.keep (frame).session.editHistory();
        const auto params = preview::parameters (page.processor);
        auto& strip = s.make<LimiterStrip> (params, variant, preview::chooseStyle (params, history));
        auto& holder = s.make<juce::Component>();
        s.place (holder, s.stageBounds());
        holder.addAndMakeVisible (strip);
        strip.setSize (width, strip.idealHeight());
        s.onFit = [&s, &strip, &holder, width, height] (int available) {
            const int shown = std::min (width, available);
            const float scale = static_cast<float> (shown) / static_cast<float> (width);
            strip.setTransform (juce::AffineTransform::scale (scale));
            s.stage().setSize (shown, juce::roundToInt (static_cast<float> (height) * scale) + 2);
            holder.setBounds (s.stageBounds());
        };
        s.setHoverTarget (strip.gain().knob());
    }
}

// Repeat a short burst every three seconds, with a deterministic starting frame for captures.
class ReverbPreview final : private juce::Timer
{
public:
    ReverbPreview (plugkit::ui::ReverbVisualizer& v, GalleryProcessor& p, juce::Component& frequency,
                   plugkit::ui::eq::BandParameters& post, const std::shared_ptr<preview::ReverbAnalysis>& analysis)
        : field (p, analysis, &post), view (v), layers (frequency)
    {
        for (int i = 0; i < 12; ++i) timerCallback();
        startTimerHz (30);
    }
    ~ReverbPreview() override { stopTimer(); }
    preview::ReverbField field;
    double keyDb = -90;
private:
    void timerCallback() override
    {
        layers.setVisible (view.view() == plugkit::ui::ReverbVisualizer::View::frequency);
        const auto signal = field.advance (sidechainLevel (tick));
        tick = (tick + 1) % 15;
        view.update (signal, 1.0 / 30);
        keyDb = signal.keyDb;
    }
    plugkit::ui::ReverbVisualizer& view;
    juce::Component& layers;
    int tick = 0;
};

plugkit::ui::eq::BandParameters& frequencyLayers (PageContext& page, Specimen& s, juce::Component& parent, int pickerX,
                                               const std::shared_ptr<preview::ReverbAnalysis>& analysis)
{
    using namespace plugkit::ui;
    struct Host final : eq::EqHost
    {
        Host (EditHistory& edits, std::shared_ptr<preview::ReverbAnalysis> source)
            : history (edits), audio (std::move (source)) {}
        EditHistory& editHistory() override { return history; }
        double sampleRate() const override { return preview::ReverbAnalysis::rate; }
        AnalyzerSettings analyzerSettings() const override { return {}; }
        int analysisCapacity() const override { return preview::ReverbAnalysis::frame; }
        int readAnalysis (eq::Tap tap, float* destination, int maxSamples) override
        {
            if (tap == eq::Tap::sidechain) return 0;
            const bool dry = tap == eq::Tap::preEq;
            auto& cursor = dry ? lastDry : lastWet;
            if (cursor == audio->sequence) return 0;
            cursor = audio->sequence;
            const auto& input = dry ? audio->input : audio->wet;
            const int count = std::min (maxSamples, analysisCapacity());
            std::copy_n (input.data(), count, destination);
            return count;
        }
        EditHistory& history;
        std::shared_ptr<preview::ReverbAnalysis> audio;
        uint64_t lastDry = 0, lastWet = 0;
    };

    staple::markOverlayLayer (parent);
    auto place = [&parent] (juce::Component& c, juce::Rectangle<int> bounds) {
        parent.addAndMakeVisible (c);
        c.setBounds (bounds);
    };
    auto& edits = s.make<EditHistory> (page.processor);
    auto& host = s.make<Host> (edits, analysis);
    auto& decayHost = s.make<Host> (edits, analysis);
    auto& state = page.processor.parameterState();
    auto& filters = s.make<eq::BandParameters> (state, 6, [] (int slot, const juce::String& field) -> juce::String {
        if (slot == 1 || slot == 6)
            return field == eq::field::frequency ? (slot == 1 ? "reverb_lowcut" : "reverb_tone") : "";
        return "band" + juce::String (slot) + "_" + field;
    });
    filters.setFixed (1, { .inUse = true, .shape = plugkit::Shape::LowCut, .frequency = 80, .q = 0.7071, .slope = 6 });
    filters.setFixed (6, { .inUse = true, .shape = plugkit::Shape::HighCut, .frequency = 7000, .q = 0.7071, .slope = 6 });
    auto& shelves = s.make<eq::BandParameters> (state, 2, [] (int slot, const juce::String& field) -> juce::String {
        if (field == eq::field::frequency)
            return slot == 1 ? "low_decay_hz" : "high_decay_hz";
        return field == eq::field::gain ? (slot == 1 ? "low_decay" : "high_decay") : "";
    });
    shelves.setFixed (1, { .inUse = true, .shape = plugkit::Shape::LowShelf, .frequency = 250, .q = 0.7071, .slope = 6 });
    shelves.setFixed (2, { .inUse = true, .shape = plugkit::Shape::HighShelf, .frequency = 4000, .q = 0.7071, .slope = 6 });
    const eq::BandParameters::GainMapping multiplier {
        [] (double times) { return 20.0 * std::log10 (std::max (times, 1.0e-6)); },
        [] (double db) { return std::pow (10.0, db / 20.0); }
    };
    auto& curve = s.make<DecayResponse>();
    for (int slot : { 1, 2 })
        shelves.setGainMapping (slot, multiplier);
    auto& post = s.make<eq::EqDisplay> (host, s.make<eq::BandEditing> (filters, host.history));
    auto& decay = s.make<eq::EqDisplay> (decayHost, s.make<eq::BandEditing> (shelves, edits));
    const display::DisplayGeometry shape { .width = parent.getWidth(), .height = parent.getHeight() - 42, .rangeDb = host.displayRangeDb() };
    const int left = juce::roundToInt (shape.xOf (DecayResponse::lowestHz));
    curve.setSize (juce::roundToInt (shape.xOf (DecayResponse::highestHz)) - left, shape.height);
    for (auto* view : { &post, &decay })
    {
        place (*view, { 0, 42, shape.width, shape.height });
        view->paintUnder = [&curve, view, &post, left] (juce::Graphics& g, const auto&) {
            juce::Graphics::ScopedSaveState saved (g);
            g.setOrigin (left, 0);
            curve.paint (g, staple::LookAndFeel::accent (*view, colour::curveMain).withMultipliedAlpha (view == &post ? 0.45f : 1.0f));
        };
    }
    auto refresh = [&state, &curve, &post, &decay] {
        auto read = [&state] (const char* id) {
            auto& param = *state.getParameter (id);
            return param.convertFrom0to1 (param.getValue());
        };
        const auto seconds = read ("decay"), low = read ("low_decay");
        const auto high = preview::trebleDecay (read ("high_decay"), read ("reverb_tone"));
        const auto lf = read ("low_decay_hz"), hf = std::max (lf * 1.25f, read ("high_decay_hz"));
        const bool held = seconds >= 20 || read ("reverb_freeze") > 0;
        curve.setDecay ([=] (double hz) { return held ? 50.0 : DecayResponse::tankDecaySeconds (hz, seconds, low, high, lf, hf); });
        post.repaint();
        decay.repaint();
    };
    for (auto id : { "decay", "reverb_freeze", "reverb_tone", "low_decay", "high_decay", "low_decay_hz", "high_decay_hz" })
        s.make<juce::ParameterAttachment> (page.parameter (id), [refresh] (float) { refresh(); });
    refresh();
    auto& layer = page.parameter ("eq_layer");
    auto& picker = s.make<staple::SegmentedSwitch> (layer);
    picker.setRefined (true);
    place (picker, { pickerX, 10, picker.idealWidth(), picker.height });
    s.make<juce::ParameterAttachment> (layer, [&post, &decay] (float index) {
        post.setVisible (index < 0.5f);
        decay.setVisible (index >= 0.5f);
    }).sendInitialUpdate();
    return filters;
}

staple::Wheel& decayWheel (PageContext& page, Specimen& s)
{
    auto& wheel = s.make<staple::Wheel> (page.parameter ("decay"), "Decay", refined::wheelCompact,
        [] (double v) { return plugkit::ui::valueText::decay (v, 20.0); }, "How long the reverb rings. Turn fully clockwise for Infinite.");
    wheel.setSatellite (page.parameter ("size"), "Size", percent, "Change the size of the space.");
    wheel.setStopDots (page.parameter ("reverb_space"), { "Room", "Chamber", "Hall", "Plate" },
                       "Choose Room, Chamber, Hall or Plate. Drag between dots to blend spaces.");
    wheel.setLook (staple::Knob::Look::refined);
    staple::useDecayEntry (wheel.knob());
    return wheel;
}

void reverbPage (PageContext& page)
{
    using namespace plugkit::ui;
    namespace strip = staple::tokens::strip;
    auto analysis = std::make_shared<preview::ReverbAnalysis>();
    using Knob = staple::LabelledKnob;
    using Icon = staple::Icon;
    {
        constexpr int width = 1000, height = 534;
        auto& s = page.add ("reverb1   /   Space study", "ReverbVisualizer + ControlStrip + Wheel",
                            "Drag the Field handles for Width or turn the Decay wheel. Freeze holds the current tail. Bypass lets it ring out. Drag BPM to simulate host tempo. Try a dotted half note at 60 BPM with Pre-delay Sync on.",
                            shellWidth (width), shellHeight (height));
        constexpr int centre = width / 2;
        constexpr int reach = strip::mediumToWheel + strip::toMedium + 2 * strip::smallPitch;
        const double fit = std::min (1.0, static_cast<double> (centre - t::layout::gap) / (reach + refined::small));
        const auto at = [fit] (int offset) { return centre + juce::roundToInt (offset * fit); };
        const int pitch = juce::roundToInt (strip::smallPitch * fit);
        constexpr int m = strip::mediumToWheel, s1 = m + strip::toMedium, s2 = s1 + strip::smallPitch;
        constexpr int nameTop = height - 12 - Knob::labelHeight;
        const int rowHeight = staple::SectionTab::idealHeight() + 4 + juce::roundToInt (refined::medium)
                              + 2 * juce::roundToInt (refined::hoverGlow) + Knob::gap + Knob::labelHeight + 12;
        const auto bounds = staple::ControlStrip::bounds ({ 0, 0, width, height }, rowHeight, refined::wheelCompact);
        const int line = staple::ControlStrip::displayBottom (bounds, refined::wheelCompact);
        const int displayWidth = width - t::layout::meterWidth - t::layout::gap;
        auto& view = s.make<ReverbVisualizer> (ReverbVisualizer::Parameters {
            page.parameter ("pre_delay_ms"), page.parameter ("decay"), page.parameter ("reverb_tone"),
            page.parameter ("character"), page.parameter ("size"), page.parameter ("distance"),
            page.parameter ("reverb_width"), page.parameter ("low_decay"), page.parameter ("high_decay") }, true);
        s.place (view, { 0, 0, displayWidth, line });
        view.setCoveredBottom (staple::ControlStrip::coveredDisplay (refined::wheelCompact));
        auto& freeze = freezeButton (page, s, "reverb_freeze", view.freezeTarget(),
                                     "Holds the current reverb tail.");
        hostTempo (page, s, view, freeze.getBounds());
        auto& layers = s.make<juce::Component>();
        layers.setInterceptsMouseClicks (false, true);
        s.place (layers, { 0, 0, displayWidth, bounds.getY() });
        auto& post = frequencyLayers (page, s, layers, freeze.getRight() + 50, analysis);
        layers.setVisible (false);
        view.onViewPicked = [&view, &layers] (int index) {
            const auto next = static_cast<ReverbVisualizer::View> (index);
            view.setView (next);
            layers.setVisible (next == ReverbVisualizer::View::frequency);
        };
        auto& feed = s.make<ReverbPreview> (view, page.processor, layers, post, analysis);
        studyMeter (s, width, bounds.getY(), feed.field.output);
        auto& panel = s.make<staple::ControlStrip>();
        s.place (panel, bounds);
        panel.setBulge (centre, refined::wheelCompact);
        auto& wheel = decayWheel (page, s);
        s.place (wheel, { centre - wheel.idealWidth() / 2, nameTop - wheel.labelTop(), wheel.idealWidth(), wheel.idealHeight() });
        s.setHoverTarget (wheel.knob());
        auto dial = [&] (int offset, const char* id, const char* label, Icon icon, const char* help, Knob::Reading format,
                         float diameter = refined::small) -> Knob& {
            auto& k = s.make<Knob> (page.parameter (id), label, diameter, std::move (format), help);
            k.setLook (staple::Knob::Look::refined, icon);
            const int w = std::max (pitch, k.knob().getIdealSize());
            s.place (k, { at (offset) - w / 2, nameTop - k.labelTop(), w, k.idealHeight() });
            return k;
        };
        auto& pre = dial (-reach, "pre_delay_ms", "Pre-delay", Icon::predelay, "Set the gap before the space starts.", {});
        dial (-s2, "character", "Character", Icon::character, "Move from clean to lively to chorus.", percent);
        auto& shimmer = dial (-s1, "reverb_shimmer", "Shimmer", Icon::shimmer, "Set the amount of pitch-shifted reverb.", percent);
        dial (-m, "distance", "Distance", Icon::distance, "Move the source nearer or farther away.", percent, refined::medium);
        dial (m, "reverb_tone", "Brightness", Icon::tone, "Set the brightness of the tail.", [] (double x) { return valueText::frequency (x); }, refined::medium);
        dial (s1, "reverb_lowcut", "Low Cut", Icon::lowCut, "Remove bass from the reverb.", [] (double x) { return x <= 20 ? juce::String ("Off") : valueText::frequency (x); });
        dial (s2, "reverb_width", "Width", Icon::width, "Set wet width from mono through natural stereo at 100% to extra width at 150%.", percent);
        auto& mix = dial (reach, "mix", "Mix", Icon::mix, "Balance the original and reverberated signal.", percent);
        auto ring = [&] (Knob& k, const char* id, const char* help) -> staple::ParameterRing& {
            auto& r = s.make<staple::ParameterRing> (k.knob(), page.parameter (id));
            r.setStyle (staple::ParameterRing::Style::hairline);
            staple::setHelp (r, help, page.parameter (id).getName (64));
            s.place (r, k.knob().getBounds() + k.getPosition());
            return r;
        };
        auto& pitchRing = ring (shimmer, "shimmer_pitch", "Shift the tail by -12, +7, +12, +19 or +24 semitones.");
        // The live parameter adds "st" to its names. Keep the editor's
        // compact signed readout on both the live and standalone studies.
        pitchRing.textFromValueFunction = [&interval = page.parameter ("shimmer_pitch")] (double index) {
            const auto name = interval.getText (interval.convertTo0to1 (static_cast<float> (index)), 32);
            return name.upToFirstOccurrenceOf (" st", false, true).replaceCharacter ('-', juce::juce_wchar (0x2212));
        };
        pitchRing.spokenValue = pitchRing.textFromValueFunction;
        staple::useSemitoneEntry (pitchRing);
        auto& duck = ring (mix, "reverb_duck", "Lower the reverb while the selected key plays. Also available in Duck & Gate.");
        duck.spokenValue = percent;
        s.make<juce::ParameterAttachment> (page.parameter ("reverb_gate_bypass"), [&mix] (float off) {
            mix.setHint (off > 0.5f ? "Blend dry and wet. Switch Duck & Gate back on above Mix to edit the ring."
                                   : "Blend dry and wet. Use 100% on a return. The outer ring sets Duck.");
        }).sendInitialUpdate();
        auto& preSync = s.make<staple::IconButton> ("Sync", Icon::note);
        s.make<std::unique_ptr<juce::ButtonParameterAttachment>> (timeEffect::bindSync (preSync, page.parameter ("reverb_sync"), timeEffect::Target::preDelay));
        s.place (preSync, staple::Wheel::cornerBounds (pre.knob(), s.stage(), staple::Wheel::Corner::upperRight));
        auto& note = dynamic_cast<juce::AudioParameterChoice&> (page.parameter ("pre_delay_note"));
        s.make<juce::ParameterAttachment> (page.parameter ("reverb_sync"), [&pre, &p = page.processor] (float on) {
            const bool synced = on > 0.5f;
            auto& target = p.parameter (synced ? "pre_delay_note" : "pre_delay_ms");
            pre.retarget (target);
            timeEffect::configureTime (pre.knob(), target, synced, false);
            pre.knob().spokenValue = pre.knob().textFromValueFunction;
        }).sendInitialUpdate();
        auto update = [&view, &note, &pre, &p = page.processor] (float) {
            // ParameterAttachment may run before the APVTS raw value has been updated.
            const auto read = [&p] (const char* id) {
                auto& param = p.parameter (id);
                return param.convertFrom0to1 (param.getValue());
            };
            const bool synced = read ("reverb_sync") > 0.5f;
            const bool bypass = read ("reverb_gate_bypass") > 0.5f;
            const double holdMs = preview::gateHoldMs (read ("reverb_hold"), read ("reverb_hold_sync") > 0.5f,
                                                       juce::roundToInt (read ("reverb_hold_note")), read ("delay_tempo"));
            const double bpm = read ("delay_tempo");
            const bool limited = synced && plugkit::noteSeconds (plugkit::noteValueAt (note.getIndex(), note.choices.size()), bpm) > 2.0;
            timeEffect::showTimeHelp (pre.knob(), "Gap before the space", limited, 2.0);
            view.setOptions ({ .space = static_cast<ReverbVisualizer::Space> (juce::roundToInt (read ("reverb_space"))),
                               .freeze = read ("reverb_freeze") > 0.5f, .gateOn = ! bypass && read ("reverb_gate") > 0.5f,
                               .gateAuto = read ("reverb_gate_auto") > 0.5f, .gateHoldMs = holdMs,
                               .gateReleaseMs = read ("reverb_release"), .gateThresholdDb = read ("reverb_threshold"),
                               .shimmer = read ("reverb_shimmer") / 100.0, .duck = bypass ? 0.0 : read ("reverb_duck") / 100.0,
                               .preDelayNote = synced ? &note : nullptr, .bpm = bpm });
        };
        for (auto id : { "reverb_space", "reverb_sync", "reverb_freeze", "reverb_shimmer", "reverb_duck", "reverb_gate",
                         "reverb_gate_auto", "reverb_gate_bypass", "reverb_threshold", "reverb_hold", "reverb_release",
                         "reverb_hold_sync", "reverb_hold_note", "pre_delay_note", "delay_tempo" })
            s.make<juce::ParameterAttachment> (page.parameter (id), update);
        update (0);
        auto& card = s.make<staple::SlideOutPanel> (-60, 0, "Gate Release", "Release", "", "");
        card.setKnobs (staple::SlideOutPanel::Knobs::oneWithRing);
        auto& gate = s.make<staple::IconButton> ("Gate", Icon::power);
        auto& clear = s.make<staple::IconButton> ("Clear Duck and Gate", Icon::close);
        staple::setHelp (clear, "Reset Duck to zero and turn Gate off. Undo restores both.", "Clear Duck and Gate");
        s.stage().addChildComponent (card);
        auto& tab = s.make<staple::SectionTab> ("Duck & Gate");
        tab.setPower (page.parameter ("reverb_gate_bypass"));
        tab.isOn = [&p = page.processor] { return p.parameter ("reverb_duck").getValue() > 0 || p.parameter ("reverb_gate").getValue() > 0; };
        for (auto id : { "reverb_duck", "reverb_gate" })
            s.make<juce::ParameterAttachment> (page.parameter (id), [&tab] (float) { tab.repaint(); });
        plugkit::ui::WetGateBinding::attachTab (tab, card, view);
        const int tabWidth = tab.idealWidth();
        s.place (tab, { std::min (width - tabWidth, at (reach) - tabWidth / 2), line + 4, tabWidth, staple::SectionTab::idealHeight() });
        auto& frame = mountStudy (page, s, "reverb1", &feed.field.output);
        auto& history = frame.session.editHistory();
        keySelector (page, s, "reverb_key", card, history, [&feed] { return feed.keyDb; });
        if (page.state == State::hover)
        {
            s.setHoverTarget (tab.face());
            s.setOnShown ([&tab] { tab.setOpen (true); });
        }
        auto& hold = s.make<staple::ParameterRing> (card.firstKnob(), page.parameter ("reverb_hold"));
        auto& beats = s.make<staple::ParameterRing> (card.firstKnob(), page.parameter ("reverb_hold_note"));
        auto& sync = s.make<staple::IconButton> ("Gate Hold Sync", Icon::note);
        auto& binding = s.make<WetGateBinding> (card, gate,
                                                WetGateBinding::Parameters { page.parameter ("reverb_gate"), page.parameter ("reverb_threshold"),
                                                                             page.parameter ("reverb_release"), nullptr, &page.parameter ("reverb_gate_auto") },
                                                history, &clear);
        binding.bindSectionBypass (page.parameter ("reverb_gate_bypass"), duck, page.parameter ("reverb_duck"));
        binding.bindHold (hold, beats, sync, page.parameter ("reverb_hold_sync"), page.parameter ("reverb_hold_note"));
        clear.onClick = [&history, &p = page.processor] {
            history.setAsOneEdit ({ { &p.parameter ("reverb_duck"), 0.0f }, { &p.parameter ("reverb_gate"), 0.0f } });
        };
        fitStudy (s, frame, width, height);
    }
    {
        auto& s = page.add ("reverb1   /   Frequency", "ui/plugkit/ui/eq/EqDisplay.h + DecayResponse.h",
                        "Double-click to add a Post EQ band. In Decay EQ, drag the shelves to change bass and treble decay. The shaded tail follows the Decay wheel.", 670, 310);
        frequencyLayers (page, s, s.stage(), 0, analysis);
    }
    {
        auto& s = page.add ("reverb1   /   Decay", controls + "Wheel.h + ValueText.h",
                            "Turn Decay to its 20 second endpoint for Infinite. Change the space using the dots.", 286, 260);
        auto& wheel = decayWheel (page, s);
        s.place (wheel, juce::Rectangle<int> (wheel.idealWidth(), wheel.idealHeight()).withCentre ({ 143, 130 }));
        s.setHoverTarget (wheel.knob());
    }
    {
        auto& s = page.add ("reverb1   /   Field floor", "ui/plugkit/ui/FieldFloor.h",
                            "The perspective grid, time marks, input and width guides beneath the reflections.", 440, 220);
        auto& view = s.make<Painted> ([&s] (juce::Graphics& g, juce::Rectangle<int> area) {
            FieldFloor floor;
            floor.setArea (area.toFloat());
            floor.setTimeScale (4.0, 8.0);
            floor.paintGrid (g);
            floor.paintDepthMarks (g, { { 1.0, "500 ms" }, { 2.0, "1 s" }, { 4.0, "2 s" }, { 8.0, "4 s" } });
            floor.paintInput (g, -12.0);
            floor.paintWidth (g, "Width 100%", false, false, staple::LookAndFeel::accent (s, colour::curveMain));
        });
        s.place (view, s.stageBounds());
        s.setFixed (true);
    }
    {
        auto& s = page.add ("reverb1   /   Decay response", "ui/plugkit/ui/DecayResponse.h",
                            "A 2.4 second tail with longer bass decay and shorter treble decay.", 440, 220);
        auto& response = s.make<DecayResponse>();
        response.setDecay ([] (double hz) { return DecayResponse::tankDecaySeconds (hz, 2.4, 1.5, 0.55); });
        response.setSize (440, 220);
        auto& view = s.make<Painted> ([&s, &response] (juce::Graphics& g, juce::Rectangle<int>) {
            response.paint (g, staple::LookAndFeel::accent (s, colour::curveMain));
        });
        s.place (view, s.stageBounds());
        s.setFixed (true);
    }
}

void noisePage (PageContext& page)
{
    auto& specimen = page.add ("Noise spectrum", "ui/plugkit/ui/NoiseView.h",
                               "Synthetic input and a slow noise average in dBFS. Amber marks eight harmonics of 60 Hz.", 900, 300);
    auto& view = specimen.make<plugkit::ui::NoiseView>();
    view.prepare (48000);
    view.showRolling();
    view.setHum (60, 8, 0.94);
    plugkit::MeanTap tap;
    tap.prepare (48000);
    juce::Random noise (20261217);
    for (int frame = 0; frame < 120; ++frame)
    {
        for (int i = 0; i < 800; ++i)
        {
            const double t = juce::MathConstants<double>::twoPi * (800 * frame + i) / 48000;
            double sample = 0.025 * (noise.nextDouble() - 0.5);
            for (int h = 1; h <= 8; ++h)
                sample += std::sin (60 * h * t) * 0.04 / h;
            if (frame >= 114)
                sample += 0.15 * std::sin (880 * t);
            tap.push (float (sample));
        }
        view.advance (tap, 1.0 / 60);
    }
    specimen.place (view, specimen.stageBounds());
    specimen.setFixed (true);
}

void eqPage (PageContext& page)
{
    dynamicPage (page);
    {
        auto& s = page.add ("eq1   /   Gain Scale", "FooterReadout.h  /  GainScaleReadout",
                            "Drag to scale all bands together. Arrow keys step 5%, or 1% with Shift. Double-click for 100%.", 286, 56);
        auto& scale = gainScaleControl (s, page.processor);
        s.place (scale, s.stageBounds().withSizeKeepingCentre (scale.getIdealWidth(), t::footer::itemHeight));
        s.setHoverTarget (scale);
    }
    {
        auto& s = page.add ("eq1   /   Analyzer", "ui/plugkit/ui/AnalyzerPopover.h",
                            "Click a row or press Space to cycle. Arrow keys adjust Tilt in half-decibel steps.", 286, 310);
        analyzerControl (s, { 13, 270, 132, 28 });
    }
    {
        auto& s = page.add ("eq1   /   Node hover card", "ui/plugkit/ui/eq/HoverCard.h",
                            "Band 3 pinned open for editing. For pointer tracking and dismissal, try the EQ display below.", 410, 220);
        auto& live = s.keep (std::make_shared<LiveEq>());
        const juce::Point<float> node { 205.0f, 178.0f };
        auto& marker = s.make<Painted> ([node] (juce::Graphics& g, juce::Rectangle<int> area) {
            g.setColour (t::band[2].withAlpha (0.3f));
            g.drawHorizontalLine (178, 0.0f, static_cast<float> (area.getWidth()));
            g.setColour (t::band[2]);
            g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre (node));
        });
        s.place (marker, s.stageBounds());
        auto& card = s.make<plugkit::ui::eq::HoverCard> (live, live.editing);
        s.place (card, s.stageBounds());
        card.show (3, node, s.stageBounds());
        s.setHoverTarget (card);
    }
    {
        auto& s = page.add ("eq1   /   Detection range", controls + "RangeBar.h",
                            "Drag either limit or move the whole interval. The minimum frequency ratio is 1.25.", 414, 228);
        auto& bar = s.make<staple::RangeBar> ("Detection Low", "Detection High", "Detection Range");
        bar.setRangeColour (t::band[2]);
        s.make<Attachment> (page.parameter ("detect_low"), bar.lowHandle());
        s.make<Attachment> (page.parameter ("detect_high"), bar.highHandle());
        s.place (bar, staple::RangeBar::boundsAbove (s.stageBounds(), 198));
    }
    {
        auto& s = page.add ("EQ curves, handles and ghost", "ui/plugkit/ui/eq/CurvesLayer.h, HandlesLayer.h, GhostLayer.h  (painters)",
                            "eq1's EQ display layers over a set of 6 Bands: each Band's curve and handle, the sum, Band 3 selected, the ghost Bell.",
                            560, 240);
        struct Bands
        {
            std::vector<plugkit::ui::eq::DisplayBand> bands = std::vector<plugkit::ui::eq::DisplayBand> (6);
            std::vector<double> gains = std::vector<double> (6);
            std::vector<float> hover = std::vector<float> (6);
            std::set<int> selected { 3 };
            plugkit::ui::eq::CurveCache curves;
            staple::SoftShadowCache shadows;
        };
        auto& state = s.keep (std::make_shared<Bands>());
        const auto add = [&state] (int slot, plugkit::Shape shape, double frequency, double gain, double q) {
            auto& band = state.bands[static_cast<size_t> (slot - 1)].eq;
            band = { .inUse = true, .shape = shape, .frequency = frequency, .gain = gain, .q = q, .slope = 24.0 };
            state.gains[static_cast<size_t> (slot - 1)] = gain;
        };
        add (1, plugkit::Shape::LowCut, 60.0, 0.0, 0.7);
        add (3, plugkit::Shape::Bell, 400.0, 4.0, 1.2);
        add (4, plugkit::Shape::Bell, 2500.0, -5.0, 2.0);
        add (6, plugkit::Shape::HighShelf, 9000.0, -4.0, 0.7);
        auto& painted = s.make<Painted> ([&state, &s] (juce::Graphics& g, juce::Rectangle<int> area) {
            namespace eq = plugkit::ui::eq;
            g.setColour (colour::bg0);
            g.fillRoundedRectangle (area.toFloat(), t::size::r2);
            const eq::DisplayGeometry geometry { .width = area.getWidth(), .height = area.getHeight(), .rangeDb = 12 };
            plugkit::ui::display::paintGrid (g, geometry);
            const eq::EqFrame frame { .bands = state.bands, .drawnGains = state.gains, .selected = state.selected, .hover = state.hover };
            state.curves.update (geometry, frame);
            state.curves.paint (g, frame, staple::LookAndFeel::accent (s, colour::curveMain));
            eq::paintGhostCurve (g, geometry, eq::ghostBell (geometry, { geometry.xOf (150.0), geometry.yOf (-6.0) }), 48000.0, 1.0f);
            eq::paintHandles (g, geometry, frame, state.shadows, {});
        });
        s.place (painted, s.stageBounds());
        s.setFixed (true);
    }
    {
        auto& s = page.add ("EQ display", "ui/plugkit/ui/eq/EqDisplay.h, HoverCard.h, EqHost.h",
                            "eq1's EQ display over a plugin's own 6 Bands: Band 1 a fixed Low Cut on the plugin's own parameter. "
                            "Double-click adds a Bell, drag moves, rest on a handle for its Hover Card, right-click for the menu.",
                            560, 240);
        auto& live = s.keep (std::make_shared<LiveEq>());
        auto& display = s.make<plugkit::ui::eq::EqDisplay> (live, live.editing);
        s.place (display, s.stageBounds());
        display.selectBand (3);
    }
    {
        auto& s = page.add ("Band panel", "ui/plugkit/ui/eq/BandPanel.h, DynamicRangeRing.h",
                            "eq1's Band panel over a plugin's own Bands, showing Band 3: Shape and Stereo Placement at its sides, Slope, "
                            "Frequency, Gain with its Dynamic Range ring where the Band has one, and Q; arrows step through the Bands.",
                            560, 170);
        auto& live = s.keep (std::make_shared<LiveEq>());
        auto& panel = s.make<plugkit::ui::eq::BandPanel> (live, live.editing);
        s.place (panel, s.stageBounds());
        panel.setAnchor ({ s.stageBounds().getCentreX(), s.stageBounds().getBottom() - 8 });
        panel.show (3);
    }
}

staple::EnvelopeInset& gateEnvelope (Specimen& s, PageContext& page)
{
    auto& attack = page.parameter ("attack");
    auto& hold = page.parameter ("hold");
    auto& release = page.parameter ("release");
    const auto& rise = attack.getNormalisableRange();
    const auto& fall = release.getNormalisableRange();
    const auto travel = plugkit::ui::gate::timingTravel (rise.start, rise.end, hold.getNormalisableRange().end, fall.start, fall.end);
    return s.make<staple::EnvelopeInset> (plugkit::ui::gate::timingParts (attack, hold, release, travel));
}

plugkit::ui::gate::MainControls gateRow (PageContext& page, Specimen& s, plugkit::ui::ThresholdLine* open = nullptr,
                          plugkit::ui::CloseLine* close = nullptr, plugkit::ui::DepthLine* floor = nullptr)
{
    namespace gate = plugkit::ui::gate;
    auto& threshold = s.make<staple::Wheel> (page.parameter ("threshold"), "Threshold", gate::wheelDiameter, gate::thresholdText);
    auto& offset = page.parameter ("hysteresis");
    auto& ring = s.make<staple::RangeRing> (threshold.knob(), "Hysteresis");
    s.make<Attachment> (offset, ring);
    auto& depth = heroDial (page, s, "range", "Depth", staple::Icon::distance, gate::heroDiameter);
    using namespace plugkit::ui;
    auto& strength = page.parameter ("gate_strength");
    auto& response = s.make<gate::Response> (strength, page.parameter ("gate_knee"),
                                             page.parameter ("gate_mode"), [] (double v) {
        return valueText::ratio (v >= 1 ? std::numeric_limits<double>::infinity() : 1.0 / (1.0 - v));
    });
    response.hero.knob().parseTypedValue = [&strength] (const juce::String& text) {
        return strength.convertFrom0to1 (strength.getValueForText (text));
    };
    gate::MainControls row { response.hero, threshold, depth };
    plugkit::ui::gate::configureRow (row, ring, offset);
    if (open && close && floor)
        plugkit::ui::gate::linkGuides (threshold.knob(), depth.knob(), *open, *close, *floor);
    return row;
}

// The studies bind absolute times. Show the departure from the selected source's
// untrimmed envelope and reset each dial to that same time on double-click.
void gateTimes (PageContext& page, Specimen& s, staple::LabelledKnob& attack, staple::LabelledKnob& release,
                staple::ParameterRing& hold)
{
    const auto update = [&attack, &release, &hold, &processor = page.processor] (float) {
        const auto read = [&processor] (const char* id) {
            auto& parameter = processor.parameter (id);
            return parameter.convertFrom0to1 (parameter.getValue());
        };
        using namespace plugkit::gateSource;
        const auto base = timingAt (static_cast<Source> (juce::roundToInt (read ("gate_source"))), read ("gate_character"));
        attack.knob().setArcOrigin (base.attackMs);
        attack.knob().setDoubleClickReturnValue (true, base.attackMs);
        hold.setDoubleClickReturnValue (true, base.holdMs);
        release.knob().setArcOrigin (base.releaseMs);
        release.knob().setDoubleClickReturnValue (true, base.releaseMs);
    };
    hold.textFromValueFunction = plugkit::ui::gate::timeText;
    hold.spokenValue = hold.textFromValueFunction;
    s.make<juce::ParameterAttachment> (page.parameter ("gate_source"), update);
    s.make<juce::ParameterAttachment> (page.parameter ("gate_character"), update).sendInitialUpdate();
}

void gatePanel (PageContext& page, Specimen& s, staple::ControlStrip& slab, plugkit::ui::gate::MainControls heroes, juce::Rectangle<int> area)
{
    using namespace plugkit::ui;
    s.place (slab, {});
    s.place (heroes.ratio, {});
    s.place (heroes.threshold, {});
    s.place (heroes.depth, {});
    auto place = [&s] (auto& item) -> auto& { s.place (item, {}); return item; };
    auto dial = [&] (const char* id, const char* label, const char* hint, staple::LabelledKnob::Reading format) -> auto& {
        return place (s.make<staple::LabelledKnob> (page.parameter (id), label, gate::sideDiameter, format, hint));
    };
    auto& attack = dial ("attack", "Attack", "Set how quickly the gate opens.", gate::timeText);
    auto& release = dial ("release", "Release", "Set how quickly the gate closes. Drag the ring for Hold.", gate::timeText);
    auto& hold = s.make<staple::ParameterRing> (release.knob(), page.parameter ("hold"));
    gate::PanelControls group { slab, heroes, attack, release, hold };
    gate::configurePanel (group);
    gateTimes (page, s, attack, release, hold);
    gate::layOutPanel (group, area);
    s.setHoverTarget (heroes.threshold.knob());
}

void gatePage (PageContext& page)
{
    {
        using namespace plugkit::ui;
        using Record = LevelGraph::Levels;
        auto& s = page.add ("gate1   /   Gate and Duck study", "LevelGraph + ThresholdLine + DepthLine + CloseLine + EnvelopeInset",
                            "Drag the threshold, closing offset or depth in the graph. Adjust timing in the inset or drag Character in the footer to adjust the envelope. Gate attenuates gaps and Duck attenuates bursts. Choose a source or trigger from a simulated external key. Hold the headphones to audition the key. The Detector study shows the filter curve. The live editor adds the key spectrum.", gate::windowWidth, gate::windowHeight);
        auto& slab = s.make<staple::ControlStrip>();
        auto& threshold = page.parameter ("threshold");
        auto& depth = s.make<DepthLine> (page.parameter ("range"), threshold);
        auto& close = s.make<CloseLine> (page.parameter ("hysteresis"), threshold, "Hysteresis");
        auto& line = s.make<ThresholdLine> (threshold);
        auto heroes = gateRow (page, s, &line, &close, &depth);
        constexpr int width = gate::windowWidth - shellWidth (0), height = gate::windowHeight - shellHeight (0);
        auto& source = s.make<preview::GateFeed> (page.processor);
        auto& history = s.make<LevelHistory<Record>> (s.stage(), source);
        auto& graph = s.make<LevelGraph> (history, &Record::inputDb, &Record::outputDb, &Record::gainReductionDb,
                                         page.processor, *page.processor.parameterState().getRawParameterValue ("bypass"));
        s.place (graph, {});
        s.place (depth, {});
        s.place (close, {});
        s.place (line, {});
        auto& inset = gateEnvelope (s, page);
        s.place (inset, {});
        const juce::Rectangle<int> area { 0, 0, width, height };
        gatePanel (page, s, slab, heroes, area);
        const auto columns = gate::layOutGraph (area, slab, graph, line, close, depth, inset);
        auto& meter = s.make<GainReductionMeter> (std::make_unique<ShownLevel<Record>> (history, &Record::gainReductionDb, 0.0), "Gate reduction", depth.getMaximum());
        auto& grLabel = s.make<MeterLabel> ("GR");
        s.place (meter, {});
        s.place (grLabel, {});
        grLabel.place (meter, columns.reduction);
        studyMeter (s, columns.output.getRight(), columns.output.getBottom(), source.output);
        history.tick (0);
        auto& frame = mountStudy (page, s, "gate1", &source.output);
        auto& body = frame.editor.study;
        auto& detector = s.make<gate::DetectorControls> (page.processor.parameterState(), frame.session.editHistory(),
            *page.processor.parameterState().getRawParameterValue ("bypass"), page.parameter ("gate_hp_on"),
            page.parameter ("gate_hp"), page.parameter ("gate_lp_on"), page.parameter ("gate_lp"), page.parameter ("gate_slope"));
        detector.mount (body);
        detector.onListen = [&processor = page.processor] (bool held) { processor.set ("gate_listen", held ? 1.0f : 0.0f); };
        s.make<juce::ParameterAttachment> (page.parameter ("gate_listen"), [&detector] (float active) {
            detector.listen.setToggleState (active > 0.5f, juce::dontSendNotification);
        }).sendInitialUpdate();
        detector.change = [&detector, &graph, &depth, &line, &close, &inset] (bool filters) {
            detector.show (filters, { &graph, &depth, &close, &line, &inset });
        };
        detector.change (false);
        detector.layout (graph.getBounds().withBottom (slab.getY()), inset);
        line.keepPillClearOf (line.getLocalArea (&inset, inset.getLocalBounds()).toFloat());
        fitStudy (s, frame, width, height);
    }
    {
        auto& s = page.add ("gate1   /   Control panel", "GateControls.h + ControlStrip + Wheel",
                            "Use the Threshold ring for Hysteresis and the Release ring for Hold. Adjust Knee on the Ratio ring in Gate mode.",
                            plugkit::ui::gate::windowWidth - shellWidth (0), 240);
        auto& slab = s.make<staple::ControlStrip>();
        auto heroes = gateRow (page, s);
        gatePanel (page, s, slab, heroes, s.stageBounds());
    }
    {
        auto& s = page.add ("gate1   /   Main controls", controls + "Wheel.h",
                            "Threshold carries Hysteresis on its ring. Ratio carries Knee. Choose a source to set the envelope.", 420, 262);
        auto row = gateRow (page, s);
        s.place (row.ratio, {});
        s.place (row.threshold, {});
        s.place (row.depth, {});
        plugkit::ui::gate::layOutRow (row, { 0, 0, 420, 220 });
        auto& source = dynamic_cast<juce::AudioParameterChoice&> (page.parameter ("gate_source"));
        auto& selector = s.make<staple::ViewSelector> ("Source");
        selector.attach (source);
        s.place (selector, { 118, 224, 184, 30 });
#if defined (PLUGKIT_GALLERY_EDITORS)
        if (! findProduct ("gate1"))
#endif
        {
            auto& timing = s.make<preview::GateTiming> (page.processor);
            s.make<juce::ParameterAttachment> (source, [&timing] (float) { timing.update (true); });
            s.make<juce::ParameterAttachment> (page.parameter ("gate_character"), [&timing] (float) { timing.update (false); }).sendInitialUpdate();
        }
        s.setHoverTarget (row.threshold.knob());
    }
    {
        auto& s = page.add ("EnvelopeInset", controls + "EnvelopeInset.h",
                            "An envelope's rise, hold and fall in a display corner, a handle per part (gate1's Timing inset).", 260, 130);
        auto& inset = gateEnvelope (s, page);
        s.place (inset, { 0, 6, inset.idealWidth(), staple::EnvelopeInset::height });
        s.fitStage();
    }
    {
        auto& s = page.add ("Timing controls", controls + "LabelledKnob.h + ParameterRing.h",
                            "Adjust Hold on the Release ring. Double-click to restore the time set by Character.", 260, 130);
        auto timingDial = [&] (const char* id, const char* name, int x) -> staple::LabelledKnob& {
            auto& dial = s.make<staple::LabelledKnob> (page.parameter (id), name, plugkit::ui::gate::sideDiameter,
                                                       plugkit::ui::gate::timeText);
            dial.setLook (staple::Knob::Look::refined);
            dial.knob().setNumericFace (plugkit::ui::gate::timeText);
            s.place (dial, { x, 6, 110, dial.idealHeight() });
            return dial;
        };
        auto& attack = timingDial ("attack", "Attack", 10);
        auto& release = timingDial ("release", "Release", 140);
        auto& hold = s.make<staple::ParameterRing> (release.knob(), page.parameter ("hold"));
        hold.setStyle (staple::ParameterRing::Style::hairline);
        release.addAndMakeVisible (hold);
        hold.setBounds (release.knob().getBounds());
        gateTimes (page, s, attack, release, hold);
    }
}

void tooltipsPage (PageContext& page)
{
    {
        auto& s = page.add ("Knob readouts", controls + "KnobTooltip.h",
                            "Hover or drag to see the current value. Double-click the readout to type a value.", 304, 132);
        int x = 2;
        for (auto [id, name, icon, hint] : {
                 std::tuple { "mix", "Mix", staple::Icon::mix, "Blend the dry and processed signals." },
                 std::tuple { "pre_delay_ms", "Pre-delay", staple::Icon::predelay, "Set the delay before the reverb begins." },
                 std::tuple { "distance", "Distance", staple::Icon::distance, "Move the source nearer or farther away." } })
        {
            auto& dial = s.make<staple::LabelledKnob> (page.parameter (id), name, refined::small);
            dial.setLook (staple::Knob::Look::refined, icon);
            dial.setHint (hint);
            s.place (dial, { x, 10, 100, dial.idealHeight() });
            if (x == 2 && page.state == State::hover)
            {
                auto& preview = s.make<staple::KnobTooltip> (dial.knob());
                s.stage().addAndMakeVisible (preview);
                preview.setInterceptsMouseClicks (false, false);
                s.setOnShown ([&preview] { preview.refresh(); });
                s.setHoverTarget (dial.knob());
            }
            x += 100;
        }
    }
    {
        auto& s = page.add ("Bottom help bar", "ui/plugkit/ui/HelpStrip.h",
                            "Move between the switches to compare their help. Collapse the bar with the chevron and click the lip to reopen it. The Gallery bar stays below the scrolling page.", 652, 100);
        auto& bar = s.make<plugkit::ui::HelpStrip> (s.stage());
        int x = 14;
        for (auto [name, hint] : {
                 std::pair { "Bypass", "Hear the unprocessed input." },
                 std::pair { "Delta", "Listen to the difference between the input and output." },
                 std::pair { "Unity", "Compensate for gain changes when comparing settings." } })
        {
            auto& button = s.make<staple::PillButton> (name);
            button.setClickingTogglesState (true);
            staple::setHelp (button, hint, name);
            s.place (button, { x, 14, button.idealWidth(), 26 });
            if (x == 14)
                s.setOnShown ([&bar, &button] { bar.showHelpOf (&button); });
            x += button.idealWidth() + 12;
        }
        s.place (bar, { 0, 88 - bar.idealHeight(), 652, bar.idealHeight() });
        bar.onToggle = [&bar] (bool) { bar.setBounds (0, 88 - bar.idealHeight(), bar.getWidth(), bar.idealHeight()); };
    }
}

using CompressorState = std::shared_ptr<preview::Compressor>;

staple::HeroRow& compressorRow (PageContext&, Specimen&, const CompressorState&);

void followDetectorPower (PageContext& page, Specimen& s, juce::Component& control, const juce::String& id)
{
    const auto* bypass = id.startsWith ("band3_") ? "band3_bypass"
                       : id == "detect_low" || id == "comp_hp_slope" ? "hp_bypass" : "lp_bypass";
    s.make<juce::ParameterAttachment> (page.parameter (bypass), [&control] (float off) {
        control.setEnabled (off < 0.5f);
    }).sendInitialUpdate();
}

void detectionButtons (PageContext& page, Specimen& s, juce::Component& parent, int centre, int y, int gap)
{
    for (auto [id, name] : { std::pair { "hp_bypass", "Low Cut" }, { "band3_bypass", "Bell" }, { "lp_bypass", "High Cut" } })
    {
        auto& button = s.make<staple::PillButton> (name);
        button.setClickingTogglesState (true);
        auto& attachment = s.make<juce::ParameterAttachment> (page.parameter (id), [&button] (float bypass) {
            button.setToggleState (bypass < 0.5f, juce::dontSendNotification);
        });
        attachment.sendInitialUpdate();
        button.onClick = [&button, &attachment] { attachment.setValueAsCompleteGesture (button.getToggleState() ? 0 : 1); };
        parent.addAndMakeVisible (button);
        button.setBounds (juce::Rectangle<int> (button.idealWidth(), 24).withCentre ({ centre, y }));
        centre += gap;
    }
}

void detectorListen (Specimen& s, juce::Component& parent, CompressorState model, int x, int y)
{
    auto& listen = s.make<staple::IconButton> ("Detection Audition", staple::Icon::headphones);
    plugkit::ui::detector::configureAudition (listen, [&listen, model] (bool held) {
        if (held) model->listen = &listen;
        else if (model->listen.getComponent() == &listen) model->listen = nullptr;
    }, "Hold to see the filtered detector on the output meters. Gallery audio is silent.");
    parent.addAndMakeVisible (listen);
    listen.setBounds (x, y, 28, 24);
}

staple::SlideOutPanel& compressorGate (PageContext& page, Specimen& s, const CompressorState& model)
{
    using namespace plugkit::ui;
    auto& enabled = page.parameter ("gate_on");
    auto& panel = s.make<staple::SlideOutPanel> (-60, 0, "Gate Attack", "Attack", "Gate Release", "Release");
    auto& power = s.make<staple::IconButton> ("Gate", staple::Icon::power);
    auto& hold = s.make<staple::ParameterRing> (panel.secondKnob(), page.parameter ("comp_gate_hold"));
    auto& range = s.make<PopoverSlider> (PopoverSlider::Fill::fromLeft, "Gate Range");
    auto& position = s.make<staple::ChoiceChip> (page.parameter ("comp_gate_position"), model->history, staple::ChoiceChip::Config {});
    auto& binding = s.make<WetGateBinding> (panel, power, WetGateBinding::Parameters {
        enabled, page.parameter ("gate_threshold"), page.parameter ("comp_gate_release"),
        nullptr, nullptr, &page.parameter ("comp_gate_attack") }, model->history);
    binding.bindDynamics (hold, range, page.parameter ("comp_gate_range"), position, power);
    panel.threshold().readLevel = [model] { return model->input; };
    return panel;
}

juce::Component& compressorStereo (PageContext& page, Specimen& s)
{
    auto& row = s.make<juce::Component> ("Saturation and stereo");
    row.setSize (664, 112);
    auto& power = s.make<staple::IconButton> ("Saturation", staple::Icon::power);
    power.setTitle ("Saturation");
    power.setClickingTogglesState (true);
    s.make<juce::ButtonParameterAttachment> (page.parameter ("saturation"), power);
    staple::setHelp (power, "Switch saturation on or off.", "Saturation");
    row.addAndMakeVisible (power);
    power.setIconSize (13.0f);
    auto selector = [&] (int x, int width, const char* id, const char* name, const char* hint) -> auto& {
        auto& choice = s.make<staple::SegmentedSwitch> (page.parameter (id));
        choice.setRefined (true);
        staple::setHelp (choice, hint, name);
        row.addAndMakeVisible (choice);
        choice.setBounds (juce::Rectangle<int> (std::min (width, choice.idealWidth()), choice.height).withCentre ({ x, 44 }));
        auto& label = s.make<juce::Label>();
        label.setText (name, juce::dontSendNotification);
        label.setFont (staple::font (staple::tokens::size::fs1, staple::Weight::medium));
        label.setColour (juce::Label::textColourId, colour::refinedLabel);
        label.setJustificationType (juce::Justification::centred);
        row.addAndMakeVisible (label);
        label.setBounds (x - width / 2, 85, width, 16);
        return choice;
    };
    auto knob = [&] (int x, const char* id, const char* name, staple::Icon glyph, const char* hint) -> auto& {
        auto& dial = s.make<staple::LabelledKnob> (page.parameter (id), name, t::knob::frequency);
        dial.setLook (staple::Knob::Look::refined, glyph);
        dial.setHint (hint);
        row.addAndMakeVisible (dial);
        dial.alignInColumn ({ x - 54, 0, 108, row.getHeight() }, 44, 85);
        return dial;
    };
    selector (120, 170, "comp_position", "SATURATION", "Pre adds saturation before compression. Post adds it after compression.");
    auto& drive = knob (264, "comp_drive", "Drive", staple::Icon::clip, "Set the amount of saturation. Adjust Colour on the outer ring.");
    auto& colourRing = s.make<staple::ParameterRing> (drive.knob(), page.parameter ("comp_colour"));
    colourRing.setStyle (staple::ParameterRing::Style::hairline);
    staple::setHelp (colourRing, "Set how much distortion the selected style adds during compression.", "Colour");
    drive.addAndMakeVisible (colourRing);
    drive.alignInColumn (drive.getBounds(), 44, 85);
    colourRing.setBounds (drive.knob().getBounds());
    power.setBounds (staple::Wheel::cornerBounds (drive.knob(), row, staple::Wheel::Corner::upperRight,
                                                 static_cast<float> (colourRing.getWidth()) / 2).constrainedWithin (row.getLocalBounds()));
    selector (440, 216, "comp_placement", "PROCESSING", "Process both channels, the centre, or the stereo difference.");
    auto& link = knob (604, "comp_link", "Stereo Link", staple::Icon::distance, "At 100% both channels follow the louder key.");
    // Colour belongs to the compressor style and stays available with saturation off.
    drive.off = [&on = page.parameter ("saturation")] { return on.getValue() < 0.5f; };
    s.make<juce::ParameterAttachment> (page.parameter ("saturation"), [&drive] (float on) {
        drive.knob().setEnabled (on > 0.5f);
        drive.repaint();
    }).sendInitialUpdate();
    s.make<juce::ParameterAttachment> (page.parameter ("comp_placement"), [&link] (float mode) {
        link.setEnabled (mode < 0.5f);
    }).sendInitialUpdate();
    return row;
}

staple::IconButton& autoReleaseAction (PageContext& page, Specimen& s)
{
    auto& button = s.make<staple::IconButton> ("Auto Release", staple::Icon::automatic);
    button.setTitle ("Auto Release");
    button.setIconSize (13.0f);
    button.setClickingTogglesState (true);
    staple::setHelp (button, "Auto adapts recovery to the music. Release sets the base time.", "Auto Release");
    s.make<juce::ButtonParameterAttachment> (page.parameter ("auto_release"), button);
    return button;
}

void compressorPreview (PageContext& page, const CompressorState& model)
{
    using namespace plugkit::ui;
    constexpr int width = preview::CompressorEditor::width, height = preview::CompressorEditor::height;
    auto& s = page.add ("comp1   /   Quick prototype", "EditorShell + FaderColumn + EqDisplay + PluginFooter",
                        "Gallery experiment. Pull Threshold down for more compression. Choose Detail for gate timing, key source, saturation and stereo processing. Levels are simulated.", width, height);
    s.keep (model);
    auto& frame = s.make<preview::CompressorFrame> (page.processor, 1.0f, *model);
    s.onFit = [&s, &frame] (int available) { s.fitWindow (available, frame.editor, frame, width, height); };
    s.place (frame, { 0, 0, width, height });
    auto& editor = frame.editor;
    auto place = [&editor] (juce::Component& c, juce::Rectangle<int> bounds) {
        editor.body.addAndMakeVisible (c);
        c.setBounds (bounds);
    };
    auto& compact = s.make<juce::Component> ("Compact controls");
    auto& expanded = s.make<juce::Component> ("Expanded controls");
    place (compact, { 0, 0, 564, 316 });
    place (expanded, { 0, 0, 884, 662 });
    staple::markOverlayLayer (expanded);
    auto& edit = s.make<eq::BandEditing> (model->bands, model->history);
    auto& eqView = s.make<eq::EqDisplay> (*model, edit);
    expanded.addAndMakeVisible (eqView);
    eqView.setBounds (0, 36, 884, 386);
    detectionButtons (page, s, expanded, 274, 16, 157);
    detectorListen (s, expanded, model, 844, 4);
    for (const auto& [id, x] : { std::pair { "comp_hp_slope", 12 }, { "comp_lp_slope", 684 } })
    {
        auto& slope = s.make<PopoverSlider> (PopoverSlider::Fill::fromLeft, page.parameter (id).getName (64));
        expanded.addAndMakeVisible (slope);
        slope.setBounds (x, 0, 144, PopoverSlider::height);
        s.make<Attachment> (page.parameter (id), slope);
        slope.describe (page.parameter (id));
        followDetectorPower (page, s, slope, id);
        staple::setHelp (slope, "Set the detector filter slope in decibels per octave.");
    }
    auto& strip = s.make<staple::ControlStrip>();
    expanded.addAndMakeVisible (strip);
    strip.setBounds (0, 404, 884, 258);
    strip.setBulge (442.0f, refined::wheelCompact);
    auto& fullRow = compressorRow (page, s, model);
    expanded.addAndMakeVisible (fullRow);
    fullRow.setBounds (12, 648 - fullRow.idealHeight(), 860, fullRow.idealHeight());
    auto& gate = compressorGate (page, s, model);
    expanded.addChildComponent (gate);
    auto& tab = s.make<staple::SectionTab> ("Gate");
    expanded.addAndMakeVisible (tab);
    WetGateBinding::attachTab (tab, gate, [&eqView] { return eqView.getBounds(); });
    tab.setBounds (872 - tab.idealWidth(), 431, tab.idealWidth(), staple::SectionTab::idealHeight());
    tab.isOn = [model] { return model->value ("gate_on") > 0.5; };
    s.make<juce::ParameterAttachment> (page.parameter ("gate_on"), [&tab] (float) { tab.repaint(); });
    if (page.state == State::hover) page.processor.set ("comp_view", 1);
    auto& layout = page.parameter ("comp_view");
    const auto row = staple::compactRow::layOut ({ 0, 12, preview::CompressorEditor::compactWidth, 286 }, 3, 222, 94);
    auto& slab = s.make<staple::ControlSlab>();
    auto placeCompact = [&compact] (juce::Component& c, juce::Rectangle<int> bounds) {
        compact.addAndMakeVisible (c);
        c.setBounds (bounds);
    };
    placeCompact (slab, row.slab);
    auto& wheel = s.make<staple::Wheel> (page.parameter ("comp"), "Comp", refined::large,
                                         [model] (double v) { return model->value ("comp_follow") > 0.5 ? juce::String (v, 0) + "%" : plugkit::ui::valueText::signedDb (model->value ("comp_threshold")); });
    s.make<juce::ParameterAttachment> (page.parameter ("comp_follow"), [&wheel] (float on) {
        wheel.setFaceCaption (on > 0.5f ? "" : "Manual");
        wheel.repaint();
    }).sendInitialUpdate();
    s.make<juce::ParameterAttachment> (page.parameter ("comp_threshold"), [&wheel] (float) { wheel.repaint(); });
    wheel.setLook (staple::Knob::Look::refined);
    placeCompact (wheel, juce::Rectangle<int> (wheel.idealWidth(), wheel.idealHeight()).withCentre (row.controls[1].getCentre()));


    struct Reduction final : LevelReading
    {
        explicit Reduction (preview::Compressor& state) : compressor (state) {}
        double next (double) override { return compressor.reduction; }
        preview::Compressor& compressor;
    };
    auto& meter = s.make<GainReductionMeter> (std::make_unique<Reduction> (*model), "Compact gain reduction", 24.0);
    auto& output = s.make<preview::CompressorOutput> (*model);
    auto& out = s.make<OutputMeter> (output);
    auto& meters = s.make<juce::Component>();
    place (meters, row.meters.reduced (0, 14));
    auto& grLabel = s.make<MeterLabel> ("GR");
    auto& outLabel = s.make<MeterLabel> ("Out");
    meters.addAndMakeVisible (meter);
    meters.addAndMakeVisible (out);
    meters.addAndMakeVisible (grLabel);
    meters.addAndMakeVisible (outLabel);

    auto& quick = s.make<juce::Component> ("Quick controls");
    place (quick, { 0, 0, 884, 520 });
    auto put = [&quick] (juce::Component& c, juce::Rectangle<int> bounds) {
        quick.addAndMakeVisible (c);
        c.setBounds (bounds);
    };
    s.make<preview::CompressorFeed> (s.stage(), output);
    staple::markOverlayLayer (quick);
    auto& spectrum = s.make<eq::EqDisplay> (*model, edit);
    spectrum.setDisplayHelp ("Drag the outer nodes to filter bass or treble in the detector. Drag the bell to change sensitivity.", "Detector EQ");
    put (spectrum, { 106, 0, 778, 520 });
    auto& threshold = page.parameter ("comp_threshold");
    auto& fader = s.make<staple::FaderColumn> ("Threshold", "Pull down for more compression", -60, 0);
    put (fader, { 0, 0, 88, 520 });
    fader.fader().describe (threshold);
    fader.fader().readLevel = [model] { return model->input; };
    s.make<staple::ThresholdAttachment> (fader.fader(), threshold, nullptr, nullptr);
    s.make<juce::ParameterAttachment> (threshold, [&fader] (float) { fader.repaint(); });
    s.setHoverTarget (fader.fader());
    // Keep the less-used stereo and drive order controls in a footer popover.
    auto& processing = s.make<FooterReadout> ("Saturation and stereo", "SAT", "");
    auto& popup = s.make<staple::Popover>();
    auto& options = compressorStereo (page, s);
    popup.setCardSize (options.getWidth() + 24, options.getHeight() + 16);
    popup.addAndMakeVisible (options);
    options.setTopLeftPosition (popup.getCardBounds().getTopLeft().translated (12, 8));
    processing.makeDraggable ("Drive", "Click to edit saturation and stereo settings. Drag to adjust Drive.");
    s.make<Attachment> (page.parameter ("comp_drive"), processing.setting());
    auto refresh = [&processing, &p = page.processor] (float) {
        const auto& drive = p.parameter ("comp_drive");
        const auto db = juce::String (drive.convertFrom0to1 (drive.getValue()), 1);
        processing.setting().setEnabled (p.parameter ("saturation").getValue() > 0.5f);
        processing.setButtonText (processing.setting().isEnabled() ? "SAT +" + db + " dB" : juce::String ("SAT Off"));
    };
    for (auto id : { "comp_drive", "saturation" })
        s.make<juce::ParameterAttachment> (page.parameter (id), refresh).sendInitialUpdate();
    processing.onClick = [&popup, &processing] {
        if (popup.isOpen()) popup.close();
        else
        {
            popup.open (processing, staple::Popover::Placement::above);
            processing.setOpen (true);
        }
    };
    popup.onClose = [&processing] { processing.setOpen (false); };
    editor.footer.addRight (processing, [&processing] { return processing.isVisible() ? 108 : 0; });
    editor.showControls = [&compact, &expanded, &tab, &quick, &meters, &processing, &popup, &editor, &meter, &out, &grLabel, &outLabel,
                           compactMeters = row.meters.reduced (0, 14)] (bool simple, bool small) {
        if (popup.isOpen()) popup.close();
        if (simple || small) tab.setOpen (false);
        processing.setVisible (! simple);
        editor.footer.resized();
        quick.setVisible (simple);
        meters.setBounds (small ? compactMeters : juce::Rectangle<int> (906, 0, 94, simple ? 520 : 662));
        auto columns = meters.getLocalBounds();
        grLabel.place (meter, columns.removeFromLeft (t::layout::meterWidth));
        outLabel.place (out, columns.removeFromRight (t::layout::meterWidth));
        compact.setVisible (small);
        expanded.setVisible (! simple && ! small);
    };
    s.make<juce::ParameterAttachment> (layout, [&editor] (float selected) {
        editor.quickMode = selected < 0.5f;
        editor.resized();
    }).sendInitialUpdate();

    // Create each control once. A style change never destroys a focused slider or its attachment.
    auto add = [&] (int column, bool primary, const char* id, const char* name, staple::Icon glyph) {
        auto& p = page.parameter (juce::String (id) == "hp_on" ? "hp_bypass" : id);
        const auto area = row.controls[static_cast<size_t> (column)];
        juce::Component* control = nullptr;
        if (p.isBoolean())
        {
            auto& button = s.make<staple::PillButton> (name);
            button.setClickingTogglesState (true);
            if (juce::String (id) == "hp_on")
            {
                auto& link = s.make<juce::ParameterAttachment> (p, [&button] (float v) {
                    button.setToggleState (v < 0.5f, juce::dontSendNotification);
                });
                link.sendInitialUpdate();
                button.onClick = [&button, &link] { link.setValueAsCompleteGesture (button.getToggleState() ? 0 : 1); };
            }
            else
                s.make<juce::ButtonParameterAttachment> (p, button);
            placeCompact (button, juce::Rectangle<int> (button.idealWidth(), 24).withCentre ({ area.getCentreX(), area.getY() + 166 }));
            control = &button;
        }
        else
        {
            auto& dial = s.make<staple::LabelledKnob> (p, name, primary ? t::knob::gain : t::knob::frequency);
            dial.setLook (staple::Knob::Look::refined, glyph);
            if (juce::String (id) == "detect_low")
                plugkit::ui::eq::setBandGlyph (dial.knob(), plugkit::ui::eq::BandGlyph::frequency);
            const juce::String target (id);
            if (target == "comp_drive" || target == "gate_threshold" || target == "detect_low")
            {
                const bool inverted = target == "detect_low";
                const auto* powerId = inverted ? "hp_bypass" : target == "comp_drive" ? "saturation" : "gate_on";
                s.make<juce::ParameterAttachment> (page.parameter (powerId), [&dial, inverted] (float on) {
                    dial.knob().setEnabled ((on > 0.5f) != inverted);
                }).sendInitialUpdate();
            }
            if (juce::String (id) == "comp_colour")
                dial.setHint ("Turn up Colour for more saturation as gain reduction increases. Watch the Out meters.");
            if (juce::String (id) == "gate_threshold")
            {
                auto& knob = dial.knob();
                auto& ring = s.make<staple::LevelRing> (knob, page.parameter ("reduction_scale"),
                    [model] (double) { return model->gateReduction; }, staple::LevelRing::Reading { true, colour::dynLive });
                knob.setEndDotsVisible (false);
                knob.setRing (&ring, refined::ringLane + 1.0f, refined::ringOffset);
                staple::setHelp (knob, "Turn to set the gate threshold. The outer ring shows how much the gate takes away.", "Gate Threshold");
            }
            placeCompact (dial, { area.getX(), area.getY() + (primary ? 0 : 132), area.getWidth(), dial.idealHeight() });
            if (juce::String (id) == "comp_release")
            {
                auto& button = autoReleaseAction (page, s);
                placeCompact (button, staple::Wheel::cornerBounds (dial.knob(), compact, staple::Wheel::Corner::upperRight));
                s.make<juce::ParameterAttachment> (page.parameter ("comp_style"), [&button] (float value) {
                    const auto& style = preview::compressorStyles.at (static_cast<size_t> (juce::roundToInt (value)));
                    button.setVisible (juce::String (style.secondaryB) == "auto_release");
                }).sendInitialUpdate();
            }
            control = &dial;
        }
        s.make<juce::ParameterAttachment> (page.parameter ("comp_style"), [column, primary, control, id] (float value) {
            const auto& style = preview::compressorStyles.at (static_cast<size_t> (juce::roundToInt (value)));
            const auto* selected = column == 0 ? (primary ? style.primaryA : style.secondaryA)
                                               : (primary ? style.primaryB : style.secondaryB);
            control->setVisible (juce::String (selected) == id);
        }).sendInitialUpdate();
    };
    using I = staple::Icon;
    add (0, true, "comp_attack", "Attack", I::attack);
    add (0, true, "comp_colour", "Colour", I::character);
    add (0, true, "gate_threshold", "Gate Threshold", I::duck);
    add (0, false, "knee", "Knee", I::inflate);
    add (0, false, "comp_hold", "Hold", I::lookahead);
    add (0, false, "hp_on", "Low Cut", I::tone);
    add (0, false, "comp_colour", "Colour", I::character);
    add (0, false, "comp_range", "Range", I::distance);
    add (0, false, "gate_on", "Gate", I::duck);
    add (2, true, "comp_release", "Release", I::release);
    add (2, true, "detect_low", "Low Cut", I::tone);
    add (2, true, "comp_drive", "Drive", I::clip);
    add (2, false, "hp_on", "On", I::tone);
    add (2, false, "comp_hold", "Hold", I::lookahead);
    add (2, false, "saturation", "Saturation", I::character);
}

void compressorDetection (PageContext& page, const CompressorState& model)
{
    using namespace plugkit::ui;
    auto& s = page.add ("comp1   /   Detection EQ", "EqDisplay + BandParameters + BandEditing",
                        "Enable Low Cut, Bell or High Cut below the graph to edit it. Drag cuts horizontally. Drag the bell for frequency and gain, or scroll for Q.", 632, 372);
    s.keep (model);
    staple::markOverlayLayer (s.stage());
    auto& edit = s.make<eq::BandEditing> (model->bands, model->history);
    auto& display = s.make<eq::EqDisplay> (*model, edit);
    s.place (display, { 0, 0, 632, 222 });
    int x = 1;
    for (auto [id, label] : { std::pair { "detect_low", "Low Cut" }, { "comp_hp_slope", "Slope" },
                              { "band3_frequency", "Frequency" }, { "band3_gain", "Gain" }, { "band3_q", "Q" },
                              { "comp_lp_slope", "Slope" }, { "detect_high", "High Cut" } })
    {
        auto& dial = s.make<staple::LabelledKnob> (page.parameter (id), label, refined::small);
        dial.setLook (staple::Knob::Look::refined, juce::String (id) == "band3_gain" ? staple::Icon::inflate : staple::Icon::tone);
        followDetectorPower (page, s, dial.knob(), id);
        s.place (dial, { x, 272, 90, dial.idealHeight() });
        x += 90;
    }
    detectionButtons (page, s, s.stage(), 91, 244, 225);
    detectorListen (s, s.stage(), model, 602, 232);
}

staple::HeroRow& compressorRow (PageContext& page, Specimen& s, const CompressorState& model)
{
    namespace compressor = plugkit::ui::compressor;
    auto& comp = heroDial (page, s, "comp", "Comp", staple::Icon::transients, refined::wheelCompact);
    auto& attack = heroDial (page, s, "comp_attack", "Attack", staple::Icon::attack, compressor::plainDiameter);
    auto& release = heroDial (page, s, "comp_release", "Release", staple::Icon::release, compressor::ringDiameter);
    staple::useUnitEntry (attack.knob(), "ms");
    staple::useUnitEntry (release.knob(), "ms");
    auto& hold = s.make<staple::ParameterRing> (release.knob(), page.parameter ("comp_hold"));
    hold.setStyle (staple::ParameterRing::Style::hairline);
    staple::setHelp (hold, "Keep gain reduction steady for this long before release begins.", "Hold");
    release.addRing (hold);
    release.setTopIcons ({ &autoReleaseAction (page, s) });
    auto& panel = s.make<staple::SlideOutPanel> (-60, 0, "Ratio", "Ratio", "", "");
    panel.setKnobs (staple::SlideOutPanel::Knobs::oneWithRing);
    panel.firstKnob().setBipolar (false);
    panel.threshold().describe (page.parameter ("comp_threshold"));
    s.make<staple::ThresholdAttachment> (panel.threshold(), page.parameter ("comp_threshold"), nullptr, nullptr);
    refine (panel.firstKnob(), staple::Icon::transients);
    s.make<Attachment> (page.parameter ("ratio"), panel.firstKnob());
    auto& knee = s.make<staple::ParameterRing> (panel.firstKnob(), page.parameter ("knee"));
    knee.setStyle (staple::ParameterRing::Style::hairline);
    staple::setHelp (knee, "Increase the knee for a gentler transition around the threshold.", "Knee");
    panel.addRing (knee);
    auto& follow = s.make<staple::PillButton> ("Follow");
    follow.setClickingTogglesState (true);
    panel.setMiddle (&follow);
    auto& label = s.make<juce::Label>();
    label.setFont (staple::font (staple::tokens::size::fs2, staple::Weight::medium));
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, colour::refinedLabel);
    label.setInterceptsMouseClicks (false, false);
    panel.addAndMakeVisible (label);
    auto& row = s.make<staple::HeroRow>();
    plugkit::ui::compressor::addMainRow (row, attack, release, comp, panel, [model] { return model->value ("comp_follow") > 0.5; },
                                          page.parameter ("comp_threshold"));
   #if defined (PLUGKIT_GALLERY_COMP1)
    if (page.liveEditor) bindCompLearn (*page.liveEditor, s, comp);
   #endif
    s.make<juce::ParameterAttachment> (page.parameter ("comp_threshold"), [&comp] (float) { comp.knob().repaint(); });
    row.add (heroDial (page, s, "comp_range", "Range", staple::Icon::distance, compressor::plainDiameter));
    auto& drive = heroDial (page, s, "comp_drive", "Drive", staple::Icon::clip, compressor::ringDiameter);
    auto& colourRing = s.make<staple::ParameterRing> (drive.knob(), page.parameter ("comp_colour"));
    colourRing.setStyle (staple::ParameterRing::Style::hairline);
    staple::setHelp (colourRing, "Set how much distortion the style adds during compression.", "Colour");
    drive.addRing (colourRing);
    auto& saturation = s.make<staple::IconButton> ("Saturation", staple::Icon::power);
    saturation.setTitle ("Saturation");
    saturation.setIconSize (13.0f);
    saturation.setClickingTogglesState (true);
    staple::setHelp (saturation, "Switch saturation on or off.", "Saturation");
    s.make<juce::ButtonParameterAttachment> (page.parameter ("saturation"), saturation);
    drive.setTopIcons ({ &saturation });
    s.make<juce::ParameterAttachment> (page.parameter ("saturation"), [&drive] (float on) {
        drive.knob().setEnabled (on > 0.5f);
    }).sendInitialUpdate();
    row.add (drive);
    label.setBounds (follow.getBounds().translated (0, -26));
    s.make<juce::ParameterAttachment> (page.parameter ("comp_follow"), [&comp, &follow] (float on) {
        comp.knob().repaint();
        follow.setToggleState (on > 0.5f, juce::dontSendNotification);
    }).sendInitialUpdate();
    auto& threshold = page.parameter ("comp_threshold");
    s.make<juce::ParameterAttachment> (threshold, [&threshold, &label] (float) {
        label.setText (threshold.getCurrentValueAsText(), juce::dontSendNotification);
    }).sendInitialUpdate();
    follow.onClick = [model, &follow, live = page.hasLiveEditor] {
        const bool enable = follow.getToggleState();
        if (enable && ! live)
            model->follow (static_cast<float> (model->value ("comp")));
        model->processor.set ("comp_follow", enable ? 1 : 0);
    };
    return row;
}

void compressorStudy (PageContext& page, const CompressorState& model)
{
    auto& s = page.add ("comp1   /   Main controls", controls + "HeroRow.h + SlideOutPanel.h",
                        page.hasLiveEditor ? "Learn Threshold uses the live detector. Open the drawer to fine-tune it. Turning Comp resumes Follow and adjusts threshold and ratio together."
                                           : "Turn Comp to adjust threshold and ratio together. Open the drawer to adjust them independently.", 860, 200);
    auto& row = compressorRow (page, s, model);
    s.place (row, { 0, (200 - row.idealHeight()) / 2, 860, row.idealHeight() });
    s.setHoverTarget (row);
    if (page.hasLiveEditor) return; // The product supplies the curve and handles Follow.
    for (auto id : { "comp_threshold", "ratio" })
        s.make<juce::ParameterAttachment> (page.parameter (id), [model] (float) {
            model->processor.set ("comp_follow", 0);
        });
    s.make<juce::ParameterAttachment> (page.parameter ("comp"), [model] (float amount) {
        model->follow (amount);
        model->processor.set ("comp_follow", 1);
    }).sendInitialUpdate();
}

void compPage (PageContext& page)
{
    using namespace plugkit::ui;
    auto model = std::make_shared<preview::Compressor> (page.processor);
    compressorPreview (page, model);
    {
        auto& study = page.add ("comp1   /   Gate", "SlideOutPanel + WetGateBinding",
                                "Switch Gate on to adjust its threshold and range. Hold surrounds Release. Choose Pre or Post to gate before or after compression.", 212, 180);
        study.keep (model);
        auto& card = compressorGate (page, study, model);
        study.place (card, card.getLocalBounds().withCentre (study.stageBounds().getCentre()));
    }
    {
        auto& study = page.add ("comp1   /   Saturation and stereo", "SegmentedSwitch + LabelledKnob",
                                "Use the Drive ring to adjust Colour even with saturation off. Enable saturation to hear the Drive setting in a host. Choose Stereo to unlink the channels, or process only Mid or Side.", 664, 112);
        auto& row = compressorStereo (page, study);
        study.place (row, row.getLocalBounds());
    }
    auto& s = page.add ("Transfer curve", "ui/plugkit/ui/TransferCurveGraph.h",
                        "The read-only rings follow the graph. Threshold meters the simulated input. Ratio shows gain reduction from 0 to 24 dB, counterclockwise. Drag the faces to edit.", 530, 350);
    struct Detector final : LevelReading
    {
        explicit Detector (CompressorState state) : model (std::move (state)) {}
        double next (double) override { return model->detector; }
        CompressorState model;
    };
    auto& bypass = *page.processor.parameterState().getRawParameterValue ("bypass");
    auto& graph = s.make<TransferCurveGraph> ([model] { return model->curve(); },
        std::make_unique<Detector> (model), bypass, [] (const plugkit::dynamics::Curve& curve) {
        return "Threshold " + juce::String (curve.thresholdDb, 1) + " dB, ratio " + juce::String (1.0 / curve.inverseRatio, 1)
             + " to 1, knee " + juce::String (curve.kneeDb, 1) + " dB";
    });
    s.place (graph, { 0, 0, 344, 344 });
    int y = 8;
    for (auto [id, label, icon] : { std::tuple { "comp_threshold", "Threshold", staple::Icon::duck },
                                    std::tuple { "ratio", "Ratio", staple::Icon::transients },
                                    std::tuple { "knee", "Knee", staple::Icon::inflate } })
    {
        auto& dial = s.make<staple::LabelledKnob> (page.parameter (id), label, refined::small);
        dial.setLook (staple::Knob::Look::refined, icon);
        if (juce::String (id) != "knee")
        {
            const bool reduction = juce::String (id) == "ratio";
            auto& knob = dial.knob();
            auto& meter = s.make<staple::LevelRing> (knob, page.parameter (reduction ? "reduction_scale" : "comp_threshold"),
                [&graph, reduction] (double) {
                    if (const auto dot = graph.dot())
                        return reduction ? dot->x - dot->y : dot->x;
                    return reduction ? 0.0 : -80.0;
                }, staple::LevelRing::Reading { reduction, reduction ? colour::dynLive : colour::anSc });
            knob.setEndDotsVisible (false);
            knob.setRing (&meter, refined::ringLane + 1.0f, refined::ringOffset);
        }
        s.place (dial, { 392, y, 150, dial.idealHeight() });
        y += 112;
    }
    auto& timing = page.add ("Timing response", "ui/plugkit/ui/TimingResponseInset.h",
                             "Drag Attack or Release horizontally. Hold Shift for fine control. Each half shows gain reduction on its own logarithmic time axis.", 406, 204);
    auto& inset = timing.make<TimingResponseInset>();
    timing.place (inset, timing.stageBounds());
    timing.setHoverTarget (inset.attack);
    for (auto* h : { &inset.attack, &inset.release })
    {
        auto& param = page.parameter (h == &inset.attack ? "comp_attack" : "comp_release");
        timing.make<juce::SliderParameterAttachment> (param, *h);
        h->setDoubleClickReturnValue (true, param.convertFrom0to1 (param.getDefaultValue()));
        h->setArrowSteps (h == &inset.attack ? 0.5 : 5, h == &inset.attack ? 0.05 : 0.5);
    }
    auto refresh = [&inset, &processor = page.processor] {
        // Parameter callbacks may precede the state tree's copy of the new value.
        auto read = [&processor] (const char* id) {
            auto& parameter = processor.parameter (id);
            return parameter.convertFrom0to1 (parameter.getValue());
        };
        std::vector<TimingResponseInset::Sample> rise, recovery;
        const double attack = read ("comp_attack"), release = read ("comp_release"), hold = read ("comp_hold");
        for (int i = 0; i <= 100; ++i)
        {
            const double ms = std::pow (10.0, i * 0.04);
            rise.push_back ({ ms / 10, 12 * (1 - std::exp (-ms / (10 * attack))) });
            recovery.push_back ({ ms, 12 * std::exp (-std::max (0.0, ms - hold) / release) });
        }
        inset.attack.setValue (attack, juce::dontSendNotification);
        inset.release.setValue (release, juce::dontSendNotification);
        inset.setResponse (std::move (rise), std::move (recovery), hold);
    };
    for (auto id : { "comp_attack", "comp_hold", "comp_release" })
        timing.make<juce::ParameterAttachment> (page.parameter (id), [refresh] (float) { refresh(); });
    refresh();
    compressorStudy (page, model);
    compressorDetection (page, model);
    if (page.hasLiveEditor)
    {
        // Keep the Quick signal selector local. The production connector
        // applies the profile and supplies the values the engine plays.
        s.make<juce::ParameterAttachment> (page.parameter ("comp_source"), [model] (float index) {
            model->source = juce::roundToInt (index);
        }).sendInitialUpdate();
        return;
    }
    s.make<juce::ParameterAttachment> (page.parameter ("comp_style"), [model] (float index) {
        if (! model->loadingSource)
            model->select (static_cast<size_t> (juce::roundToInt (index)));
    }).sendInitialUpdate();
    s.make<juce::ParameterAttachment> (page.parameter ("comp_source"), [model] (float index) {
        model->chooseSource (static_cast<size_t> (juce::roundToInt (index)));
    }).sendInitialUpdate();
}

} // namespace

const std::vector<PageInfo>& pages()
{
    static const std::vector<PageInfo> all {
        { "eq1", "eq1", "Band editing, dynamics, detection and analyzer settings.", eqPage, true },
        { "reverb1", "reverb1", "Tail, room, plate and field views linked to the decay wheel.", reverbPage, true },
        { "limiter1", "limiter1", "History, loudness, quality settings and linked strips.", limiterPage, true },
        { "gate1", "gate1", "Gate and Duck with live reduction, threshold, hysteresis and timing.", gatePage, true },
        { "comp1", "comp1", "Compression, detector EQ, timing and transfer curve.", compPage, true },
        { "delay1", "delay1", "Ping-pong echoes, stereo field, loop response and tap controls.", delayPage, true },
#if defined (PLUGKIT_GALLERY_NOISE1)
        { "noise1", "noise1", "Learn a noise profile, reduce hum and hiss, then inspect the removed signal.", [] (PageContext&) {}, true },
#endif
        { "Complete editor", "editor", "A working plugin window with simulated audio levels and a separate Gallery session.", [] (PageContext& page) { editorPage (page); } },
        { "Plugin footer", "footer", "Selectors, readouts and toggles with the complete editor below.", footerPage },
        { "Switches and tabs", "switches", "Section tabs, the view selector, switches, pills, chips and section icons.", switchesPage },
        { "Tooltips", "tooltips", "Editable values and the plugin help bar below the footer.", tooltipsPage },
        { "Meters and footer", "meters", "Output and Gain Reduction meters, the Output readout and its popover.", metersPage },
        { "Knobs and rings", "knobs", "From a single Knob to a Wheel with a value, satellite, dots and corner actions.", [](PageContext& page) { knobsPage (page); wheelExamples (page); } },
        { "Tokens", "tokens", "Staple's colours, type, radii and spacing (staple/Tokens.h, staple/Fonts.h).", tokensPage },
        { "Icons", "icons", "Every staple::Icon, and the IconButton toggle they sit on.", iconsPage },
        { "Noise spectrum", "noise", "Input, profile, harmonics and confidence.", noisePage },
    };
    return all;
}

} // namespace gallery
