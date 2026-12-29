// Copied from eq1's plugin/BandEditing.cpp (eq1 at d715e43), made generic over BandParameters; listed in eq1#231.

#include "plugkit/ui/eq/BandEditing.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

namespace plugkit::ui::eq
{

BandEditing::BandEditing (BandParameters& parameters, EditHistory& editHistory) : bands (parameters), history (editHistory) {}

BandEditing::~BandEditing()
{
    endDrag();
    endDynamicRangeDrag();
}

void BandEditing::setWithinGesture (int slot, const juce::String& name, double value)
{
    if (auto* p = parameter (slot, name))
        p->setValueNotifyingHost (p->convertTo0to1 (p->getNormalisableRange().snapToLegalValue (static_cast<float> (value))));
}

void BandEditing::set (int slot, const juce::String& name, double value)
{
    auto* p = parameter (slot, name);
    if (p == nullptr)
        return;
    p->beginChangeGesture();
    setWithinGesture (slot, name, value);
    p->endChangeGesture();
}

double BandEditing::storedGain (double heard) const
{
    const double gainScale = bands.gainScale();
    return gainScale > 0.0 ? heard / gainScale : 0.0;
}

bool BandEditing::isFull() const { return freeSlots() == 0; }

int BandEditing::freeSlots() const { return static_cast<int> (lowestFreeSlots().size()); }

std::vector<int> BandEditing::lowestFreeSlots() const
{
    std::vector<int> free;
    for (int slot = 1; slot <= slots(); ++slot)
        if (! bands.isFixed (slot) && parameter (slot, field::inUse) != nullptr && ! band (slot).eq.inUse)
            free.push_back (slot);
    return free;
}

void BandEditing::setDefaults (int slot, bool adding)
{
    const BandSettings defaults;
    set (slot, field::shape, static_cast<double> (defaults.shape));
    set (slot, field::q, defaults.q);
    set (slot, field::slope, defaults.slope);
    set (slot, field::brickwall, static_cast<double> (defaults.brickwall));
    set (slot, field::placement, static_cast<double> (defaults.placement));
    set (slot, field::dynamicRange, 0.0);
    for (const auto& extra : bands.extraFields())
        if (extra.setOnAdd || ! adding)
            set (slot, extra.name, extra.defaultValue);
    set (slot, field::dynamicsBypass, 0.0);
    set (slot, field::bypass, 0.0);
}

std::optional<int> BandEditing::add (double frequency, double gain)
{
    const auto free = lowestFreeSlots();
    if (free.empty())
        return std::nullopt;
    const int slot = free.front();
    // The slot's settings first, so the audio never plays the Band with what the slot held before.
    history.beginTransaction();
    set (slot, field::shape, static_cast<double> (BandSettings {}.shape));
    set (slot, field::frequency, frequency);
    set (slot, field::gain, bands.gainPlainOf (slot, storedGain (gain)));
    setDefaults (slot, true);
    set (slot, field::inUse, 1.0);
    history.endTransaction();
    return slot;
}

std::optional<int> BandEditing::grab (double frequency)
{
    history.beginTransaction();
    const auto slot = add (frequency, 0.0);
    if (! slot)
    {
        history.endTransaction();
        return slot;
    }
    beginDrag ({ *slot });
    grabbing = true;
    return slot;
}

void BandEditing::deleteBand (int slot)
{
    if (canDelete (slot))
        set (slot, field::inUse, 0.0);
}

void BandEditing::deleteBands (const std::vector<int>& slotsToDelete)
{
    history.beginTransaction();
    for (int slot : slotsToDelete)
        deleteBand (slot);
    history.endTransaction();
}

namespace
{
bool changes (juce::RangedAudioParameter* parameter, double plain)
{
    if (! parameter) return false;
    const auto next = parameter->getNormalisableRange().snapToLegalValue (static_cast<float> (plain));
    return ! juce::approximatelyEqual (next, parameter->convertFrom0to1 (parameter->getValue()));
}

void setParameter (juce::RangedAudioParameter& parameter, float plain)
{
    if (! changes (&parameter, plain)) return;
    parameter.beginChangeGesture();
    parameter.setValueNotifyingHost (parameter.convertTo0to1 (plain));
    parameter.endChangeGesture();
}
} // namespace

void BandEditing::activate (int slot)
{
    if (auto* power = bands.detector (slot).enabled)
        setParameter (*power, 1.0f);
}

void BandEditing::beginDrag (std::vector<int> slotsToDrag)
{
    endDrag();
    for (int slot : slotsToDrag)
    {
        const auto settings = band (slot).eq;
        if (settings.bypass && (slotsToDrag.size() != 1 || ! bands.isDetector (slot))) continue;
        dragged.push_back ({ slot, settings.frequency, settings.gain, (hasGain (settings.shape) || bands.gainMapping (slot).toDb) && parameter (slot, field::gain) != nullptr, settings.bypass });
        if (auto* p = parameter (slot, field::frequency))
            p->beginChangeGesture();
        if (dragged.back().movesGain)
            parameter (slot, field::gain)->beginChangeGesture();
    }
}

void BandEditing::dragBy (double frequencyRatio, double gainOffset)
{
    if (dragged.empty())
        return;
    for (const auto& d : dragged)
        if (! d.pendingActivation && band (d.slot).eq.bypass)
        {
            endDrag();
            return;
        }
    gainOffset = storedGain (gainOffset);
    // The furthest the group can go before one of its Bands leaves a range.
    for (const auto& d : dragged)
    {
        if (const auto* p = parameter (d.slot, field::frequency))
        {
            const auto& range = p->getNormalisableRange();
            frequencyRatio = juce::jlimit (range.start / d.frequency, range.end / d.frequency, frequencyRatio);
        }
        if (d.movesGain)
        {
            const auto& range = parameter (d.slot, field::gain)->getNormalisableRange();
            const double lowest = bands.gainDbOf (d.slot, range.start), highest = bands.gainDbOf (d.slot, range.end);
            gainOffset = juce::jlimit (lowest - d.gain, highest - d.gain, gainOffset);
        }
    }
    for (auto& d : dragged)
    {
        if (d.pendingActivation)
        {
            if (! changes (parameter (d.slot, field::frequency), d.frequency * frequencyRatio)
                && ! (d.movesGain && changes (parameter (d.slot, field::gain), d.gain + gainOffset)))
                continue;
            activate (d.slot);
            d.pendingActivation = false;
        }
        setWithinGesture (d.slot, field::frequency, d.frequency * frequencyRatio);
        if (d.movesGain)
            setWithinGesture (d.slot, field::gain, bands.gainPlainOf (d.slot, d.gain + gainOffset));
    }
}

void BandEditing::endDrag()
{
    for (const auto& d : dragged)
    {
        if (auto* p = parameter (d.slot, field::frequency))
            p->endChangeGesture();
        if (d.movesGain)
            parameter (d.slot, field::gain)->endChangeGesture();
    }
    dragged.clear();
    if (std::exchange (grabbing, false))
        history.endTransaction();
}

void BandEditing::beginDynamicRangeDrag (int slot)
{
    endDynamicRangeDrag();
    auto* p = parameter (slot, field::dynamicRange);
    if (p == nullptr)
        return;
    rangeDragged = slot;
    history.beginTransaction();
    p->beginChangeGesture();
}

void BandEditing::dragDynamicRangeTo (double heardEnd)
{
    const double gainScale = bands.gainScale();
    if (rangeDragged == 0 || gainScale < 0.01)
        return;
    const auto current = band (rangeDragged);
    if (current.eq.bypass || (isDynamic (current) && current.dynamicsBypass))
    {
        endDynamicRangeDrag();
        return;
    }
    const double stored = heardEnd / gainScale - current.eq.gain;
    setWithinGesture (rangeDragged, field::dynamicRange, std::round (stored * 2.0) / 2.0);
}

void BandEditing::endDynamicRangeDrag()
{
    if (rangeDragged == 0)
        return;
    parameter (std::exchange (rangeDragged, 0), field::dynamicRange)->endChangeGesture();
    history.endTransaction();
}

void BandEditing::setDynamicRange (int slot, double dynamicRange) { set (slot, field::dynamicRange, dynamicRange); }

void BandEditing::nudge (const std::vector<int>& slotsToNudge, double semitones, double gainOffset)
{
    // A drag from where the Bands are, so they stop together as a drag's do.
    beginDrag (slotsToNudge);
    dragBy (std::pow (2.0, semitones / 12.0), gainOffset);
    endDrag();
}

void BandEditing::scaleQ (int slot, double factor)
{
    const double q = band (slot).eq.q * factor;
    if (! bands.isDetector (slot) || ! band (slot).eq.bypass)
        return set (slot, field::q, q);
    if (! changes (parameter (slot, field::q), q)) return;
    history.beginTransaction();
    activate (slot);
    set (slot, field::q, q);
    history.endTransaction();
}

void BandEditing::scaleQ (const std::vector<int>& slotsToScale, double factor)
{
    history.beginTransaction();
    for (int slot : slotsToScale)
        if (! band (slot).eq.bypass || (slotsToScale.size() == 1 && bands.isDetector (slot))) scaleQ (slot, factor);
    history.endTransaction();
}

void BandEditing::setShape (int slot, Shape shape)
{
    if (auto* choice = bands.detector (slot).shape)
    {
        const auto& options = BandParameters::detectorShapes;
        auto it = std::find (options.begin(), options.end(), shape);
        if (it == options.end() || band (slot).eq.shape == shape) return;
        history.beginTransaction();
        activate (slot);
        setParameter (*choice, static_cast<float> (it - options.begin()));
        history.endTransaction();
    }
    else if (canChangeShape (slot))
        set (slot, field::shape, static_cast<double> (shape));
}

void BandEditing::editEach (const std::vector<int>& slotsToEdit, const std::function<void (int, const DisplayBand&)>& edit)
{
    history.beginTransaction();
    for (int slot : slotsToEdit)
        edit (slot, band (slot));
    history.endTransaction();
}

void BandEditing::setBypass (const std::vector<int>& slotsToEdit, bool bypass)
{
    editEach (slotsToEdit, [&] (int slot, const DisplayBand&) {
        if (auto* power = bands.detector (slot).enabled)
            setParameter (*power, bypass ? 0.0f : 1.0f);
        else
            set (slot, field::bypass, bypass ? 1.0 : 0.0);
    });
}

void BandEditing::invertGain (const std::vector<int>& slotsToEdit)
{
    editEach (slotsToEdit, [&] (int slot, const DisplayBand& settings) {
        if (! hasGain (settings.eq.shape))
            return;
        set (slot, field::gain, bands.gainPlainOf (slot, -settings.eq.gain));
        set (slot, field::dynamicRange, -settings.dynamicRange);
    });
}

void BandEditing::clearDynamics (const std::vector<int>& slotsToEdit)
{
    editEach (slotsToEdit, [&] (int slot, const DisplayBand& settings) {
        if (! hasDynamics (settings.eq.shape))
            return;
        set (slot, field::dynamicRange, 0.0);
        for (const auto& extra : bands.extraFields())
            if (extra.dynamics)
                set (slot, extra.name, extra.defaultValue);
        set (slot, field::dynamicsBypass, 0.0);
    });
}

void BandEditing::setShape (const std::vector<int>& slotsToEdit, Shape shape)
{
    editEach (slotsToEdit, [&] (int slot, const DisplayBand& current) {
        if (slotsToEdit.size() > 1 && bands.isDetector (slot) && current.eq.bypass) return;
        setShape (slot, shape);
    });
}

void BandEditing::setSlope (const std::vector<int>& slotsToEdit, double slope)
{
    editEach (slotsToEdit, [&] (int slot, const DisplayBand& settings) {
        if (! hasSlope (settings.eq.shape))
            return;
        if (settings.eq.bypass && bands.isDetector (slot))
        {
            if (slotsToEdit.size() != 1 || ! changes (parameter (slot, field::slope), slope)) return;
            activate (slot);
        }
        set (slot, field::slope, slope);
        if (isCut (settings.eq.shape))
            set (slot, field::brickwall, 0.0);
    });
}

void BandEditing::setBrickwall (const std::vector<int>& slotsToEdit)
{
    editEach (slotsToEdit, [&] (int slot, const DisplayBand& settings) {
        if (isCut (settings.eq.shape))
            set (slot, field::brickwall, 1.0);
    });
}

void BandEditing::setPlacement (const std::vector<int>& slotsToEdit, StereoPlacement placement)
{
    editEach (slotsToEdit, [&] (int slot, const DisplayBand&) {
        if (! bands.isFixed (slot))
            set (slot, field::placement, static_cast<double> (placement));
    });
}

std::vector<int> BandEditing::split (const std::vector<int>& slotsToSplit)
{
    std::vector<int> stereo;
    for (int slot : slotsToSplit)
        if (const auto settings = band (slot).eq; settings.inUse && settings.placement == StereoPlacement::Stereo && ! bands.isFixed (slot)
                                                  && parameter (slot, field::placement) != nullptr)
            stereo.push_back (slot);
    std::sort (stereo.begin(), stereo.end(), [this] (int a, int b) {
        return std::pair (band (a).eq.frequency, a) < std::pair (band (b).eq.frequency, b);
    });

    // Each Right half takes the next free slot, lowest first.
    const auto free = lowestFreeSlots();
    stereo.resize (std::min (stereo.size(), free.size()));
    std::vector<int> lefts;
    history.beginTransaction();
    for (size_t i = 0; i < stereo.size(); ++i)
    {
        const int slot = stereo[i], right = free[i];
        // The new Band's settings first, by normalised value so they are exact.
        for (const auto& name : bands.fields())
        {
            if (name == field::placement)
                continue;
            auto* to = parameter (right, name);
            const auto* from = parameter (slot, name);
            if (to == nullptr || from == nullptr)
                continue;
            to->beginChangeGesture();
            to->setValueNotifyingHost (from->getValue());
            to->endChangeGesture();
        }
        set (right, field::placement, static_cast<double> (StereoPlacement::Right));
        set (slot, field::placement, static_cast<double> (StereoPlacement::Left));
        set (right, field::inUse, 1.0);
        lefts.push_back (slot);
    }
    history.endTransaction();
    std::sort (lefts.begin(), lefts.end());
    return lefts;
}

CopiedBand BandEditing::copy (int slot) const
{
    CopiedBand copied;
    for (const auto& name : bands.fields())
        if (const auto* p = parameter (slot, name))
            copied[name] = static_cast<double> (p->convertFrom0to1 (p->getValue()));
    // A fixed Band's missing fields go as it reads them, so its copy plays the same.
    const auto settings = band (slot).eq;
    copied.try_emplace (field::shape, static_cast<double> (settings.shape));
    copied.try_emplace (field::frequency, settings.frequency);
    copied.try_emplace (field::gain, settings.gain);
    copied.try_emplace (field::q, settings.q);
    copied.try_emplace (field::slope, settings.slope);
    return copied;
}

std::vector<int> BandEditing::paste (const std::vector<CopiedBand>& copied)
{
    const auto free = lowestFreeSlots();
    const auto frequencyOf = [] (const CopiedBand& band) {
        const auto found = band.find (field::frequency);
        return found != band.end() ? found->second : BandSettings {}.frequency;
    };
    // The lowest-Frequency Bands that fit, then back in the order given.
    std::vector<size_t> chosen (copied.size());
    std::iota (chosen.begin(), chosen.end(), size_t { 0 });
    std::stable_sort (chosen.begin(), chosen.end(), [&] (size_t a, size_t b) { return frequencyOf (copied[a]) < frequencyOf (copied[b]); });
    chosen.resize (std::min (chosen.size(), free.size()));
    std::sort (chosen.begin(), chosen.end());

    std::vector<int> pasted;
    history.beginTransaction();
    for (size_t i : chosen)
    {
        const int slot = free[pasted.size()];
        // The slot's settings first, so the audio never plays the Band with what the slot held before. A field the
        // copy leaves out takes its default.
        setDefaults (slot, false);
        set (slot, field::frequency, BandSettings {}.frequency);
        set (slot, field::gain, bands.gainPlainOf (slot, BandSettings {}.gain));
        for (const auto& [name, value] : copied[i])
            if (name != field::inUse)
                set (slot, name, value);
        set (slot, field::inUse, 1.0);
        pasted.push_back (slot);
    }
    history.endTransaction();
    return pasted;
}

} // namespace plugkit::ui::eq
