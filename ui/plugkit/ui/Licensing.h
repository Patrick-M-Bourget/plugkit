#pragma once

// Tiers, the Trial and offline License Keys, shared by every plugin that sells a Pro Tier (eq1's ADR 0004, "One
// binary for every Tier, offline License Keys, and a Heartbeat kept apart from licensing"). Nothing here touches the
// network: a License Key is verified against the public key the plugin builds in, and the Trial is a file on the
// machine.

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>

namespace plugkit::ui
{

// What this machine is entitled to use. It belongs to the machine, never to a session or Preset.
enum class Tier
{
    free,
    trial,
    pro
};

// "Free Tier", "Trial" or "Pro Tier".
juce::String tierName (Tier tier);

// A signed proof of purchase: who owns it, which product and major version it unlocks, when it was issued and its key
// ID. The Tier a key gives is always the Pro Tier.
struct LicenseKey
{
    juce::String product;
    juce::String email;
    int majorVersion = 1;
    juce::String issued; // ISO date, "2026-12-14"
    juce::String keyId;

    bool operator== (const LicenseKey&) const = default;
};

// A key pair as JUCE's RSAKey strings ("<exponent>,<modulus>" in hex). The private half signs keys and never enters a
// repository: plugkit_license_tool writes it to a file the seller keeps; tests make theirs at run time.
struct LicenseKeyPair
{
    juce::String publicKey, privateKey;
};

// A new key pair of the given modulus size in bits (512 or more), its primes drawn from the operating system's random
// source. 2048 bits takes a second or two; tests use 512.
LicenseKeyPair makeLicenseKeyPair (int bits);

// The License Key's text: "<standard base64 of the JSON payload>.<hex signature>". The signature is RSA (JUCE's
// RSAKey: value^exponent mod modulus) applied with the private key to the little-endian integer of these bytes: the
// payload's SHA-256, then "plugkit-license-1", then 0xff up to floor(highestBit(modulus) / 8) bytes. A key server
// (eq1#62) signs the same way. The payload holds product, email, tier ("pro"), major, issued and keyId. Empty if
// privateKey isn't a valid key.
juce::String signLicenseKey (const LicenseKey& key, const juce::String& privateKey);

// What verifyLicenseKey found: the key, or a plain sentence saying why not.
struct LicenseCheck
{
    std::optional<LicenseKey> key;
    juce::String problem;

    bool isValid() const { return key.has_value(); }
};

// Verifies text as a License Key for product and majorVersion against publicKey, offline. Whitespace anywhere (an
// email's line breaks) is ignored. Malformed text, a changed payload, another key pair's signature, another product's
// key and another major version's key are each refused with their own sentence. With an empty publicKey, as in a
// build made before the seller has a key pair, every key is refused.
LicenseCheck verifyLicenseKey (const juce::String& text, const juce::String& product, int majorVersion, const juce::String& publicKey);

// The Trial: the Pro Tier for a number of days from an explicit start, once per machine, kept in a small JSON file.
// Days are counted from the start, at the latest time the file has seen, so turning the clock back never lengthens
// it. Deleting the file resets it (ADR 0004 accepts that).
class TrialRecord
{
public:
    static constexpr int defaultDays = 14;

    explicit TrialRecord (juce::File file, int days = defaultDays);

    // Whether a Trial has ever been started on this machine.
    bool isUsed() const;
    // Days left at now, rounded up, from days to 0: a Trial started a moment ago has 14 left, one started 13 days and
    // an hour ago has 1, and one started 14 days ago or more has 0. 0 when none was started.
    int daysLeft (juce::Time now) const;
    bool isRunning (juce::Time now) const { return daysLeft (now) > 0; }
    // Starts the Trial at now. False, changing nothing, when one was already started or the file can't be written.
    bool start (juce::Time now);
    // Notes now as seen, when more than an hour later than any time seen before, so a clock turned back later can't
    // win the days back.
    void noteSeen (juce::Time now);

    const juce::File& file() const { return path; }

private:
    struct Times
    {
        juce::int64 started = 0, latestSeen = 0; // milliseconds since 1970; 0 for none
    };
    Times read() const;
    bool write (Times times) const;

    juce::File path;
    int days;
};

// The machine's Tier, from the stored License Key and the Trial file: the Pro Tier with a valid key, else the Trial
// while one runs, else the Free Tier. Each plugin instance holds one; instances in one process see a change at once,
// and other processes (the plugin's other formats, another host) when they next refresh(), which a slow
// message-thread poll calls. The Tier is readable from any thread, the audio thread's included; everything else is
// message-thread only.
class Entitlement
{
public:
    struct Config
    {
        juce::String product;     // "eq1": names the folders and the key's product
        juce::String company;     // names the machine-wide folder; the product when empty
        int majorVersion = 1;     // the major version keys must name
        juce::String publicKey;   // the built-in public key; empty refuses every key
        juce::File trialFile;     // empty for defaultTrialFile
        juce::File licenseFile;   // empty for defaultLicenseFile
        int trialDays = TrialRecord::defaultDays;
        std::function<juce::Time()> clock; // now; empty for the system clock
        int pollMilliseconds = 2000;       // how often to look for another process's change; 0 for never (tests)
    };

    explicit Entitlement (Config config);
    ~Entitlement();

    // Per machine, shared by every user: /Users/Shared/<company>/<product>/Trial.json on macOS,
    // ProgramData\<company>\<product>\Trial.json on Windows, the user's data folder elsewhere.
    static juce::File defaultTrialFile (const juce::String& company, const juce::String& product);
    // Per user: <application data>/<product>/License.key (on macOS in Application Support).
    static juce::File defaultLicenseFile (const juce::String& product);

    Tier tier() const { return current.load (std::memory_order_relaxed); }
    bool isPro() const { return tier() != Tier::free; } // what the Pro Tier allows: the Pro Tier or a Trial

    // The Trial: whether it can be started (never started on this machine), and days left while it runs.
    bool canStartTrial() const;
    int trialDaysLeft() const;
    // Starts the Trial. False when it was already used or the file can't be written.
    bool startTrial();

    // The stored License Key's owner, or empty when there is no valid key.
    juce::String licensedTo() const;
    // Verifies text and, if valid, stores it as this user's License Key (replacing any other).
    LicenseCheck activate (const juce::String& text);
    // Removes the stored key: back to the Trial if it still runs, else the Free Tier.
    void removeLicense();

    // Reads the files again if either changed since the last read, or if the Trial's days left changed (always, when
    // asked). Called by the poll, and by tests and plugins that want an answer now.
    void refresh (bool always = false);

    // Called on the message thread after the Tier, the Trial's days or the licensee changes.
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void entitlementChanged() = 0;
    };
    void addListener (Listener* listener) { listeners.add (listener); }
    void removeListener (Listener* listener) { listeners.remove (listener); }

    const Config& config() const { return settings; }

private:
    juce::Time now() const;
    void reread();

    Config settings;
    TrialRecord trial;
    std::atomic<Tier> current { Tier::free };
    std::optional<LicenseKey> license;
    int lastDaysLeft = 0;
    juce::Time trialModified, licenseModified;
    bool trialExisted = false, licenseExisted = false;
    juce::ListenerList<Listener> listeners;

    struct Poll;
    std::unique_ptr<Poll> poll;

    JUCE_DECLARE_NON_COPYABLE (Entitlement)
};

} // namespace plugkit::ui
