// Copied from eq1's plugin/PresetBar.cpp (eq1 at dbb1127), in namespace plugkit::ui, taking the Session and its
// Preset Library, and saying a file that isn't a Preset is "not a Preset", where eq1's says "not an eq1 Preset", with
// plugkit's own Lock Mix switch (PresetBar.h).

#include "PresetBar.h"
#include "staple/Help.h"

#include "Session.h"
#include "staple/Fonts.h"
#include "staple/Tokens.h"

#include <cmath>
#include <utility>

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

constexpr float namePadding = 14.0f, dotSize = 5.0f, dotGap = staple::tokens::header::modifiedDotGap;

juce::Font nameFont() { return staple::font (size::fs4, staple::Weight::medium); }

// The entry held, or nullptr: how PresetLibrary and the browser take the side's last loaded entry.
const PresetLibrary::Entry* orNull (const std::optional<PresetLibrary::Entry>& entry) { return entry.has_value() ? &*entry : nullptr; }
} // namespace

PresetNameButton::PresetNameButton() : juce::Button ("Presets")
{
    setTitle ("Presets");
    setHasFocusOutline (true);
    setButtonText ("No Preset");
}

void PresetNameButton::show (const juce::String& name, bool isModified)
{
    const bool nowModified = isModified && name.isNotEmpty();
    if (name == loadedName && nowModified == modified)
        return;
    loadedName = name;
    modified = nowModified;
    setButtonText (name.isEmpty() ? juce::String ("No Preset") : name);
    setTooltip (name);
    repaint();
}

juce::Colour PresetNameButton::nameInk() const { return loadedName.isEmpty() ? colour::text3 : colour::text1; }

int PresetNameButton::getIdealWidth() const
{
    const float width = juce::GlyphArrangement::getStringWidth (nameFont(), getButtonText()) + 2.0f * namePadding + dotGap + dotSize;
    return juce::jmax (minimumWidth, static_cast<int> (std::ceil (width)));
}

void PresetNameButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto bounds = getLocalBounds().toFloat();
    if (highlighted || down)
    {
        g.setColour (colour::fill1);
        g.fillRoundedRectangle (bounds, size::r3);
    }
    // The name and the dot, centred together; the name gives way to the dot when it doesn't fit.
    const auto area = bounds.reduced (namePadding, 0.0f);
    const float dotSpace = modified ? dotGap + dotSize : 0.0f;
    const float nameWidth = juce::jmin (juce::GlyphArrangement::getStringWidth (nameFont(), getButtonText()), area.getWidth() - dotSpace);
    const float left = area.getCentreX() - (nameWidth + dotSpace) / 2.0f;
    g.setFont (nameFont());
    g.setColour (nameInk());
    g.drawText (getButtonText(), juce::Rectangle<float> (left, area.getY(), nameWidth + 1.0f, area.getHeight()), juce::Justification::centredLeft, true);
    if (modified)
    {
        g.setColour (colour::text3);
        g.fillEllipse (left + nameWidth + dotGap, area.getCentreY() - dotSize / 2.0f, dotSize, dotSize);
    }
}

std::unique_ptr<juce::AccessibilityHandler> PresetNameButton::createAccessibilityHandler()
{
    return accessibility::handler (
        *this,
        juce::AccessibilityRole::button,
        [this] { return spokenValue != nullptr ? spokenValue() : juce::String(); },
        [this] { triggerClick(); });
}

PresetBar::PresetBar (Session& s)
    : EditorTick::Client (static_cast<juce::Component&> (*this)), session (s), library (s.presetLibrary())
{
    presets.onClick = [this] {
        if (browser.isVisible())
            browser.close();
        else
        {
            const auto entry = lastLoadedEntry();
            browser.open (session.loadedPresetName(), orNull (entry));
        }
    };
    browser.opener = &presets;
    presets.spokenValue = [this] {
        const auto name = session.loadedPresetName();
        return name.isEmpty() ? juce::String ("No Preset") : name + (session.isLoadedPresetModified() ? ", Modified" : "");
    };
    browser.onLoad = [this] (const PresetLibrary::Entry& entry) { load (entry.preset, entry.name, entry.folder); };
    browser.onSave = [this] (const juce::String& name) { saveAs (name); };
    browser.onLoadFile = [this] {
        browser.close();
        chooseFileToLoad();
    };
    previous.onClick = [this] { step (-1); };
    next.onClick = [this] { step (1); };
    for (auto* button : { &previous, &next })
    {
        button->setTitle (button->getName());
        button->setIconSize (16.0f);
    }
    lockMix.setTitle (lockMix.getName());
    lockMix.setTooltip ("Lock Mix: keep Mix where it is when a Preset loads");
    lockMix.setIconSize (16.0f);
    staple::setHelp (previous, "Loads the Preset before this one in the list", "Previous Preset");
    staple::setHelp (presets, "Opens the Preset browser to load, save or find a Preset", "Presets");
    staple::setHelp (next, "Loads the Preset after this one in the list", "Next Preset");
    staple::setHelp (lockMix, "While lit, Mix stays where it is when a Preset loads", "Lock Mix");
    lockMix.setClickingTogglesState (true);
    lockMix.setToggleState (session.isMixLocked(), juce::dontSendNotification);
    lockMix.onClick = [this] { session.setMixLocked (lockMix.getToggleState()); };
    for (juce::Button* button : std::initializer_list<juce::Button*> { &previous, &presets, &next, &lockMix })
    {
        // Tab reaches them, but a click leaves focus where it was, so Delete still reaches the display.
        button->setMouseClickGrabsKeyboardFocus (false);
        addChildComponent (*button);
    }
    for (juce::Button* button : std::initializer_list<juce::Button*> { &previous, &presets, &next })
        button->setVisible (true);
    lockMix.setVisible (session.offersLockMix());
    showLoadedPreset();
}

