// Copied from eq1's plugin/PresetLibrary.cpp (eq1 at dbb1127), in namespace plugkit::ui, its product name, file
// extension, root type and Factory Presets from its Config (PresetLibrary.h).

#include "PresetLibrary.h"

#include <algorithm>
#include <functional>
#include <iterator>
#include <set>

namespace plugkit::ui
{

namespace
{
juce::ValueTree fromXml (const std::unique_ptr<juce::XmlElement>& xml)
{
    return xml != nullptr ? juce::ValueTree::fromXml (*xml) : juce::ValueTree();
}

bool byName (const juce::String& a, const juce::String& b) { return a.compareNatural (b) < 0; }

// Files by the name of the Preset they hold, folders by their whole name.
std::vector<juce::File> byFileName (const juce::Array<juce::File>& found)
{
    const auto name = [] (const juce::File& f) { return f.isDirectory() ? f.getFileName() : f.getFileNameWithoutExtension(); };
    std::vector<juce::File> files (found.begin(), found.end());
    std::sort (files.begin(), files.end(), [&] (const juce::File& a, const juce::File& b) { return byName (name (a), name (b)); });
    return files;
}

// Calls visit for root, then each of its subfolders, depth-first, each level by name; a folder reached
// twice (by a link back up the tree) is visited once.
void eachFolder (const juce::File& root, const std::function<void (const juce::File&)>& visit)
{
    std::set<juce::String> visited;
    const std::function<void (const juce::File&)> walk = [&] (const juce::File& folder) {
        if (! visited.insert (folder.getLinkedTarget().getFullPathName()).second)
            return;
        visit (folder);
        for (const auto& subfolder : byFileName (folder.findChildFiles (juce::File::findDirectories, false)))
            walk (subfolder);
    };
    if (root.isDirectory())
        walk (root);
}

// A folder in the User folder as Entry::folder names it: "User", or "User/Drums" with / on every OS.
juce::String folderPath (const juce::File& folder, const juce::File& userFolder)
{
    return folder == userFolder ? PresetLibrary::userFolderName : PresetLibrary::userFolderName + "/" + folder.getRelativePathFrom (userFolder).replaceCharacter ('\\', '/');
}
} // namespace

PresetLibrary::PresetLibrary (Config c, juce::File folder)
    : config (std::move (c)), userFolder (folder == juce::File() ? defaultUserFolder (config.productName) : std::move (folder))
{
}

std::vector<PresetLibrary::FactoryPresetData> PresetLibrary::bundledFactoryPresets (const BundledFiles& files,
                                                                                    const juce::String& fileExtension,
                                                                                    const std::vector<FactoryPresetInfo>& table)
{
    std::vector<FactoryPresetData> bundled; // in the bundle's order, each named by its file
    for (int i = 0; i < files.count; ++i)
    {
        int size = 0;
        const auto* data = files.getNamedResource (files.resourceNames[i], size);
        bundled.push_back ({ juce::String::fromUTF8 (files.originalFilenames[i]).upToLastOccurrenceOf (fileExtension, false, false), data, size });
    }
    const auto dash = juce::String::fromUTF8 (" \xe2\x80\x93 ");
    std::vector<FactoryPresetData> presets;
    for (const auto& row : table)
    {
        const auto group = juce::String::fromUTF8 (row.group);
        const auto name = juce::String::fromUTF8 (row.name);
        const auto fileName = row.file != nullptr ? juce::String::fromUTF8 (row.file) : group.isEmpty() ? name : group + dash + name;
        const auto file = std::find_if (bundled.begin(), bundled.end(), [&fileName] (const auto& f) { return f.name == fileName; });
        jassert (file != bundled.end()); // the table names a file the plugin doesn't bundle
        if (file == bundled.end())
            continue;
        presets.push_back ({ name, file->data, file->size, group, juce::String::fromUTF8 (row.hint) });
        bundled.erase (file);
    }
    presets.insert (presets.end(), bundled.begin(), bundled.end());
    return presets;
}

juce::File PresetLibrary::defaultUserFolder (const juce::String& productName)
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (productName).getChildFile ("Presets");
}

std::vector<juce::File> PresetLibrary::userPresets() const
{
    std::vector<juce::File> files;
    eachFolder (userFolder, [&] (const juce::File& folder) {
        for (const auto& found : byFileName (folder.findChildFiles (juce::File::findFiles, false, "*" + config.fileExtension)))
            files.push_back (found);
    });
    return files;
}

std::vector<juce::String> PresetLibrary::userSubfolders() const
{
    std::vector<juce::String> paths;
    eachFolder (userFolder, [&] (const juce::File& folder) {
        if (folder != userFolder)
            paths.push_back (folderPath (folder, userFolder));
    });
    return paths;
}

juce::String PresetLibrary::legalName (const juce::String& name)
{
    return juce::File::createLegalFileName (name.trim()).trim();
}

std::optional<juce::File> PresetLibrary::save (const juce::String& name, const juce::ValueTree& preset) const
{
    const auto fileName = legalName (name);
    if (fileName.isEmpty())
        return std::nullopt;
    const auto file = userFolder.getChildFile (fileName + config.fileExtension);
    const auto xml = preset.createXml();
    if (xml == nullptr || ! userFolder.createDirectory() || ! xml->writeTo (file))
        return std::nullopt;
    return file;
}

