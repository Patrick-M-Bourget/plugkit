#include "Licensing.h"

#include <juce_cryptography/juce_cryptography.h>

#include <random>

namespace plugkit::ui
{

juce::String tierName (Tier tier)
{
    switch (tier)
    {
        case Tier::free: return "Free Tier";
        case Tier::trial: return "Trial";
        case Tier::pro: return "Pro Tier";
    }
    return {};
}

namespace
{
// What the signature covers is a padded block: the payload's SHA-256, a fixed tag, then 0xff up to one byte short of
// the modulus, so the signed value is as wide as the key and can't be made by multiplying other keys' values.
const char* const signatureTag = "plugkit-license-1";

juce::BigInteger signedValue (const juce::MemoryBlock& payload, const juce::BigInteger& modulus)
{
    juce::MemoryBlock block = juce::SHA256 (payload).getRawData();
    block.append (signatureTag, std::strlen (signatureTag));
    const auto width = static_cast<size_t> (modulus.getHighestBit() / 8); // whole bytes below the modulus's top bit
    while (block.getSize() < width)
        block.append ("\xff", 1);
    block.setSize (juce::jmin (block.getSize(), width));
    juce::BigInteger value;
    value.loadFromMemoryBlock (block);
    return value;
}

juce::BigInteger modulusOf (const juce::String& key)
{
    juce::BigInteger modulus;
    modulus.parseString (key.fromFirstOccurrenceOf (",", false, false), 16);
    return modulus;
}

juce::BigInteger randomOddNumber (int bits, std::random_device& source)
{
    juce::BigInteger n;
    for (int bit = 0; bit < bits; bit += 32)
    {
        const auto word = static_cast<juce::uint32> (source());
        for (int i = 0; i < 32 && bit + i < bits; ++i)
            n.setBit (bit + i, ((word >> i) & 1u) != 0);
    }
    n.setBit (bits - 1);
    n.setBit (bits - 2); // so two primes' product has the full width
    n.setBit (0);
    return n;
}

juce::BigInteger randomPrime (int bits, std::random_device& source)
{
    auto candidate = randomOddNumber (bits, source);
    while (! juce::Primes::isProbablyPrime (candidate, 30))
        candidate += 2;
    return candidate;
}

juce::String canonical (const juce::String& text)
{
    return text.removeCharacters (" \t\r\n");
}

bool decodeBase64 (const juce::String& text, juce::MemoryBlock& out)
{
    juce::MemoryOutputStream stream (out, false);
    return juce::Base64::convertFromBase64 (stream, text);
}

juce::Time systemNow()
{
    return juce::Time::getCurrentTime();
}

constexpr juce::int64 msPerDay = 24LL * 60 * 60 * 1000;
} // namespace

LicenseKeyPair makeLicenseKeyPair (int bits)
{
    jassert (bits >= 512);
    std::random_device source;
    const juce::BigInteger e (65537);
    for (;;)
    {
        auto p = randomPrime (bits / 2, source);
        auto q = randomPrime (bits - bits / 2, source);
        if (p == q)
            continue;
        const auto n = p * q;
        auto m = (p - 1) * (q - 1);
        auto divisor = e;
        if (divisor.findGreatestCommonDivisor (m) != 1)
            continue;
        auto d = e;
        d.inverseModulo (m);
        return { e.toString (16) + "," + n.toString (16), d.toString (16) + "," + n.toString (16) };
    }
}

juce::String signLicenseKey (const LicenseKey& key, const juce::String& privateKey)
{
    const juce::RSAKey rsa (privateKey);
    if (! rsa.isValid())
        return {};
    auto* object = new juce::DynamicObject();
    object->setProperty ("product", key.product);
    object->setProperty ("email", key.email);
    object->setProperty ("tier", "pro");
    object->setProperty ("major", key.majorVersion);
    object->setProperty ("issued", key.issued);
    object->setProperty ("keyId", key.keyId);
    const auto json = juce::JSON::toString (juce::var (object), true);
    const juce::MemoryBlock payload (json.toRawUTF8(), json.getNumBytesAsUTF8());

    auto value = signedValue (payload, modulusOf (privateKey));
    rsa.applyToValue (value);
    return juce::Base64::toBase64 (payload.getData(), payload.getSize()) + "." + value.toString (16);
}

LicenseCheck verifyLicenseKey (const juce::String& text, const juce::String& product, int majorVersion, const juce::String& publicKey)
{
    const auto refused = [] (juce::String why) { return LicenseCheck { std::nullopt, std::move (why) }; };
    const juce::RSAKey rsa (publicKey);
    if (publicKey.isEmpty() || ! rsa.isValid())
        return refused ("This build can't check License Keys yet.");

    const auto key = canonical (text);
    const auto payloadText = key.upToFirstOccurrenceOf (".", false, false);
    const auto signatureText = key.fromFirstOccurrenceOf (".", false, false);
    juce::MemoryBlock payload;
    if (! key.contains (".") || payloadText.isEmpty() || signatureText.isEmpty()
        || ! signatureText.containsOnly ("0123456789abcdefABCDEF") || ! decodeBase64 (payloadText, payload))
        return refused ("That isn't a License Key. Paste the whole key from your email.");

    const auto json = juce::JSON::parse (payload.toString());
    if (! json.isObject() || ! json.hasProperty ("email") || ! json.hasProperty ("major") || ! json.hasProperty ("product"))
        return refused ("That isn't a License Key. Paste the whole key from your email.");

    juce::BigInteger signature;
    signature.parseString (signatureText, 16);
    rsa.applyToValue (signature);
    if (signature != signedValue (payload, modulusOf (publicKey)))
        return refused ("This License Key isn't valid. Check it was copied whole, or contact support.");

    LicenseKey licence { .product = json["product"].toString(),
                         .email = json["email"].toString(),
                         .majorVersion = static_cast<int> (json["major"]),
                         .issued = json["issued"].toString(),
                         .keyId = json["keyId"].toString() };
    if (licence.product != product)
        return refused ("This License Key is for " + licence.product + ", not " + product + ".");
    if (licence.majorVersion != majorVersion)
        return refused ("This License Key is for version " + juce::String (licence.majorVersion) + ", not version "
                        + juce::String (majorVersion) + ".");
    return { licence, {} };
}

// TrialRecord

TrialRecord::TrialRecord (juce::File file, int dayCount) : path (std::move (file)), days (dayCount) {}

TrialRecord::Times TrialRecord::read() const
{
    if (! path.existsAsFile())
        return {};
    const auto json = juce::JSON::parse (path.loadFileAsString());
    return { .started = static_cast<juce::int64> (json["started"]), .latestSeen = static_cast<juce::int64> (json["latestSeen"]) };
}

bool TrialRecord::write (Times times) const
{
    auto* object = new juce::DynamicObject();
    object->setProperty ("started", times.started);
    object->setProperty ("latestSeen", times.latestSeen);
    if (! path.getParentDirectory().createDirectory())
        return false;
    return path.replaceWithText (juce::JSON::toString (juce::var (object)));
}

bool TrialRecord::isUsed() const
{
    return read().started != 0 || path.existsAsFile();
}

int TrialRecord::daysLeft (juce::Time now) const
{
    const auto times = read();
    if (times.started == 0)
        return 0;
    const auto latest = juce::jmax (now.toMilliseconds(), times.latestSeen, times.started);
    const auto end = times.started + days * msPerDay;
    if (latest >= end)
        return 0;
    return static_cast<int> ((end - latest + msPerDay - 1) / msPerDay);
}

bool TrialRecord::start (juce::Time now)
{
    if (isUsed())
        return false;
    const auto ms = juce::jmax<juce::int64> (1, now.toMilliseconds());
    return write ({ ms, ms });
}

void TrialRecord::noteSeen (juce::Time now)
{
    auto times = read();
    // Within the hour, nothing is written: every instance on the machine calls this as it refreshes.
    if (times.started == 0 || now.toMilliseconds() <= times.latestSeen + 60LL * 60 * 1000)
        return;
    times.latestSeen = now.toMilliseconds();
    write (times);
}

// Entitlement

namespace
{
// Every Entitlement in this process, so a change in one reaches the others at once. A host may make a plugin instance
// on any thread, so the list is locked.
juce::Array<Entitlement*, juce::CriticalSection>& liveEntitlements()
{
    static juce::Array<Entitlement*, juce::CriticalSection> live;
    return live;
}

void rereadAll()
{
    auto& live = liveEntitlements();
    const juce::ScopedLock lock (live.getLock());
    for (auto* e : live)
        e->refresh (true);
}
} // namespace

struct Entitlement::Poll final : juce::Timer
{
    explicit Poll (Entitlement& e) : owner (e) {}
    void timerCallback() override { owner.refresh(); }
    Entitlement& owner;
};

Entitlement::Entitlement (Config config)
    : settings ([&]
                {
                    if (config.company.isEmpty())
                        config.company = config.product;
                    if (config.trialFile == juce::File())
                        config.trialFile = defaultTrialFile (config.company, config.product);
                    if (config.licenseFile == juce::File())
                        config.licenseFile = defaultLicenseFile (config.product);
                    return std::move (config);
                }()),
      trial (settings.trialFile, settings.trialDays)
{
    reread();
    liveEntitlements().add (this);
    if (settings.pollMilliseconds > 0)
    {
        poll = std::make_unique<Poll> (*this);
        poll->startTimer (settings.pollMilliseconds);
    }
}

Entitlement::~Entitlement()
{
    poll.reset();
    liveEntitlements().removeFirstMatchingValue (this);
}

juce::File Entitlement::defaultTrialFile (const juce::String& company, const juce::String& product)
{
#if JUCE_MAC
    auto folder = juce::File ("/Users/Shared");
#elif JUCE_WINDOWS
    auto folder = juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory);
#else
    auto folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
#endif
    return folder.getChildFile (company).getChildFile (product).getChildFile ("Trial.json");
}

