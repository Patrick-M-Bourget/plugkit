# plugkit Gallery: a standalone app showing every plugkit UI piece live, on pages by category (Gallery.h). Built with
# plugkit's own build only (not in a plugin that fetches plugkit), so scripts/check.sh build compiles it on every CI run.
# Launch it with scripts/gallery.sh; `scripts/gallery.sh render` writes the pages docs/COMPONENTS.md embeds.
juce_add_gui_app(plugkit_gallery
    PRODUCT_NAME "plugkit Gallery"
    COMPANY_NAME "plugkit"
    BUNDLE_ID com.plugkit.gallery)

target_sources(plugkit_gallery PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Gallery.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Pages.cpp)

target_compile_definitions(plugkit_gallery PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_APPLICATION_NAME_STRING="plugkit Gallery" JUCE_APPLICATION_VERSION_STRING="1.0")

target_link_libraries(plugkit_gallery PRIVATE
    plugkit::ui
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
target_compile_options(plugkit_gallery PRIVATE ${plugkit_compile_options})
if(MSVC)
    target_compile_options(plugkit_gallery PRIVATE /utf-8)
endif()

# Optional sibling checkouts. Compile the product code into the Gallery so
# reviewing an editor requires neither installed formats nor a running DAW.
set(PLUGKIT_GALLERY_PLUGIN_ROOT "" CACHE PATH "Folder containing the comp1 and delay1 source checkouts")
if(PLUGKIT_GALLERY_PLUGIN_ROOT)
    target_sources(plugkit_gallery PRIVATE NativeEditors.cpp NativeEditorChecks.cpp)
    foreach(product IN ITEMS comp1 delay1)
        set(root "${PLUGKIT_GALLERY_PLUGIN_ROOT}/${product}")
        if(NOT EXISTS "${root}/plugin/PluginProcessor.cpp")
            message(FATAL_ERROR "Missing ${product} in PLUGKIT_GALLERY_PLUGIN_ROOT")
        endif()
        add_subdirectory("${root}/engine" "${CMAKE_CURRENT_BINARY_DIR}/${product}-engine")
        file(GLOB presets CONFIGURE_DEPENDS "${root}/presets/factory/*.${product}preset")
        juce_add_binary_data(gallery_${product}_presets
            NAMESPACE ${product}Presets HEADER_NAME ${product}Presets.h SOURCES ${presets})

        # Isolate the factory tables and entry points of the two products.
        set(shims "${CMAKE_CURRENT_BINARY_DIR}/${product}-include")
        file(CONFIGURE OUTPUT "${shims}/FactoryPresets.h"
            CONTENT "#pragma once\n#include \"@product@Presets.h\"\nnamespace FactoryPresets = @product@Presets;\n" @ONLY)
        file(GLOB sources CONFIGURE_DEPENDS "${root}/plugin/*.cpp")
        list(APPEND sources "${CMAKE_CURRENT_SOURCE_DIR}/${product}Factory.cpp")
        set_property(SOURCE ${sources} APPEND PROPERTY INCLUDE_DIRECTORIES "${shims}")
        set_property(SOURCE ${sources} APPEND PROPERTY COMPILE_DEFINITIONS "createPluginFilter=createGalleryProcessor_${product}" "JucePlugin_Name=\"${product}\"")
        target_sources(plugkit_gallery PRIVATE ${sources})
        target_link_libraries(plugkit_gallery PRIVATE ${product}::engine gallery_${product}_presets)
    endforeach()
    target_include_directories(plugkit_gallery PRIVATE "${PLUGKIT_GALLERY_PLUGIN_ROOT}")
    target_compile_definitions(plugkit_gallery PRIVATE PLUGKIT_GALLERY_EDITORS=1)
endif()
