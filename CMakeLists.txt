cmake_minimum_required(VERSION 3.22)

# Must come before project(). macOS 12 is JUCE 9's default, and new Xcode releases need it.
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")

project(ChordView VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(MSVC)
    # Static runtime: the plugin then doesn't need the Visual C++ redistributable
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(CHORDVIEW_BUILD_PLUGIN "Build the plugin (downloads JUCE)" ON)
option(CHORDVIEW_BUILD_CLAP "Also build a CLAP plugin (downloads clap-juce-extensions)" ON)
option(CHORDVIEW_MTS_ESP "Support MTS-ESP microtuning (downloads the MTS-ESP client)" ON)
option(CHORDVIEW_UPDATE_CHECK "Let the plugin ask GitHub whether a newer release is out" ON)
option(CHORDVIEW_BUILD_TESTS "Build the unit tests" ON)
option(CHORDVIEW_BUILD_SNAPSHOT "Build the headless screenshot tool" OFF)
option(CHORDVIEW_BUILD_HOST_TESTS "Build tools that load the built plugins like a DAW would" OFF)
option(CHORDVIEW_COPY_PLUGINS "Install plugins into ~/.vst3, ~/.lv2 and ~/.clap after building" OFF)

set(CHORDVIEW_GITHUB_REPO "" CACHE STRING
    "GitHub repository (owner/name) whose releases the update check asks about; empty = take it from the git remote")

#===============================================================================
# Analysis core: plain C++, no JUCE
add_library(chordview_core STATIC
    src/core/Analyzer.cpp
    src/core/ChordNamer.cpp
    src/core/Edo.cpp
    src/core/JustIntonation.cpp
    src/core/Key.cpp
    src/core/Scala.cpp
    src/core/Theory.cpp
    src/core/Version.cpp)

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
# Which GitHub repository the update check asks: given explicitly (the release workflow does),
# or read from this checkout's "origin" remote.
set(chordview_update_repo "")

if(CHORDVIEW_UPDATE_CHECK)
    set(chordview_update_repo "${CHORDVIEW_GITHUB_REPO}")

    if(NOT chordview_update_repo)
        find_package(Git QUIET)

        if(GIT_FOUND)
            execute_process(COMMAND "${GIT_EXECUTABLE}" remote get-url origin
                            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                            OUTPUT_VARIABLE chordview_origin
                            OUTPUT_STRIP_TRAILING_WHITESPACE
                            ERROR_QUIET
                            RESULT_VARIABLE chordview_git_result)

            if(chordview_git_result EQUAL 0 AND chordview_origin MATCHES "github\\.com[:/]([^/]+/[^/]+)$")
                string(REGEX REPLACE "\\.git$" "" chordview_update_repo "${CMAKE_MATCH_1}")
            endif()
        endif()
    endif()
endif()

if(chordview_update_repo)
    message(STATUS "Chord View ${PROJECT_VERSION}: update checks ask github.com/${chordview_update_repo}")
else()
    message(STATUS "Chord View ${PROJECT_VERSION}: update checks are off")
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
    PRODUCT_NAME "ChordView"
    PLUGIN_NAME "Chord View"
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
    NEEDS_CURL TRUE
    NEEDS_WEB_BROWSER FALSE
    COPY_PLUGIN_AFTER_BUILD ${CHORDVIEW_COPY_PLUGINS})

set(CHORDVIEW_UI_SOURCES
    src/plugin/ChordEngine.cpp
    src/plugin/PluginEditor.cpp
    src/plugin/PluginProcessor.cpp
    src/plugin/TuningProvider.cpp
    src/plugin/UpdateChecker.cpp
    src/ui/ChordDisplay.cpp
    src/ui/ChordWheel.cpp
    src/ui/KeyboardView.cpp
    src/ui/LookAndFeel.cpp
    src/ui/SettingsPanel.cpp
    src/ui/Theme.cpp)

