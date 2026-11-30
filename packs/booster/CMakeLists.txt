# Booster: Loop Lab's track effect as a plugin. It has its own processor and window in src/;
# the DSP in dsp/ is plain C++ with no dependencies.
tw_pack_version(PACK_VERSION booster)

add_executable(booster_dsp_tests tests/unit.cpp)
add_test(NAME booster COMMAND booster_dsp_tests)
add_executable(booster_render tests/render.cpp)

if(NOT TW_BUILD_PLUGINS)
  return()
endif()

tw_plugin(LoopLabBooster "Loop Lab Booster" Lbst booster "Fx;Dynamics" ${PACK_VERSION}
  src/PluginProcessor.cpp src/PluginEditor.cpp)