juce::ValueTree PresetLibrary::read (const juce::File& file) const
{
    const auto preset = file.existsAsFile() ? fromXml (juce::XmlDocument::parse (file)) : juce::ValueTree();
    return preset.hasType (config.rootType) ? preset : juce::ValueTree();
}

std::vector<PresetLibrary::FactoryPreset> PresetLibrary::factoryPresets() const
{
    std::vector<FactoryPreset> presets;
    juce::StringArray groups; // in the order the config first names them
    for (const auto& data : config.factoryPresets)
    {
        presets.push_back ({ data.name, fromXml (juce::XmlDocument::parse (juce::String::fromUTF8 (data.data, data.size))), data.group, data.hint });
        if (data.group.isNotEmpty())
            groups.addIfNotAlreadyThere (data.group);
    }
    // Ungrouped by name, ahead of the groups; a group's Presets keep the config's order, as the plugin curates it.
    std::stable_sort (presets.begin(), presets.end(), [&groups] (const FactoryPreset& a, const FactoryPreset& b) {
        const int ga = groups.indexOf (a.group), gb = groups.indexOf (b.group);
        if (ga != gb)
            return ga < gb;
        return ga < 0 && byName (a.name, b.name);
    });
    return presets;
}

std::vector<PresetLibrary::Entry> PresetLibrary::listing() const
{
    std::vector<Entry> entries;
    for (auto& factory : factoryPresets())
        entries.push_back ({ factory.name,
                             factory.group.isEmpty() ? factoryFolderName : factoryFolderName + "/" + factory.group,
                             {},
                             factory.preset,
                             factory.hint });
    for (const auto& file : userPresets())
        if (auto preset = read (file); preset.isValid())
            entries.push_back ({ file.getFileNameWithoutExtension(), folderPath (file.getParentDirectory(), userFolder), file, preset });
    return entries;
}

std::vector<PresetLibrary::Folder> PresetLibrary::folders (const std::vector<Entry>& entries, const std::vector<juce::String>& subfolders)
{
    std::vector<Folder> found { { factoryFolderName, factoryFolderName, 0, 0 }, { userFolderName, userFolderName, 0, 0 } };
    const auto add = [&found] (const juce::String& path) -> Folder& {
        const auto at = std::find_if (found.begin(), found.end(), [&path] (const Folder& f) { return f.path == path; });
        if (at != found.end())
            return *at;
        const auto parts = juce::StringArray::fromTokens (path, "/", {});
        Folder folder { path, parts[parts.size() - 1], parts.size() - 1, 0 };
        // A Factory group goes after Factory and the groups before it, ahead of User.
        if (path.startsWith (factoryFolderName + "/"))
        {
            const auto user = std::find_if (found.begin(), found.end(), [] (const Folder& f) { return f.path == userFolderName; });
            return *found.insert (user, std::move (folder));
        }
        return found.emplace_back (std::move (folder));
    };
    for (const auto& path : subfolders)
        add (path);
    for (const auto& entry : entries)
    {
        // Its enclosing folders first, so one holding only subfolders is listed above them.
        for (int slash = entry.folder.indexOfChar ('/'); slash > 0; slash = entry.folder.indexOfChar (slash + 1, '/'))
            if (const auto enclosing = entry.folder.substring (0, slash); enclosing != userFolderName && enclosing != factoryFolderName)
                add (enclosing);
        ++add (entry.folder).count;
    }
    return found;
}

std::vector<PresetLibrary::Entry> PresetLibrary::search (const std::vector<Entry>& entries, const juce::String& text)
{
    std::vector<Entry> found;
    std::copy_if (entries.begin(), entries.end(), std::back_inserter (found), [&] (const Entry& entry) { return entry.name.containsIgnoreCase (text); });
    return found;
}

std::optional<std::size_t> PresetLibrary::find (const std::vector<Entry>& entries, const juce::String& loadedPreset, const Entry* lastLoaded)
{
    const auto index = [&] (auto matches) -> std::optional<std::size_t> {
        const auto found = std::find_if (entries.begin(), entries.end(), matches);
        if (found == entries.end())
            return std::nullopt;
        return static_cast<std::size_t> (found - entries.begin());
    };
    if (lastLoaded != nullptr && lastLoaded->name == loadedPreset)
        if (const auto i = index ([&] (const Entry& entry) { return entry.folder == lastLoaded->folder && entry.name == lastLoaded->name; }))
            return i;
    return index ([&] (const Entry& entry) { return entry.name == loadedPreset; });
}

std::optional<std::size_t> PresetLibrary::step (const std::vector<Entry>& entries, const juce::String& loadedPreset, int by, const Entry* lastLoaded)
{
    if (entries.empty())
        return std::nullopt;
    const auto size = static_cast<int> (entries.size());
    const auto loaded = find (entries, loadedPreset, lastLoaded);
    // Not in the library: as if just before the first, for forward, or just after the last, for back.
    const auto from = loaded.has_value() ? static_cast<int> (*loaded) : (by > 0 ? -1 : size);
    return static_cast<std::size_t> (((from + by) % size + size) % size);
}

} // namespace plugkit::ui
