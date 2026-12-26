cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "")   # antes de project()
project(RichClipper VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # sin depender de VC++ Redistributable
option(RICH_BUILD_TESTS "Compila las pruebas de audio" ON)

# JUCE se descarga solo durante la configuración: no hay que instalar nada a mano.
# Para usar una copia local: -DFETCHCONTENT_SOURCE_DIR_JUCE=/ruta/a/JUCE
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.12
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(RichAssets SOURCES
    Resources/bg_a.jpg Resources/bg_b.jpg
    Resources/RichPanel-Medium.ttf Resources/RichPanel-Regular.ttf)

juce_add_plugin(RichClipper
    PRODUCT_NAME                "RICH CLIPPER"
    COMPANY_NAME                "The Headquarters"
    BUNDLE_ID                   com.theheadquarters.richclipper
    PLUGIN_MANUFACTURER_CODE    Thhq
    PLUGIN_CODE                 Rclp
    DESCRIPTION                 "Clipper de precision con curvas, oversampling y glue de bus"
    FORMATS                     VST3
    VST3_CATEGORIES             Fx Dynamics Mastering
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE)

set(RICH_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Presets.cpp
    Source/dsp/ClipperEngine.cpp
    Source/gui/Skin.cpp
    Source/gui/Controls.cpp
    Source/gui/ScreenView.cpp)

target_sources(RichClipper PRIVATE ${RICH_SOURCES})
target_include_directories(RichClipper PRIVATE Source)
target_compile_definitions(RichClipper PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(RichClipper
    PRIVATE
        RichAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(RICH_BUILD_TESTS)
    enable_testing()
    juce_add_console_app(RichClipperTests PRODUCT_NAME "RichClipperTests")
    target_sources(RichClipperTests PRIVATE Tests/Tests.cpp ${RICH_SOURCES})
    target_include_directories(RichClipperTests PRIVATE Source)
    target_compile_definitions(RichClipperTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="RICH CLIPPER" JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(RichClipperTests PRIVATE
        RichAssets juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags)
    add_test(NAME dsp COMMAND RichClipperTests)
endif()
