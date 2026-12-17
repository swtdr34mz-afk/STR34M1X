# STR34M1X - the plugin for the mix bus (VST3; AU on the Mac; LV2 on Linux) and the standalone app, with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DPK_JUCE_DIR=/path/to/JUCE).
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
# Windows: build the MSVC runtime into the plugin (no MSVCP140.dll needed). Must be set before project(),
# and MSVC is not known yet there, so check WIN32. Otherwise hosts with an older runtime DLL fail to scan it.
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

file(STRINGS VERSION PK_VERSION LIMIT_COUNT 1)
project(STR34M1X VERSION ${PK_VERSION} LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PK_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
set(PK_FORMATS "" CACHE STRING "the formats (empty: VST3 and Standalone; AU on the Mac, LV2 on Linux)")
if(PK_JUCE_DIR)
    add_subdirectory(${PK_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

if(PK_FORMATS)
    set(FORMATS ${PK_FORMATS})
else()
    set(FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND FORMATS AU)
    elseif(UNIX)
        list(APPEND FORMATS LV2)
    endif()
endif()

juce_add_plugin(STR34M1X
    PLUGIN_NAME "STR34M1X"
    PRODUCT_NAME "STR34M1X"
    COMPANY_NAME "swtdr34mz"
    BUNDLE_ID "com.swtdr34mz.str34m1x"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE Pk3t
    FORMATS ${FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Analyzer
    AU_MAIN_TYPE kAudioUnitType_Effect
    LV2URI "https://github.com/swtdr34mz-afk/STR34M1X"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "STR34M1X sends your audio input to your phone."
    # (the Mac's sandboxed hosts: the phone link listens on the home network)
    APP_SANDBOX_ENABLED FALSE
    PLIST_TO_MERGE "<plist><dict><key>NSLocalNetworkUsageDescription</key><string>STR34M1X plays your mix on your phone over your home network.</string></dict></plist>")

juce_add_binary_data(PKData SOURCES
    fonts/SpaceGrotesk-Medium.ttf
    fonts/SpaceGrotesk-Bold.ttf
    fonts/JetBrainsMono-Bold.ttf
    assets/logo.jpg
    web/phone.html)

target_sources(STR34M1X PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/PhoneLink.cpp
    src/Art.cpp
    src/Metal.cpp
    dsp/pocket.c
    third_party/qrcodegen/qrcodegen.cpp)

target_include_directories(STR34M1X PRIVATE dsp src third_party/qrcodegen)

target_compile_definitions(STR34M1X PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(STR34M1X
    PRIVATE
        PKData
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
