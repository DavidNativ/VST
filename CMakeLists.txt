cmake_minimum_required(VERSION 3.22)

project(RandSynth VERSION 0.11.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows : runtime C++ statique -> le .vst3 fonctionne sans installer le redistribuable Visual C++.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(RANDSYNTH_BUILD_PLUGIN "Compiler le plugin (nécessite JUCE)" ON)
option(RANDSYNTH_BUILD_TESTS "Compiler les tests du moteur" ON)

# Sources en UTF-8 (textes accentués de l'interface)
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_compile_definitions($<$<CXX_COMPILER_ID:MSVC>:_USE_MATH_DEFINES>)

# Pas de contraction en FMA : garde l'ordre des calculs de la référence (tests au bit près).
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-ffp-contract=off)
endif()

# ------------------------------------------------------------------ moteur (C++ pur)
add_library(randsynth_engine INTERFACE)
target_include_directories(randsynth_engine INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/engine)

# ------------------------------------------------------------------ tests
if(RANDSYNTH_BUILD_TESTS)
    enable_testing()
    add_executable(test_reference tests/test_reference.cpp)
    target_link_libraries(test_reference PRIVATE randsynth_engine)
    add_test(NAME reference_vectors COMMAND test_reference ${CMAKE_CURRENT_SOURCE_DIR}/tests/vectors)

    add_executable(test_plugin_mode tests/test_plugin_mode.cpp)
    target_link_libraries(test_plugin_mode PRIVATE randsynth_engine)
    add_test(NAME plugin_mode COMMAND test_plugin_mode)

    add_executable(test_vocoder tests/test_vocoder.cpp)
    target_link_libraries(test_vocoder PRIVATE randsynth_engine)
    add_test(NAME vocoder COMMAND test_vocoder)

    add_executable(test_tracker tests/test_tracker.cpp)
    target_link_libraries(test_tracker PRIVATE randsynth_engine)
    add_test(NAME tracker COMMAND test_tracker)

    add_executable(test_distortion tests/test_distortion.cpp)
    target_link_libraries(test_distortion PRIVATE randsynth_engine)
    add_test(NAME distortion COMMAND test_distortion)

    add_executable(test_spark tests/test_spark.cpp)
    target_link_libraries(test_spark PRIVATE randsynth_engine)
    add_test(NAME spark COMMAND test_spark)

    add_executable(test_flamenco tests/test_flamenco.cpp)
    target_link_libraries(test_flamenco PRIVATE randsynth_engine)
    add_test(NAME flamenco COMMAND test_flamenco)

    add_executable(test_taraf tests/test_taraf.cpp)
    target_link_libraries(test_taraf PRIVATE randsynth_engine)
    add_test(NAME taraf COMMAND test_taraf)

    add_executable(test_granular tests/test_granular.cpp)
    target_link_libraries(test_granular PRIVATE randsynth_engine)
    add_test(NAME granular COMMAND test_granular)
endif()

