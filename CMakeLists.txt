cmake_minimum_required(VERSION 3.22)

# Universal binary + deployment target must be set before project().
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
endif()

project(Maudlin VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(MAUDLIN_BUILD_STANDALONE "Also build a standalone app" OFF)
option(MAUDLIN_BUILD_TESTS "Build the headless DSP tests" ON)

# JUCE: fetched automatically. To use a local checkout instead, configure with
#   -DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.9
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(MAUDLIN_FORMATS VST3)
if(APPLE)
    list(APPEND MAUDLIN_FORMATS AU)
endif()
if(MAUDLIN_BUILD_STANDALONE)
    list(APPEND MAUDLIN_FORMATS Standalone)
endif()

juce_add_plugin(Maudlin
    PRODUCT_NAME "Maudlin"
    COMPANY_NAME "meetmaudlin"
    BUNDLE_ID "com.meetmaudlin.maudlin"
    PLUGIN_MANUFACTURER_CODE Mdln
    PLUGIN_CODE Mdl1
    FORMATS ${MAUDLIN_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Delay
    DESCRIPTION "Stereo MN3205 bucket-brigade analogue delay")

target_sources(Maudlin PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(Maudlin PRIVATE Source)

target_compile_definitions(Maudlin PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Maudlin
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MAUDLIN_BUILD_TESTS)
    enable_testing()
    add_executable(maudlin_engine_tests tests/EngineTests.cpp)
    target_include_directories(maudlin_engine_tests PRIVATE Source)
    add_test(NAME engine COMMAND maudlin_engine_tests)
endif()
