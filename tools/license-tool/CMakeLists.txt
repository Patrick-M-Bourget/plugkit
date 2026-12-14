# plugkit_license_tool: makes a seller's key pair and signs License Keys by hand (Licensing.h). Built only on request:
#   cmake --build <build> --target plugkit_license_tool
# The private key it writes stays outside every repository.
juce_add_console_app(plugkit_license_tool PRODUCT_NAME "plugkit_license_tool")
set_target_properties(plugkit_license_tool PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(plugkit_license_tool PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Main.cpp
    ${PROJECT_SOURCE_DIR}/ui/plugkit/ui/Licensing.cpp)
target_include_directories(plugkit_license_tool PRIVATE ${PROJECT_SOURCE_DIR}/ui)
target_compile_definitions(plugkit_license_tool PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(plugkit_license_tool PRIVATE juce::juce_core juce::juce_events juce::juce_cryptography
    juce::juce_recommended_config_flags)
