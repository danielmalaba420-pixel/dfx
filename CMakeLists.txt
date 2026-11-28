cmake_minimum_required(VERSION 3.22)

# Mac : Apple Silicon et Intel, macOS 11+ (avant project())
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

project(DFX VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(DFX
    COMPANY_NAME "Danova"
    COMPANY_WEBSITE "https://danova.cd"
    BUNDLE_ID "com.danova.dfx"
    PLUGIN_MANUFACTURER_CODE Dnva
    PLUGIN_CODE Dfxb
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS AU VST3 Standalone
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Sampler
    PRODUCT_NAME "DFX")

juce_add_binary_data(DFXAssets SOURCES
    Assets/skin_bg.png
    Assets/Inter-SemiBold.otf
    Assets/Inter-Medium.otf
    Assets/Inter-Bold.otf
    Assets/InterDisplay-SemiBold.otf)

target_sources(DFX PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(DFX PRIVATE
    Source Source/Engine
    third_party
    third_party/signalsmith-stretch/include)

target_compile_definitions(DFX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(DFX
    PRIVATE
        DFXAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Outil de verification : rend l'interface en PNG (cmake -DDFX_SNAPSHOT=ON)
option(DFX_SNAPSHOT "Build the editor snapshot tool" OFF)
if(DFX_SNAPSHOT)
    juce_add_console_app(DFXSnapshot PRODUCT_NAME "DFXSnapshot")
    target_sources(DFXSnapshot PRIVATE tools/snapshot/main.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(DFXSnapshot PRIVATE Source Source/Engine third_party third_party/signalsmith-stretch/include)
    target_compile_definitions(DFXSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="DFX" DFX_SNAPSHOT_BUILD=1)
    target_link_libraries(DFXSnapshot PRIVATE DFXAssets juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