juce::File Entitlement::defaultLicenseFile (const juce::String& product)
{
    auto folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
#if JUCE_MAC
    folder = folder.getChildFile ("Application Support");
#endif
    return folder.getChildFile (product).getChildFile ("License.key");
}

juce::Time Entitlement::now() const
{
    return settings.clock ? settings.clock() : systemNow();
}

bool Entitlement::canStartTrial() const
{
    return ! trial.isUsed();
}

int Entitlement::trialDaysLeft() const
{
    return trial.daysLeft (now());
}

bool Entitlement::startTrial()
{
    if (! trial.start (now()))
        return false;
    rereadAll();
    return true;
}

juce::String Entitlement::licensedTo() const
{
    return license ? license->email : juce::String();
}

LicenseCheck Entitlement::activate (const juce::String& text)
{
    auto check = verifyLicenseKey (text, settings.product, settings.majorVersion, settings.publicKey);
    if (! check.isValid())
        return check;
    if (! settings.licenseFile.getParentDirectory().createDirectory() || ! settings.licenseFile.replaceWithText (canonical (text)))
        return { std::nullopt, "The License Key is valid but couldn't be saved to " + settings.licenseFile.getFullPathName() + "." };
    rereadAll();
    return check;
}

void Entitlement::removeLicense()
{
    settings.licenseFile.deleteFile();
    rereadAll();
}

