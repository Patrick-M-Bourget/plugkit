# The DSP Engine: plain C++. It includes and links nothing of JUCE's (tests/CMakeLists.txt checks it).
add_compile_options(${@NAME@_compile_options})
add_library(@NAME@_engine STATIC
    src/Engine.cpp
)
add_library(@NAME@::engine ALIAS @NAME@_engine)

target_include_directories(@NAME@_engine PUBLIC include PRIVATE src)
target_compile_features(@NAME@_engine PUBLIC cxx_std_20)
# plugkit's shared Engine pieces: the Smoother, the run grid, subnormal flushing, the settings hand-off and the
# units. Public, as a plugin's Engine headers usually read plugkit's types.
target_link_libraries(@NAME@_engine PUBLIC plugkit::dsp)

if(MSVC)
    target_compile_options(@NAME@_engine PRIVATE /W4)
else()
    target_compile_options(@NAME@_engine PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()
