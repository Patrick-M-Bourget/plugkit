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
set(PLUGKIT_GALLERY_PLUGIN_ROOT "" CACHE PATH "Sibling plugin checkouts for live Gallery editors")
if(PLUGKIT_GALLERY_PLUGIN_ROOT)
    target_sources(plugkit_gallery PRIVATE NativeEditors.cpp NativeEditorChecks.cpp)
    # Use the local products that are available. Never fetch or install them.
    set(registry "")
    foreach(product IN ITEMS comp1 delay1 eq1 gate1 limiter1 noise1 reverb1)
        set(root "${PLUGKIT_GALLERY_PLUGIN_ROOT}/${product}")
        if(NOT EXISTS "${root}/plugin/PluginProcessor.cpp")
            continue()
        endif()
        message(STATUS "Gallery live editor: ${product}")
        if(product STREQUAL "comp1")
            set_property(SOURCE Pages.cpp APPEND PROPERTY COMPILE_DEFINITIONS PLUGKIT_GALLERY_COMP1=1)
        endif()
        if(product STREQUAL "noise1")
            set_property(SOURCE Pages.cpp NativeEditors.cpp NativeEditorChecks.cpp APPEND PROPERTY COMPILE_DEFINITIONS PLUGKIT_GALLERY_NOISE1=1)
            set_property(SOURCE NativeEditors.cpp NativeEditorChecks.cpp APPEND PROPERTY COMPILE_DEFINITIONS "JucePlugin_Name=\"noise1\"")
        endif()
        add_subdirectory("${root}/engine" "${CMAKE_CURRENT_BINARY_DIR}/${product}-engine")
        file(GLOB presets CONFIGURE_DEPENDS "${root}/presets/factory/*.${product}preset")
        juce_add_binary_data(gallery_${product}_presets
            NAMESPACE ${product}Presets HEADER_NAME ${product}Presets.h SOURCES ${presets})

        # Isolate the factory tables and entry points of each product.
        set(shims "${CMAKE_CURRENT_BINARY_DIR}/${product}-include")
        file(CONFIGURE OUTPUT "${shims}/FactoryPresets.h"
            CONTENT "#pragma once\n#include \"@product@Presets.h\"\nnamespace FactoryPresets = @product@Presets;\n" @ONLY)
        file(GLOB sources CONFIGURE_DEPENDS "${root}/plugin/*.cpp")
        string(APPEND registry "GALLERY_PRODUCT(${product})\n")
        if(product STREQUAL "gate1" OR product STREQUAL "comp1")
            list(APPEND sources "${CMAKE_CURRENT_SOURCE_DIR}/${product}Factory.cpp")
        else()
            configure_file(PluginFactory.cpp.in "${product}Factory.cpp" @ONLY)
            if(product STREQUAL "reverb1")
                set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/${product}Factory.cpp" APPEND PROPERTY COMPILE_DEFINITIONS PLUGKIT_GALLERY_REVERB1=1)
            endif()
            list(APPEND sources "${CMAKE_CURRENT_BINARY_DIR}/${product}Factory.cpp")
        endif()
        set_property(SOURCE ${sources} APPEND PROPERTY INCLUDE_DIRECTORIES "${shims}")
        set_property(SOURCE ${sources} APPEND PROPERTY COMPILE_DEFINITIONS "createPluginFilter=createGalleryProcessor_${product}" "JucePlugin_Name=\"${product}\"")
        target_sources(plugkit_gallery PRIVATE ${sources})
        target_link_libraries(plugkit_gallery PRIVATE ${product}::engine gallery_${product}_presets)
    endforeach()
    if(NOT registry)
        message(FATAL_ERROR "No plugin sources found in PLUGKIT_GALLERY_PLUGIN_ROOT")
    endif()
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/Products.inc" CONTENT "@registry@" @ONLY)
    target_include_directories(plugkit_gallery PRIVATE "${PLUGKIT_GALLERY_PLUGIN_ROOT}"
        "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
    target_compile_definitions(plugkit_gallery PRIVATE PLUGKIT_GALLERY_EDITORS=1)
endif()

# F1 works offline, including when the app is moved out of the build tree.
set(manual_source "${CMAKE_CURRENT_SOURCE_DIR}/../docs/manuals")
if(APPLE)
    set(manual_destination "$<TARGET_BUNDLE_CONTENT_DIR:plugkit_gallery>/Resources/manuals")
else()
    set(manual_destination "$<TARGET_FILE_DIR:plugkit_gallery>/manuals")
endif()
file(GLOB_RECURSE manual_files CONFIGURE_DEPENDS "${manual_source}/*.md" "${manual_source}/*.png")
set_property(TARGET plugkit_gallery APPEND PROPERTY LINK_DEPENDS "${manual_files}")
add_custom_command(TARGET plugkit_gallery POST_BUILD
    # Incremental builds must drop retired screenshots from the generated bundle.
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${manual_destination}/images"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${manual_source}" "${manual_destination}"
    VERBATIM)
# The plain guides are always bundled. Add linked HTML when Python-Markdown is available.
find_package(Python3 3.8 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    set(manual_script "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/manuals.py")
    set_property(TARGET plugkit_gallery APPEND PROPERTY LINK_DEPENDS "${manual_script}")
    add_custom_command(TARGET plugkit_gallery POST_BUILD
        COMMAND "${Python3_EXECUTABLE}" "${manual_script}" --output "${manual_destination}" --optional
        VERBATIM)
endif()
