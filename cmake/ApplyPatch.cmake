# Applies PATCH to the working directory once; a no-op when it is already applied. FetchContent runs it as a
# dependency's PATCH_COMMAND (PlugkitPlugin.cmake).
# Usage: cmake -DPATCH=<file> -P ApplyPatch.cmake
# New in plugkit, lifted from eq1's and comp1's cmake/ApplyPatch.cmake, which were the same file.
execute_process(COMMAND git apply --reverse --check "${PATCH}"
    RESULT_VARIABLE alreadyApplied OUTPUT_QUIET ERROR_QUIET)
if(NOT alreadyApplied EQUAL 0)
    execute_process(COMMAND git apply "${PATCH}" RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Could not apply ${PATCH}")
    endif()
endif()
