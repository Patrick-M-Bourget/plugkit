// New in plugkit for eq1's first sale (eq1#58 to #61), shared so comp1 can sell its own Pro Tier.
#include "Upgrade.h"

#include "staple/Fonts.h"
#include "staple/Painting.h"
#include "staple/Tokens.h"

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

constexpr int padding = 16, buttonGap = 8;

// A card as Staple's popovers draw theirs: menu fill, a line2 edge, r3 corners and a soft shadow.
void paintCard (juce::Graphics& g, juce::Rectangle<float> card)
{
    staple::drawSoftShadow (g, card, size::r3, juce::DropShadow (colour::shadow.withAlpha (0.45f), 18, { 0, 6 }));
    g.setColour (colour::menu);
    g.fillRoundedRectangle (card, size::r3);
    g.setColour (colour::line2);
    g.drawRoundedRectangle (card.reduced (0.5f), size::r3, 1.0f);
}

juce::Font titleFont() { return staple::font (size::fs4, staple::Weight::semiBold); }
juce::Font bodyFont() { return staple::font (size::fs3); }

// Lays buttons out from the left of row, each at its ideal width.
void layOutButtons (juce::Rectangle<int> row, std::initializer_list<staple::PillButton*> buttons)
{
    for (auto* b : buttons)
    {
        if (! b->isVisible())
            continue;
        b->setBounds (row.removeFromLeft (b->idealWidth()));
        row.removeFromLeft (buttonGap);
    }
}
} // namespace

void UpgradeConfig::open (const juce::URL& url) const
{
    if (openUrl)
        openUrl (url);
    else
        url.launchInDefaultBrowser();
}

// UpgradePrompt

UpgradePrompt::UpgradePrompt (Entitlement& e, UpgradeConfig c) : entitlement (e), config (std::move (c))
{
    setTitle ("Upgrade");
    setAccessible (true);
    setVisible (false);
    trial.setToggleState (true, juce::dontSendNotification); // lit: the action the card is for
    buy.setToggleState (true, juce::dontSendNotification);
    trial.setClickingTogglesState (false);
    buy.setClickingTogglesState (false);
    trial.onClick = [this]
    {
        if (entitlement.startTrial())
            hide();
    };
    buy.onClick = [this] { config.open (juce::URL (config.checkoutUrl)); };
    enterKey.onClick = [this]
    {
        hide();
        if (onEnterLicenseKey)
            onEnterLicenseKey();
    };
    notNow.onClick = [this] { hide(); };
    for (auto* b : { &trial, &buy, &enterKey, &notNow })
        addChildComponent (b);
    enterKey.setVisible (true);
    notNow.setVisible (true);
    entitlement.addListener (this);
    entitlementChanged();
}

UpgradePrompt::~UpgradePrompt()
{
    entitlement.removeListener (this);
}

void UpgradePrompt::show()
{
    ++shownCount;
    entitlementChanged();
    setVisible (true);
    toFront (false);
}

void UpgradePrompt::visibilityChanged()
{
    if (! isVisible())
        shownCount = 0;
}

void UpgradePrompt::entitlementChanged()
{
    // A Trial or a key from anywhere (the badge, another instance) lifts the cap: nothing left to offer.
    if (entitlement.isPro())
        hide();
    const bool offerTrial = entitlement.canStartTrial();
    trial.setVisible (offerTrial);
    buy.setVisible (! offerTrial);
    resized();
    repaint();
}

void UpgradePrompt::paint (juce::Graphics& g)
{
    paintCard (g, getLocalBounds().toFloat());
    auto area = getLocalBounds().reduced (padding);
    g.setFont (titleFont());
    g.setColour (colour::text1);
    g.drawText (config.capLine, area.removeFromTop (20), juce::Justification::centredLeft, true);
    g.setFont (bodyFont());
    g.setColour (colour::text2);
    const auto detail = entitlement.canStartTrial() ? juce::String ("Try every Pro feature free for 14 days, or enter a License Key.")
                                                    : juce::String ("Buy the Pro Tier to lift the limit, or enter a License Key.");
    g.drawText (detail, area.removeFromTop (20), juce::Justification::centredLeft, true);
}

void UpgradePrompt::resized()
{
    auto row = getLocalBounds().reduced (padding).removeFromBottom (staple::PillButton::height);
    layOutButtons (row, { &trial, &buy, &enterKey });
    notNow.setBounds (row.removeFromRight (notNow.idealWidth()));
}

// CapBanner

CapBanner::CapBanner()
{
    setVisible (false);
    unlock.setCompact (std::nullopt);
    unlock.onClick = [this]
    {
        if (onUnlock)
            onUnlock();
    };
    addAndMakeVisible (unlock);
}

void CapBanner::setMessage (const juce::String& message)
{
    if (message == text)
        return;
    text = message;
    setTitle (text);
    setVisible (text.isNotEmpty());
    resized();
    repaint();
}

int CapBanner::idealWidth() const
{
    return 12 + staple::textWidth (bodyFont(), text) + 10 + unlock.idealWidth() + 4;
}

void CapBanner::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (colour::raised);
    g.fillRoundedRectangle (r, r.getHeight() / 2.0f);
    g.setColour (colour::curveMain.withAlpha (0.45f));
    g.drawRoundedRectangle (r, r.getHeight() / 2.0f, 1.0f);
    g.setFont (bodyFont());
    g.setColour (colour::text1);
    g.drawText (text, getLocalBounds().withTrimmedLeft (12).withTrimmedRight (unlock.getWidth() + 14), juce::Justification::centredLeft, true);
}

void CapBanner::resized()
{
    const int h = staple::PillButton::compactHeight - 4;
    unlock.setBounds (getLocalBounds().removeFromRight (unlock.idealWidth() + 4).withSizeKeepingCentre (unlock.idealWidth(), h));
}

