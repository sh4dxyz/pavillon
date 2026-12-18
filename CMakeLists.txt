cmake_minimum_required(VERSION 3.22)
project(PAVILLON VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
  set(PAVILLON_FORMATS VST3 AU)
else()
  set(PAVILLON_FORMATS VST3)
endif()

# JUCE : soit un checkout local (-DPAVILLON_JUCE_DIR=...), soit téléchargé.
if(PAVILLON_JUCE_DIR)
  add_subdirectory(${PAVILLON_JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                            GIT_TAG 8.0.8 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
  set(PAVILLON_MANIFEST TRUE)
else()
  set(PAVILLON_MANIFEST FALSE)
endif()
juce_add_plugin(Pavillon
  COMPANY_NAME "Big Mah"
  PLUGIN_MANUFACTURER_CODE BigM
  PLUGIN_CODE Pavl
  FORMATS ${PAVILLON_FORMATS}
  AU_MAIN_TYPE kAudioUnitType_Effect
  PRODUCT_NAME "PAVILLON"
  VST3_CATEGORIES Fx Distortion Dynamics
  IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
  VST3_AUTO_MANIFEST ${PAVILLON_MANIFEST}
  COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(PavillonAssets SOURCES
  assets/bg.png assets/horn.png assets/plate_off.png assets/plate_on.png
  assets/check_off.png assets/check_on.png assets/knob_disc.png assets/ear_sheet.png)

target_sources(Pavillon PRIVATE
  Source/Engine.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/EarFx.cpp)

target_compile_definitions(Pavillon PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)

target_link_libraries(Pavillon
  PRIVATE PavillonAssets juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Test console (traitement hors ligne, sans interface)
juce_add_console_app(PavillonTest PRODUCT_NAME "PavillonTest")
target_sources(PavillonTest PRIVATE tests/EngineTest.cpp Source/Engine.cpp)
target_include_directories(PavillonTest PRIVATE Source)
target_compile_definitions(PavillonTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(PavillonTest PRIVATE juce::juce_dsp juce::juce_audio_basics
  juce::juce_recommended_config_flags)

if(UNIX AND NOT APPLE AND CMAKE_BUILD_TYPE STREQUAL "Release")
  find_program(PAVILLON_STRIP strip)
  if(PAVILLON_STRIP)   # binaire allégé (retire les symboles de debug)
    add_custom_command(TARGET Pavillon_VST3 POST_BUILD
      COMMAND ${PAVILLON_STRIP} --strip-unneeded "$<TARGET_FILE:Pavillon_VST3>")
  endif()
endif()

# Outil de capture d'interface hors-écran (développement)
juce_add_console_app(PavillonShot PRODUCT_NAME "PavillonShot")
target_sources(PavillonShot PRIVATE tests/Snapshot.cpp Source/Engine.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/EarFx.cpp)
target_include_directories(PavillonShot PRIVATE Source)
target_compile_definitions(PavillonShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(PavillonShot PRIVATE PavillonAssets juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
