cmake_minimum_required(VERSION 3.22)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(POLIKOVS VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.13 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(POLIKOVS
  COMPANY_NAME "Polikovs" PLUGIN_MANUFACTURER_CODE Plkv PLUGIN_CODE Pk01
  FORMATS VST3 PRODUCT_NAME "POLIKOVS" IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE
  VST3_CATEGORIES Instrument Synth)
target_sources(POLIKOVS PRIVATE Source/Plugin.cpp)
target_compile_definitions(POLIKOVS PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
if(MSVC)
  target_compile_options(POLIKOVS PUBLIC /utf-8)
endif()
target_link_libraries(POLIKOVS PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
