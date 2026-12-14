// Licensing (Licensing.h): offline License Keys, the Trial and the machine's Tier, for every plugin that sells a Pro
// Tier (eq1's ADR 0004). Key pairs are made here at run time: no private key is ever committed.

#include "plugkit/ui/Licensing.h"

#include <catch2/catch_test_macros.hpp>

using plugkit::ui::Entitlement;
using plugkit::ui::LicenseKey;
using plugkit::ui::LicenseKeyPair;
using plugkit::ui::Tier;
using plugkit::ui::TrialRecord;

namespace
{
// One 512-bit pair for the whole run (each takes a moment), and a second, the "other seller".
const LicenseKeyPair& testPair()
{
    static const auto pair = plugkit::ui::makeLicenseKeyPair (512);
    return pair;
}
const LicenseKeyPair& otherPair()
{
    static const auto pair = plugkit::ui::makeLicenseKeyPair (512);
    return pair;
}

LicenseKey buyer()
{
    return { .product = "eq1", .email = "buyer@example.com", .majorVersion = 1, .issued = "2026-12-14", .keyId = "k-0001" };
}

juce::String signedKey (LicenseKey key = buyer(), const LicenseKeyPair& pair = testPair())
{
    return plugkit::ui::signLicenseKey (key, pair.privateKey);
}

const juce::Time day0 (2026, 11, 14, 12, 0); // 14 Dec 2026, 12:00 (months count from 0)

juce::Time daysAfter (juce::Time start, double days)
{
    return start + juce::RelativeTime::days (days);
}

// Temporary files for one machine's Trial and one user's key, removed at the end.
struct Machine
{
    juce::TemporaryFile folder;
    juce::File trial() const { return folder.getFile().getChildFile ("Trial.json"); }
    juce::File key() const { return folder.getFile().getChildFile ("License.key"); }
    juce::Time time = day0;
    ~Machine() { folder.getFile().deleteRecursively(); }

    Entitlement::Config config()
    {
        return { .product = "eq1",
                 .majorVersion = 1,
                 .publicKey = testPair().publicKey,
                 .trialFile = trial(),
                 .licenseFile = key(),
                 .clock = [this] { return time; },
                 .pollMilliseconds = 0 };
    }
};
} // namespace

TEST_CASE ("A License Key signed with the seller's key pair verifies offline", "[licensing]")
{
    const auto check = plugkit::ui::verifyLicenseKey (signedKey(), "eq1", 1, testPair().publicKey);
    REQUIRE (check.isValid());
    CHECK (*check.key == buyer());
    CHECK (check.problem.isEmpty());
}

TEST_CASE ("A License Key pasted with line breaks and spaces still verifies", "[licensing]")
{
    auto key = signedKey();
    juce::String broken;
    for (int i = 0; i < key.length(); i += 20)
        broken << "  " << key.substring (i, i + 20) << "\r\n";
    CHECK (plugkit::ui::verifyLicenseKey (broken, "eq1", 1, testPair().publicKey).isValid());
}

TEST_CASE ("Bad License Keys are refused, each with a plain sentence", "[licensing]")
{
    const auto& pub = testPair().publicKey;
    const auto refusal = [&] (const juce::String& text, const juce::String& product = "eq1", int major = 1)
    {
        const auto check = plugkit::ui::verifyLicenseKey (text, product, major, pub);
        CHECK_FALSE (check.isValid());
        CHECK (check.problem.endsWith ("."));
        return check.problem;
    };

    SECTION ("malformed")
    {
        CHECK (refusal ("hello").contains ("isn't a License Key"));
        CHECK (refusal ("").contains ("isn't a License Key"));
        CHECK (refusal ("abc.xyz").contains ("isn't a License Key"));
        CHECK (refusal (juce::Base64::toBase64 ("not json") + ".abcd").contains ("isn't a License Key"));
    }
    SECTION ("tampered: the email changed after signing")
    {
        const auto key = signedKey();
        juce::MemoryOutputStream decoded;
        REQUIRE (juce::Base64::convertFromBase64 (decoded, key.upToFirstOccurrenceOf (".", false, false)));
        const auto changed = decoded.toString().replace ("buyer@example.com", "friend@example.com");
        const auto tampered = juce::Base64::toBase64 (changed) + "." + key.fromFirstOccurrenceOf (".", false, false);
        CHECK (refusal (tampered).contains ("isn't valid"));
    }
    SECTION ("tampered: the signature changed")
    {
        auto key = signedKey();
        const auto last = key.getLastCharacter();
        key = key.dropLastCharacters (1) + (last == '0' ? "1" : "0");
        CHECK (refusal (key).contains ("isn't valid"));
    }
    SECTION ("signed by another key pair")
    {
        CHECK (refusal (signedKey (buyer(), otherPair())).contains ("isn't valid"));
    }
    SECTION ("another major version")
    {
        auto v2 = buyer();
        v2.majorVersion = 2;
        CHECK (refusal (signedKey (v2)) == "This License Key is for version 2, not version 1.");
    }
    SECTION ("another product")
    {
        CHECK (refusal (signedKey(), "comp1") == "This License Key is for eq1, not comp1.");
    }
    SECTION ("a build with no public key yet")
    {
        const auto check = plugkit::ui::verifyLicenseKey (signedKey(), "eq1", 1, {});
        CHECK_FALSE (check.isValid());
        CHECK (check.problem == "This build can't check License Keys yet.");
    }
}

