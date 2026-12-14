// What a plugin shows about its Tier (Upgrade.h): the prompt at its cap, the banner, the License Key dialog and the
// header's Tier badge, each following an Entitlement (Licensing.h). Key pairs are made at run time.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/EditorShell.h"
#include "plugkit/ui/HeaderBar.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/Upgrade.h"

#include <catch2/catch_test_macros.hpp>

using plugkit::test::TestProcessor;
using plugkit::ui::CapBanner;
using plugkit::ui::Entitlement;
using plugkit::ui::LicenseDialog;
using plugkit::ui::TierBadge;
using plugkit::ui::UpgradeConfig;
using plugkit::ui::UpgradePrompt;

namespace
{
const plugkit::ui::LicenseKeyPair& testPair()
{
    static const auto pair = plugkit::ui::makeLicenseKeyPair (512);
    return pair;
}

juce::String keyFor (const juce::String& email)
{
    return plugkit::ui::signLicenseKey ({ .product = "eq1", .email = email, .majorVersion = 1, .issued = "2026-12-14", .keyId = "k" },
                                        testPair().privateKey);
}

struct Machine
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::TemporaryFile folder;
    juce::Time time { 2026, 11, 14, 12, 0 };
    std::unique_ptr<Entitlement> entitlement;
    std::vector<juce::URL> opened;

    Machine()
    {
        entitlement = std::make_unique<Entitlement> (Entitlement::Config { .product = "eq1",
                                                                           .majorVersion = 1,
                                                                           .publicKey = testPair().publicKey,
                                                                           .trialFile = folder.getFile().getChildFile ("Trial.json"),
                                                                           .licenseFile = folder.getFile().getChildFile ("License.key"),
                                                                           .clock = [this] { return time; },
                                                                           .pollMilliseconds = 0 });
    }
    ~Machine()
    {
        entitlement.reset();
        folder.getFile().deleteRecursively();
    }

    UpgradeConfig config()
    {
        return { .capLine = "The Free Tier plays up to 6 Bands.",
                 .checkoutUrl = "https://example.com/checkout",
                 .keyFileExtension = ".eq1license",
                 .openUrl = [this] (const juce::URL& url) { opened.push_back (url); } };
    }
};
} // namespace

TEST_CASE ("The prompt offers the Trial while it's unused, then Buy", "[upgrade]")
{
    Machine machine;
    UpgradePrompt prompt (*machine.entitlement, machine.config());
    prompt.setBounds (prompt.idealSize());
    prompt.show();
    REQUIRE (prompt.isVisible());
    CHECK (prompt.primaryButton().getButtonText() == "Start 14-day Trial");

    prompt.primaryButton().onClick();
    CHECK (machine.entitlement->tier() == plugkit::ui::Tier::trial);
    CHECK_FALSE (prompt.isVisible()); // starting the Trial closes it

    machine.time = machine.time + juce::RelativeTime::days (15);
    machine.entitlement->refresh();
    prompt.show();
    CHECK (prompt.primaryButton().getButtonText() == "Buy");
}

TEST_CASE ("Buy opens the checkout URL", "[upgrade]")
{
    Machine machine;
    REQUIRE (machine.entitlement->startTrial());
    UpgradePrompt prompt (*machine.entitlement, machine.config());
    prompt.setBounds (prompt.idealSize());
    prompt.show();
    prompt.primaryButton().onClick();
    REQUIRE (machine.opened.size() == 1);
    CHECK (machine.opened[0].toString (true) == "https://example.com/checkout");
}

TEST_CASE ("Showing the prompt again keeps one card", "[upgrade]")
{
    Machine machine;
    juce::Component parent;
    UpgradePrompt prompt (*machine.entitlement, machine.config());
    parent.addChildComponent (prompt);
    prompt.show();
    prompt.show();
    CHECK (parent.getNumChildComponents() == 1);
    CHECK (prompt.timesShown() == 2);
    prompt.hide();
    prompt.show();
    CHECK (prompt.timesShown() == 1);
}

TEST_CASE ("A Trial started elsewhere closes the prompt", "[upgrade]")
{
    Machine machine;
    UpgradePrompt prompt (*machine.entitlement, machine.config());
    prompt.show();
    REQUIRE (machine.entitlement->startTrial());
    CHECK_FALSE (prompt.isVisible());
}

TEST_CASE ("Enter License Key hands over to the plugin's dialog", "[upgrade]")
{
    Machine machine;
    UpgradePrompt prompt (*machine.entitlement, machine.config());
    bool asked = false;
    prompt.onEnterLicenseKey = [&] { asked = true; };
    prompt.show();
    prompt.licenseKeyButton().onClick();
    CHECK (asked);
    CHECK_FALSE (prompt.isVisible());
}

