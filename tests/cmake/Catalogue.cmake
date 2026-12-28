cmake_minimum_required(VERSION 3.28)
# Compare actual transitive sources with the catalogue, including controls
# that are only exercised by the Gallery and have no production caller yet.
file(STRINGS "${LISTING}" sources)
file(GLOB_RECURSE implementations "${ROOT}/*.cpp")
foreach(source IN LISTS implementations)
    if(NOT source IN_LIST sources)
        message(FATAL_ERROR "Missing from plugkit::ui: ${source}")
    endif()
endforeach()
