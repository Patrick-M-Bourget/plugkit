# plugkit-ui: the JUCE layer a plugin's Plugin Shell shares, copied from eq1's plugin/ (eq1 at dbb1127); each file names
# its eq1 source in its header. Staple, the UI kit, keeps its namespace staple; the rest is plugkit::ui.
#
# Each plugin pins JUCE. plugkit-ui links the juce:: targets its consumer has already fetched, so the plugin's JUCE
# is the one built, and never fetches JUCE itself when they exist: a plugin fetches JUCE before plugkit. A consumer
# without JUCE (a plugin's Engine-only build) gets no plugkit::ui. plugkit's own build fetches the JUCE eq1 and comp1
# pin, to build and test it.
if(NOT TARGET juce::juce_gui_basics)
    if(NOT PROJECT_IS_TOP_LEVEL)
        message(STATUS "plugkit-ui: no juce:: targets, so no plugkit::ui; fetch JUCE before plugkit to link it")
        return()
    endif()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.3
        GIT_SHALLOW TRUE
        SYSTEM)
    FetchContent_MakeAvailable(JUCE)
endif()

# Staple's one font, Manrope (SIL Open Font License 1.1, assets/fonts/OFL.txt), bundled so the editor never falls
# back to a system font. As eq1's plugin/CMakeLists.txt, under plugkit's name.
juce_add_binary_data(plugkit-ui-fonts
    NAMESPACE StapleFonts
    HEADER_NAME StapleFonts.h
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/manrope-regular.ttf
        ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/manrope-medium.ttf
        ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/manrope-semibold.ttf
        ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/manrope-bold.ttf)

# Each module owns its sources exactly once. As with JUCE, they compile with the final
# target's flags. Link the desired module privately on the plugin, never on its wrappers
# or test consumers. The full plugkit::ui target remains available to existing clients.
function(_plugkit_ui_module name)
    add_library(plugkit-ui-${name} INTERFACE)
    add_library(plugkit::ui_${name} ALIAS plugkit-ui-${name})
    list(TRANSFORM ARGN PREPEND "plugkit/ui/")
    target_sources(plugkit-ui-${name} INTERFACE ${ARGN})
endfunction()

_plugkit_ui_module(core
    ABCompare.cpp
    Accessibility.cpp
    CompareGroup.cpp
    EditHistory.cpp
    EditorShell.cpp
    EditorTick.cpp
    FooterPopoverFrame.cpp
    FooterReadout.cpp
    FooterSelector.cpp
    GlobalBypassFade.cpp
    HeaderBar.cpp
    HeaderBypass.cpp
    HelpStrip.cpp
    KeyboardControl.cpp
    KeyboardSlider.cpp
    MeterLabel.cpp
    MeterNumber.cpp
    OutputMeter.cpp
    OutputParameters.cpp
    OutputPopover.cpp
    OutputReadout.cpp
    ParameterTable.cpp
    PeakMeter.cpp
    PluginFooter.cpp
    PopoverSlider.cpp
    PresetBar.cpp
    PresetBrowser.cpp
    PresetLibrary.cpp
    PresetSettings.cpp
    Session.cpp
    SetTogether.cpp
    UiScaleMenu.cpp
    UserSettings.cpp
    ValueText.cpp
    ViewSwitch.cpp
    display/DisplayGeometry.cpp
    staple/Accessibility.cpp
    staple/Fonts.cpp
    staple/Help.cpp
    staple/Icons.cpp
    staple/LookAndFeel.cpp
    staple/Painting.cpp
    staple/TipWatchdog.cpp
    staple/TooltipWindow.cpp
    staple/WindowBackground.cpp
    staple/controls/ChoiceChip.cpp
    staple/controls/ControlStrip.cpp
    staple/controls/DragHandle.cpp
    staple/controls/HandlePainting.cpp
    staple/controls/IconButton.cpp
    staple/controls/Knob.cpp
    staple/controls/KnobTooltip.cpp
    staple/controls/LabelledKnob.cpp
    staple/controls/LevelRing.cpp
    staple/controls/Overlay.cpp
    staple/controls/ParameterRing.cpp
    staple/controls/ParseValue.cpp
    staple/controls/PillButton.cpp
    staple/controls/Popover.cpp
    staple/controls/PowerToggle.cpp
    staple/controls/SectionTab.cpp
    staple/controls/SegmentedSwitch.cpp
    staple/controls/SlideOutPanel.cpp
    staple/controls/TextChip.cpp
    staple/controls/Tween.cpp
    staple/controls/TypeIn.cpp
    staple/controls/Wheel.cpp)
