# The CMake every plugin's Plugin Shell repeated: CLAP from clap-juce-extensions, and how each format's binary is
# linked, stripped and signed. plugkit's root CMakeLists.txt includes this file, so a plugin that fetches plugkit
# (FetchContent_MakeAvailable) can call both functions from its plugin/CMakeLists.txt. README.md, "Building a
# plugin".
# New in plugkit, lifted from eq1's and comp1's plugin/CMakeLists.txt, which held the same code under their own names.

include_guard(GLOBAL)

# An empty STRIP value selects the configuration default. Preserve it when
# cmake_parse_arguments supports explicit empty values (CMake 3.31 and up).
if(POLICY CMP0174)
    cmake_policy(SET CMP0174 NEW)
endif()

# plugkit_fetch_clap_juce_extensions(): fetches clap-juce-extensions, which defines clap_juce_extensions_plugin(). CLAP
# comes from it until JUCE ships native CLAP, pinned to a main commit: no release supports JUCE 9 yet (0.26.0 does
# not). Two patches: one asks the host to rescan parameter values after a state load (upstream PR
# free-audio/clap-juce-extensions#189), drop it once merged; the other reads a host's text for a value as UTF-8, so
# "∞" (gate1's and comp1's Ratio) converts back to its value. Call it after fetching JUCE.
function(plugkit_fetch_clap_juce_extensions)
    include(FetchContent)
    FetchContent_Declare(clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG 7adee3a1bd4684d4caa5601100e364abccff4b4d
        PATCH_COMMAND ${CMAKE_COMMAND}
            -DPATCH=${CMAKE_CURRENT_FUNCTION_LIST_DIR}/patches/clap-juce-extensions-rescan-after-state-load.patch
            -P ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ApplyPatch.cmake
        COMMAND ${CMAKE_COMMAND}
            -DPATCH=${CMAKE_CURRENT_FUNCTION_LIST_DIR}/patches/clap-juce-extensions-text-to-value-utf8.patch
            -P ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ApplyPatch.cmake
        SYSTEM
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(clap-juce-extensions)

    # A source override skips PATCH_COMMAND. Warn only about known unpatched
    # code, leaving developer checkouts and alternate implementations alone.
    if(FETCHCONTENT_SOURCE_DIR_CLAP-JUCE-EXTENSIONS)
        set(wrapper "${clap-juce-extensions_SOURCE_DIR}/src/wrapper/clap-juce-wrapper.cpp")
        if(EXISTS "${wrapper}")
            file(STRINGS "${wrapper}" asciiReadback REGEX "processorParam->getValueForText[(]display[)]")
            if(asciiReadback)
                message(WARNING
                    "The local CLAP wrapper reads parameter text as ASCII. Unicode minus and infinity "
                    "will not round-trip. Clear FETCHCONTENT_SOURCE_DIR_CLAP-JUCE-EXTENSIONS or "
                    "use a copy with PlugKit's patches. Run the CLAP parameter text test after rebuilding.")
            endif()
        endif()
    endif()
endfunction()

# plugkit_finish_plugin(<target> STRIP <value>): links, strips and signs each format's binary of the juce_add_plugin
# target <target> (VST3, AU, AAX, Standalone and CLAP; the ones it has). Call it after clap_juce_extensions_plugin().
# STRIP is the plugin's <prefix>STRIP option: empty, ON or OFF.
#
# Each format's binary is linked without the code nothing reaches from its entry points (a plugin's exported factory,
# the Standalone's main, static initialisers and Objective-C classes are the roots the linker keeps). A shipping build
# compiles with debug information, keeps it beside the bundle (a .dSYM on macOS, a PDB on Windows) and strips the
# binary of its local symbols; a crash log is symbolicated against the .dSYM, whose UUID is the binary's (check.sh
# size checks it). Both are decided per configuration, so a multi-config generator (Xcode, Visual Studio) gets each
# right: with STRIP empty every configuration but Debug strips and is dead-stripped, and Debug keeps its symbols and
# unused code for the debugger. ON strips and dead-strips every configuration; OFF strips none but leaves
# dead-stripping as by default (check.sh sets it, so its Release test builds keep their symbols and are linked like
# the shipping build).
function(plugkit_finish_plugin target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "STRIP" "")
    if(NOT TARGET ${target})
        message(FATAL_ERROR "plugkit_finish_plugin: no target ${target}")
    endif()
    set(release_config "$<NOT:$<CONFIG:Debug>>")
    if("${arg_STRIP}" STREQUAL "")
        set(strip "${release_config}")
    elseif(arg_STRIP)
        set(strip 1)
    else()
        set(strip 0)
    endif()
    set(dead_strip "$<OR:${strip},${release_config}>")
    if(APPLE)
        # JUCE hides its C++ symbols. When a host test enables OBJCXX, CMake
        # compiles JUCE's .mm files with a separate visibility setting. Keep
        # both SharedCode and the wrappers isolated from the host's JUCE.
        set_target_properties(${target} PROPERTIES OBJCXX_VISIBILITY_PRESET hidden)
        target_compile_options(${target} PUBLIC $<${strip}:-g>)
    endif()
    foreach(format VST3 AU AAX Standalone CLAP)
        set(binary ${target}_${format})
        # AU is built on macOS only (and AAX only where its SDK is found).
        if(NOT TARGET ${binary})
            continue()
        endif()
        if(APPLE)
            set_target_properties(${binary} PROPERTIES OBJCXX_VISIBILITY_PRESET hidden)
            target_link_options(${binary} PRIVATE $<${dead_strip}:LINKER:-dead_strip>)
            # With link-time optimisation the linker compiles everything into one temporary object, which it deletes
            # after the link unless told where to keep it; dsymutil reads the debug information from there. A
            # Universal link runs the linker once per architecture, each writing to the one path it is given, so each
            # architecture gets its own.
            list(LENGTH CMAKE_OSX_ARCHITECTURES arch_count)
            if(arch_count GREATER 1)
                foreach(arch IN LISTS CMAKE_OSX_ARCHITECTURES)
                    target_link_options(${binary} PRIVATE
                        "$<${strip}:SHELL:-Xarch_${arch} -Wl,-object_path_lto,${CMAKE_CURRENT_BINARY_DIR}/${binary}-${arch}-lto.o>")
                endforeach()
            else()
                target_link_options(${binary} PRIVATE
                    $<${strip}:LINKER:-object_path_lto,${CMAKE_CURRENT_BINARY_DIR}/${binary}-lto.o>)
            endif()
            # Stripping invalidates the linker's ad hoc signature, without which macOS loads no arm64 code, so the
            # binary is signed ad hoc again. A command whose expression is empty (a configuration that doesn't strip)
            # isn't run.
            if(NOT strip STREQUAL "0")
                add_custom_command(TARGET ${binary} POST_BUILD
                    COMMAND "$<${strip}:dsymutil;$<TARGET_FILE:${binary}>;-o;$<TARGET_BUNDLE_DIR:${binary}>.dSYM>"
                    COMMAND "$<${strip}:strip;-x;-no_code_signature_warning;$<TARGET_FILE:${binary}>>"
                    COMMAND "$<${strip}:codesign;--force;--sign;-;$<TARGET_FILE:${binary}>>"
                    COMMAND_EXPAND_LISTS
                    VERBATIM)
            endif()
            # The linker signs only the binary, and JUCE then writes the VST3's moduleinfo.json into the bundle, so the
            # bundle's seal no longer matches and hosts such as Live refuse to load it. Signing the whole bundle ad
            # hoc, after every other step, seals it as it ships; the release signature (release-mac.sh) replaces it.
            add_custom_command(TARGET ${binary} POST_BUILD
                COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:${binary}>"
                VERBATIM)
        elseif(MSVC)
            # /OPT:REF and /OPT:ICF are the linker's defaults until /DEBUG turns them off, so they are spelled out;
            # /DEBUG writes the PDB beside the binary from the objects' debug information. CMake's own default format
            # is kept where it applies (Debug and RelWithDebInfo).
            target_link_options(${binary} PRIVATE $<${dead_strip}:/OPT:REF;/OPT:ICF>)
            set_property(TARGET ${target} ${binary} PROPERTY MSVC_DEBUG_INFORMATION_FORMAT
                $<$<OR:${strip},$<CONFIG:Debug,RelWithDebInfo>>:ProgramDatabase>)
            target_link_options(${binary} PRIVATE $<${strip}:/DEBUG>)
        endif()
    endforeach()
endfunction()

# plugkit_add_clap_text_test(<target>): a test, in the directory that calls it (a plugin's tests/CMakeLists.txt), that
# loads <target>'s CLAP as a host does and checks every parameter reads back its own text (plugkit_clap_text_check,
# test-support/clap/ClapTextCheck.cpp), as clap-validator's param-conversions test does. Call it where the plugin
# builds its CLAP.
function(plugkit_add_clap_text_test target)
    if(NOT TARGET ${target}_CLAP)
        message(FATAL_ERROR "plugkit_add_clap_text_test: no target ${target}_CLAP (call clap_juce_extensions_plugin() first)")
    endif()
    if(NOT TARGET plugkit_clap_text_check)
        add_executable(plugkit_clap_text_check ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../test-support/clap/ClapTextCheck.cpp)
        target_link_libraries(plugkit_clap_text_check PRIVATE clap ${CMAKE_DL_LIBS})
    endif()
    # Building the check builds the plugin it loads.
    add_dependencies(plugkit_clap_text_check ${target}_CLAP)
    add_test(NAME "The CLAP reads back every parameter's text"
        COMMAND plugkit_clap_text_check "$<TARGET_FILE:${target}_CLAP>")
endfunction()

include("${CMAKE_CURRENT_LIST_DIR}/PlugkitEffect.cmake")