// LicenseDialog

LicenseDialog::LicenseDialog (Entitlement& e, UpgradeConfig c) : entitlement (e), config (std::move (c))
{
    setTitle ("License Key");
    setVisible (false);
    field.setMultiLine (true, true);
    field.setReturnKeyStartsNewLine (false);
    field.setTextToShowWhenEmpty ("Paste your License Key, or drop the " + config.keyFileExtension + " file here", colour::text3);
    field.setFont (staple::font (size::fs2));
    field.setColour (juce::TextEditor::backgroundColourId, colour::fill1);
    field.setColour (juce::TextEditor::outlineColourId, colour::line3);
    field.setColour (juce::TextEditor::focusedOutlineColourId, colour::focus);
    field.setColour (juce::TextEditor::textColourId, colour::text1);
    field.setTitle ("License Key");
    field.onReturnKey = [this] { activate (field.getText()); };
    addAndMakeVisible (field);

    activateButton.setToggleState (true, juce::dontSendNotification);
    activateButton.onClick = [this] { activate (field.getText()); };
    remove.onClick = [this] { entitlement.removeLicense(); };
    close.onClick = [this] { hide(); };
    for (auto* b : { &activateButton, &remove, &close })
        addAndMakeVisible (b);
    entitlement.addListener (this);
    showState();
}

LicenseDialog::~LicenseDialog()
{
    entitlement.removeListener (this);
}

void LicenseDialog::show()
{
    refused = false;
    showState();
    setVisible (true);
    toFront (true);
}

bool LicenseDialog::activate (const juce::String& text)
{
    const auto check = entitlement.activate (text);
    refused = ! check.isValid();
    if (refused)
        messageText = check.problem;
    else
        field.clear();
    showState();
    return check.isValid();
}

void LicenseDialog::entitlementChanged()
{
    refused = false;
    showState();
}

void LicenseDialog::showState()
{
    const auto owner = entitlement.licensedTo();
    if (! refused)
        messageText = owner.isNotEmpty() ? "Licensed to " + owner : juce::String();
    remove.setVisible (owner.isNotEmpty());
    resized();
    repaint();
}

bool LicenseDialog::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && juce::File (files[0]).hasFileExtension (config.keyFileExtension);
}

void LicenseDialog::filesDropped (const juce::StringArray& files, int, int)
{
    if (isInterestedInFileDrag (files))
        activate (juce::File (files[0]).loadFileAsString());
}

void LicenseDialog::paint (juce::Graphics& g)
{
    paintCard (g, getLocalBounds().toFloat());
    auto area = getLocalBounds().reduced (padding);
    g.setFont (titleFont());
    g.setColour (colour::text1);
    g.drawText ("License Key", area.removeFromTop (20), juce::Justification::centredLeft, true);
    if (messageText.isNotEmpty())
    {
        g.setFont (bodyFont());
        g.setColour (refused ? colour::stateOff : colour::text2);
        const auto line = getLocalBounds().reduced (padding).withTrimmedBottom (staple::PillButton::height + 6).removeFromBottom (18);
        g.drawText (messageText, line, juce::Justification::centredLeft, true);
    }
}

void LicenseDialog::resized()
{
    auto area = getLocalBounds().reduced (padding);
    area.removeFromTop (28);
    auto row = area.removeFromBottom (staple::PillButton::height);
    area.removeFromBottom (6 + 18 + 4);
    field.setBounds (area);
    layOutButtons (row, { &activateButton, &remove });
    close.setBounds (row.removeFromRight (close.idealWidth()));
}

// TierBadge

TierBadge::TierBadge (Entitlement& e) : entitlement (e)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (false);
    entitlement.addListener (this);
    entitlementChanged();
}

TierBadge::~TierBadge()
{
    entitlement.removeListener (this);
}

juce::String TierBadge::text() const
{
    switch (entitlement.tier())
    {
        case Tier::pro: return "Licensed to " + entitlement.licensedTo();
        case Tier::trial:
        {
            const int days = entitlement.trialDaysLeft();
            return "Trial: " + juce::String (days) + (days == 1 ? " day left" : " days left");
        }
        case Tier::free: break;
    }
    return "Free Tier";
}

int TierBadge::idealWidth() const
{
    return staple::textWidth (staple::font (size::fs2, staple::Weight::medium), text()) + 18;
}

void TierBadge::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (static_cast<float> (getWidth()), 20.0f).reduced (0.5f);
    const bool trial = entitlement.tier() == Tier::trial;
    const bool free = entitlement.tier() == Tier::free;
    g.setColour (isMouseOver() ? colour::fill2 : colour::fill1);
    g.fillRoundedRectangle (r, r.getHeight() / 2.0f);
    g.setColour (trial ? colour::curveMain.withAlpha (0.5f) : colour::line2);
    g.drawRoundedRectangle (r, r.getHeight() / 2.0f, 1.0f);
    g.setFont (staple::font (size::fs2, staple::Weight::medium));
    g.setColour (trial ? colour::curveMain : free ? colour::text2 : colour::text3);
    g.drawText (text(), r, juce::Justification::centred, true);
}

void TierBadge::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && onClick)
        onClick();
}

void TierBadge::entitlementChanged()
{
    setTitle (text());
    if (auto* parent = getParentComponent())
        parent->resized();
    repaint();
}

std::unique_ptr<juce::AccessibilityHandler> TierBadge::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::button,
                                                         juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press,
                                                                                                 [this]
                                                                                                 {
                                                                                                     if (onClick)
                                                                                                         onClick();
                                                                                                 }));
}

} // namespace plugkit::ui
