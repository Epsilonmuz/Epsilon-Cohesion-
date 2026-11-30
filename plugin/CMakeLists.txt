# Epsilon Cohesion plugin targets. Plugin codes are permanent: changing them breaks
# saved sessions (docs/DECISIONS.md D-008).
set(COHESION_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND COHESION_FORMATS AU)
endif()

juce_add_plugin(EpsilonCohesion
  COMPANY_NAME "Epsilon Sounds"
  COMPANY_WEBSITE "https://github.com/Epsilonmuz"
  BUNDLE_ID com.epsilonsounds.cohesion
  PLUGIN_MANUFACTURER_CODE Epsi
  PLUGIN_CODE Ecoh
  PRODUCT_NAME "Epsilon Cohesion"
  VERSION ${PROJECT_VERSION}
  FORMATS ${COHESION_FORMATS}
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  VST3_CATEGORIES Fx Analyzer
  AU_MAIN_TYPE kAudioUnitType_Effect
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(EpsilonCohesion PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp
  Source/ui/Views.cpp)

target_include_directories(EpsilonCohesion PRIVATE Source)

target_compile_definitions(EpsilonCohesion PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(EpsilonCohesion
  PRIVATE
    cohesion_core
    juce::juce_audio_utils
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# Headless Linux test bench (CI sanitizer jobs, local runs): drop optional X11
# extensions JUCE only uses for multi-monitor / cursors / compositing at runtime.
if(UNIX AND NOT APPLE AND COHESION_LINUX_TEST_BENCH)
  target_compile_definitions(EpsilonCohesion PUBLIC
    JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XRENDER=0 JUCE_USE_XCURSOR=0 JUCE_USE_XINPUT=0 JUCE_ALSA=0 JUCE_JACK=0)
endif()

# Debug builds must still run in real time on a 2019 Intel MacBook Pro
# (Xcode "Run" uses Debug). Optimise Debug too; CI checks this (DECISIONS D-010).
if(NOT MSVC)
  target_compile_options(EpsilonCohesion PRIVATE $<$<CONFIG:Debug>:-O3>)
endif()

if(COHESION_BUILD_TESTS)
  juce_add_console_app(test_processor PRODUCT_NAME "Cohesion processor test")
  target_sources(test_processor PRIVATE ${PROJECT_SOURCE_DIR}/tests/plugin/test_processor.cpp)
  target_include_directories(test_processor PRIVATE Source ${PROJECT_SOURCE_DIR}/tests)
  target_compile_definitions(test_processor PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(test_processor PRIVATE EpsilonCohesion cohesion_core juce::juce_audio_utils)
  add_test(NAME plugin.processor COMMAND test_processor ${PROJECT_BINARY_DIR}/evidence)
endif()
