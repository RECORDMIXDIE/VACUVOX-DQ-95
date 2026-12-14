cmake_minimum_required(VERSION 3.22)

project(VacuvoxDQ95 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment version")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal macOS architectures")
    endif()
endif()

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(VacuvoxDQ95
    COMPANY_NAME "Vacuvox Emulation Lab"
    PLUGIN_MANUFACTURER_CODE VvxE
    PLUGIN_CODE Dq95
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "Vacuvox DQ-95"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx" "EQ" "Mastering"
    AU_MAIN_TYPE kAudioUnitType_Effect
)

target_sources(VacuvoxDQ95
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/DSP/DQ95Constants.h
        Source/DSP/Oversampler.h
        Source/DSP/PermalloyTransformer.h
        Source/DSP/PassiveInductorBand.h
        Source/DSP/DeccaPassiveShelf.h
        Source/DSP/KlangfilmTubeStage.h
        Source/DSP/DQ95ChannelEngine.h
        Source/UI/DQ95LookAndFeel.h
        Source/UI/DQ95Components.h
)

target_compile_definitions(VacuvoxDQ95
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(VacuvoxDQ95
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Standalone C++20 DSP Verification Target
add_executable(dq95_dsp_verify Tests/dq95_dsp_verify.cpp)
target_compile_features(dq95_dsp_verify PRIVATE cxx_std_20)
