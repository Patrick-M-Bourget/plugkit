#pragma once

// What a plugin shows about its Tier (Licensing.h): the prompt at its cap (Start Trial or Buy), the banner over a
// session that is over the cap, the License Key dialog and the header's Tier badge. Each follows an Entitlement and is
// placed by the plugin, so comp1 can use them with its own cap and words. Message thread only.

#include "Licensing.h"
#include "staple/controls/PillButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace plugkit::ui
{

// The plugin's words and links for the pieces below.
struct UpgradeConfig
{
    juce::String capLine;          // the prompt's first line: eq1's "The Free Tier plays up to 6 Bands."
    juce::String checkoutUrl;      // where Buy goes
    juce::String keyFileExtension; // the key file a user drops: ".eq1license"
    // Opens a URL; the default browser when empty. Tests pass their own.
    std::function<void (const juce::URL&)> openUrl;

    void open (const juce::URL& url) const;
};

// A card the plugin shows when it blocks an action at its cap (eq1's 7th Band): its capLine, then "Start 14-day
// Trial" while the machine's Trial is unused, otherwise "Buy", with "Enter License Key" and "Not now". It is inline,
// never a modal: show() while it is open keeps the one card. It closes once the machine has the Pro Tier or a Trial,
// started here or anywhere else.
class UpgradePrompt final : public juce::Component, private Entitlement::Listener
{
public:
    UpgradePrompt (Entitlement& entitlement, UpgradeConfig config);
    ~UpgradePrompt() override;

    void show();
    void hide() { setVisible (false); }
    // How many times show() has been called since the card was last hidden: 1 while one action's prompt is open.
    int timesShown() const { return shownCount; }

    // "Enter License Key": the plugin opens its LicenseDialog.
    std::function<void()> onEnterLicenseKey;

    juce::Rectangle<int> idealSize() const { return { 0, 0, 470, 112 }; }
    void paint (juce::Graphics& g) override;
    void resized() override;
    void visibilityChanged() override;

    // The action the card offers now, for tests and accessibility: the Trial button or Buy.
    juce::Button& primaryButton() { return entitlement.canStartTrial() ? static_cast<juce::Button&> (trial) : buy; }
    juce::Button& licenseKeyButton() { return enterKey; }

private:
    void entitlementChanged() override;

    Entitlement& entitlement;
    UpgradeConfig config;
    staple::PillButton trial { "Start 14-day Trial" }, buy { "Buy" }, enterKey { "Enter License Key" }, notNow { "Not now" };
    int shownCount = 0;
};

// One line over a session that is over the cap ("2 Bands bypassed: the Free Tier plays 6.") with an "Unlock" button.
// Hidden while the plugin's message is empty.
class CapBanner final : public juce::Component
{
public:
    CapBanner();
    void setMessage (const juce::String& message);
    const juce::String& message() const { return text; }
    std::function<void()> onUnlock;

    int idealWidth() const;
    static constexpr int height = 30;
    void paint (juce::Graphics& g) override;
    void resized() override;
    juce::Button& unlockButton() { return unlock; }

private:
    juce::String text;
    staple::PillButton unlock { "Unlock" };
};

// A card to paste a License Key into, or drop the key file on: "Activate" verifies it (offline) and says why not in
// plain words; once licensed it says who to, with "Remove License".
class LicenseDialog final : public juce::Component, public juce::FileDragAndDropTarget, private Entitlement::Listener
{
public:
    LicenseDialog (Entitlement& entitlement, UpgradeConfig config);
    ~LicenseDialog() override;

    void show();
    void hide() { setVisible (false); }

    // Activates text as if pasted and Activate pressed. Returns whether it was accepted.
    bool activate (const juce::String& text);
    // The line under the field: a refusal, or "Licensed to <email>".
    const juce::String& message() const { return messageText; }

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    juce::Rectangle<int> idealSize() const { return { 0, 0, 420, 200 }; }
    void paint (juce::Graphics& g) override;
    void resized() override;

    juce::TextEditor& keyField() { return field; }

private:
    void entitlementChanged() override;
    void showState();

    Entitlement& entitlement;
    UpgradeConfig config;
    juce::TextEditor field;
    staple::PillButton activateButton { "Activate" }, remove { "Remove License" }, close { "Close" };
    juce::String messageText;
    bool refused = false;
};

// The header's Tier line: "Free Tier", "Trial: N days left" or "Licensed to <email>". A click calls onClick, where
// the plugin opens its prompt or dialog. HeaderBar::setTierBadge places it after the wordmark.
class TierBadge final : public juce::Component, private Entitlement::Listener
{
public:
    explicit TierBadge (Entitlement& entitlement);
    ~TierBadge() override;

    juce::String text() const;
    int idealWidth() const;
    std::function<void()> onClick;

    void paint (juce::Graphics& g) override;
    void mouseUp (const juce::MouseEvent& e) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    void entitlementChanged() override;
    Entitlement& entitlement;
};

} // namespace plugkit::ui
