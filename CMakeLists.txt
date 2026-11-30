# © 2026 Danvion Michael Grant — all rights reserved
cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")

project(TunsicelodyVibes VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(TV_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND TV_FORMATS AU)
endif()

juce_add_plugin(TunsicelodyVibes
    COMPANY_NAME "Danvion Michael Grant"
    COMPANY_COPYRIGHT "Copyright (c) 2026 Danvion Michael Grant - all rights reserved"
    BUNDLE_ID com.dmgrant.tunsicelodyvibes
    PLUGIN_MANUFACTURER_CODE Dmgr
    PLUGIN_CODE Tvib
    PRODUCT_NAME "Tunsicelody Vibes"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Sampler
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    FORMATS ${TV_FORMATS})

juce_generate_juce_header(TunsicelodyVibes)

juce_add_binary_data(TunsicelodyVibesAssets SOURCES
    Assets/background.jpg
    Assets/disc.png
    Assets/arm.png)

target_sources(TunsicelodyVibes PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(TunsicelodyVibes PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_MP3AUDIOFORMAT=1)

target_link_libraries(TunsicelodyVibes
    PRIVATE
        TunsicelodyVibesAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

option(BUILD_HOST_TEST "Build the engine unit test and the host test" OFF)
if(BUILD_HOST_TEST)
    add_executable(EngineTests Tests/EngineTests.cpp)
    target_include_directories(EngineTests PRIVATE Source)

    juce_add_console_app(HostTest PRODUCT_NAME "HostTest")
    juce_generate_juce_header(HostTest)
    target_sources(HostTest PRIVATE
        Tests/HostTest.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)
    target_include_directories(HostTest PRIVATE Source)
    target_compile_definitions(HostTest PRIVATE
        JucePlugin_Name="Tunsicelody Vibes"
        JUCE_STANDALONE_APPLICATION=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_USE_MP3AUDIOFORMAT=1)
    target_link_libraries(HostTest PRIVATE
        TunsicelodyVibesAssets
        juce::juce_audio_utils
        juce::juce_recommended_config_flags)
endif()
