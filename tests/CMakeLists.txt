# As eq1's tests/CMakeLists.txt: Catch2 at the same version, one executable, ctest labels from the tests' tags.
FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1
    GIT_SHALLOW TRUE
    SYSTEM)
FetchContent_MakeAvailable(Catch2)
add_compile_options(${plugkit_compile_options})

include(Catch)

# One source per line, sorted, so tickets adding tests in parallel merge cleanly.
add_executable(plugkit_dsp_tests
    AliasingTest.cpp
    AllocationGuardTest.cpp
    AutoReleaseTest.cpp
    BandTest.cpp
    BellResponseTest.cpp
    BellStabilityTest.cpp
    BesselTest.cpp
    BiquadTest.cpp
    BleedHarnessTest.cpp
    BleedRenderTest.cpp
    ClipperTest.cpp
    CrossfadeTest.cpp
    DecayTest.cpp
    DelayLineTest.cpp
    DelayTimeTest.cpp
    DetectionEqTest.cpp
    DeHumStageTest.cpp
    GatedDeHumStageTest.cpp
    HumIdentityTransitionTest.cpp
    HumInactiveSlotTest.cpp
    AdaptiveDeHumStageTest.cpp
    SpectralDenoiseStageTest.cpp
    DetectionTest.cpp
    DetectorTest.cpp
    DiffuserTest.cpp
    DitherTest.cpp
    Double2Test.cpp
    DryWetTest.cpp
    DuckerTest.cpp
    EarlyReflectionsTest.cpp
    FeedbackLoopTest.cpp
    FreezeTest.cpp
    GateTest.cpp
    InflateTest.cpp
    LatestValueTest.cpp
    LearnLevelsTest.cpp
    LevelLearnerTest.cpp
    LfoTest.cpp
    LimiterTest.cpp
    LookaheadTest.cpp
    LoudnessTest.cpp
    MatchedDesignTest.cpp
    MeasuredAutoGainTest.cpp
    MeasureTest.cpp
    ModulationTest.cpp
    NoiseProfileLearnerTest.cpp
    NoiseProfileUpdateTest.cpp
    NoSubnormalsTest.cpp
    NonFiniteTest.cpp
    NoteValueTest.cpp
    OutputLevelTapTest.cpp
    InputStageTest.cpp
    OutputStageTest.cpp
    OversampledSectionTest.cpp
    OversamplerTest.cpp
    PitchShifterTest.cpp
    RenderTest.cpp
    ReverbTankTest.cpp
    SaturationTest.cpp
    ShapeResponseTest.cpp
    SidechainDelayTest.cpp
    SignalsTest.cpp
    SmootherTest.cpp
    SmoothstepTest.cpp
    SpectrumTest.cpp
    SquaredMagnitudeTest.cpp
    StereoPlacementTest.cpp
    SweepableFilterTest.cpp
    TapRingTest.cpp
    TapSetTest.cpp
    CrossoverTest.cpp
    TransferCurveTest.cpp
    TwoStageLimiterTest.cpp
    UnitsTest.cpp
    VuDetectorTest.cpp
    WetGateTest.cpp
)
target_link_libraries(plugkit_dsp_tests PRIVATE plugkit::dsp plugkit::test_support Catch2::Catch2WithMain)
# The bleed render command's executable, so the render test can run it as a subprocess with the real path.
target_compile_definitions(plugkit_dsp_tests PRIVATE BLEED_RENDER_PATH="$<TARGET_FILE:bleed-render>")
add_dependencies(plugkit_dsp_tests bleed-render)
catch_discover_tests(plugkit_dsp_tests ADD_TAGS_AS_LABELS)

# The CMake script NoJuce.cmake runs as a test: plugkit-dsp stays plain C++.
add_test(NAME dsp_has_no_juce
    COMMAND ${CMAKE_COMMAND} "-DDSP_DIR=${PROJECT_SOURCE_DIR}/dsp"
        "-DLINKS=$<TARGET_PROPERTY:plugkit-dsp,LINK_LIBRARIES>;$<TARGET_PROPERTY:plugkit-dsp,INTERFACE_LINK_LIBRARIES>"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/NoJuce.cmake)

# Check all STRIP modes, including an empty value, without a CMP0174 warning.
add_test(NAME finish_plugin_configures
    COMMAND ${CMAKE_COMMAND} -G "${CMAKE_GENERATOR}"
        -S "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FinishPlugin"
        -B "${CMAKE_CURRENT_BINARY_DIR}/FinishPlugin")
set_tests_properties(finish_plugin_configures PROPERTIES FAIL_REGULAR_EXPRESSION "CMP0174")