void Entitlement::refresh (bool always)
{
    if (always)
    {
        reread();
        return;
    }
    const auto& t = settings.trialFile;
    const auto& l = settings.licenseFile;
    const bool changed = t.existsAsFile() != trialExisted || l.existsAsFile() != licenseExisted
                         || t.getLastModificationTime() != trialModified || l.getLastModificationTime() != licenseModified
                         || trial.daysLeft (now()) != lastDaysLeft;
    if (changed)
        reread();
}

void Entitlement::reread()
{
    const auto& t = settings.trialFile;
    const auto& l = settings.licenseFile;
    trialExisted = t.existsAsFile();
    licenseExisted = l.existsAsFile();
    trialModified = t.getLastModificationTime();
    licenseModified = l.getLastModificationTime();

    license.reset();
    if (licenseExisted)
        license = verifyLicenseKey (l.loadFileAsString(), settings.product, settings.majorVersion, settings.publicKey).key;

    const auto time = now();
    lastDaysLeft = trial.daysLeft (time);
    const auto tier = license ? Tier::pro : lastDaysLeft > 0 ? Tier::trial : Tier::free;
    current.store (tier, std::memory_order_relaxed);
    if (tier == Tier::trial)
        trial.noteSeen (time);
    trialModified = t.getLastModificationTime();

    listeners.call ([] (Listener& listener) { listener.entitlementChanged(); });
}

} // namespace plugkit::ui
