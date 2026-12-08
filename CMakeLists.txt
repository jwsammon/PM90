cmake_minimum_required(VERSION 3.22)
project(PM90 VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use a local JUCE copy if given (-DJUCE_DIR=...), otherwise download it.
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(PM_FORMATS AU VST3)
else()
    set(PM_FORMATS VST3)
endif()

juce_add_plugin(PM90
    COMPANY_NAME "Pianoman Productions"
    COMPANY_WEBSITE "https://castaspell.biz"
    BUNDLE_ID com.pianomanproductions.pm90
    PLUGIN_MANUFACTURER_CODE Pman
    PLUGIN_CODE Pm90
    FORMATS ${PM_FORMATS}
    PRODUCT_NAME "PM90"
    DESCRIPTION "Auto roll and build-up"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Drum
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(PM90Assets SOURCES Resources/pianoman_logo.png)

target_sources(PM90 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/RollEngine.cpp Source/Roll.cpp Source/Sounds.cpp Source/DrumFinder.cpp)

target_compile_definitions(PM90 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_MP3AUDIOFORMAT=1)

target_link_libraries(PM90
    PRIVATE juce::juce_audio_utils juce::juce_dsp PM90Assets
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Optional tests: -DPM90_TESTS=ON
option(PM90_TESTS "Build tests" OFF)
if(PM90_TESTS)
    juce_add_console_app(PM90EngineTests PRODUCT_NAME "PM90EngineTests")
    target_sources(PM90EngineTests PRIVATE tools/EngineTests.cpp Source/RollEngine.cpp Source/Roll.cpp Source/Sounds.cpp)
    target_link_libraries(PM90EngineTests PRIVATE juce::juce_core juce::juce_recommended_config_flags)

    juce_add_console_app(PM90PluginTests PRODUCT_NAME "PM90PluginTests")
    target_sources(PM90PluginTests PRIVATE tools/PluginTests.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/RollEngine.cpp Source/Roll.cpp Source/Sounds.cpp Source/DrumFinder.cpp)
    target_compile_definitions(PM90PluginTests PRIVATE JucePlugin_Name="PM90" JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1)
    target_link_libraries(PM90PluginTests PRIVATE juce::juce_audio_utils PM90Assets juce::juce_recommended_config_flags)
endif()
