#include "PluginEditor.h"

#include "PedalFace.h"

juce::AudioProcessorEditor* createBoosterEditor(BoosterProcessor& p) {
  ppj::FaceHost host;
  host.processor = &p;
  host.state = &p.state;
  host.productName = "Loop Lab Booster";
  for (int i = 0; i < looplab::kPresetCount; ++i) host.presetNames.add(juce::String(juce::CharPointer_UTF8(looplab::kPresets[i].name)));
  host.currentPreset = [&p] { return p.matchingPreset(); };
  host.loadPreset = [&p](int i) { p.loadPreset(i); };
  host.level = [&p] { return p.takeLevel(); };
  host.bypassId = "bypass";
  return new ppj::FaceEditor(host, [](ppj::FaceHost& h) { return std::make_unique<PedalFace>(h); });
}
