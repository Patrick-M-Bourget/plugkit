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
