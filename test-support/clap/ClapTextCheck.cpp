// plugkit_clap_text_check <plugin.clap binary>: loads a plugin's CLAP the way a host does and checks that every
// parameter reads back its own text: for a spread of values (each step of a stepped one), the text the plugin shows
// converts back to a value that shows the same text. clap-validator's param-conversions test checks this, and a host
// relies on it when someone types a value. plugkit_add_clap_text_test() (cmake/PlugkitPlugin.cmake) runs it as a
// plugin's test.
// New in plugkit: the Mac mini's clap-validator run found gate1's Ratio "∞" coming back as 1.50, because
// clap-juce-extensions passed the host's UTF-8 text to JUCE as ASCII (patches/clap-juce-extensions-text-to-value-utf8.patch).

#include <clap/clap.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#if defined(_WIN32)
    #include <windows.h>
#else
    #include <dlfcn.h>
#endif

namespace
{
const void* hostExtension (const clap_host_t*, const char*) { return nullptr; }
void hostRequest (const clap_host_t*) {}

const clap_host_t host {
    CLAP_VERSION_INIT, nullptr, "plugkit_clap_text_check", "plugkit", "", "1",
    hostExtension, hostRequest, hostRequest, hostRequest,
};

const clap_plugin_entry_t* loadEntry (const char* path)
{
#if defined(_WIN32)
    auto* library = LoadLibraryA (path);
    return library != nullptr ? reinterpret_cast<const clap_plugin_entry_t*> (GetProcAddress (library, "clap_entry")) : nullptr;
#else
    auto* library = dlopen (path, RTLD_NOW | RTLD_LOCAL);
    if (library == nullptr)
        std::fprintf (stderr, "%s\n", dlerror());
    return library != nullptr ? static_cast<const clap_plugin_entry_t*> (dlsym (library, "clap_entry")) : nullptr;
#endif
}

bool text (const clap_plugin_t* plugin, const clap_plugin_params_t* params, clap_id id, double value, std::string& out)
{
    char buffer[256] {};
    if (! params->value_to_text (plugin, id, value, buffer, sizeof (buffer) - 1))
        return false;
    out = buffer;
    return true;
}

// The values a parameter is checked at: its ends, its default and nine between, or each step of a stepped one.
std::vector<double> valuesFor (const clap_param_info_t& info)
{
    std::vector<double> values { info.min_value, info.max_value, info.default_value };
    if ((info.flags & CLAP_PARAM_IS_STEPPED) != 0 && info.max_value - info.min_value <= 200.0)
        for (auto step = info.min_value; step <= info.max_value; step += 1.0)
            values.push_back (step);
    else
        for (int i = 1; i < 10; ++i)
            values.push_back (info.min_value + (info.max_value - info.min_value) * i / 10.0);
    return values;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf (stderr, "usage: %s <plugin.clap binary> [path given to the entry's init]\n", argv[0]);
        return 2;
    }
    const auto* entry = loadEntry (argv[1]);
    if (entry == nullptr || ! entry->init (argc > 2 ? argv[2] : argv[1]))
    {
        std::fprintf (stderr, "%s: no CLAP entry\n", argv[1]);
        return 2;
    }
    const auto* factory = static_cast<const clap_plugin_factory_t*> (entry->get_factory (CLAP_PLUGIN_FACTORY_ID));
    int failures = 0;
    for (uint32_t p = 0; factory != nullptr && p < factory->get_plugin_count (factory); ++p)
    {
        const auto* descriptor = factory->get_plugin_descriptor (factory, p);
        const auto* plugin = factory->create_plugin (factory, &host, descriptor->id);
        if (plugin == nullptr || ! plugin->init (plugin))
        {
            std::fprintf (stderr, "%s: can't create\n", descriptor->id);
            return 2;
        }
        const auto* params = static_cast<const clap_plugin_params_t*> (plugin->get_extension (plugin, CLAP_EXT_PARAMS));
        for (uint32_t i = 0; params != nullptr && i < params->count (plugin); ++i)
        {
            clap_param_info_t info {};
            params->get_info (plugin, i, &info);
            for (const auto value : valuesFor (info))
            {
                std::string shown, again;
                if (! text (plugin, params, info.id, value, shown))
                    continue;
                double read = 0.0;
                if (! params->text_to_value (plugin, info.id, shown.c_str(), &read) || ! text (plugin, params, info.id, read, again)
                    || again != shown)
                {
                    std::printf ("%s: %g shows \"%s\", which reads back as %g (\"%s\")\n", info.name, value, shown.c_str(), read,
                                 again.c_str());
                    ++failures;
                }
            }
        }
        plugin->destroy (plugin);
    }
    entry->deinit();
    if (failures == 0)
        std::printf ("Every parameter reads back its own text\n");
    return failures == 0 ? 0 : 1;
}
