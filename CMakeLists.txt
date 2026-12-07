# LOAF BREAKER X: a plugin of its own (VST3, Standalone; AU on a Mac), no FM-1 inside: its engine (Source/engine) is
# plain C++ written for a computer, at the host's rate. JUCE from JUCE_DIR (a checkout) or fetched.
cmake_minimum_required(VERSION 3.22)
project(LoafBreakerX VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 20)
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.6 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()
set(FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FORMATS AU)
endif()
juce_add_plugin(LoafBreakerX
    COMPANY_NAME "FLEXOR"
    PLUGIN_MANUFACTURER_CODE Flxr
    PLUGIN_CODE Lbx1
    PRODUCT_NAME "LOAF BREAKER X"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum
    ICON_BIG Resources/icon.png
    ICON_SMALL Resources/icon_small.png
    FORMATS ${FORMATS})
juce_add_binary_data(LbxAssets SOURCES
    Resources/BarlowCondensed-Medium.ttf Resources/BarlowCondensed-SemiBold.ttf Resources/BarlowCondensed-Bold.ttf
    Resources/loaflord_face.png Resources/loaflord_title.png
    Resources/breaks/index.txt Resources/breaks/b0.wav Resources/breaks/b1.wav Resources/breaks/b2.wav
    Resources/breaks/b3.wav Resources/breaks/b4.wav Resources/breaks/b5.wav)
target_sources(LoafBreakerX PRIVATE Source/plugin/PluginProcessor.cpp Source/plugin/PluginEditor.cpp Source/plugin/Panels.cpp)
target_include_directories(LoafBreakerX PRIVATE Source)
target_compile_definitions(LoafBreakerX PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(LoafBreakerX PRIVATE LbxAssets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# the engine's own test (no JUCE): ctest, or build/render directly
add_executable(lbx_render tests/render.cpp)
target_include_directories(lbx_render PRIVATE Source)
enable_testing()
add_test(NAME engine COMMAND lbx_render ${CMAKE_CURRENT_SOURCE_DIR}/Resources/breaks)

# the plugin as a host drives it, and a picture of its window
juce_add_console_app(lbx_snap PRODUCT_NAME "lbx_snap")
target_sources(lbx_snap PRIVATE tests/snap.cpp)
target_include_directories(lbx_snap PRIVATE Source)
target_compile_definitions(lbx_snap PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(lbx_snap PRIVATE LoafBreakerX LbxAssets juce::juce_audio_utils juce::juce_recommended_config_flags)

# the pictures of the plugin: lbx_shots OUTDIR BREAK.wav SNARE.wav
juce_add_console_app(lbx_shots PRODUCT_NAME "lbx_shots")
target_sources(lbx_shots PRIVATE tests/shots.cpp)
target_include_directories(lbx_shots PRIVATE Source)
target_compile_definitions(lbx_shots PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(lbx_shots PRIVATE LoafBreakerX LbxAssets juce::juce_audio_utils juce::juce_recommended_config_flags)
