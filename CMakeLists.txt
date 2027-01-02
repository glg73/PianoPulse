cmake_minimum_required(VERSION 3.22)
project(PianoPulse VERSION 1.0.1 LANGUAGES C CXX)

option(PIANOPULSE_BUILD_TESTS "Build PianoPulse checks" ON)

if(DEFINED JUCE_ROOT)
    add_subdirectory("${JUCE_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/JUCE")
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/JUCE" "${CMAKE_CURRENT_BINARY_DIR}/JUCE")
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

juce_add_plugin(PianoPulse
    COMPANY_NAME "GianluigiAntonelli"
    COMPANY_WEBSITE "www.GianluigiAntonelli.com"
    BUNDLE_ID "com.GianluigiAntonelli.PianoPulse"
    PLUGIN_MANUFACTURER_CODE GLG1
    PLUGIN_CODE PiPu
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_CURL TRUE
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

set(PP_ASSETS "${CMAKE_CURRENT_BINARY_DIR}/PianoPulseResources")
file(MAKE_DIRECTORY "${PP_ASSETS}")
function(pp_asset original name)
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/${original}" "${PP_ASSETS}/${name}" COPYONLY)
endfunction()
pp_asset("Piano/Concert Grand.wav" "Concert_Grand.wav")
pp_asset("Piano/Concert Upright.wav" "Concert_Upright.wav")
pp_asset("Piano/Parlor Grand.wav" "Parlor_Grand.wav")
pp_asset("Piano/Head Filter.wav" "Head_Filter.wav")
pp_asset("Grafiche/PianoPulse_logo.png" "PianoPulse_logo.png")
pp_asset("Grafiche/Manrope-Variable.ttf" "ManropeVariable.ttf")
pp_asset("Grafiche/buy me a cappuccino.png" "buy_me_a_cappuccino.png")
pp_asset("Grafiche/buy me a cappuccino 2.png" "buy_me_a_cappuccino_2.png")

juce_add_binary_data(PianoPulseAssets SOURCES
    "${PP_ASSETS}/Concert_Grand.wav"
    "${PP_ASSETS}/Concert_Upright.wav"
    "${PP_ASSETS}/Parlor_Grand.wav"
    "${PP_ASSETS}/Head_Filter.wav"
    "${PP_ASSETS}/PianoPulse_logo.png"
    "${PP_ASSETS}/ManropeVariable.ttf"
    "${PP_ASSETS}/buy_me_a_cappuccino.png"
    "${PP_ASSETS}/buy_me_a_cappuccino_2.png")

juce_generate_juce_header(PianoPulse)
target_compile_features(PianoPulse PRIVATE cxx_std_17)
target_compile_definitions(PianoPulse PUBLIC
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_WEB_BROWSER=0)
target_link_libraries(PianoPulse PRIVATE
    PianoPulseAssets
    juce::juce_audio_utils
    juce::juce_dsp)

if(PIANOPULSE_BUILD_TESTS)
    include(CTest)
    add_executable(PianoPulseChecks EXCLUDE_FROM_ALL tests/PianoPulseChecks.cpp)
    target_include_directories(PianoPulseChecks PRIVATE Source "${CMAKE_CURRENT_BINARY_DIR}/PianoPulse_artefacts/JuceLibraryCode")
    target_link_libraries(PianoPulseChecks PRIVATE PianoPulse PianoPulseAssets juce::juce_audio_utils juce::juce_dsp)
    add_test(NAME PianoPulseChecks COMMAND PianoPulseChecks "${CMAKE_CURRENT_SOURCE_DIR}/tests/seed.wav")
endif()
