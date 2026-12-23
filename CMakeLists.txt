cmake_minimum_required(VERSION 3.22)
# Release support: Apple Silicon (M2 and later), macOS 11+.
if(CMAKE_HOST_APPLE)
  if(NOT DEFINED CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "Supported Mac architecture")
  endif()
  if(NOT CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
    message(FATAL_ERROR "YodoStage supports native Apple Silicon arm64 builds only")
  endif()
  set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "Minimum macOS version")
endif()
project(YodoStage VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(CTest)
include(FetchContent)
set(JUCE_PATH "" CACHE PATH "Optional existing JUCE 8.0.12 checkout")
if(JUCE_PATH)
  add_subdirectory("${JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE")
else()
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 29396c22c93392d6738e021b83196283d6e4d850 GIT_SHALLOW FALSE)
  FetchContent_MakeAvailable(JUCE)
endif()
juce_add_plugin(YodoStage
  COMPANY_NAME "Doornenbal Audio"
  BUNDLE_ID "nl.doornenbal.yodostage"
  PLUGIN_MANUFACTURER_CODE Jdau
  PLUGIN_CODE Yst1
  FORMATS VST3
  PRODUCT_NAME "YodoStage"
  IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE VST3_CATEGORIES Fx Analyzer)
juce_generate_juce_header(YodoStage)
target_sources(YodoStage PRIVATE Source/Plugin.cpp)
target_compile_definitions(YodoStage PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(YodoStage PRIVATE juce::juce_audio_processors juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
if(BUILD_TESTING)
  add_executable(Checks tests/Checks.cpp)
  target_include_directories(Checks PRIVATE "${JUCE_MODULES_DIR}")
  target_compile_definitions(Checks PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
  target_link_libraries(Checks PRIVATE YodoStage)
  add_test(NAME StageChecks COMMAND Checks)
endif()
set_source_files_properties(Source/Plugin.cpp tests/Checks.cpp PROPERTIES INCLUDE_DIRECTORIES "${JUCE_MODULES_DIR}/juce_audio_processors_headless/format_types/VST3_SDK")
