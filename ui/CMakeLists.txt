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

# An interface library, as JUCE's modules are: its sources compile into each target that links it, with that
# target's JUCE configuration, so a plugin links one copy of JUCE and of plugkit-ui. Link it from one target per
# executable (the plugin's). One source per line, sorted.
add_library(plugkit-ui INTERFACE)
add_library(plugkit::ui ALIAS plugkit-ui)
target_sources(plugkit-ui INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/ABCompare.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/Accessibility.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/AnalyzerPopover.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/DynamicsSection.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/DetectionRangeBar.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/QualityPopover.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/DelayVisualizer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/ReverbVisualizer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/LimiterStrip.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/LimiterDisplay.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/AnalyzerSpectrum.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/CompareGroup.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/DuckBand.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/EditHistory.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/EditorShell.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/EditorTick.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/FieldFloor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/FooterPopoverFrame.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/FooterAdvanced.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/HeaderBypass.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/FooterSelector.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/FooterReadout.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/PluginFooter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/GainReductionMeter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/GlobalBypassFade.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/HeaderBar.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/HelpStrip.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/KeyboardControl.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/KeyboardSlider.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/KeyMeter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/LevelGraph.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/LoudnessMeter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/LoudnessPanel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/VuMeter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/PeakMeter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/MeterLabel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/MeterNumber.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/OutputMeter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/OutputParameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/OutputPopover.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/OutputReadout.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/PeakHistoryGraph.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/PopoverSlider.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/PresetBar.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/PresetBrowser.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/PresetLibrary.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/PresetSettings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/Session.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/ParameterTable.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/SetTogether.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/ThresholdLine.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/TapLane.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/LoopFilterResponse.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/DecayResponse.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/TimeEffectView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/TransferCurveGraph.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/UiScaleMenu.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/ViewSwitch.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/UserSettings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/ValueText.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/display/AnalyzerLayer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/display/CachedGradientFill.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/display/DisplayFades.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/display/DisplayGeometry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/display/DisplayRange.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/display/EdgeFadeLayer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/DetectionHandles.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/display/GridLayer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/BandClipboard.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/BandEditing.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/BandMenu.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/BandPanel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/BandParameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/CurvesLayer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/DynamicRangeRing.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/EqDisplay.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/GhostLayer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/HandlesLayer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/HoverCard.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/eq/ShapeIcon.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/Accessibility.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/Fonts.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/Help.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/Icons.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/LookAndFeel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/Painting.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/TipWatchdog.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/TooltipWindow.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/WindowBackground.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/ChoiceChip.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/ControlSlab.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/ControlGroups.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/DisplayTray.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/EnvelopeInset.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/DisplayRangeChip.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/LinkedDrag.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/DragHandle.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/EdgeSelector.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/HandlePainting.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/HeroControl.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/FaderColumn.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/IconButton.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/Knob.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/KnobTooltip.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/LabelledKnob.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/LevelRing.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/Overlay.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/ParameterRing.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/ParseValue.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/PillButton.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/Popover.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/RangeBar.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/RangeRing.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/SegmentedSwitch.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/SectionIcons.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/SectionTab.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/ControlStrip.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/CyclingRow.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/ViewSelector.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/HeroRow.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/SlideOutPanel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/TextChip.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/Tween.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/TypeIn.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/Wheel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/ArcSlider.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/KnobSideButtons.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/PowerToggle.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/SplitReadout.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/plugkit/ui/staple/controls/TapLabel.cpp
)
target_include_directories(plugkit-ui INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(plugkit-ui INTERFACE cxx_std_20)
# juce_dsp for the Analyzer's FFT: a consumer that fetched JUCE has it. plugkit-dsp for the Output Level.
target_link_libraries(plugkit-ui INTERFACE plugkit-ui-fonts plugkit::dsp juce::juce_gui_basics juce::juce_audio_processors juce::juce_dsp juce::juce_data_structures)
