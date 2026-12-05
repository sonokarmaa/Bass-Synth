cmake_minimum_required(VERSION 3.22)

# Universal binary + minimum macOS must be set BEFORE project()
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures for macOS")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(GrecoBass VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

option(GRECO_BUILD_TESTS "Build the headless DSP/preset test runner" OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.8
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# ---- Stock presets embedded in the binary (BinaryData) ----------------------
file(GLOB GRECO_STOCK_PRESETS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Presets/Stock/*.grecopreset")
juce_add_binary_data(GrecoBassData SOURCES ${GRECO_STOCK_PRESETS})
set_target_properties(GrecoBassData PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(GRECO_SOURCES
    Source/Parameters.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/DSP/SynthEngine.cpp
    Source/DSP/FxChain.cpp
    Source/Presets/PresetManager.cpp
    Source/UI/GrecoLookAndFeel.cpp
    Source/UI/Controls.cpp
    Source/UI/Visualizer.cpp
    Source/UI/PresetPage.cpp)

if(APPLE)
    set(GRECO_FORMATS AU VST3)
else()
    set(GRECO_FORMATS VST3)
endif()

juce_add_plugin(GrecoBass
    COMPANY_NAME                "GrecoPlugin"
    COMPANY_WEBSITE             "https://github.com/GrecoPlugin"
    BUNDLE_ID                   com.grecoplugin.grecobass
    PLUGIN_MANUFACTURER_CODE    Grpl
    PLUGIN_CODE                 Gbs1
    PRODUCT_NAME                "GrecoBass"
    FORMATS                     ${GRECO_FORMATS}
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice
    VST3_CATEGORIES             Instrument Synth
    VERSION                     ${PROJECT_VERSION})

target_sources(GrecoBass PRIVATE ${GRECO_SOURCES})
target_include_directories(GrecoBass PRIVATE Source)

target_compile_definitions(GrecoBass PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=1)

target_link_libraries(GrecoBass
    PRIVATE
        GrecoBassData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

if(GRECO_BUILD_TESTS)
    juce_add_console_app(GrecoBassTests PRODUCT_NAME "GrecoBassTests")
    target_sources(GrecoBassTests PRIVATE ${GRECO_SOURCES} Tests/Tests.cpp)
    target_include_directories(GrecoBassTests PRIVATE Source)
    target_compile_definitions(GrecoBassTests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
    target_link_libraries(GrecoBassTests PRIVATE GrecoBassData juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
