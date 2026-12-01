# Volume 1: Tilt EQ, Color Limiter, Tube Tape, Dual Delay, Drum Gate. All five use the shared table-driven shell.
tw_pack_version(PACK_VERSION volume-1)

add_executable(volume1_dsp_tests tests/unit.cpp)
target_include_directories(volume1_dsp_tests PRIVATE ${TW_CORE_DSP})
add_test(NAME volume-1 COMMAND volume1_dsp_tests)
add_executable(volume1_render tests/render.cpp)
target_include_directories(volume1_render PRIVATE ${TW_CORE_DSP})

if(NOT TW_BUILD_PLUGINS)
  return()
endif()

tw_plugin(Seesaw    "Tilt EQ"       Sesw seesaw     "Fx;EQ"         ${PACK_VERSION} plugins/seesaw/Plugin.cpp)
tw_plugin(Iron      "Color Limiter" Iron iron       "Fx;Dynamics"   ${PACK_VERSION} plugins/iron/Plugin.cpp)
tw_plugin(ValveReel "Tube Tape"     Vlrl valve-reel "Fx;Distortion" ${PACK_VERSION} plugins/valve-reel/Plugin.cpp)
tw_plugin(Throw     "Dual Delay"    Thrw throw      "Fx;Delay"      ${PACK_VERSION} plugins/throw/Plugin.cpp)
tw_plugin(DrumGate  "Drum Gate"     Dgat drum-gate  "Fx;Dynamics"   ${PACK_VERSION} plugins/drum-gate/Plugin.cpp)
