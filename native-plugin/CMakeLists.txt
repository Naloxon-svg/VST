cmake_minimum_required(VERSION 3.22)
project(HybridAnalogDrumMachine VERSION 0.1.0 LANGUAGES C CXX)

include(FetchContent)
set(HADM_JUCE_VERSION "9.0.6" CACHE STRING "JUCE version to build against")
FetchContent_Declare(
  JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG ${HADM_JUCE_VERSION}
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

file(GLOB HADM_FACTORY_SAMPLE_FILES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/factory-packs/embedded/*.wav"
)
juce_add_binary_data(HADMFactorySamples SOURCES ${HADM_FACTORY_SAMPLE_FILES})
target_compile_features(HADMFactorySamples PUBLIC cxx_std_17)

set(HADM_PLATFORM_DEFINITIONS)
if(CMAKE_CROSSCOMPILING AND CMAKE_SYSTEM_NAME STREQUAL "Windows")
  # The drum machine is an instrument, not a plug-in host. Disabling these
  # optional host formats avoids pulling unrelated VST2/LV2 code into MinGW builds.
  list(APPEND HADM_PLATFORM_DEFINITIONS
    JUCE_PLUGINHOST_VST=0
    JUCE_PLUGINHOST_LV2=0
  )
endif()

juce_add_plugin(HybridAnalogDrumMachine
  COMPANY_NAME "Independent Developer"
  BUNDLE_ID "audio.hybridanalog.drum-machine"
  PLUGIN_MANUFACTURER_CODE HAdm
  PLUGIN_CODE HdM1
  PRODUCT_NAME "Hybrid Analog Drum Machine"
  DESCRIPTION "Hybrid PCM and circuit-inspired drum instrument"
  FORMATS VST3 Standalone
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
)

juce_generate_juce_header(HybridAnalogDrumMachine)

target_sources(HybridAnalogDrumMachine PRIVATE
  src/DrumMachineCore.cpp
  src/PluginProcessor.cpp
  src/PluginEditor.cpp
)

target_include_directories(HybridAnalogDrumMachine PRIVATE src)
target_compile_features(HybridAnalogDrumMachine PRIVATE cxx_std_17)
target_compile_definitions(HybridAnalogDrumMachine PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  ${HADM_PLATFORM_DEFINITIONS}
)
target_link_libraries(HybridAnalogDrumMachine PRIVATE
  HADMFactorySamples
  juce::juce_audio_utils
  juce::juce_audio_processors
  juce::juce_dsp
  PUBLIC
  juce::juce_recommended_config_flags
  juce::juce_recommended_lto_flags
  juce::juce_recommended_warning_flags
)

option(HADM_BUILD_TESTS "Build the standalone DSP and sequencer tests" ON)
if(HADM_BUILD_TESTS)
  enable_testing()
  add_executable(hadm_core_tests
    tests/core_tests.cpp
    src/DrumMachineCore.cpp
  )
  target_include_directories(hadm_core_tests PRIVATE src)
  target_compile_features(hadm_core_tests PRIVATE cxx_std_17)
  add_test(NAME hadm_core_tests COMMAND hadm_core_tests)

  juce_add_console_app(hadm_processor_state_tests
    PRODUCT_NAME "Hybrid Analog Drum Machine Arrangement Tests"
  )
  juce_generate_juce_header(hadm_processor_state_tests)
  target_sources(hadm_processor_state_tests PRIVATE
    tests/processor_state_tests.cpp
    src/DrumMachineCore.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
  )
  target_include_directories(hadm_processor_state_tests PRIVATE src)
  target_compile_features(hadm_processor_state_tests PRIVATE cxx_std_17)
  target_compile_definitions(hadm_processor_state_tests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    ${HADM_PLATFORM_DEFINITIONS}
  )
  target_link_libraries(hadm_processor_state_tests PRIVATE
    HADMFactorySamples
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
  )
  add_test(NAME hadm_processor_state_tests COMMAND hadm_processor_state_tests)

  juce_add_console_app(hadm_plugin_state_tests
    PRODUCT_NAME "Hybrid Analog Drum Machine State Tests"
  )
  juce_generate_juce_header(hadm_plugin_state_tests)
  target_sources(hadm_plugin_state_tests PRIVATE
    tests/plugin_state_tests.cpp
    src/DrumMachineCore.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
  )
  target_include_directories(hadm_plugin_state_tests PRIVATE src)
  target_compile_features(hadm_plugin_state_tests PRIVATE cxx_std_17)
  target_compile_definitions(hadm_plugin_state_tests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    ${HADM_PLATFORM_DEFINITIONS}
  )
  target_link_libraries(hadm_plugin_state_tests PRIVATE
    HADMFactorySamples
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
  )
  add_test(NAME hadm_plugin_state_tests COMMAND hadm_plugin_state_tests)
endif()
