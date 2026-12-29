# Shared audio effects. Product identity, categorisation and UI dependencies
# stay in the product. Each plugin/Sources.cmake also feeds the live Gallery.
function(plugkit_add_effect target)
    cmake_parse_arguments(PARSE_ARGV 1 effect "DIRECT_DSP"
        "PRODUCT_NAME;COMPANY_NAME;BUNDLE_ID;PLUGIN_MANUFACTURER_CODE;PLUGIN_CODE;UI_MODULE;AAX_CATEGORY;LTO;STRIP"
        "VST3_CATEGORIES;CLAP_FEATURES")
    if(effect_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "${target}: unknown effect arguments ${effect_UNPARSED_ARGUMENTS}")
    endif()
    foreach(field PRODUCT_NAME COMPANY_NAME BUNDLE_ID PLUGIN_MANUFACTURER_CODE PLUGIN_CODE UI_MODULE)
        if("${effect_${field}}" STREQUAL "")
            message(FATAL_ERROR "${target}: missing ${field}")
        endif()
    endforeach()
    if(NOT TARGET plugkit::ui_${effect_UI_MODULE})
        message(FATAL_ERROR "${target}: unknown PlugKit UI module ${effect_UI_MODULE}")
    endif()
    if(NOT effect_AAX_CATEGORY)
        set(effect_AAX_CATEGORY AAX_ePlugInCategory_Effect)
    endif()

    plugkit_fetch_clap_juce_extensions()
    add_compile_options(${${target}_compile_options})
    juce_add_plugin(${target}
        PRODUCT_NAME "${effect_PRODUCT_NAME}"
        COMPANY_NAME "${effect_COMPANY_NAME}"
        BUNDLE_ID "${effect_BUNDLE_ID}"
        PLUGIN_MANUFACTURER_CODE ${effect_PLUGIN_MANUFACTURER_CODE}
        PLUGIN_CODE ${effect_PLUGIN_CODE}
        FORMATS VST3 AU AAX Standalone
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        VST3_CATEGORIES Fx ${effect_VST3_CATEGORIES}
        AU_MAIN_TYPE kAudioUnitType_Effect
        AAX_CATEGORY ${effect_AAX_CATEGORY}
        COPY_PLUGIN_AFTER_BUILD FALSE)

    include("${CMAKE_CURRENT_SOURCE_DIR}/Sources.cmake")
    target_sources(${target} PRIVATE ${plugin_sources})
    file(GLOB presets CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/presets/factory/*.${target}preset")
    juce_add_binary_data(${target}_factory_presets
        NAMESPACE FactoryPresets HEADER_NAME FactoryPresets.h SOURCES ${presets})

    # Wrappers and SharedCode must agree on the JUCE configuration.
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0 JUCE_USE_OPUS=0
        JUCE_USE_MP3AUDIOFORMAT=0 JUCE_USE_WINDOWS_MEDIA_FORMAT=0 JUCE_USE_WEBP=0)
    # Keep the direct DSP consumer's JUCE framework ordering intact.
    set(ui plugkit::ui_${effect_UI_MODULE})
    set(dependencies juce::juce_audio_utils ${ui})
    if(effect_DIRECT_DSP)
        set(dependencies ${ui} juce::juce_audio_utils juce::juce_dsp)
    endif()
    target_link_libraries(${target}
        PRIVATE ${target}::engine ${target}_factory_presets
            ${dependencies}
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    if(effect_LTO)
        target_link_libraries(${target} PUBLIC juce::juce_recommended_lto_flags)
    endif()
    clap_juce_extensions_plugin(TARGET ${target}
        CLAP_ID "${effect_BUNDLE_ID}"
        CLAP_FEATURES audio-effect ${effect_CLAP_FEATURES} mono stereo)
    plugkit_finish_plugin(${target} STRIP "${effect_STRIP}")
endfunction()