set(CHORDVIEW_JUCE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_sources(ChordView PRIVATE ${CHORDVIEW_UI_SOURCES})
target_compile_definitions(ChordView
    PUBLIC
        ${CHORDVIEW_JUCE_DEFINITIONS}
        JUCE_USE_CURL=1 # HTTPS for the update check on Linux
    PRIVATE
        CHORDVIEW_VERSION="${PROJECT_VERSION}"
        CHORDVIEW_GITHUB_REPO="${chordview_update_repo}")
target_compile_options(ChordView PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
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
# Install (component "chordview"; JUCE and CLAP have install rules of their own, so use
#   cmake --install <build> --component chordview).
# Linux gets the standard plugin folders (lib/vst3, lib/lv2, lib/clap) and bin/chord-view.
# Windows and macOS get one folder per format: the layout of the release archives.
include(GNUInstallDirs)

if(WIN32 OR APPLE)
    set(chordview_vst3_dir VST3)
    set(chordview_lv2_dir LV2)
    set(chordview_clap_dir CLAP)
    set(chordview_app_dir Standalone)
else()
    set(chordview_vst3_dir "${CMAKE_INSTALL_LIBDIR}/vst3")
    set(chordview_lv2_dir "${CMAKE_INSTALL_LIBDIR}/lv2")
    set(chordview_clap_dir "${CMAKE_INSTALL_LIBDIR}/clap")
    set(chordview_app_dir "${CMAKE_INSTALL_BINDIR}")
endif()

get_target_property(chordview_vst3 ChordView_VST3 JUCE_PLUGIN_ARTEFACT_FILE)
get_target_property(chordview_lv2 ChordView_LV2 JUCE_PLUGIN_ARTEFACT_FILE)
get_target_property(chordview_app ChordView_Standalone JUCE_PLUGIN_ARTEFACT_FILE)

install(DIRECTORY "${chordview_vst3}" DESTINATION "${chordview_vst3_dir}" USE_SOURCE_PERMISSIONS COMPONENT chordview)
install(DIRECTORY "${chordview_lv2}" DESTINATION "${chordview_lv2_dir}" USE_SOURCE_PERMISSIONS COMPONENT chordview)

if(APPLE)
    get_target_property(chordview_au ChordView_AU JUCE_PLUGIN_ARTEFACT_FILE)
    install(DIRECTORY "${chordview_au}" DESTINATION AU USE_SOURCE_PERMISSIONS COMPONENT chordview)
    install(DIRECTORY "${chordview_app}" DESTINATION "${chordview_app_dir}" USE_SOURCE_PERMISSIONS COMPONENT chordview)
elseif(WIN32)
    install(PROGRAMS "${chordview_app}" DESTINATION "${chordview_app_dir}" COMPONENT chordview)
else()
    install(PROGRAMS "${chordview_app}" DESTINATION "${chordview_app_dir}" RENAME chord-view COMPONENT chordview)
    install(FILES packaging/linux/chord-view.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications" COMPONENT chordview)
    install(FILES packaging/linux/chord-view.svg DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps"
            COMPONENT chordview)
endif()

if(CHORDVIEW_BUILD_CLAP)
    get_target_property(chordview_clap ChordView_CLAP JUCE_PLUGIN_ARTEFACT_FILE)

    if(APPLE)
        install(DIRECTORY "${chordview_clap}" DESTINATION "${chordview_clap_dir}" USE_SOURCE_PERMISSIONS COMPONENT chordview)
    else()
        install(PROGRAMS "${chordview_clap}" DESTINATION "${chordview_clap_dir}" COMPONENT chordview)
    endif()
endif()

#===============================================================================
# Renders the editor to PNGs without a DAW (for checking the UI): ChordViewSnapshot <dir>
if(CHORDVIEW_BUILD_SNAPSHOT)
    juce_add_console_app(ChordViewSnapshot PRODUCT_NAME "ChordViewSnapshot")
    target_sources(ChordViewSnapshot PRIVATE tools/Snapshot.cpp ${CHORDVIEW_UI_SOURCES})
    # Its update checker reads a cache the tool writes itself, so it never goes online
    target_compile_definitions(ChordViewSnapshot PRIVATE
        ${CHORDVIEW_JUCE_DEFINITIONS} JUCE_USE_CURL=0
        CHORDVIEW_VERSION="${PROJECT_VERSION}"
        CHORDVIEW_GITHUB_REPO="example/chord-view-snapshot"
        CHORDVIEW_SETTINGS_NAME="ChordViewSnapshot")
    target_compile_options(ChordViewSnapshot PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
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
#   ChordViewHostTest "<build>/ChordView_artefacts/Release/VST3/ChordView.vst3" ".../LV2/ChordView.lv2"
#   clap_smoke_test ".../CLAP/ChordView.clap"
if(CHORDVIEW_BUILD_HOST_TESTS)
    juce_add_console_app(ChordViewHostTest PRODUCT_NAME "ChordViewHostTest")
    target_sources(ChordViewHostTest PRIVATE tools/HostTest.cpp)
    target_compile_definitions(ChordViewHostTest PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_LV2=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(ChordViewHostTest PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)

    # One real update check against GitHub, as an old version (0.0.1) with its own settings file
    juce_add_console_app(ChordViewUpdateCheckTest PRODUCT_NAME "ChordViewUpdateCheckTest" NEEDS_CURL TRUE)
    target_sources(ChordViewUpdateCheckTest PRIVATE tools/UpdateCheckTest.cpp src/plugin/UpdateChecker.cpp)
    target_compile_definitions(ChordViewUpdateCheckTest PRIVATE
        JUCE_USE_CURL=1 JUCE_WEB_BROWSER=0
        CHORDVIEW_VERSION="0.0.1"
        CHORDVIEW_GITHUB_REPO="${chordview_update_repo}"
        CHORDVIEW_SETTINGS_NAME="ChordViewUpdateCheckTest")
    target_link_libraries(ChordViewUpdateCheckTest PRIVATE
        chordview_core juce::juce_events juce::juce_data_structures juce::juce_recommended_config_flags)

    if(CHORDVIEW_BUILD_CLAP AND NOT WIN32)
        add_executable(clap_smoke_test tools/ClapSmokeTest.cpp)
        target_link_libraries(clap_smoke_test PRIVATE clap ${CMAKE_DL_LIBS})
    endif()
endif()