int PresetBar::lockMixRoom() const { return session.offersLockMix() ? lockMixSize + gap : 0; }

int PresetBar::getIdealWidth() const { return 2 * (stepButtonSize + gap + lockMixRoom()) + presets.getIdealWidth(); }

int PresetBar::getSmallestWidth() const { return 2 * (stepButtonSize + gap + lockMixRoom()) + PresetNameButton::minimumWidth; }

void PresetBar::tick (double)
{
    showLoadedPreset();
    lockMix.setToggleState (session.isMixLocked(), juce::dontSendNotification);
}

void PresetBar::showLoadedPreset()
{
    const int widthBefore = getIdealWidth();
    const auto name = session.loadedPresetName();
    presets.show (name, session.isLoadedPresetModified());
    const auto entry = lastLoadedEntry();
    browser.showLoaded (name, orNull (entry));
    if (getIdealWidth() != widthBefore && onIdealWidthChange != nullptr)
        onIdealWidthChange();
}

void PresetBar::edited()
{
    showLoadedPreset();
    if (onEdit != nullptr)
        onEdit();
}

std::optional<PresetLibrary::Entry> PresetBar::lastLoadedEntry() const
{
    const auto folder = session.loadedPresetFolder();
    if (folder.isEmpty())
        return std::nullopt;
    return PresetLibrary::Entry { session.loadedPresetName(), folder, {}, {} };
}

void PresetBar::load (const juce::ValueTree& preset, const juce::String& name, const juce::String& folder)
{
    if (session.loadPreset (preset, name, folder))
        edited();
    else
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Load Preset", "That file isn't a Preset.", {}, this);
}

void PresetBar::step (int by)
{
    const auto listing = library.listing();
    const auto entry = lastLoadedEntry();
    if (const auto i = PresetLibrary::step (listing, session.loadedPresetName(), by, orNull (entry)))
        load (listing[*i].preset, listing[*i].name, listing[*i].folder);
}

// The file chooser calls back after the editor may have closed: its callback holds the bar by a
// SafePointer and does nothing once it is gone.
void PresetBar::saveAs (const juce::String& name)
{
    if (PresetLibrary::legalName (name).isEmpty())
        return;
    const auto preset = session.presetState();
    if (const auto file = library.save (name, preset))
    {
        session.presetSaved (preset, file->getFileNameWithoutExtension(), PresetLibrary::userFolderName);
        edited();
    }
    else
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                "Save as User Preset",
                                                "Couldn't write the Preset to " + library.folder().getFullPathName() + ".",
                                                {},
                                                this);
}

void PresetBar::chooseFileToLoad()
{
    chooser = std::make_unique<juce::FileChooser> ("Load Preset File", library.folder(), "*" + library.fileExtension());
    const juce::Component::SafePointer<PresetBar> bar (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [bar] (const juce::FileChooser& chosen) {
        if (const auto file = chosen.getResult(); bar != nullptr && file.existsAsFile())
            bar->load (bar->library.read (file), file.getFileNameWithoutExtension(), {});
    });
}

void PresetBar::resized()
{
    auto area = getLocalBounds();
    // Mirror Lock Mix on the left only while the preset name has room.
    if (const int room = lockMixRoom(); room > 0)
    {
        lockMix.setBounds (area.removeFromRight (room).removeFromRight (lockMixSize).withSizeKeepingCentre (lockMixSize, lockMixSize));
        area.removeFromLeft (juce::jlimit (0, room, getWidth() - getSmallestWidth() + room));
    }
    previous.setBounds (area.removeFromLeft (stepButtonSize).withSizeKeepingCentre (stepButtonSize, stepButtonSize));
    next.setBounds (area.removeFromRight (stepButtonSize).withSizeKeepingCentre (stepButtonSize, stepButtonSize));
    presets.setBounds (area.reduced (gap, 0).withSizeKeepingCentre (area.getWidth() - 2 * gap, PresetNameButton::height));
}

} // namespace plugkit::ui
