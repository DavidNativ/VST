cmake_minimum_required(VERSION 3.22)
project(MakamShifter VERSION 0.2.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Sources en UTF-8 (commentaires et textes accentués de l'interface)
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

# JUCE : soit un clone local (-DJUCE_PATH=/chemin/vers/JUCE), soit téléchargé automatiquement.
if(DEFINED JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(MAKAM_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND MAKAM_FORMATS AU)
endif()

juce_add_plugin(MakamShifter
    COMPANY_NAME "D"
    PRODUCT_NAME "Makam Shifter"
    PLUGIN_MANUFACTURER_CODE Dmkm
    PLUGIN_CODE Mksh
    FORMATS ${MAKAM_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE          # CC64 (pédale de sustain) = décalage manuel
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Makam Shifter a besoin de l'entrée audio pour traiter la guitare."
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(MakamShifter PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(MakamShifter PRIVATE Source)

target_compile_definitions(MakamShifter PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(MakamShifter
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Harnais hors-ligne du moteur DSP (sans JUCE) : voir tests/run_all.py
add_executable(makam_offline_test tests/offline_test.cpp)
target_include_directories(makam_offline_test PRIVATE Source tests)

# Outil de vérification (Linux/CI) : capture de l'interface, chargement du processeur
option(MAKAM_BUILD_TOOLS "Outils de vérification (capture de l'interface)" OFF)
if(MAKAM_BUILD_TOOLS)
    juce_add_console_app(makam_ui_snapshot PRODUCT_NAME "makam_ui_snapshot")
    target_sources(makam_ui_snapshot PRIVATE tools/ui_snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(makam_ui_snapshot PRIVATE Source)
    target_compile_definitions(makam_ui_snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="Makam Shifter"
        JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
    target_link_libraries(makam_ui_snapshot PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
