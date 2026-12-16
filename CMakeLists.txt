cmake_minimum_required(VERSION 3.22)

# macOS 11+ (pass -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" for a universal build).
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(PurpleHaze VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: pass -DJUCE_DIR=/path/to/JUCE to use a local checkout, otherwise it is downloaded.
set(JUCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.15
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(PurpleHaze
    COMPANY_NAME                "Nolan Audio"
    BUNDLE_ID                   com.nolanaudio.purplehaze
    PLUGIN_MANUFACTURER_CODE    Nlan
    PLUGIN_CODE                 PHze
    PRODUCT_NAME                "Purple Haze"
    FORMATS                     VST3 AU Standalone
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             Fx Delay
    AU_MAIN_TYPE                kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD     TRUE)

set(HAZE_SOURCES
    Source/Params.cpp
    Source/Presets.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/HazeLookAndFeel.cpp)

set(HAZE_LIBS juce::juce_audio_utils juce::juce_dsp)

target_sources(PurpleHaze PRIVATE ${HAZE_SOURCES})
target_include_directories(PurpleHaze PRIVATE Source)
target_compile_definitions(PurpleHaze PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(PurpleHaze
    PRIVATE ${HAZE_LIBS}
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline tests: cmake -B build -DHAZE_BUILD_TESTS=ON
option(HAZE_BUILD_TESTS "Build the offline test executable" OFF)
if(HAZE_BUILD_TESTS)
    juce_add_console_app(HazeTests PRODUCT_NAME "HazeTests")
    target_sources(HazeTests PRIVATE tests/HazeTests.cpp ${HAZE_SOURCES})
    target_include_directories(HazeTests PRIVATE Source)
    target_compile_definitions(HazeTests PRIVATE
        JucePlugin_Name="Purple Haze"
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(HazeTests PRIVATE
        ${HAZE_LIBS}
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