# ------------------------------------------------------------------ plugin
if(RANDSYNTH_BUILD_PLUGIN)
    # JUCE : dossier local (-DJUCE_DIR=...) ou téléchargé automatiquement.
    set(JUCE_DIR "" CACHE PATH "Dossier JUCE local (vide = téléchargement)")
    if(JUCE_DIR)
        add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/juce)
    else()
        include(FetchContent)
        FetchContent_Declare(juce
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 8.0.10
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(juce)
    endif()

    # Deux plugins, mêmes sources :
    #   RandSynth    : instrument (modulateur du vocodeur par l'entrée sidechain)
    #   RandSynth FX : effet audio à poser sur la piste guitare (l'entrée sert de modulateur, et passe en dry)
    set(RANDSYNTH_SOURCES plugin/Parameters.cpp plugin/PluginProcessor.cpp plugin/PluginEditor.cpp)

    # Presets d'usine : tous les .xml de presets/RandSynth (partagés par RandSynth et RandSynth FX) et
    # presets/RandGuitar, intégrés au plugin. Ajouter un fichier puis relancer CMake (ou recompiler : la liste
    # est relue à chaque compilation grâce à CONFIGURE_DEPENDS).
    file(GLOB RANDSYNTH_PRESET_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/presets/RandSynth/*.xml)
    file(GLOB RANDGUITAR_PRESET_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/presets/RandGuitar/*.xml)
    juce_add_binary_data(RandSynthPresets NAMESPACE RandSynthPresets HEADER_NAME RandSynthPresets.h
                         SOURCES ${RANDSYNTH_PRESET_FILES})
    juce_add_binary_data(RandGuitarPresets NAMESPACE RandGuitarPresets HEADER_NAME RandGuitarPresets.h
                         SOURCES ${RANDGUITAR_PRESET_FILES})
    file(GLOB RANDSPARK_PRESET_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/presets/RandSpark/*.xml)
    juce_add_binary_data(RandSparkPresets NAMESPACE RandSparkPresets HEADER_NAME RandSparkPresets.h
                         SOURCES ${RANDSPARK_PRESET_FILES})
    # Interface de la gamme Rand (Shared/RandUI) : chaque plugin n'embarque que ses accents et son glyphe.
    # Tous les jeux ont le même espace de noms (RandUIAssets) : chaque cible n'en lie qu'un.
    set(RANDUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Shared/RandUI/assets)
    function(rand_ui_assets target glyph)
        set(files ${RANDUI_DIR}/BarlowCondensed-SemiBold.ttf ${RANDUI_DIR}/BarlowCondensed-ExtraBold.ttf
                  ${RANDUI_DIR}/JetBrainsMono-Regular.ttf ${RANDUI_DIR}/interrupteur_normal@2x.png
                  ${RANDUI_DIR}/interrupteur_compact@2x.png ${RANDUI_DIR}/glyphe_${glyph}_noir.svg)
        foreach(accent ${ARGN})
            file(GLOB acc CONFIGURE_DEPENDS ${RANDUI_DIR}/potard_*_${accent}@2x.png ${RANDUI_DIR}/potard_*_${accent}_bipolaire@2x.png)
            list(APPEND files ${acc} ${RANDUI_DIR}/fader_${accent}@2x.png ${RANDUI_DIR}/led_${accent}@2x.png)
        endforeach()
        juce_add_binary_data(${target} NAMESPACE RandUIAssets HEADER_NAME RandUIAssets.h SOURCES ${files})
        set_target_properties(${target} PROPERTIES POSITION_INDEPENDENT_CODE ON)
    endfunction()
    rand_ui_assets(RandUIAssets_Synth aizawa vert-eau neon-cyan)
    rand_ui_assets(RandUIAssets_Guitar rossler rouge jaune)
    rand_ui_assets(RandUIAssets_Spark halvorsen ambre acide)
    rand_ui_assets(RandUIAssets_Flamenco thomas oro clavel)
    rand_ui_assets(RandUIAssets_Taraf dadras indigo safran)
    file(GLOB RANDFLAMENCO_PRESET_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/presets/RandFlamenco/*.xml)
    juce_add_binary_data(RandFlamencoPresets NAMESPACE RandFlamencoPresets HEADER_NAME RandFlamencoPresets.h
                         SOURCES ${RANDFLAMENCO_PRESET_FILES})
    file(GLOB RANDTARAF_PRESET_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/presets/RandTaraf/*.xml)
    juce_add_binary_data(RandTarafPresets NAMESPACE RandTarafPresets HEADER_NAME RandTarafPresets.h
                         SOURCES ${RANDTARAF_PRESET_FILES})
    set_target_properties(RandFlamencoPresets RandTarafPresets PROPERTIES POSITION_INDEPENDENT_CODE ON)
    set_target_properties(RandSynthPresets RandGuitarPresets RandSparkPresets PROPERTIES POSITION_INDEPENDENT_CODE ON)

    function(randsynth_plugin target product code is_fx)
        if(is_fx)
            set(synth FALSE)
            set(cats Fx Synth)
        else()
            set(synth TRUE)
            set(cats Instrument Synth)
        endif()
        juce_add_plugin(${target}
            PRODUCT_NAME "${product}"
            COMPANY_NAME "RandM4L"
            BUNDLE_ID "com.randm4l.${target}"
            PLUGIN_MANUFACTURER_CODE Rndm
            PLUGIN_CODE ${code}
            FORMATS VST3 Standalone
            IS_SYNTH ${synth}
            NEEDS_MIDI_INPUT TRUE
            NEEDS_MIDI_OUTPUT FALSE
            IS_MIDI_EFFECT FALSE
            EDITOR_WANTS_KEYBOARD_FOCUS FALSE
            VST3_CATEGORIES ${cats}
            COPY_PLUGIN_AFTER_BUILD FALSE)
        target_sources(${target} PRIVATE ${RANDSYNTH_SOURCES} plugin/StandaloneApp.cpp)
        target_compile_definitions(${target} PUBLIC
            JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
            RANDSYNTH_FX=$<BOOL:${is_fx}>
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0
            JUCE_DISPLAY_SPLASH_SCREEN=0)
        target_link_libraries(${target}
            PRIVATE
                randsynth_engine
                RandSynthPresets
                RandUIAssets_Synth
                juce::juce_audio_utils
                juce::juce_audio_processors
            PUBLIC
                juce::juce_recommended_config_flags
                juce::juce_recommended_lto_flags
                juce::juce_recommended_warning_flags)
    endfunction()

    randsynth_plugin(RandSynth "RandSynth" Rsyn FALSE)
    randsynth_plugin(RandSynthFX "RandSynth FX" Rsfx TRUE)

    # RandGuitar : effet guitare (distorsion aléatoire + découpeur granulaire), même moteur et même interface de base
    set(RANDGUITAR_SOURCES plugin_guitar/GuitarParameters.cpp plugin_guitar/GuitarProcessor.cpp plugin_guitar/GuitarEditor.cpp)
    juce_add_plugin(RandGuitar
        PRODUCT_NAME "RandGuitar"
        COMPANY_NAME "RandM4L"
        BUNDLE_ID "com.randm4l.RandGuitar"
        PLUGIN_MANUFACTURER_CODE Rndm
        PLUGIN_CODE Rgtr
        FORMATS VST3 Standalone
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES Fx Distortion
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(RandGuitar PRIVATE ${RANDGUITAR_SOURCES} plugin_guitar/StandaloneApp.cpp)
    target_compile_definitions(RandGuitar PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(RandGuitar
        PRIVATE randsynth_engine RandGuitarPresets RandUIAssets_Guitar juce::juce_audio_utils juce::juce_audio_processors
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

    # RandSpark : étincelles sonores, glitch humanoïde (même moteur de base, interface de la charte)
    set(RANDSPARK_SOURCES plugin_spark/SparkParameters.cpp plugin_spark/SparkProcessor.cpp plugin_spark/SparkEditor.cpp)
    juce_add_plugin(RandSpark
        PRODUCT_NAME "RandSpark"
        COMPANY_NAME "RandM4L"
        BUNDLE_ID "com.randm4l.RandSpark"
        PLUGIN_MANUFACTURER_CODE Rndm
        PLUGIN_CODE Rspk
        FORMATS VST3 Standalone
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES Fx Distortion
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(RandSpark PRIVATE ${RANDSPARK_SOURCES} plugin_spark/StandaloneApp.cpp)
    target_compile_definitions(RandSpark PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
                               JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(RandSpark
        PRIVATE randsynth_engine RandSparkPresets RandUIAssets_Spark juce::juce_audio_utils juce::juce_audio_processors
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

    # RandFlamenco : compás vivant, palmas, abanico, segunda (guitare flamenca)
    set(RANDFLAMENCO_SOURCES plugin_flamenco/FlamencoParameters.cpp plugin_flamenco/FlamencoProcessor.cpp plugin_flamenco/FlamencoEditor.cpp)
    juce_add_plugin(RandFlamenco
        PRODUCT_NAME "RandFlamenco"
        COMPANY_NAME "RandM4L"
        BUNDLE_ID "com.randm4l.RandFlamenco"
        PLUGIN_MANUFACTURER_CODE Rndm
        PLUGIN_CODE Rflm
        FORMATS VST3 Standalone
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES Fx
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(RandFlamenco PRIVATE ${RANDFLAMENCO_SOURCES} plugin_flamenco/StandaloneApp.cpp)
    target_compile_definitions(RandFlamenco PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
                               JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(RandFlamenco
        PRIVATE randsynth_engine RandFlamencoPresets RandUIAssets_Flamenco juce::juce_audio_utils juce::juce_audio_processors
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

    # RandTaraf : cordes sympathiques pour guitare
    set(RANDTARAF_SOURCES plugin_taraf/TarafParameters.cpp plugin_taraf/TarafProcessor.cpp plugin_taraf/TarafEditor.cpp)
    juce_add_plugin(RandTaraf
        PRODUCT_NAME "RandTaraf"
        COMPANY_NAME "RandM4L"
        BUNDLE_ID "com.randm4l.RandTaraf"
        PLUGIN_MANUFACTURER_CODE Rndm
        PLUGIN_CODE Rtrf
        FORMATS VST3 Standalone
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES Fx
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(RandTaraf PRIVATE ${RANDTARAF_SOURCES} plugin_taraf/StandaloneApp.cpp)
    target_compile_definitions(RandTaraf PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
                               JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(RandTaraf
        PRIVATE randsynth_engine RandTarafPresets RandUIAssets_Taraf juce::juce_audio_utils juce::juce_audio_processors
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
endif()

# ------------------------------------------------------------------ hôte de vérification (facultatif)
option(RANDSYNTH_BUILD_HOST_CHECK "Compiler l'hôte de vérification du .vst3" OFF)
if(RANDSYNTH_BUILD_PLUGIN AND RANDSYNTH_BUILD_HOST_CHECK)
    foreach(variant 0 1)
        if(variant)
            set(t host_check_fx)
        else()
            set(t host_check)
        endif()
        juce_add_console_app(${t} PRODUCT_NAME "${t}")
        target_sources(${t} PRIVATE tools/host_check.cpp ${RANDSYNTH_SOURCES})
        target_compile_definitions(${t} PRIVATE RANDSYNTH_FX=${variant} JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1
                                   JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
                                   JucePlugin_Name="RandSynth" JucePlugin_VersionString="${PROJECT_VERSION}")
        target_link_libraries(${t} PRIVATE randsynth_engine RandSynthPresets RandUIAssets_Synth juce::juce_audio_processors juce::juce_gui_basics
                              juce::juce_recommended_config_flags)
    endforeach()

    # test du fond génératif (comparaison aux PNG de référence de la charte)
    juce_add_console_app(background_check PRODUCT_NAME "background_check")
    target_sources(background_check PRIVATE tools/background_check.cpp)
    target_compile_definitions(background_check PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(background_check PRIVATE juce::juce_gui_basics juce::juce_recommended_config_flags)

    # démos d'écoute de RandFlamenco (guitare flamenca de synthèse)
    juce_add_console_app(flamenco_demo PRODUCT_NAME "flamenco_demo")
    target_sources(flamenco_demo PRIVATE tools/flamenco_demo.cpp ${RANDFLAMENCO_SOURCES})
    target_compile_definitions(flamenco_demo PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
                               JucePlugin_Name="RandFlamenco" JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(flamenco_demo PRIVATE randsynth_engine RandFlamencoPresets RandUIAssets_Flamenco juce::juce_audio_processors
                          juce::juce_audio_utils juce::juce_gui_basics juce::juce_recommended_config_flags)

    # vérification des presets (usine + enregistrement) pour les trois plugins
    foreach(pc preset_check_synth preset_check_fx preset_check_guitar preset_check_spark preset_check_flamenco preset_check_taraf)
        juce_add_console_app(${pc} PRODUCT_NAME "${pc}")
        if(pc STREQUAL "preset_check_flamenco")
            target_sources(${pc} PRIVATE tools/preset_check.cpp ${RANDFLAMENCO_SOURCES})
            target_compile_definitions(${pc} PRIVATE PRESET_FLAMENCO=1 JucePlugin_Name="RandFlamenco")
            target_link_libraries(${pc} PRIVATE RandFlamencoPresets RandUIAssets_Flamenco)
        elseif(pc STREQUAL "preset_check_taraf")
            target_sources(${pc} PRIVATE tools/preset_check.cpp ${RANDTARAF_SOURCES})
            target_compile_definitions(${pc} PRIVATE PRESET_TARAF=1 JucePlugin_Name="RandTaraf")
            target_link_libraries(${pc} PRIVATE RandTarafPresets RandUIAssets_Taraf)
        elseif(pc STREQUAL "preset_check_spark")
            target_sources(${pc} PRIVATE tools/preset_check.cpp ${RANDSPARK_SOURCES})
            target_compile_definitions(${pc} PRIVATE PRESET_SPARK=1 JucePlugin_Name="RandSpark")
            target_link_libraries(${pc} PRIVATE RandSparkPresets RandUIAssets_Spark)
        elseif(pc STREQUAL "preset_check_guitar")
            target_sources(${pc} PRIVATE tools/preset_check.cpp ${RANDGUITAR_SOURCES})
            target_compile_definitions(${pc} PRIVATE PRESET_GUITAR=1 JucePlugin_Name="RandGuitar")
            target_link_libraries(${pc} PRIVATE RandGuitarPresets RandUIAssets_Guitar)
        else()
            target_sources(${pc} PRIVATE tools/preset_check.cpp ${RANDSYNTH_SOURCES})
            if(pc STREQUAL "preset_check_fx")
                target_compile_definitions(${pc} PRIVATE RANDSYNTH_FX=1)
            else()
                target_compile_definitions(${pc} PRIVATE RANDSYNTH_FX=0)
            endif()
            target_compile_definitions(${pc} PRIVATE JucePlugin_Name="RandSynth")
            target_link_libraries(${pc} PRIVATE RandSynthPresets RandUIAssets_Synth)
        endif()
        target_compile_definitions(${pc} PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
                                   JucePlugin_VersionString="${PROJECT_VERSION}")
        target_link_libraries(${pc} PRIVATE randsynth_engine juce::juce_audio_processors juce::juce_audio_utils
                              juce::juce_gui_basics juce::juce_recommended_config_flags)
    endforeach()

    juce_add_console_app(host_check_guitar PRODUCT_NAME "host_check_guitar")
    target_sources(host_check_guitar PRIVATE tools/host_check_guitar.cpp ${RANDGUITAR_SOURCES})
    target_compile_definitions(host_check_guitar PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0
                               JUCE_USE_CURL=0 JucePlugin_Name="RandGuitar" JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(host_check_guitar PRIVATE randsynth_engine RandGuitarPresets RandUIAssets_Guitar juce::juce_audio_processors juce::juce_gui_basics
                          juce::juce_recommended_config_flags)
endif()
