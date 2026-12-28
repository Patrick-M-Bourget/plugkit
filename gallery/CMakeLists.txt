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
        # Consume the same explicit list as the shipping editor. Older sibling
        # checkouts predate Sources.cmake and still require discovery.
        if(EXISTS "${root}/plugin/Sources.cmake")
            include("${root}/plugin/Sources.cmake")
            list(TRANSFORM plugin_sources PREPEND "${root}/plugin/" OUTPUT_VARIABLE sources)
        else()
            file(GLOB sources CONFIGURE_DEPENDS "${root}/plugin/*.cpp")
        endif()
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
# Rebuild the resource set independently of the executable. Recording the input
# list also invalidates the stamp when a guide or screenshot has been removed.
find_package(Python3 3.8 QUIET COMPONENTS Interpreter)
set(manual_script "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/manuals.py")
set(manual_manifest "${CMAKE_CURRENT_BINARY_DIR}/manual-inputs.txt")
file(CONFIGURE OUTPUT "${manual_manifest}" CONTENT "@manual_files@\n@Python3_EXECUTABLE@\n" @ONLY)
set(manual_stamp "${CMAKE_CURRENT_BINARY_DIR}/manuals-$<CONFIG>.stamp")
set(render_guides)
if(Python3_Interpreter_FOUND)
    list(APPEND render_guides COMMAND "${Python3_EXECUTABLE}" "${manual_script}"
        --output "${manual_destination}" --optional --html-only)
endif()
add_custom_command(OUTPUT "${manual_stamp}"
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${manual_destination}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${manual_source}" "${manual_destination}"
    ${render_guides}
    COMMAND ${CMAKE_COMMAND} -E touch "${manual_stamp}"
    DEPENDS ${manual_files} "${manual_manifest}" "${manual_script}"
    COMMENT "Bundling Gallery manuals"
    VERBATIM)
add_custom_target(plugkit_gallery_manuals DEPENDS "${manual_stamp}")
add_dependencies(plugkit_gallery plugkit_gallery_manuals)