# plugkit-ui's tests, in a plain executable compiling JUCE and plugkit-ui as a plugin's tests do. One source per line,
# as above.
include(../gallery/Sources.cmake)
add_executable(plugkit_plugin_tests
    ui/ABCompareTest.cpp
    ui/AccessibilityTest.cpp
    ${gallery_sources}
    ui/GalleryThemeTest.cpp
    ui/PluginControlsTest.cpp
    ui/DynamicsSectionTest.cpp
    ui/AnalyzerPopoverTest.cpp
    ui/AnalyzerSpectrumTest.cpp
    ui/NoiseViewTest.cpp
    ui/AssumedSampleRateTest.cpp
    ui/CachedGradientFillTest.cpp
    ui/DisplayFadesTest.cpp
    ui/DisplayControlsTest.cpp
    ui/DisplayGeometryTest.cpp
    ui/DisplayLayersTest.cpp
    ui/EditHistoryTest.cpp
    ui/EditorShellTest.cpp
    ui/EditorTickTest.cpp
    ui/FooterAdvancedTest.cpp
    ui/PluginFooterTest.cpp
    ui/HeaderBypassTest.cpp
    ui/FooterSelectorTest.cpp
    ui/GainReductionMeterTest.cpp
    ui/GlobalBypassFadeTest.cpp
    ui/HeaderTest.cpp
    ui/HelpStripTest.cpp
    ui/HostTransportTest.cpp
    ui/KeyboardControlTest.cpp
    ui/KeyMeterTest.cpp
    ui/KnobReadoutTest.cpp
    ui/LatencyReporterTest.cpp
    ui/LevelGraphTest.cpp
    ui/LoudnessMeterTest.cpp
    ui/LoudnessPanelTest.cpp
    ui/PeakMeterTest.cpp
    ui/MainPanelRowTest.cpp
    ui/FaderColumnTest.cpp
    ui/DisplayTrayTest.cpp
    ui/EqBandEditingTest.cpp
    ui/EqBandGesturesTest.cpp
    ui/EqBandPanelTest.cpp
    ui/EqDisplayTest.cpp
    ui/HoverCardTest.cpp
    ui/EqLayersTest.cpp
    ui/OutputMeterTest.cpp
    ui/OutputPopoverTest.cpp
    ui/OutputReadoutTest.cpp
    ui/PeakHistoryGraphTest.cpp
    ui/PopoverSliderTest.cpp
    ui/EnvelopeInsetTest.cpp
    ui/ThresholdLineTest.cpp
    ui/LoopFilterResponseTest.cpp
    ui/TimeEffectViewTest.cpp
    ui/TapLaneTest.cpp
    ui/PresetBrowserTest.cpp
    ui/PresetLibraryTest.cpp
    ui/PresetTest.cpp
    ui/RestoreTest.cpp
    ui/ParameterTableTest.cpp
    ui/SetTogetherTest.cpp
    ui/StapleControlsTest.cpp
    ui/StapleParameterControlsTest.cpp
    ui/StapleTest.cpp
    ui/HeroRowTest.cpp
    ui/SlideOutPanelTest.cpp
    ui/SectionIconsTest.cpp
    ui/SuiteControlsTest.cpp
    ui/StateTest.cpp
    ui/TooltipHostedTest.cpp
    ui/TransferCurveGraphTest.cpp
    ui/TypeInTest.cpp
    ui/UiScaleTest.cpp
    ui/ViewTest.cpp
    ui/CompactRowTest.cpp
    ui/ValueTextTest.cpp
    ui/WheelTest.cpp
    ui/DecayResponseTest.cpp
    ui/KnobExtrasTest.cpp
    ui/RefinedLookTest.cpp
    ui/SectionTabTest.cpp
    ui/LinkedDragTest.cpp
    ui/ControlStripTest.cpp
)
target_compile_definitions(plugkit_plugin_tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 PLUGKIT_HARNESS_VAR_PREFIX="PLUGKIT_")
target_link_libraries(plugkit_plugin_tests PRIVATE
    plugkit::ui
    plugkit::editor_harness
    Catch2::Catch2WithMain
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
catch_discover_tests(plugkit_plugin_tests)

# The complete target must still expose every component after a module split.
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/ui-sources-$<CONFIG>.txt"
    CONTENT "$<JOIN:$<TARGET_PROPERTY:plugkit_plugin_tests,SOURCES>,\n>")
add_test(NAME ui_catalogue_complete
    COMMAND ${CMAKE_COMMAND} "-DROOT=${PROJECT_SOURCE_DIR}/ui/plugkit/ui"
        "-DLISTING=${CMAKE_CURRENT_BINARY_DIR}/ui-sources-$<CONFIG>.txt"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Catalogue.cmake")

# Under RealtimeSanitizer only (scripts/check.sh rtsan): a realtime AllocationGuard reports each call that isn't
# realtime-safe on its thread, and leaves alone what its thread does once its counts are read and a footprint guard.
if(CMAKE_CXX_FLAGS MATCHES "-fsanitize=realtime")
    add_executable(plugkit_realtime_sanitizer_probe RealtimeSanitizerProbe.cpp)
    target_link_libraries(plugkit_realtime_sanitizer_probe PRIVATE plugkit::test_support)
    foreach(call malloc calloc realloc free mutex condition_variable)
        add_test(NAME "A realtime AllocationGuard reports ${call}"
            COMMAND plugkit_realtime_sanitizer_probe ${call})
        # RealtimeSanitizer's report, naming the call; a probe that runs on unreported fails both expressions. The
        # report exits with an error rather than aborting (its default on macOS), which ctest would fail whatever the
        # output.
        set_tests_properties("A realtime AllocationGuard reports ${call}" PROPERTIES
            ENVIRONMENT "RTSAN_OPTIONS=halt_on_error=1:abort_on_error=0"
            PASS_REGULAR_EXPRESSION "RealtimeSanitizer: (unsafe-library-call|blocking-call)"
            FAIL_REGULAR_EXPRESSION "nothing reported")
    endforeach()
    foreach(call after-read footprint)
        add_test(NAME "A realtime AllocationGuard leaves ${call} alone"
            COMMAND plugkit_realtime_sanitizer_probe ${call})
        set_tests_properties("A realtime AllocationGuard leaves ${call} alone" PROPERTIES
            FAIL_REGULAR_EXPRESSION "RealtimeSanitizer")
    endforeach()
endif()
