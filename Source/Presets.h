#pragma once

// Factory presets. Values are in natural units (see Params.cpp); anything a
// preset doesn't list goes to its default.

#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>

namespace haze
{

struct Preset
{
    juce::String name;
    juce::String category;
    std::vector<std::pair<juce::String, float>> values;
};

const std::vector<Preset>& factoryPresets();

/** Every parameter to its default, then the preset's values. */
void applyPreset (juce::AudioProcessorValueTreeState& state, const Preset& preset);

} // namespace haze
