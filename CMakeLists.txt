# Tonewerx: packs of AU / VST3 plugins built from one shared core.
#
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
#
# packs.json is the single list of packs, versions, plugins and plugin codes; the CI workflow
# reads the same file. JUCE is fetched at configure time: -DTW_JUCE_DIR=/path/to/JUCE uses a
# copy on disk, -DTW_BUILD_PLUGINS=OFF builds just the DSP tests.
cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")

project(Tonewerx LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(TW_BUILD_PLUGINS "Build the AU / VST3 plugins (needs JUCE)" ON)
set(TW_JUCE_DIR "" CACHE PATH "A JUCE checkout to use instead of fetching one")

enable_testing()

set(TW_CORE_DSP ${CMAKE_CURRENT_SOURCE_DIR}/core/dsp)
set(TW_CORE_JUCE ${CMAKE_CURRENT_SOURCE_DIR}/core/juce)

file(READ ${CMAKE_CURRENT_SOURCE_DIR}/packs.json TW_PACKS)
string(JSON TW_MAKER GET "${TW_PACKS}" maker)
string(JSON TW_MAKER_CODE GET "${TW_PACKS}" makerCode)

# tw_pack_version(<out> <pack id>): the pack's version from packs.json.
function(tw_pack_version out id)
  string(JSON count LENGTH "${TW_PACKS}" packs)
  math(EXPR last "${count} - 1")
  foreach(i RANGE ${last})
    string(JSON pid GET "${TW_PACKS}" packs ${i} id)
    if(pid STREQUAL id)
      string(JSON v GET "${TW_PACKS}" packs ${i} version)
      set(${out} ${v} PARENT_SCOPE)
      return()
    endif()
  endforeach()
  message(FATAL_ERROR "packs.json has no pack '${id}'")
endfunction()

if(TW_BUILD_PLUGINS)
  if(TW_JUCE_DIR)
    add_subdirectory(${TW_JUCE_DIR} juce EXCLUDE_FROM_ALL)
  else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
  endif()
  if(APPLE)
    set(TW_FORMATS AU VST3)
  else()
    # Elsewhere the standalone app is only for looking at the window while developing.
    set(TW_FORMATS VST3 Standalone)
  endif()
endif()

# tw_plugin(<target> <product name> <4-char code> <bundle suffix> <VST3 categories> <version> [MIDI_OUT] [STANDALONE] <sources...>)
# One maker for everything, so all plugins group together in hosts. Product names are plain
# words (an ampersand breaks JUCE's VST3 packaging step). Codes are permanent once released.
# MIDI_OUT: the plugin sends MIDI to the host (and the shared virtual port). STANDALONE: also build
# a Mac app that listens to the microphone.
function(tw_plugin target product code bundle categories version)
  cmake_parse_arguments(PARSE_ARGV 6 TW "MIDI_OUT;STANDALONE" "" "")
  set(formats ${TW_FORMATS})
  if(TW_STANDALONE)
    list(APPEND formats Standalone)
    list(REMOVE_DUPLICATES formats)
  endif()
  set(midi_out FALSE)
  if(TW_MIDI_OUT)
    set(midi_out TRUE)
  endif()
  juce_add_plugin(${target}
    PRODUCT_NAME "${product}"
    COMPANY_NAME "${TW_MAKER}"
    BUNDLE_ID "co.dunwell.tonewerx.${bundle}"
    PLUGIN_MANUFACTURER_CODE ${TW_MAKER_CODE}
    PLUGIN_CODE ${code}
    VERSION ${version}
    FORMATS ${formats}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT ${midi_out}
    MICROPHONE_PERMISSION_ENABLED ${TW_STANDALONE}
    MICROPHONE_PERMISSION_TEXT "Listens to your voice to turn it into MIDI."
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES ${categories}
    AU_MAIN_TYPE kAudioUnitType_Effect)
  target_sources(${target} PRIVATE ${TW_UNPARSED_ARGUMENTS})
  target_include_directories(${target} PRIVATE ${TW_CORE_DSP} ${TW_CORE_JUCE} ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(${target} PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_REPORT_APP_USAGE=0)
  target_link_libraries(${target}
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
endfunction()

add_subdirectory(packs/booster)
add_subdirectory(packs/volume-1)
add_subdirectory(packs/voice)