TEST_CASE ("The dialog activates a pasted key and names the licensee", "[upgrade]")
{
    Machine machine;
    LicenseDialog dialog (*machine.entitlement, machine.config());
    dialog.setBounds (dialog.idealSize());
    CHECK (dialog.activate ("  " + keyFor ("buyer@example.com") + "\n"));
    CHECK (dialog.message() == "Licensed to buyer@example.com");
    CHECK (machine.entitlement->tier() == plugkit::ui::Tier::pro);
}

TEST_CASE ("The dialog says why a key is refused", "[upgrade]")
{
    Machine machine;
    LicenseDialog dialog (*machine.entitlement, machine.config());
    CHECK_FALSE (dialog.activate ("not a key"));
    CHECK (dialog.message().contains ("isn't a License Key"));
    CHECK (machine.entitlement->tier() == plugkit::ui::Tier::free);
}

TEST_CASE ("The dialog activates a dropped key file, and only takes the plugin's extension", "[upgrade]")
{
    Machine machine;
    LicenseDialog dialog (*machine.entitlement, machine.config());
    const auto file = machine.folder.getFile().getChildFile ("buyer.eq1license");
    REQUIRE (file.getParentDirectory().createDirectory());
    REQUIRE (file.replaceWithText (keyFor ("buyer@example.com")));
    CHECK_FALSE (dialog.isInterestedInFileDrag ({ machine.folder.getFile().getChildFile ("notes.txt").getFullPathName() }));
    REQUIRE (dialog.isInterestedInFileDrag ({ file.getFullPathName() }));
    dialog.filesDropped ({ file.getFullPathName() }, 0, 0);
    CHECK (machine.entitlement->licensedTo() == "buyer@example.com");
}

TEST_CASE ("The Tier badge follows the Tier", "[upgrade]")
{
    Machine machine;
    TierBadge badge (*machine.entitlement);
    CHECK (badge.text() == "Free Tier");
    REQUIRE (machine.entitlement->startTrial());
    CHECK (badge.text() == "Trial: 14 days left");
    machine.time = machine.time + juce::RelativeTime::days (13);
    machine.entitlement->refresh();
    CHECK (badge.text() == "Trial: 1 day left");
    REQUIRE (machine.entitlement->activate (keyFor ("buyer@example.com")).isValid());
    CHECK (badge.text() == "Licensed to buyer@example.com");
    CHECK (badge.getTitle() == badge.text());
}

TEST_CASE ("The banner shows only with a message, and Unlock calls the plugin", "[upgrade]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    CapBanner banner;
    CHECK_FALSE (banner.isVisible());
    bool unlocked = false;
    banner.onUnlock = [&] { unlocked = true; };
    banner.setMessage ("2 Bands bypassed: the Free Tier plays 6.");
    CHECK (banner.isVisible());
    banner.setBounds (0, 0, banner.idealWidth(), CapBanner::height);
    banner.unlockButton().onClick();
    CHECK (unlocked);
    banner.setMessage ({});
    CHECK_FALSE (banner.isVisible());
}

TEST_CASE ("The header places a Tier badge after the wordmark, and none by default", "[upgrade]")
{
    Machine machine;
    harness::OpenEditor<TestProcessor> editor;
    auto* header = &dynamic_cast<plugkit::ui::EditorShell&> (*editor.editor).header();
    const auto childrenBefore = header->getNumChildComponents();

    TierBadge badge (*machine.entitlement);
    header->setTierBadge (&badge, [&] { return badge.idealWidth(); });
    CHECK (header->getNumChildComponents() == childrenBefore + 1);
    CHECK (badge.getX() > header->wordmarkArea().getRight());
    CHECK (badge.getWidth() == badge.idealWidth());

    header->setTierBadge (nullptr, {});
    CHECK (header->getNumChildComponents() == childrenBefore);
}

TEST_CASE ("Screens: the Tier pieces", "[.screens]")
{
    Machine machine;
    struct Canvas final : juce::Component
    {
        void paint (juce::Graphics& g) override { g.fillAll (staple::tokens::colour::bg0); }
    } canvas;
    canvas.setBounds (0, 0, 510, 470);
    UpgradePrompt prompt (*machine.entitlement, machine.config());
    LicenseDialog dialog (*machine.entitlement, machine.config());
    CapBanner banner;
    TierBadge badge (*machine.entitlement);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &prompt, &dialog, &banner, &badge })
        canvas.addAndMakeVisible (c);
    badge.setBounds (20, 16, badge.idealWidth(), 24);
    banner.setMessage ("2 Bands bypassed: the Free Tier plays 6.");
    banner.setBounds (20, 52, banner.idealWidth(), CapBanner::height);
    prompt.show();
    prompt.setBounds (prompt.idealSize().withPosition (20, 100));
    dialog.show();
    dialog.setBounds (dialog.idealSize().withPosition (20, 240));
    dialog.activate ("not a key");
    harness::writeSnapshot (canvas, "upgrade-pieces");
}
