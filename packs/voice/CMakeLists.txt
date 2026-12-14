# Voice: Voice to MIDI. Sing, hum or beatbox; it plays notes, drum pads and CC dials.
# Besides the AU and VST3 it builds a standalone app that listens to the Mac's microphone.
tw_pack_version(PACK_VERSION voice)

add_executable(voice_dsp_tests tests/unit.cpp)
target_include_directories(voice_dsp_tests PRIVATE ${TW_CORE_DSP})
add_test(NAME voice COMMAND voice_dsp_tests)

if(NOT TW_BUILD_PLUGINS)
  return()
endif()

tw_plugin(VoiceMidi "Voice to MIDI" Vmid voice-to-midi "Fx;Analyzer" ${PACK_VERSION} MIDI_OUT STANDALONE plugins/voice-to-midi/Plugin.cpp)
