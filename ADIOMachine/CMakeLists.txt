cmake_minimum_required(VERSION 3.22)

# Muss vor project() stehen: Universal Binary (Apple Silicon + Intel), ab macOS 11
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimale macOS-Version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Architekturen")

project(ADIOMachine VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE wird beim ersten Konfigurieren automatisch von GitHub geladen (Internet nötig)
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ADIOMachine
    COMPANY_NAME "ADIO"
    PRODUCT_NAME "ADIO Machine"
    PLUGIN_MANUFACTURER_CODE Adio
    PLUGIN_CODE Adm1
    FORMATS VST3 AU Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    VST3_CATEGORIES Instrument Synth)

target_sources(ADIOMachine PRIVATE
    Source/ParamIDs.h
    Source/SynthEngine.h
    Source/Modulation.h
    Source/Wavetables.h
    Source/Wavetables.cpp
    Source/Effects.h
    Source/Arpeggiator.h
    Source/PitchToMidi.h
    Source/PitchToMidi.cpp
    Source/PromptEngine.h
    Source/PromptEngine.cpp
    Source/FactoryPresets.h
    Source/FactoryPresets.cpp
    Source/PresetManager.h
    Source/PresetManager.cpp
    Source/SoftLookAndFeel.h
    Source/UIComponents.h
    Source/SoftPanels.h
    Source/PresetBrowser.h
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp)

# Optional: Logo-Schrift Righteous (freie Google-Schrift, Lizenz OFL).
# Datei Righteous-Regular.ttf in den Ordner Assets legen, dann wird sie automatisch eingebunden.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Righteous-Regular.ttf")
    juce_add_binary_data(ADIOAssets SOURCES Assets/Righteous-Regular.ttf)
    target_link_libraries(ADIOMachine PRIVATE ADIOAssets)
    target_compile_definitions(ADIOMachine PRIVATE ADIO_HAS_RIGHTEOUS=1)
endif()

target_compile_definitions(ADIOMachine PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(ADIOMachine
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
