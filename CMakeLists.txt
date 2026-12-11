cmake_minimum_required(VERSION 3.22)

project(MicrotonalRetuner VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(MTR_BUILD_PLUGIN "Build the JUCE plugin (downloads JUCE)" ON)
option(MTR_BUILD_TESTS "Build the unit tests" ON)
option(MTR_BUILD_CLAP "Also build a CLAP plugin" ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
endif()

# ---- Core (no JUCE, unit tested) -------------------------------------------
add_library(retuner_core STATIC
    src/core/Tuning.cpp
    src/core/RetuneEngine.cpp)
target_include_directories(retuner_core PUBLIC src/core)
set_target_properties(retuner_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(MTR_BUILD_TESTS)
    enable_testing()
    add_executable(retuner_tests tests/test_main.cpp)
    target_link_libraries(retuner_tests PRIVATE retuner_core)
    add_test(NAME retuner_tests COMMAND retuner_tests)
endif()

if(NOT MTR_BUILD_PLUGIN)
    return()
endif()

# ---- JUCE plugin -------------------------------------------------------------
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

set(MTR_FORMATS VST3)
if(APPLE)
    list(APPEND MTR_FORMATS AU)
endif()

juce_add_plugin(MicrotonalRetuner
    PRODUCT_NAME "Microtonal Retuner"
    COMPANY_NAME "Lorenz Beyer"
    BUNDLE_ID "de.lorenzbeyer.microtonalretuner"
    PLUGIN_MANUFACTURER_CODE Lzby
    PLUGIN_CODE MtRt
    FORMATS ${MTR_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Tools
    AU_MAIN_TYPE kAudioUnitType_MusicDevice)

target_sources(MicrotonalRetuner PRIVATE
    src/plugin/PluginProcessor.cpp
    src/plugin/PluginEditor.cpp)

target_compile_definitions(MicrotonalRetuner PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(MicrotonalRetuner
    PRIVATE
        retuner_core
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MTR_BUILD_CLAP)
    FetchContent_Declare(clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG main
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(clap-juce-extensions)

    clap_juce_extensions_plugin(TARGET MicrotonalRetuner
        CLAP_ID "de.lorenzbeyer.microtonal-retuner"
        CLAP_FEATURES instrument note-effect utility)
endif()
