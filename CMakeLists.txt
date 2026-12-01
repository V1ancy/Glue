cmake_minimum_required(VERSION 3.22)
project(DVIANCE_Glue VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")

# JUCE : chemin local (-DJUCE_DIR=...) ou téléchargement automatique
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(GLUE_FORMATS VST3)
if(APPLE)
    list(APPEND GLUE_FORMATS AU)
endif()

juce_add_plugin(DVIANCE_Glue
    COMPANY_NAME "DVIANCE"
    BUNDLE_ID "com.dviance.glue"
    PLUGIN_MANUFACTURER_CODE Dvnc
    PLUGIN_CODE Glu1
    FORMATS ${GLUE_FORMATS}
    PRODUCT_NAME "DVIANCE Glue"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Dynamics Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(DVIANCE_Glue PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(DVIANCE_Glue PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(DVIANCE_Glue
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Outil de capture de l'interface (développement)
option(GLUE_SNAPSHOT "Construire l'outil de capture de l'UI" OFF)
if(GLUE_SNAPSHOT)
    juce_add_console_app(GlueSnapshot PRODUCT_NAME "GlueSnapshot")
    target_sources(GlueSnapshot PRIVATE tests/snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(GlueSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="DVIANCE Glue")
    target_link_libraries(GlueSnapshot PRIVATE juce::juce_audio_utils juce::juce_dsp)
endif()
