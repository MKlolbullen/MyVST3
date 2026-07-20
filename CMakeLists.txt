cmake_minimum_required(VERSION 3.22)

project(MyVST3 VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Fetch JUCE at configure time. Pinned to a release tag for reproducible builds.
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(MyVST3
    COMPANY_NAME "VictorAudio"                  # change me
    PLUGIN_MANUFACTURER_CODE Vcau               # exactly 4 chars, first uppercase
    PLUGIN_CODE Myv3                            # exactly 4 chars, unique per plugin
    FORMATS VST3 Standalone                     # add LV2 / AU / CLAP later
    PRODUCT_NAME "MyVST3"
    NEEDS_CURL TRUE                             # AI MIDI generator uses HTTPS
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE                # installs to ~/.vst3 on Linux
    VST3_CATEGORIES Fx
)

target_sources(MyVST3
    PRIVATE
        src/PluginProcessor.cpp
        src/PluginEditor.cpp
        src/ui/Views.cpp
        src/ui/GenView.cpp
        src/ui/TracksView.cpp
        src/ui/LibraryView.cpp
        src/ui/SampleView.cpp
        src/ui/TapView.cpp
        src/ai/MidiGenerator.cpp
)

# JUCE_USE_CURL stays on (Linux default) — the AI MIDI generator needs HTTPS.
target_compile_definitions(MyVST3
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(MyVST3
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
