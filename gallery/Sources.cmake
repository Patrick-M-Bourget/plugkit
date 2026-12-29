# Shared by the desktop app and the Gallery UI tests.
set(gallery_sources
    Gallery.cpp
    Pages.cpp
    ComponentPages.cpp
    DynamicsPages.cpp
    EditorStudies.cpp
    FrequencyPages.cpp
    MeterPages.cpp
    TimeEffectPages.cpp)
list(TRANSFORM gallery_sources PREPEND "${CMAKE_CURRENT_LIST_DIR}/")
