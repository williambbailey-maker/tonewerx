#pragma once

#include "PluginProcessor.h"

/** The pedal window (PedalFace.h) in the shared faceplate frame: presets bar, face, drawer. */
juce::AudioProcessorEditor* createBoosterEditor(BoosterProcessor&);
