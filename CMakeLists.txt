cmake_minimum_required(VERSION 3.22)

if(CMAKE_BINARY_DIR MATCHES "'")
    message(FATAL_ERROR
        "CMAKE_BINARY_DIR contains an apostrophe ('), which breaks JUCE's "
        "POST_BUILD shell steps. Configure the build directory somewhere "
        "without an apostrophe, e.g.:\n"
        "  cmake -S . -B /tmp/masterclear-build -G Ninja")
endif()

project(MasterClear VERSION 0.1.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS deployment target")
endif()

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(MasterClearPlugin
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "Gabci Audio"
    BUNDLE_ID "com.gabciaudio.masterclear"
    PLUGIN_MANUFACTURER_CODE Gabc
    PLUGIN_CODE Mclr
    FORMATS VST3 Standalone
    PRODUCT_NAME "MasterClear"
    COMPANY_COPYRIGHT "Gabci Audio (c) 2026"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Mastering
    COPY_PLUGIN_AFTER_BUILD FALSE
)

target_compile_definitions(MasterClearPlugin
    PUBLIC
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1
)

target_sources(MasterClearPlugin
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PluginParameters.cpp
        Source/CrossoverEngine.cpp
        Source/DeMudProcessor.cpp
        Source/CrestReducer.cpp
        Source/SpectrumAnalyzer.cpp
        Source/MasterClearLookAndFeel.cpp
        Source/SpectrumDisplayComponent.cpp
        Source/AboutPanel.cpp
)

target_link_libraries(MasterClearPlugin
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

option(MASTERCLEAR_BUILD_LOADTEST "Build the MasterClear standalone CPU load-test console app" ON)
if(MASTERCLEAR_BUILD_LOADTEST)
    add_subdirectory(Tests)
endif()
