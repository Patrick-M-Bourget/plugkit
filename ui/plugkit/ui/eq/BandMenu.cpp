// Copied from eq1's plugin/BandMenu.cpp (eq1 at d715e43), made generic; listed in eq1#231.

#include "plugkit/ui/eq/BandMenu.h"

#include "plugkit/ui/ValueText.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace plugkit::ui::eq
{

namespace
{
// The Slope list's values, in dB/oct; Brickwall follows them.
constexpr std::array<double, 9> listedSlopes { 6.0, 12.0, 18.0, 24.0, 30.0, 36.0, 48.0, 72.0, 96.0 };

// Off a default by more than its parameter's round trip through a normalised value: log ranges don't give their
// defaults back exactly.
bool differs (double value, double defaultValue) { return std::abs (value - defaultValue) > 1.0e-5 * std::max (1.0, std::abs (defaultValue)); }

bool isBrickwall (const DisplayBand& band) { return isCut (band.eq.shape) && band.eq.brickwall; }
} // namespace

juce::String slopeText (double slope, bool brickwall) { return brickwall ? juce::String ("Brickwall") : valueText::slope (slope); }

juce::PopupMenu slopeMenu (BandEditing& edit, const std::vector<int>& slots)
{
    std::vector<DisplayBand> bands;
    for (int slot : slots)
        bands.push_back (edit.band (slot));
    const auto any = [&] (auto&& predicate) { return std::any_of (bands.begin(), bands.end(), predicate); };
    // Ticked when at least one Band is one the item applies to, and every such Band has its value.
    const auto shared = [&] (auto&& appliesTo, auto&& hasValue) {
        return any (appliesTo) && std::all_of (bands.begin(), bands.end(), [&] (const DisplayBand& b) { return ! appliesTo (b) || hasValue (b); });
    };
    // The Slope parameter is continuous: a listed value is ticked where every Band holds it, within its parameter's round trip.
    const auto withSlope = [] (const DisplayBand& b) { return hasSlope (b.eq.shape); };
    const auto cut = [] (const DisplayBand& b) { return isCut (b.eq.shape); };
    juce::PopupMenu slopes;
    for (double slope : listedSlopes)
        slopes.addItem (valueText::slope (slope),
                        true,
                        shared (withSlope, [slope] (const DisplayBand& b) { return ! isBrickwall (b) && ! differs (b.eq.slope, slope); }),
                        [&edit, slots, slope] { edit.setSlope (slots, slope); });
    if (! slots.empty() && edit.parameters().isDetector (slots.front())) return slopes;
    slopes.addItem ("Brickwall", any (cut), shared (cut, isBrickwall), [&edit, slots] { edit.setBrickwall (slots); });
    return slopes;
}

juce::PopupMenu BandMenu::build() const
{
    juce::PopupMenu menu;
    std::vector<DisplayBand> bands;
    for (int slot : selection)
        bands.push_back (editing.band (slot));
    const auto any = [&] (auto&& predicate) { return std::any_of (bands.begin(), bands.end(), predicate); };
    const auto shared = [&] (auto&& appliesTo, auto&& hasValue) {
        return any (appliesTo) && std::all_of (bands.begin(), bands.end(), [&] (const DisplayBand& b) { return ! appliesTo (b) || hasValue (b); });
    };
    const auto all = [] (const DisplayBand&) { return true; };
    // The actions keep the selection by copy and BandEditing by reference: they outlive this BandMenu.
    auto& edit = editing;
    const auto slots = selection;
    const auto& parameters = editing.parameters();
    const bool anyMovable = std::any_of (slots.begin(), slots.end(), [&] (int slot) { return edit.canChangeShape (slot); });
    const bool anyDeletable = std::any_of (slots.begin(), slots.end(), [&] (int slot) { return edit.canDelete (slot); });

    if (parameters.detectorOnly())
    {
        if (! slots.empty())
        {
            const bool off = ! any ([] (const DisplayBand& b) { return ! b.eq.bypass; });
            menu.addItem (off ? "Enable" : "Bypass", [&edit, slots, off] { edit.setBypass (slots, ! off); });
            if (slots.size() == 1 && anyMovable)
            {
                juce::PopupMenu shapes;
                for (const auto shape : BandParameters::detectorShapes)
                    shapes.addItem (shapeNames()[static_cast<int> (shape)], true, bands.front().eq.shape == shape,
                                    [&edit, slots, shape] { edit.setShape (slots, shape); });
                menu.addSubMenu ("Shape", shapes);
            }
            if (slots.size() == 1 && parameters.find (slots.front(), field::slope))
                menu.addSubMenu ("Slope", slopeMenu (editing, selection));
        }
        if (selectAll) menu.addItem ("Select All", selectAll);
        return menu;
    }

    // Paste, with the Bands on the clipboard that fit into the free Band Slots.
    const auto pasted = clipboardBands (format, clipboard);
    const auto toPaste = static_cast<int> (pasted.size());
    const int pastes = std::min (toPaste, editing.freeSlots());
    const auto addPaste = [&] {
        menu.addItem (pastes > 0 && pastes < toPaste ? "Paste (" + juce::String (pastes) + " of " + juce::String (toPaste) + ")" : juce::String ("Paste"),
                      pastes > 0,
                      false,
                      [&edit, pasted, selectPasted = select] { selectPasted (edit.paste (pasted)); });
    };

    if (! bands.empty())
    {
        // Group commands act on the entire selection. Never change an inactive band silently.
        const bool editable = ! any ([] (const DisplayBand& b) { return b.eq.bypass; });
        const bool dynamicsEditable = editable && ! any ([] (const DisplayBand& b) { return b.dynamicsBypass && b.dynamicRange != 0.0; });
        const bool allBypassed = ! any ([] (const DisplayBand& b) { return ! b.eq.bypass; });
        const bool anyBypassable = std::any_of (slots.begin(), slots.end(), [&] (int slot) { return parameters.find (slot, field::bypass) != nullptr; });
        menu.addItem (allBypassed ? "Remove Bypass" : "Bypass", anyBypassable, false, [&edit, slots, allBypassed] { edit.setBypass (slots, ! allBypassed); });
        menu.addItem ("Invert Gain", dynamicsEditable && any ([] (const DisplayBand& b) { return hasGain (b.eq.shape); }), false, [&edit, slots] { edit.invertGain (slots); });
        if (parameters.find (slots.front(), field::dynamicRange) != nullptr)
        {
            // A Shape with dynamics whose every dynamics setting is already its default has nothing to clear.
            const bool toClear = std::any_of (slots.begin(), slots.end(), [&] (int slot) {
                const auto band = edit.band (slot);
                if (! hasDynamics (band.eq.shape))
                    return false;
                if (differs (band.dynamicRange, 0.0) || band.dynamicsBypass)
                    return true;
                return std::any_of (parameters.extraFields().begin(), parameters.extraFields().end(), [&] (const auto& extra) {
                    return extra.dynamics && differs (parameters.value (slot, extra.name, extra.defaultValue), extra.defaultValue);
                });
            });
            menu.addItem ("Clear Dynamics", dynamicsEditable && toClear, false, [&edit, slots] { edit.clearDynamics (slots); });
        }

        menu.addSeparator();
        juce::PopupMenu shapes;
        for (int i = 0; i < shapeNames().size(); ++i)
        {
            const auto shape = static_cast<Shape> (i);
            shapes.addItem (shapeNames()[i], true, shared (all, [shape] (const DisplayBand& b) { return b.eq.shape == shape; }),
                            [&edit, slots, shape] { edit.setShape (slots, shape); });
        }
        menu.addSubMenu ("Shape", shapes, editable && anyMovable);

        menu.addSubMenu ("Slope", slopeMenu (editing, selection), editable && any ([] (const DisplayBand& b) { return hasSlope (b.eq.shape); }));

        juce::PopupMenu placements;
        for (int i = 0; i < placementNames().size(); ++i)
        {
            const auto placement = static_cast<StereoPlacement> (i);
            placements.addItem (placementNames()[i],
                                true,
                                shared (all, [placement] (const DisplayBand& b) { return b.eq.placement == placement; }),
                                [&edit, slots, placement] { edit.setPlacement (slots, placement); });
        }
        menu.addSubMenu ("Stereo Placement", placements, editable && stereoPlacementAvailable && anyMovable);

        menu.addSeparator();
        const auto copy = [&edit, slots, toClipboard = copyToClipboard, format = format] { toClipboard (copiedText (format, edit, slots)); };
        menu.addItem ("Cut", anyDeletable, false, [copy, deleteBands = deleteSelection] {
            copy();
            deleteBands();
        });
        menu.addItem ("Copy", copy);
        addPaste();
        const auto toSplit = static_cast<int> (std::count_if (slots.begin(), slots.end(), [&] (int slot) {
            return edit.canChangeShape (slot) && edit.band (slot).eq.placement == StereoPlacement::Stereo;
        }));
        const int splits = std::min (toSplit, editing.freeSlots());
        menu.addItem (splits > 0 && splits < toSplit ? "Split (" + juce::String (splits) + " of " + juce::String (toSplit) + ")" : juce::String ("Split"),
                      editable && stereoPlacementAvailable && splits > 0,
                      false,
                      [&edit, slots, selectLefts = select] { selectLefts (edit.split (slots)); });
        menu.addSeparator();
        menu.addItem ("Delete", anyDeletable, false, deleteSelection);
    }
    else
    {
        addPaste();
    }
    if (selectAll != nullptr)
    {
        menu.addSeparator();
        menu.addItem ("Select All", selectAll);
    }
    return menu;
}

} // namespace plugkit::ui::eq
