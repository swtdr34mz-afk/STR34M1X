# The panel as a picture, headless (Linux):  cmake -S tools/render -B build-render -DPK_JUCE_DIR=/path/to/JUCE
cmake_minimum_required(VERSION 3.22)
project(PKRender VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(PK_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(PK_JUCE_DIR)
    add_subdirectory(${PK_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()
set(R ${CMAKE_CURRENT_SOURCE_DIR}/../..)
file(STRINGS ${R}/VERSION PK_VERSION LIMIT_COUNT 1)
set(PK_SOURCES ${R}/src/PluginProcessor.cpp ${R}/src/PluginEditor.cpp ${R}/src/PhoneLink.cpp ${R}/src/Art.cpp ${R}/src/Metal.cpp
    ${R}/dsp/pocket.c ${R}/third_party/qrcodegen/qrcodegen.cpp)
juce_add_binary_data(PKRenderData SOURCES ${R}/fonts/SpaceGrotesk-Medium.ttf ${R}/fonts/SpaceGrotesk-Bold.ttf ${R}/fonts/JetBrainsMono-Bold.ttf
    ${R}/assets/logo.jpg ${R}/web/phone.html)
set(PK_DEFS
    JucePlugin_Name="STR34M1X" JucePlugin_VersionString="${PK_VERSION}" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
    JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0
    JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XSHM=0 JUCE_USE_XRENDER=0 JUCE_USE_XCURSOR=0 JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_MODAL_LOOPS_PERMITTED=0)

foreach(t pk_render pk_ui_test)
    juce_add_console_app(${t} PRODUCT_NAME "${t}")
    target_include_directories(${t} PRIVATE ${R}/dsp ${R}/src ${R}/third_party/qrcodegen)
    target_compile_definitions(${t} PRIVATE ${PK_DEFS})
    target_link_libraries(${t} PRIVATE PKRenderData juce::juce_audio_utils juce::juce_recommended_config_flags)
endforeach()
target_sources(pk_render PRIVATE render.cpp ${PK_SOURCES})
target_sources(pk_ui_test PRIVATE ui_test.cpp ${PK_SOURCES})
