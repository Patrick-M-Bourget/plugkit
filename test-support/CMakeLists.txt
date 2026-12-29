# plugkit::test_support: helpers for a plugin's test executables, kept out of plugkit-dsp. An object library, so a
# test executable that links it always gets AllocationGuard's operator new and delete, which replace the standard
# ones there, whatever the link order.
add_library(plugkit-test-support OBJECT
    src/AllocationGuard.cpp
)
add_library(plugkit::test_support ALIAS plugkit-test-support)

target_include_directories(plugkit-test-support PUBLIC include)
target_compile_features(plugkit-test-support PUBLIC cxx_std_20)
target_compile_options(plugkit-test-support PRIVATE ${plugkit_compile_options})

# plugkit::editor_harness: the editor test harness (plugkit/test/EditorHarness.h), for a plugin's editor tests, with
# plugkit-ui's headers but not its sources, which the plugin's own target compiles. The test target defines
# PLUGKIT_HARNESS_VAR_PREFIX, the plugin's VAR_PREFIX, and links Catch2. Only where plugkit-ui is.
if(TARGET plugkit-ui)
    add_library(plugkit-editor-harness INTERFACE)
    add_library(plugkit::editor_harness ALIAS plugkit-editor-harness)
    target_include_directories(plugkit-editor-harness INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        $<TARGET_PROPERTY:plugkit-ui,INTERFACE_INCLUDE_DIRECTORIES>)
endif()

# Optional suite check. A normal kit build and plugin consumers never build another host.
if(PROJECT_IS_TOP_LEVEL AND PLUGKIT_BUILD_TESTS AND TARGET juce::juce_audio_processors)
    add_executable(plugkit_vst3_recall_check EXCLUDE_FROM_ALL src/Vst3RecallCheck.cpp)
    target_compile_definitions(plugkit_vst3_recall_check PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(plugkit_vst3_recall_check PRIVATE
        juce::juce_audio_processors juce::juce_audio_formats juce::juce_recommended_config_flags)
endif()

# bleed-render: the drum-bleed offline render command. Renders the seeded fixture into 32-bit float
# WAVs with a reproducibility manifest; verifies a directory against its manifest. Plain C++20, no JUCE.
if(PROJECT_IS_TOP_LEVEL AND PLUGKIT_BUILD_TESTS AND TARGET plugkit::dsp)
    add_executable(bleed-render bleed-render/BleedRender.cpp)
    target_link_libraries(bleed-render PRIVATE plugkit::dsp)
    target_include_directories(bleed-render PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(bleed-render PRIVATE cxx_std_20)
    target_compile_options(bleed-render PRIVATE ${plugkit_compile_options})
endif()
