cmake_minimum_required(VERSION 3.22)

project(VisualKompressor VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# JUCE automatisch herunterladen (nur beim ersten Konfigurieren, braucht Internet)
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(
    JUCE
    URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.9.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------------------
# Wohin das fertige Plugin nach dem Bauen kopiert wird: der Standard-Ordner
# fuer VST3-Plugins des jeweiligen Systems.
#   Windows: C:\Program Files\Common Files\VST3 (PowerShell als Administrator!)
#   macOS:   ~/Library/Audio/Plug-Ins/VST3
#   Linux:   ~/.vst3
# ---------------------------------------------------------------------------
if(WIN32)
    set(BEBE_VST3_DIR "C:/Program Files/Common Files/VST3")
elseif(APPLE)
    set(BEBE_VST3_DIR "$ENV{HOME}/Library/Audio/Plug-Ins/VST3")
else()
    set(BEBE_VST3_DIR "$ENV{HOME}/.vst3")
endif()

# ---------------------------------------------------------------------------
# Das Plugin
# ---------------------------------------------------------------------------
juce_add_plugin(VisualKompressor
    COMPANY_NAME            "Bebe Audio"
    BUNDLE_ID               com.bebeaudio.visualkompressor
    PLUGIN_MANUFACTURER_CODE Bebe        # 4 Zeichen, mind. ein Grossbuchstabe
    PLUGIN_CODE             Vkmp         # 4 Zeichen, pro Plugin eindeutig!
    PRODUCT_NAME            "Visual Kompressor"
    FORMATS                 VST3
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    VST3_CATEGORIES         Fx Dynamics
    COPY_PLUGIN_AFTER_BUILD TRUE         # nach dem Bauen automatisch kopieren ...
    VST3_COPY_DIR           "${BEBE_VST3_DIR}")  # ... in den VST3-Ordner (siehe oben)

target_sources(VisualKompressor PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Visualisers.cpp)

target_compile_definitions(VisualKompressor PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(VisualKompressor
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
