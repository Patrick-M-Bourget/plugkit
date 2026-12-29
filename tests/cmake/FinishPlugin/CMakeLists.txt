# New in plugkit, for each plugin's release configuration.
# Configure at the minimum policy version used by the plugins.
# The default STRIP value is explicitly empty, which exercises CMP0174.
cmake_minimum_required(VERSION 3.28)
project(FinishPlugin LANGUAGES CXX)
include(../../../cmake/PlugkitPlugin.cmake)

# A shared-code target and a single format are enough to generate the link
# and post-build rules without fetching JUCE or installing a plugin SDK.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/stub.cpp" "void stub() {}\n")
foreach(mode IN ITEMS default ON OFF)
    set(target "fixture_${mode}")
    add_library(${target} STATIC "${CMAKE_CURRENT_BINARY_DIR}/stub.cpp")
    add_library(${target}_VST3 MODULE "${CMAKE_CURRENT_BINARY_DIR}/stub.cpp")
    set_property(TARGET ${target}_VST3 PROPERTY BUNDLE TRUE)
    # juce_add_plugin sets this for C++ on SharedCode and each wrapper.
    set_target_properties(${target} ${target}_VST3 PROPERTIES CXX_VISIBILITY_PRESET hidden)
    target_link_libraries(${target}_VST3 PRIVATE ${target})

    if(mode STREQUAL "default")
        plugkit_finish_plugin(${target} STRIP "")
    else()
        plugkit_finish_plugin(${target} STRIP "${mode}")
    endif()
    if(APPLE)
        foreach(part ${target} ${target}_VST3)
            get_target_property(visibility ${part} OBJCXX_VISIBILITY_PRESET)
            if(NOT visibility STREQUAL "hidden")
                message(FATAL_ERROR "${part} exposes JUCE symbols when OBJCXX is enabled")
            endif()
        endforeach()
    endif()
endforeach()
