// Copied from eq1's plugin/BandClipboard.cpp (eq1 at d715e43), made generic; listed in eq1#231.

#include "plugkit/ui/eq/BandClipboard.h"

#include <algorithm>

namespace plugkit::ui::eq
{

namespace
{
const juce::Identifier bandType { "Band" }, parameterType { "PARAM" }, idProperty { "id" }, valueProperty { "value" },
    versionProperty { "version" };
} // namespace

juce::ValueTree captureBands (const ClipboardFormat& format, const std::vector<CopiedBand>& bands)
{
    juce::ValueTree tree (format.type);
    tree.setProperty (versionProperty, format.version, nullptr);
    for (const auto& band : bands)
    {
        juce::ValueTree child (bandType);
        for (const auto& [name, value] : band)
            child.appendChild (juce::ValueTree (parameterType).setProperty (idProperty, name, nullptr).setProperty (valueProperty, value, nullptr),
                               nullptr);
        tree.appendChild (child, nullptr);
    }
    return tree;
}

juce::String copiedText (const ClipboardFormat& format, const BandEditing& editing, const std::vector<int>& slots)
{
    std::vector<CopiedBand> bands;
    for (int slot : slots)
        bands.push_back (editing.copy (slot));
    return captureBands (format, bands).toXmlString();
}

std::vector<CopiedBand> readBands (const ClipboardFormat& format, const juce::ValueTree& tree)
{
    const bool own = tree.hasType (format.type);
    if (! own && std::find (format.alsoReads.begin(), format.alsoReads.end(), tree.getType()) == format.alsoReads.end())
        return {};
    auto upToDate = tree.createCopy();
    if (own && format.migrate != nullptr)
        format.migrate (upToDate);
    std::vector<CopiedBand> bands;
    for (const auto& child : upToDate)
    {
        if (! child.hasType (bandType))
            continue;
        CopiedBand band;
        for (const auto& saved : child)
            if (saved.hasType (parameterType) && saved.hasProperty (idProperty))
                band[saved.getProperty (idProperty).toString()] = static_cast<double> (saved.getProperty (valueProperty));
        bands.push_back (band);
    }
    return bands;
}

std::vector<CopiedBand> clipboardBands (const ClipboardFormat& format, const juce::String& text)
{
    const auto xml = juce::parseXML (text);
    return xml != nullptr ? readBands (format, juce::ValueTree::fromXml (*xml)) : std::vector<CopiedBand> {};
}

} // namespace plugkit::ui::eq