target_include_directories(plugkit-ui-core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(plugkit-ui-core INTERFACE cxx_std_20)
target_link_libraries(plugkit-ui-core INTERFACE
    plugkit-ui-fonts plugkit::dsp juce::juce_gui_basics juce::juce_audio_processors
    juce::juce_dsp juce::juce_data_structures)

_plugkit_ui_module(display
    display/DisplayFades.cpp
    display/EdgeFadeLayer.cpp
    display/GridLayer.cpp)
target_link_libraries(plugkit-ui-display INTERFACE plugkit::ui_core)

_plugkit_ui_module(spectrum
    AnalyzerSpectrum.cpp)
target_link_libraries(plugkit-ui-spectrum INTERFACE plugkit::ui_core)

_plugkit_ui_module(frequency
    display/AnalyzerLayer.cpp
    eq/BandClipboard.cpp
    eq/BandEditing.cpp
    eq/BandMenu.cpp
    eq/BandPanel.cpp
    eq/BandParameters.cpp
    eq/CurvesLayer.cpp
    eq/DetectionRangeBar.cpp
    eq/DynamicRangeRing.cpp
    eq/EqDisplay.cpp
    eq/GhostLayer.cpp
    eq/HandlesLayer.cpp
    eq/HoverCard.cpp
    eq/ShapeIcon.cpp
    staple/controls/EdgeSelector.cpp
    staple/controls/RangeBar.cpp
    staple/controls/RangeRing.cpp)
target_link_libraries(plugkit-ui-frequency INTERFACE plugkit::ui_display plugkit::ui_spectrum)

_plugkit_ui_module(eq
    AnalyzerPopover.cpp
    display/DisplayRange.cpp
    eq/DynamicsSection.cpp
    staple/controls/CyclingRow.cpp
    staple/controls/DisplayRangeChip.cpp)
target_link_libraries(plugkit-ui-eq INTERFACE plugkit::ui_frequency)

_plugkit_ui_module(dynamics
    GainReductionMeter.cpp
    LevelGraph.cpp
    ThresholdLine.cpp
    TransferCurveGraph.cpp
    display/CachedGradientFill.cpp
    staple/controls/EnvelopeInset.cpp
    staple/controls/HeroControl.cpp
    staple/controls/HeroRow.cpp)
target_link_libraries(plugkit-ui-dynamics INTERFACE plugkit::ui_frequency)

_plugkit_ui_module(time
    DuckBand.cpp
    FieldFloor.cpp
    TimeEffectView.cpp)
target_link_libraries(plugkit-ui-time INTERFACE plugkit::ui_frequency)

_plugkit_ui_module(delay
    DelayVisualizer.cpp
    KeyMeter.cpp
    TapLane.cpp)
target_link_libraries(plugkit-ui-delay INTERFACE plugkit::ui_time)

_plugkit_ui_module(reverb
    DecayResponse.cpp
    ReverbVisualizer.cpp)
target_link_libraries(plugkit-ui-reverb INTERFACE plugkit::ui_time)

_plugkit_ui_module(limiter
    LimiterDisplay.cpp
    LimiterStrip.cpp
    LoudnessMeter.cpp
    LoudnessPanel.cpp
    PeakHistoryGraph.cpp
    QualityPopover.cpp
    VuMeter.cpp
    staple/controls/LinkedDrag.cpp)
target_link_libraries(plugkit-ui-limiter INTERFACE plugkit::ui_display)

# The Gallery and library tests exercise the whole catalogue, including these standalone
# components. Keep the direct include property for consumers that need headers only.
add_library(plugkit-ui INTERFACE)
add_library(plugkit::ui ALIAS plugkit-ui)
target_include_directories(plugkit-ui INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(plugkit-ui INTERFACE
    plugkit::ui_eq plugkit::ui_dynamics plugkit::ui_delay plugkit::ui_reverb plugkit::ui_limiter)
target_sources(plugkit-ui INTERFACE
    plugkit/ui/DetectionHandles.cpp
    plugkit/ui/FooterAdvanced.cpp
    plugkit/ui/LoopFilterResponse.cpp
    plugkit/ui/staple/controls/ArcSlider.cpp
    plugkit/ui/staple/controls/ControlGroups.cpp
    plugkit/ui/staple/controls/ControlSlab.cpp
    plugkit/ui/staple/controls/DisplayTray.cpp
    plugkit/ui/staple/controls/FaderColumn.cpp
    plugkit/ui/staple/controls/KnobSideButtons.cpp
    plugkit/ui/staple/controls/SectionIcons.cpp
    plugkit/ui/staple/controls/SplitReadout.cpp
    plugkit/ui/staple/controls/TapLabel.cpp
    plugkit/ui/staple/controls/ViewSelector.cpp)
