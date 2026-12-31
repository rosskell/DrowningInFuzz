cmake_minimum_required(VERSION 3.22)

project(ProFuzz VERSION 0.12.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ---------------------------------------------------------------------------
# Fetch JUCE automatically (no manual SDK download needed).
# First configure will clone JUCE; subsequent configures reuse the cache.
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------------------
# Plugin target
# ---------------------------------------------------------------------------
option(JUCE_COPY_PLUGIN_AFTER_BUILD "Install Drowning in Fuzz after building" OFF)
juce_add_plugin(ProFuzz
    COMPANY_NAME            "Donaldson Audio"
    BUNDLE_ID               "me.donaldsons.profuzz"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${JUCE_COPY_PLUGIN_AFTER_BUILD}
    PLUGIN_MANUFACTURER_CODE Dnld
    PLUGIN_CODE             Pfzz
    FORMATS                 VST3 Standalone
    PRODUCT_NAME            "Drowning in Fuzz")

juce_add_binary_data(PedalArt SOURCES Assets/plate.png Assets/hardware.png)

juce_generate_juce_header(ProFuzz)

target_sources(ProFuzz PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(ProFuzz PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(ProFuzz
    PRIVATE
        PedalArt
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    add_custom_target(FuzzInstaller
        COMMAND wix build -arch x64 -pdbtype none
            -d "Version=${PROJECT_VERSION}"
            -d "ReleaseDir=${CMAKE_CURRENT_BINARY_DIR}/ProFuzz_artefacts/$<CONFIG>"
            -d "Presets=${CMAKE_CURRENT_SOURCE_DIR}/dist/Presets"
            -o "${CMAKE_CURRENT_BINARY_DIR}/Drowning-in-Fuzz-${PROJECT_VERSION}-x64.msi"
            "${CMAKE_CURRENT_SOURCE_DIR}/installer/Fuzz.wxs"
        DEPENDS ProFuzz_Standalone ProFuzz_VST3 VERBATIM)
endif()

# Preserve the separate Dfzz host ID for projects that used the studio controls.
juce_add_plugin(DrowningInFuzzStudio
    VERSION                 0.7.0
    COMPANY_NAME            "Donaldson Audio"
    BUNDLE_ID               "me.donaldsons.drowninginfuzz"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Dnld
    PLUGIN_CODE             Dfzz
    FORMATS                 VST3
    PRODUCT_NAME            "Drowning in Fuzz Studio")

juce_generate_juce_header(DrowningInFuzzStudio)

target_sources(DrowningInFuzzStudio PRIVATE
    SourceStudio/PluginProcessor.cpp
    SourceStudio/PluginEditor.cpp)

target_compile_definitions(DrowningInFuzzStudio PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(DrowningInFuzzStudio
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Vocal distortion plugin target
# ---------------------------------------------------------------------------
juce_add_plugin(DrowningInVox
    VERSION                 0.7.0
    COMPANY_NAME            "Donaldson Audio"
    BUNDLE_ID               "me.donaldsons.drowninginvox"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Dnld
    PLUGIN_CODE             Dvox
    FORMATS                 VST3
    PRODUCT_NAME            "Drowning in Vox")

juce_generate_juce_header(DrowningInVox)

target_sources(DrowningInVox PRIVATE
    SourceVox/VocalDistortionProcessor.cpp
    SourceVox/VocalDistortionEditor.cpp)

target_compile_definitions(DrowningInVox PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(DrowningInVox
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

add_executable(PresetCheck EXCLUDE_FROM_ALL scripts/check_presets.cpp)
target_include_directories(PresetCheck PRIVATE Source "$<TARGET_PROPERTY:ProFuzz,INCLUDE_DIRECTORIES>")
target_compile_definitions(PresetCheck PRIVATE "$<TARGET_PROPERTY:ProFuzz,COMPILE_DEFINITIONS>")
target_link_libraries(PresetCheck PRIVATE ProFuzz)
