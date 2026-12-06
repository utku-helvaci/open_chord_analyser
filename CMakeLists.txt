cmake_minimum_required(VERSION 3.22)

project(ChordView VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(CHORDVIEW_BUILD_PLUGIN "Build the plugin (downloads JUCE)" ON)
option(CHORDVIEW_BUILD_CLAP "Also build a CLAP plugin (downloads clap-juce-extensions)" ON)
option(CHORDVIEW_MTS_ESP "Support MTS-ESP microtuning (downloads the MTS-ESP client)" ON)
option(CHORDVIEW_BUILD_TESTS "Build the unit tests" ON)
option(CHORDVIEW_BUILD_SNAPSHOT "Build the headless screenshot tool" OFF)
option(CHORDVIEW_BUILD_HOST_TESTS "Build tools that load the built plugins like a DAW would" OFF)
option(CHORDVIEW_COPY_PLUGINS "Install plugins into ~/.vst3, ~/.lv2 and ~/.clap after building" OFF)

#===============================================================================
# Analysis core: plain C++, no JUCE
add_library(chordview_core STATIC
    src/core/Analyzer.cpp
    src/core/ChordNamer.cpp
    src/core/Edo.cpp
    src/core/JustIntonation.cpp
    src/core/Key.cpp
    src/core/Scala.cpp
    src/core/Theory.cpp)

target_include_directories(chordview_core PUBLIC src)
target_compile_features(chordview_core PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(chordview_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(chordview_core PRIVATE -Wall -Wextra -Wshadow)
endif()

if(CHORDVIEW_BUILD_TESTS)
    enable_testing()
    add_executable(chordview_core_tests tests/CoreTests.cpp)
    target_link_libraries(chordview_core_tests PRIVATE chordview_core)
    add_test(NAME core COMMAND chordview_core_tests)
endif()

if(NOT CHORDVIEW_BUILD_PLUGIN)
    return()
endif()

#===============================================================================
# Dependencies. To build offline, point CMake at existing checkouts, e.g.
#   -DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE
#   -DFETCHCONTENT_SOURCE_DIR_CLAP_JUCE_EXTENSIONS=/path/to/clap-juce-extensions
#   -DFETCHCONTENT_SOURCE_DIR_MTS_ESP=/path/to/MTS-ESP
include(FetchContent)

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.6
    GIT_SHALLOW TRUE
    GIT_PROGRESS TRUE)
FetchContent_MakeAvailable(JUCE)

if(CHORDVIEW_MTS_ESP)
    FetchContent_Declare(mts_esp
        GIT_REPOSITORY https://github.com/ODDSound/MTS-ESP.git
        GIT_TAG f214739b8832e7f297cb9970d0c0efbf783f1462)
    FetchContent_MakeAvailable(mts_esp)

    add_library(mts_esp_client STATIC ${mts_esp_SOURCE_DIR}/Client/libMTSClient.cpp)
    target_include_directories(mts_esp_client SYSTEM PUBLIC ${mts_esp_SOURCE_DIR}/Client)
    target_compile_definitions(mts_esp_client INTERFACE CHORDVIEW_HAS_MTS_ESP=1)
    target_link_libraries(mts_esp_client PRIVATE ${CMAKE_DL_LIBS})
endif()

#===============================================================================
set(CHORDVIEW_FORMATS VST3 LV2 Standalone)

if(APPLE)
    list(APPEND CHORDVIEW_FORMATS AU)
endif()

juce_add_plugin(ChordView
    PRODUCT_NAME "Chord View"
    COMPANY_NAME "Chord View"
    BUNDLE_ID com.chordview.chordview
    DESCRIPTION "Shows the notes and chord you play - 12-TET, EDOs and free microtonal tunings"
    PLUGIN_MANUFACTURER_CODE Chvw
    PLUGIN_CODE Cvw1
    FORMATS ${CHORDVIEW_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT TRUE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Analyzer
    LV2URI "urn:chordview:chord-view"
    LV2_PLUGIN_CLASS MIDIPlugin
    COPY_PLUGIN_AFTER_BUILD ${CHORDVIEW_COPY_PLUGINS})

set(CHORDVIEW_UI_SOURCES
    src/plugin/ChordEngine.cpp
    src/plugin/PluginEditor.cpp
    src/plugin/PluginProcessor.cpp
    src/plugin/TuningProvider.cpp
    src/ui/ChordDisplay.cpp
    src/ui/ChordWheel.cpp
    src/ui/KeyboardView.cpp
    src/ui/LookAndFeel.cpp
    src/ui/SettingsPanel.cpp
    src/ui/Theme.cpp)

set(CHORDVIEW_JUCE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_sources(ChordView PRIVATE ${CHORDVIEW_UI_SOURCES})
target_compile_definitions(ChordView PUBLIC ${CHORDVIEW_JUCE_DEFINITIONS})
target_link_libraries(ChordView
    PRIVATE
        chordview_core
        juce::juce_audio_utils
        $<$<BOOL:${CHORDVIEW_MTS_ESP}>:mts_esp_client>
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(CHORDVIEW_BUILD_CLAP)
    FetchContent_Declare(clap_juce_extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG 1a1f724153f7fe9960804b045d8d708f3eb29ac3)
    FetchContent_MakeAvailable(clap_juce_extensions)

    clap_juce_extensions_plugin(TARGET ChordView
        CLAP_ID "com.chordview.chord-view"
        CLAP_FEATURES note-effect analyzer utility)
endif()

#===============================================================================
# Renders the editor to PNGs without a DAW (for checking the UI): ChordViewSnapshot <dir>
if(CHORDVIEW_BUILD_SNAPSHOT)
    juce_add_console_app(ChordViewSnapshot PRODUCT_NAME "ChordViewSnapshot")
    target_sources(ChordViewSnapshot PRIVATE tools/Snapshot.cpp ${CHORDVIEW_UI_SOURCES})
    target_compile_definitions(ChordViewSnapshot PRIVATE ${CHORDVIEW_JUCE_DEFINITIONS})
    target_link_libraries(ChordViewSnapshot
        PRIVATE
            chordview_core
            juce::juce_audio_utils
            $<$<BOOL:${CHORDVIEW_MTS_ESP}>:mts_esp_client>
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()

#===============================================================================
# Host tests: load the built VST3/LV2 through JUCE's hosting code and the CLAP through a tiny CLAP host.
#   ChordViewHostTest "<build>/ChordView_artefacts/Release/VST3/Chord View.vst3" ".../LV2/Chord View.lv2"
#   clap_smoke_test ".../CLAP/Chord View.clap"
if(CHORDVIEW_BUILD_HOST_TESTS)
    juce_add_console_app(ChordViewHostTest PRODUCT_NAME "ChordViewHostTest")
    target_sources(ChordViewHostTest PRIVATE tools/HostTest.cpp)
    target_compile_definitions(ChordViewHostTest PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_LV2=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(ChordViewHostTest PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)

    if(CHORDVIEW_BUILD_CLAP AND NOT WIN32)
        add_executable(clap_smoke_test tools/ClapSmokeTest.cpp)
        target_link_libraries(clap_smoke_test PRIVATE clap ${CMAKE_DL_LIBS})
    endif()
endif()
