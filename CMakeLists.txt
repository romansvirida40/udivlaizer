cmake_minimum_required(VERSION 3.22)

project(UDIVLAIZER VERSION 1.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)
if (MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # static CRT: no VC++ redist needed
endif()

option(UDV_BUILD_TESTS      "Build the offline DSP test-suite"              ON)
option(UDV_BUILD_STANDALONE "Also build a Standalone app (handy for testing)" ON)
option(UDV_BUILD_TOOLS      "Build the UI snapshot tool (developer only)"   OFF)

# ---------------------------------------------------------------- JUCE
# Use -DJUCE_DIR=/path/to/JUCE for an existing checkout, otherwise JUCE 8.0.4 is fetched.
if (DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------- DSP core (framework-free)
add_library(udv_dsp STATIC
    Source/dsp/ReverbEngine.cpp
    Source/dsp/DelayEngine.cpp
    Source/dsp/Router.cpp)
target_include_directories(udv_dsp PUBLIC Source/dsp)
set_target_properties(udv_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
if (MSVC)
    target_compile_options(udv_dsp PRIVATE /O2 /fp:fast /W3)
else()
    target_compile_options(udv_dsp PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter)
endif()

# ---------------------------------------------------------------- assets (IBM Plex fonts, SIL OFL 1.1; rendered knob bodies)
juce_add_binary_data(udv_assets SOURCES
    assets/fonts/IBMPlexSans-Light.ttf
    assets/fonts/IBMPlexSans-Regular.ttf
    assets/fonts/IBMPlexSans-Medium.ttf
    assets/fonts/IBMPlexSans-SemiBold.ttf
    assets/fonts/IBMPlexMono-Regular.ttf
    assets/fonts/IBMPlexMono-Medium.ttf
    assets/images/knob_copper.png
    assets/images/knob_plum.png
    assets/images/knob_graphite.png
    assets/images/knob_pearl.png)
set_target_properties(udv_assets PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---------------------------------------------------------------- plugin
set(UDV_FORMATS VST3)
if (UDV_BUILD_STANDALONE)
    list(APPEND UDV_FORMATS Standalone)
endif()

juce_add_plugin(UDIVLAIZER
    COMPANY_NAME                "UDIVLAIZER"
    BUNDLE_ID                   "com.udivlaizer.udivlaizer"
    PLUGIN_MANUFACTURER_CODE    Udvz
    PLUGIN_CODE                 Udvl
    FORMATS                     ${UDV_FORMATS}
    PRODUCT_NAME                "UDIVLAIZER"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Reverb Delay
    DESCRIPTION                 "Algorithmic reverb + character delay with architectural visualisation")

set(UDV_PLUGIN_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/presets/PresetManager.cpp
    Source/presets/FactoryPresets.cpp
    Source/ui/LookAndFeel.cpp
    Source/ui/HouseVisualizer.cpp
    Source/ui/PresetBrowser.cpp
    Source/ui/Graphs.cpp)

target_sources(UDIVLAIZER PRIVATE ${UDV_PLUGIN_SOURCES})
target_include_directories(UDIVLAIZER PRIVATE Source)

target_compile_definitions(UDIVLAIZER PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(UDIVLAIZER
    PRIVATE
        udv_dsp
        udv_assets
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------- tests
if (UDV_BUILD_TESTS)
    add_executable(udv_dsp_tests tests/DspTests.cpp)
    target_link_libraries(udv_dsp_tests PRIVATE udv_dsp)
    enable_testing()
    add_test(NAME dsp COMMAND udv_dsp_tests)
endif()

# ---------------------------------------------------------------- developer tools
if (UDV_BUILD_TOOLS)
    juce_add_console_app(udv_snapshot PRODUCT_NAME "udv_snapshot")
    target_sources(udv_snapshot PRIVATE tools/Snapshot.cpp ${UDV_PLUGIN_SOURCES})
    target_include_directories(udv_snapshot PRIVATE Source)
    target_compile_definitions(udv_snapshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="UDIVLAIZER" JucePlugin_VersionString="1.3.0"
        UDV_SNAPSHOT_TOOL=1)
    target_link_libraries(udv_snapshot PRIVATE udv_dsp udv_assets juce::juce_audio_utils juce::juce_audio_processors juce::juce_dsp
                                       juce::juce_recommended_config_flags)
endif()

if (UDV_BUILD_TOOLS)
    juce_add_console_app(udv_hosttest PRODUCT_NAME "udv_hosttest")
    target_sources(udv_hosttest PRIVATE tools/HostTest.cpp)
    target_compile_definitions(udv_hosttest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(udv_hosttest PRIVATE juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags)
endif()
