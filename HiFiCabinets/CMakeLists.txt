cmake_minimum_required (VERSION 3.22)
project (HiFiCabinets VERSION 1.1.0 LANGUAGES C CXX)
set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if (DEFINED JUCE_DIR)
    add_subdirectory (${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include (FetchContent)
    FetchContent_Declare (JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable (JUCE)
endif()

set (HIFI_FORMATS VST3 CACHE STRING "Formatos")
juce_add_plugin (HiFiCabinets
    PRODUCT_NAME "HiFi Cabinets" COMPANY_NAME "Nostalgic Plugins" BUNDLE_ID com.nostalgicplugins.hificabinets
    PLUGIN_MANUFACTURER_CODE Nstg PLUGIN_CODE HfCb FORMATS ${HIFI_FORMATS}
    VST3_CATEGORIES Fx Mastering IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data (HiFiAssets SOURCES
    Assets/box0.bin Assets/box1.bin Assets/box2.bin Assets/box3.bin Assets/box4.bin Assets/box5.bin
    Assets/thumbs.jpg Assets/models.jpg
    Assets/GeistRegular.ttf Assets/GeistMedium.ttf Assets/GeistSemiBold.ttf Assets/Michroma-Regular.ttf)
target_sources (HiFiCabinets PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions (HiFiCabinets PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
if (MSVC)
    target_compile_options (HiFiCabinets PRIVATE /utf-8)
endif()
target_link_libraries (HiFiCabinets PRIVATE HiFiAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Aplicacion independiente
option (HIFI_APP "Compilar la aplicacion" ON)
macro (hifi_setup target)
    target_sources (${target} PRIVATE App/Main.cpp App/AppEngine.cpp App/AudioPage.cpp App/Loopback.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions (${target} PRIVATE JucePlugin_Name="HiFi Cabinets" JucePlugin_VersionString="${PROJECT_VERSION}" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_ASIO=1 JUCE_WASAPI=1 JUCE_DIRECTSOUND=0)
    target_link_libraries (${target} PRIVATE HiFiAssets juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    if (MSVC)
        target_compile_options (${target} PRIVATE /utf-8)
    endif()
    if (WIN32)
        target_link_libraries (${target} PRIVATE ole32 uuid)
    endif()
endmacro()
if (HIFI_APP)
    juce_add_gui_app (HiFiApp PRODUCT_NAME "HiFi Cabinets" COMPANY_NAME "Nostalgic Plugins" VERSION ${PROJECT_VERSION} ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icono.png")
    hifi_setup (HiFiApp)
endif()

option (HIFI_TESTS "Compilar las pruebas" OFF)
if (HIFI_TESTS)
    target_compile_definitions (HiFiCabinets PUBLIC JUCE_MODAL_LOOPS_PERMITTED=1)
    juce_add_console_app (HiFiTests PRODUCT_NAME "HiFiTests")
    target_sources (HiFiTests PRIVATE Tests/Tests.cpp)
    target_include_directories (HiFiTests PRIVATE Source $<TARGET_PROPERTY:HiFiCabinets,INCLUDE_DIRECTORIES>)
    target_link_libraries (HiFiTests PRIVATE HiFiCabinets)
    juce_add_console_app (HiFiAppTests PRODUCT_NAME "HiFiAppTests")
    hifi_setup (HiFiAppTests)
    target_compile_definitions (HiFiAppTests PRIVATE HIFI_APP_TESTS=1 JUCE_MODAL_LOOPS_PERMITTED=1)
endif()
