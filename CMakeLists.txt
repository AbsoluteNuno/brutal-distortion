cmake_minimum_required(VERSION 3.22)

# Static runtime on Windows so users don't need the VC++ redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")

project(BloodyRabbit VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(BR_FORMATS VST3 AU Standalone)
else()
    set(BR_FORMATS VST3 Standalone)
endif()

juce_add_plugin(BloodyRabbit
    COMPANY_NAME "BloodyRabbit"
    PLUGIN_MANUFACTURER_CODE Brbt
    PLUGIN_CODE Brab
    FORMATS ${BR_FORMATS}
    PRODUCT_NAME "Bloody Rabbit"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

# Embeds the cab IR and the logo inside the plugin
juce_add_binary_data(BRAssets SOURCES
    Assets/cab.wav
    Assets/logo.png
    Assets/bg.jpg
    Assets/overlay.png
    Assets/knob.png)

target_sources(BloodyRabbit PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(BloodyRabbit PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(BloodyRabbit
    PRIVATE
        BRAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)
