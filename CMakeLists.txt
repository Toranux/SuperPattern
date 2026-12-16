cmake_minimum_required(VERSION 3.22)

project(SuperPattern VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: link the C++ runtime statically, so the app and the VST3 run on PCs
# without the Visual C++ Redistributable installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(SP_COPY_PLUGINS       "Install the plugins into the user's plug-in folders after building" ON)
option(SP_BUILD_TESTS        "Build the engine tests (ctest)" OFF)
option(SP_BUILD_SCREENSHOTS  "Build the tool that renders the documentation screenshots" OFF)
option(SP_APP_STORE          "Mac App Store build: sandboxed Standalone + AUv3 (use the Xcode generator)" OFF)
set(SP_BUILD_NUMBER "" CACHE STRING "CFBundleVersion, e.g. the CI run number (defaults to the project version)")

# ---- JUCE -------------------------------------------------------------------------
# Use a local checkout with -DJUCE_PATH=/path/to/JUCE, otherwise it is downloaded.
if(DEFINED JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---- Plugin -----------------------------------------------------------------------
set(SP_PLUGIN_EXTRA_ARGS)
if(SP_BUILD_NUMBER)
    list(APPEND SP_PLUGIN_EXTRA_ARGS BUILD_VERSION ${SP_BUILD_NUMBER})
endif()

if(APPLE AND SP_APP_STORE)
    # The App Store allows no AU v2 / VST3. The AUv3 is embedded in the app (Xcode generator only).
    if(NOT CMAKE_GENERATOR STREQUAL "Xcode")
        message(FATAL_ERROR "SP_APP_STORE needs the Xcode generator (-G Xcode) to embed the AUv3 in the app")
    endif()
    set(SP_FORMATS Standalone AUv3)
    list(APPEND SP_PLUGIN_EXTRA_ARGS
        APP_SANDBOX_ENABLED TRUE
        APP_SANDBOX_OPTIONS com.apple.security.files.user-selected.read-write
        HARDENED_RUNTIME_ENABLED TRUE
        PLIST_TO_MERGE "<plist><dict><key>LSApplicationCategoryType</key><string>public.app-category.music</string><key>ITSAppUsesNonExemptEncryption</key><false/></dict></plist>")
elseif(APPLE)
    set(SP_FORMATS AU VST3 Standalone)
else()
    set(SP_FORMATS VST3 Standalone)
endif()

juce_add_plugin(SuperPattern
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "Toranux"
    COMPANY_WEBSITE "https://superpattern.toranux.com"
    BUNDLE_ID "com.toranux.superpattern"
    PLUGIN_MANUFACTURER_CODE Omdx
    PLUGIN_CODE SpPt
    FORMATS ${SP_FORMATS}
    PRODUCT_NAME "SuperPattern"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icon/icon_1024.png"
    DESCRIPTION "MIDI pattern rack: step sequencers that play any instrument"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${SP_COPY_PLUGINS}
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Generator
    ${SP_PLUGIN_EXTRA_ARGS})
# The AUv3 extension's bundle ID is com.toranux.superpattern.superpatternAUv3 (set by JUCE).

set(SP_ENGINE_SOURCES
    Source/PluginProcessor.cpp
    Source/Timeline.cpp
    Source/SongExport.cpp
    Source/DeviceRegistry.cpp
    Source/DrumSequencer.cpp
    Source/MelodySequencer.cpp
    Source/MonoSequencer.cpp
    Source/ChordSequencer.cpp
    Source/KarvanDrum.cpp
    Source/KarvanCatalogue.cpp
    Source/KarvanCommon.cpp
    Source/KarvanKit.cpp
    Source/KarvanMelody.cpp
    Source/KarvanMelodyCatalogue.cpp
    Source/KarvanPhrases.cpp
    Source/KarvanPhraseModels.cpp
    Source/Control/DeviceRemote.cpp
    Source/Control/DrumRemote.cpp
    Source/Control/MelodyRemote.cpp
    Source/Control/MonoRemote.cpp
    Source/Control/ChordRemote.cpp
    Source/Control/KarvanDrumRemote.cpp
    Source/Control/KarvanMelodyRemote.cpp
    Source/Control/ControlApi.cpp
    Source/Control/ControlSong.cpp
    Source/Control/ControlGuide.cpp
    Source/Control/ControlServer.cpp
    Source/Control/Mcp.cpp
    Source/Control/LocalHttp.cpp)

set(SP_UI_SOURCES
    Source/PluginEditor.cpp
    Source/UI/Theme.cpp
    Source/UI/DeviceComponent.cpp
    Source/UI/DeviceUIRegistry.cpp
    Source/UI/DrumSequencerUI.cpp
    Source/UI/MelodySequencerUI.cpp
    Source/UI/MonoSequencerUI.cpp
    Source/UI/ChordSequencerUI.cpp
    Source/UI/KarvanLook.cpp
    Source/UI/KarvanDrumUI.cpp
    Source/UI/KarvanMelodyUI.cpp
    Source/UI/PatternSelector.cpp
    Source/UI/TimelinePanel.cpp
    Source/UI/AiSettingsPanel.cpp)

target_sources(SuperPattern PRIVATE ${SP_ENGINE_SOURCES} ${SP_UI_SOURCES} Source/SandboxAccess.cpp Source/StandaloneApp.cpp)
if(APPLE)
    target_sources(SuperPattern PRIVATE Source/SandboxAccess.mm)
endif()

# The local control server is left out of the sandboxed App Store build (no network-server entitlement).
if(SP_APP_STORE)
    set(SP_CONTROL_SERVER 0)
else()
    set(SP_CONTROL_SERVER 1)
endif()

target_compile_definitions(SuperPattern PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1   # Source/StandaloneApp.cpp: native window
    SP_CONTROL_SERVER=${SP_CONTROL_SERVER}      # local AI control server (docs/AI_CONTROL.md)
    SP_VERSION_STRING="${PROJECT_VERSION}")

target_link_libraries(SuperPattern
    PRIVATE juce::juce_audio_utils juce::juce_audio_devices
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# ---- MCP bridge: "superpattern-mcp --mcp" ----------------------------------------
# The program AI apps start (MCP over stdio). juce_core only: no window, no audio engine.
# It ships next to the Standalone app (macOS: inside SuperPattern.app/Contents/MacOS).
if(SP_CONTROL_SERVER)
    juce_add_console_app(SuperPatternMcp VERSION ${PROJECT_VERSION})
    target_sources(SuperPatternMcp PRIVATE
        Source/Control/BridgeMain.cpp
        Source/Control/McpBridge.cpp
        Source/Control/LocalHttp.cpp)
    target_compile_definitions(SuperPatternMcp PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        SP_VERSION_STRING="${PROJECT_VERSION}")
    set_target_properties(SuperPatternMcp PROPERTIES OUTPUT_NAME "superpattern-mcp")
    target_link_libraries(SuperPatternMcp
        PRIVATE juce::juce_core
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

    add_dependencies(SuperPattern_Standalone SuperPatternMcp)
    if(APPLE)
        set(SP_BRIDGE_DESTINATION "$<TARGET_BUNDLE_CONTENT_DIR:SuperPattern_Standalone>/MacOS/")
    else()
        set(SP_BRIDGE_DESTINATION "$<TARGET_FILE_DIR:SuperPattern_Standalone>/")
    endif()
    add_custom_command(TARGET SuperPattern_Standalone POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:SuperPatternMcp>" "${SP_BRIDGE_DESTINATION}"
        VERBATIM)
endif()

# ---- Tests ------------------------------------------------------------------------
if(SP_BUILD_TESTS)
    enable_testing()
    # Plain executable linked to the plugin's shared code (a JUCE console app would redefine
    # JUCE_STANDALONE_APPLICATION).
    add_executable(SuperPatternTests tests/EngineTests.cpp)
    target_include_directories(SuperPatternTests PRIVATE Source)
    target_link_libraries(SuperPatternTests PRIVATE SuperPattern juce::juce_audio_utils juce::juce_audio_devices)
    add_test(NAME engine COMMAND SuperPatternTests)
    set_tests_properties(engine PROPERTIES ENVIRONMENT "SUPERPATTERN_CONTROL=0")   # no network port in the engine tests

    # The control API (what AIs use) and its HTTP server.
    add_executable(SuperPatternControlTests tests/ControlTests.cpp)
    target_include_directories(SuperPatternControlTests PRIVATE Source)
    if(TARGET SuperPatternMcp)
        target_compile_definitions(SuperPatternControlTests PRIVATE SP_BRIDGE_PATH="$<TARGET_FILE:SuperPatternMcp>")
        add_dependencies(SuperPatternControlTests SuperPatternMcp)
    endif()
    target_link_libraries(SuperPatternControlTests PRIVATE SuperPattern juce::juce_audio_utils juce::juce_audio_devices)
    add_test(NAME control COMMAND SuperPatternControlTests)
endif()

# ---- Screenshot renderer (docs/images) --------------------------------------------
if(SP_BUILD_SCREENSHOTS)
    add_executable(SuperPatternScreenshots tools/RenderScreenshots.cpp)
    target_include_directories(SuperPatternScreenshots PRIVATE Source)
    target_link_libraries(SuperPatternScreenshots PRIVATE SuperPattern juce::juce_audio_utils juce::juce_audio_devices)
endif()
