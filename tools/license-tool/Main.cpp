// plugkit_license_tool: a seller's key pair and License Keys signed by hand, for support and comps (Licensing.h).
//
//   plugkit_license_tool genkey <folder> [bits]
//       Writes <folder>/public.key and <folder>/private.key (2048 bits by default). The public
//       key goes into the plugin's source; the private key stays with the seller (and later the key server's secret),
//       never in a repository.
//   plugkit_license_tool sign <private.key> <product> <email> <major> [keyId]
//       Prints a License Key. keyId defaults to a random one; the issue date is today.
//   plugkit_license_tool verify <public.key> <product> <major> <key file or ->
//       Checks a key as the plugin would.

#include "plugkit/ui/Licensing.h"

#include <iostream>

#if JUCE_MAC || JUCE_LINUX
    #include <sys/stat.h>
#endif

namespace
{
int usage()
{
    std::cerr << "usage:\n"
                 "  plugkit_license_tool genkey <folder> [bits]\n"
                 "  plugkit_license_tool sign <private.key> <product> <email> <major> [keyId]\n"
                 "  plugkit_license_tool verify <public.key> <product> <major> <key file or ->\n";
    return 2;
}

juce::File argFile (const juce::String& path)
{
    return juce::File::getCurrentWorkingDirectory().getChildFile (path);
}
} // namespace

int main (int argc, char* argv[])
{
    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add (juce::CharPointer_UTF8 (argv[i]));
    if (args.isEmpty())
        return usage();

    if (args[0] == "genkey" && (args.size() == 2 || args.size() == 3))
    {
        const auto folder = argFile (args[1]);
        const int bits = args.size() == 3 ? args[2].getIntValue() : 2048;
        if (bits < 512)
            return usage();
        if (folder.getChildFile ("private.key").exists())
        {
            std::cerr << "refusing to overwrite " << folder.getChildFile ("private.key").getFullPathName() << "\n";
            return 1;
        }
        std::cerr << "making a " << bits << "-bit key pair...\n";
        const auto pair = plugkit::ui::makeLicenseKeyPair (bits);
        folder.createDirectory();
        folder.getChildFile ("public.key").replaceWithText (pair.publicKey + "\n");
        const auto privateFile = folder.getChildFile ("private.key");
        privateFile.replaceWithText (pair.privateKey + "\n");
#if JUCE_MAC || JUCE_LINUX
        chmod (privateFile.getFullPathName().toRawUTF8(), 0600);
#endif
        std::cout << "wrote " << folder.getChildFile ("public.key").getFullPathName() << " and " << privateFile.getFullPathName()
                  << "\nKeep private.key out of every repository.\n";
        return 0;
    }

    if (args[0] == "sign" && (args.size() == 5 || args.size() == 6))
    {
        const auto privateKey = argFile (args[1]).loadFileAsString().trim();
        const plugkit::ui::LicenseKey key { .product = args[2],
                                           .email = args[3],
                                           .majorVersion = args[4].getIntValue(),
                                           .issued = juce::Time::getCurrentTime().formatted ("%Y-%m-%d"),
                                           .keyId = args.size() == 6 ? args[5] : juce::Uuid().toDashedString() };
        const auto text = plugkit::ui::signLicenseKey (key, privateKey);
        if (text.isEmpty())
        {
            std::cerr << "not a private key: " << args[1] << "\n";
            return 1;
        }
        std::cout << text << "\n";
        return 0;
    }

    if (args[0] == "verify" && args.size() == 5)
    {
        const auto publicKey = argFile (args[1]).loadFileAsString().trim();
        juce::String text;
        if (args[4] == "-")
        {
            std::string line, all;
            while (std::getline (std::cin, line))
                all += line;
            text = juce::String (all);
        }
        else
        {
            text = argFile (args[4]).loadFileAsString();
        }
        const auto check = plugkit::ui::verifyLicenseKey (text, args[2], args[3].getIntValue(), publicKey);
        if (! check.isValid())
        {
            std::cout << "refused: " << check.problem << "\n";
            return 1;
        }
        std::cout << "valid: " << check.key->email << ", " << check.key->product << " v" << check.key->majorVersion << ", issued "
                  << check.key->issued << ", key " << check.key->keyId << "\n";
        return 0;
    }
    return usage();
}
