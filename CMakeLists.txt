cmake_minimum_required (VERSION 3.22)

project (PocketLooper VERSION 1.0.0)

set (CMAKE_CXX_STANDARD 17)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE is downloaded automatically on the first configure (needs internet once).
# To use a copy you already have:  cmake -B build -DFETCHCONTENT_SOURCE_DIR_JUCE=C:/path/to/JUCE
include (FetchContent)
FetchContent_Declare (JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.6
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable (JUCE)

juce_add_plugin (PocketLooper
    COMPANY_NAME                "PocketTools"
    PRODUCT_NAME                "Pocket Looper"
    PLUGIN_MANUFACTURER_CODE    Pktt
    PLUGIN_CODE                 Plpr
    FORMATS                     VST3
    VST3_CATEGORIES             Fx
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    NEEDS_CURL                  FALSE
    NEEDS_WEB_BROWSER           FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE)      # copy the .vst3 yourself, see README (avoids needing admin rights while building)

target_sources (PocketLooper PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/LooperEngine.h
    Source/FootswitchDecoder.h)

target_compile_definitions (PocketLooper PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries (PocketLooper
    PRIVATE
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
