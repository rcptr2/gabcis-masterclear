juce_add_console_app(MasterClearLoadTest
    PRODUCT_NAME "MasterClearLoadTest"
)

target_sources(MasterClearLoadTest PRIVATE LoadTest.cpp)

target_include_directories(MasterClearLoadTest PRIVATE ${CMAKE_SOURCE_DIR}/Source)

# Link against the plugin's own shared-code object library (the CMake
# target JUCE creates from juce_add_plugin(MasterClearPlugin ...)) so the
# EXACT same compiled PluginProcessor/DSP objects are measured, with all
# the correct JucePlugin_* macros already baked in -- no source duplication.
target_link_libraries(MasterClearLoadTest
    PRIVATE
        MasterClearPlugin
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
