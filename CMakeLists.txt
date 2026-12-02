cmake_minimum_required(VERSION 3.22)
project(PianoPulse VERSION 1.0.0 LANGUAGES C CXX)

if(NOT DEFINED JUCE_ROOT)
    set(JUCE_ROOT "/Applications/JUCE_old(2)")
endif()
add_subdirectory("${JUCE_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/JUCE")

juce_add_plugin(PianoPulse
    COMPANY_NAME "GianluigiAntonelli"
    COMPANY_WEBSITE "www.GianluigiAntonelli.com"
    BUNDLE_ID "com.GianluigiAntonelli.PianoPulse"
    PLUGIN_MANUFACTURER_CODE GLG1
    PLUGIN_CODE PiPu
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "PianoPulse"
    COPY_PLUGIN_AFTER_BUILD FALSE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Grafiche/PianoPulse_Icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Grafiche/PianoPulse_Icon.png")

target_sources(PianoPulse PRIVATE
    Source/PianoPulseProcessor.cpp
    Source/PianoPulseEditor.cpp
    Source/PianoPulsePresets.cpp
    Source/KarplusStrong.cpp
    Source/Impulse.cpp)

juce_add_binary_data(PianoPulseAssets SOURCES
    "Piano/Concert Grand.wav"
    "Piano/Concert Upright.wav"
    "Piano/Parlor Grand.wav"
    "Piano/Head Filter.wav"
    "Grafiche/PianoPulse_logo.png"
    "Grafiche/Manrope-Variable.ttf"
    "Grafiche/Brasley Medium.otf"
    "Grafiche/buy me a cappuccino.png"
    "Grafiche/buy me a cappuccino 2.png")

juce_generate_juce_header(PianoPulse)
target_compile_features(PianoPulse PRIVATE cxx_std_17)
target_compile_definitions(PianoPulse PUBLIC
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(PianoPulse PRIVATE
    PianoPulseAssets
    juce::juce_audio_utils
    juce::juce_dsp)

if(UNIX AND NOT APPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(PIANOPULSE_GTK REQUIRED gtk+-x11-3.0 webkit2gtk-4.1 libcurl)
    target_include_directories(PianoPulse PRIVATE ${PIANOPULSE_GTK_INCLUDE_DIRS})
    target_link_libraries(PianoPulse PRIVATE ${PIANOPULSE_GTK_LIBRARIES})
endif()

add_executable(PianoPulseChecks EXCLUDE_FROM_ALL tests/PianoPulseChecks.cpp)
target_include_directories(PianoPulseChecks PRIVATE Source "${CMAKE_CURRENT_BINARY_DIR}/PianoPulse_artefacts/JuceLibraryCode")
target_link_libraries(PianoPulseChecks PRIVATE PianoPulse PianoPulseAssets juce::juce_audio_utils juce::juce_dsp)

enable_testing()
add_test(NAME PianoPulseChecks COMMAND PianoPulseChecks "${CMAKE_CURRENT_SOURCE_DIR}/tests/seed.wav")