TEST_CASE ("A Trial lasts 14 days from its start", "[licensing]")
{
    Machine machine;
    TrialRecord trial (machine.trial());
    CHECK_FALSE (trial.isUsed());
    CHECK (trial.daysLeft (day0) == 0);

    REQUIRE (trial.start (day0));
    CHECK (trial.isUsed());
    CHECK (trial.daysLeft (day0) == 14);
    CHECK (trial.daysLeft (daysAfter (day0, 13)) == 1);
    CHECK (trial.daysLeft (daysAfter (day0, 13.9)) == 1);
    CHECK (trial.daysLeft (daysAfter (day0, 14)) == 0);
    CHECK_FALSE (trial.isRunning (daysAfter (day0, 20)));
}

TEST_CASE ("A Trial can't be started twice", "[licensing]")
{
    Machine machine;
    TrialRecord trial (machine.trial());
    REQUIRE (trial.start (day0));
    CHECK_FALSE (trial.start (daysAfter (day0, 30)));
    CHECK (trial.daysLeft (daysAfter (day0, 30)) == 0);
}

TEST_CASE ("Turning the clock back doesn't lengthen a Trial", "[licensing]")
{
    Machine machine;
    TrialRecord trial (machine.trial());
    REQUIRE (trial.start (day0));
    trial.noteSeen (daysAfter (day0, 10));

    SECTION ("to before the start")
    {
        CHECK (trial.daysLeft (daysAfter (day0, -30)) == 4);
    }
    SECTION ("to the start")
    {
        CHECK (trial.daysLeft (day0) == 4);
    }
    SECTION ("to a day after the latest seen counts from there")
    {
        CHECK (trial.daysLeft (daysAfter (day0, 11)) == 3);
    }
}

TEST_CASE ("Deleting the Trial file resets the Trial (accepted by ADR 0004)", "[licensing]")
{
    Machine machine;
    TrialRecord trial (machine.trial());
    REQUIRE (trial.start (day0));
    machine.trial().deleteFile();
    CHECK_FALSE (trial.isUsed());
}

TEST_CASE ("The machine is on the Free Tier until it has a Trial or a key", "[licensing]")
{
    Machine machine;
    Entitlement entitlement (machine.config());
    CHECK (entitlement.tier() == Tier::free);
    CHECK_FALSE (entitlement.isPro());
    CHECK (entitlement.canStartTrial());
    CHECK (entitlement.licensedTo().isEmpty());
}

TEST_CASE ("Starting the Trial reaches every Entitlement on the machine", "[licensing]")
{
    Machine machine;
    Entitlement first (machine.config()), second (machine.config());
    REQUIRE (first.startTrial());
    CHECK (first.tier() == Tier::trial);
    CHECK (second.tier() == Tier::trial); // the same process: at once
    CHECK (second.trialDaysLeft() == 14);
    CHECK_FALSE (second.canStartTrial());
    CHECK_FALSE (second.startTrial());

    machine.time = daysAfter (day0, 14);
    first.refresh();
    CHECK (first.tier() == Tier::free);
}

TEST_CASE ("Another process's change is seen on the next refresh", "[licensing]")
{
    Machine machine;
    Entitlement here (machine.config());
    // Another format writes the files itself.
    REQUIRE (TrialRecord (machine.trial()).start (day0));
    CHECK (here.tier() == Tier::free);
    here.refresh();
    CHECK (here.tier() == Tier::trial);

    REQUIRE (machine.key().replaceWithText (signedKey()));
    here.refresh();
    CHECK (here.tier() == Tier::pro);
    CHECK (here.licensedTo() == "buyer@example.com");
}

TEST_CASE ("Activating a key unlocks the Pro Tier for every Entitlement and names the licensee", "[licensing]")
{
    Machine machine;
    Entitlement first (machine.config()), second (machine.config());
    const auto check = first.activate (signedKey());
    REQUIRE (check.isValid());
    CHECK (first.tier() == Tier::pro);
    CHECK (second.tier() == Tier::pro);
    CHECK (second.licensedTo() == "buyer@example.com");
    CHECK (machine.key().existsAsFile());
}

TEST_CASE ("A refused key changes nothing", "[licensing]")
{
    Machine machine;
    Entitlement entitlement (machine.config());
    const auto check = entitlement.activate (signedKey (buyer(), otherPair()));
    CHECK_FALSE (check.isValid());
    CHECK (entitlement.tier() == Tier::free);
    CHECK_FALSE (machine.key().existsAsFile());
}

TEST_CASE ("Removing the key falls back to the Trial while it runs, else the Free Tier", "[licensing]")
{
    Machine machine;
    Entitlement entitlement (machine.config());
    REQUIRE (entitlement.activate (signedKey()).isValid());

    SECTION ("with a Trial running")
    {
        REQUIRE (entitlement.startTrial());
        CHECK (entitlement.tier() == Tier::pro);
        entitlement.removeLicense();
        CHECK (entitlement.tier() == Tier::trial);
    }
    SECTION ("with none")
    {
        entitlement.removeLicense();
        CHECK (entitlement.tier() == Tier::free);
        CHECK (entitlement.licensedTo().isEmpty());
    }
}

TEST_CASE ("A stored key the build can't verify gives the Free Tier", "[licensing]")
{
    Machine machine;
    REQUIRE (machine.key().getParentDirectory().createDirectory());
    REQUIRE (machine.key().replaceWithText (signedKey (buyer(), otherPair())));
    Entitlement entitlement (machine.config());
    CHECK (entitlement.tier() == Tier::free);
}

TEST_CASE ("Listeners hear the Tier change", "[licensing]")
{
    Machine machine;
    Entitlement first (machine.config()), second (machine.config());
    struct Counter final : Entitlement::Listener
    {
        int calls = 0;
        void entitlementChanged() override { ++calls; }
    } counter;
    second.addListener (&counter);
    REQUIRE (first.startTrial());
    CHECK (counter.calls >= 1);
    second.removeListener (&counter);
}
