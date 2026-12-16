#include "Presets.h"
#include "Params.h"

namespace haze
{

// Division index: 0 1/32, 1 1/16T, 2 1/16, 3 1/16D, 4 1/8T, 5 1/8, 6 1/8D,
//                 7 1/4T, 8 1/4, 9 1/4D, 10 1/2T, 11 1/2, 12 1/2D, 13 1 bar
// Buckets index:  0 1024, 1 2048, 2 4096, 3 8192
// Mode index:     0 Stereo, 1 Wide, 2 Ping-Pong
const std::vector<Preset>& factoryPresets()
{
    using namespace IDs;
    static const std::vector<Preset> presets {
        { "Init", "Init", {} },

        // ---- Vocal throws
        { "Purple Throw", "Vocal", { { sync, 1 }, { division, 8 }, { feedback, 42 }, { drive, 30 }, { tone, 6500 },
            { lowCut, 220 }, { wobble, 22 }, { flutter, 15 }, { age, 30 }, { mode, 2 }, { duck, 60 }, { mix, 34 } } },
        { "Dotted Smoke", "Vocal", { { sync, 1 }, { division, 6 }, { feedback, 48 }, { drive, 25 }, { tone, 5200 },
            { lowCut, 250 }, { wobble, 28 }, { flutter, 18 }, { age, 35 }, { mode, 1 }, { duck, 50 }, { mix, 30 } } },
        { "Ad-Lib Bounce", "Vocal", { { sync, 1 }, { division, 5 }, { feedback, 34 }, { drive, 20 }, { tone, 7500 },
            { lowCut, 300 }, { wobble, 15 }, { flutter, 12 }, { age, 20 }, { mode, 2 }, { duck, 35 }, { mix, 38 } } },
        { "Hook Halo", "Vocal", { { sync, 1 }, { division, 9 }, { feedback, 55 }, { drive, 18 }, { tone, 4800 },
            { lowCut, 280 }, { wobble, 30 }, { flutter, 14 }, { age, 30 }, { buckets, 3 }, { mode, 1 }, { duck, 55 },
            { width, 130 }, { mix, 32 } } },
        { "Dark Room", "Vocal", { { sync, 1 }, { division, 11 }, { feedback, 58 }, { drive, 35 }, { tone, 2400 },
            { lowCut, 200 }, { wobble, 25 }, { flutter, 20 }, { age, 45 }, { mode, 1 }, { duck, 45 }, { mix, 30 } } },
        { "Rap Slap", "Vocal", { { sync, 0 }, { time, 95 }, { feedback, 12 }, { drive, 45 }, { tone, 6000 },
            { lowCut, 180 }, { wobble, 8 }, { flutter, 10 }, { age, 25 }, { buckets, 1 }, { mode, 0 }, { mix, 24 } } },
        { "Doubler", "Vocal", { { sync, 0 }, { time, 32 }, { feedback, 0 }, { drive, 15 }, { tone, 9000 },
            { lowCut, 150 }, { wobble, 35 }, { flutter, 20 }, { age, 10 }, { buckets, 1 }, { mode, 1 }, { width, 150 },
            { mix, 40 } } },
        { "Triplet Drip", "Vocal", { { sync, 1 }, { division, 4 }, { feedback, 40 }, { drive, 22 }, { tone, 5800 },
            { lowCut, 350 }, { wobble, 18 }, { flutter, 14 }, { age, 30 }, { mode, 2 }, { duck, 45 }, { mix, 33 } } },
        { "Last Word", "Vocal", { { sync, 1 }, { division, 8 }, { feedback, 62 }, { drive, 28 }, { tone, 4200 },
            { lowCut, 320 }, { wobble, 20 }, { flutter, 16 }, { age, 35 }, { mode, 1 }, { duck, 85 }, { mix, 42 } } },

        // ---- Lo-fi
        { "Cassette Ghost", "Lo-Fi", { { sync, 1 }, { division, 8 }, { feedback, 45 }, { drive, 50 }, { tone, 3800 },
            { lowCut, 250 }, { wobble, 60 }, { flutter, 50 }, { age, 75 }, { buckets, 0 }, { mode, 1 }, { duck, 30 },
            { mix, 35 } } },
        { "Broken Walkman", "Lo-Fi", { { sync, 1 }, { division, 6 }, { feedback, 52 }, { drive, 65 }, { tone, 2800 },
            { lowCut, 400 }, { wobble, 75 }, { flutter, 70 }, { age, 90 }, { buckets, 0 }, { mode, 0 }, { mix, 38 } } },
        { "Warped Memory", "Lo-Fi", { { sync, 1 }, { division, 11 }, { feedback, 60 }, { drive, 30 }, { tone, 3500 },
            { lowCut, 220 }, { wobble, 100 }, { flutter, 30 }, { age, 60 }, { buckets, 1 }, { mode, 1 }, { duck, 40 },
            { mix, 36 } } },
        { "Underwater", "Lo-Fi", { { sync, 1 }, { division, 9 }, { feedback, 50 }, { drive, 20 }, { tone, 1200 },
            { lowCut, 120 }, { wobble, 55 }, { flutter, 25 }, { age, 55 }, { mode, 1 }, { mix, 40 } } },
        { "Hot Chip", "Lo-Fi", { { sync, 1 }, { division, 5 }, { feedback, 45 }, { drive, 100 }, { tone, 4500 },
            { lowCut, 300 }, { wobble, 20 }, { flutter, 20 }, { age, 50 }, { buckets, 1 }, { mode, 2 }, { mix, 30 } } },

        // ---- Ambient
        { "Nebula Wash", "Ambient", { { sync, 1 }, { division, 12 }, { feedback, 82 }, { drive, 15 }, { tone, 4000 },
            { lowCut, 300 }, { wobble, 40 }, { flutter, 15 }, { age, 35 }, { buckets, 3 }, { mode, 1 }, { duck, 50 },
            { width, 140 }, { mix, 40 } } },
        { "Endless Haze", "Ambient", { { sync, 1 }, { division, 11 }, { feedback, 98 }, { drive, 20 }, { tone, 3200 },
            { lowCut, 350 }, { wobble, 45 }, { flutter, 20 }, { age, 40 }, { mode, 2 }, { duck, 60 }, { mix, 35 } } },
        { "Cloud Bounce", "Ambient", { { sync, 1 }, { division, 10 }, { feedback, 70 }, { drive, 10 }, { tone, 5500 },
            { lowCut, 400 }, { wobble, 30 }, { flutter, 10 }, { age, 20 }, { buckets, 3 }, { mode, 2 }, { duck, 40 },
            { width, 120 }, { mix, 38 } } },
        { "Violet Fog", "Ambient", { { sync, 1 }, { division, 13 }, { feedback, 75 }, { drive, 25 }, { tone, 2200 },
            { lowCut, 180 }, { wobble, 50 }, { flutter, 25 }, { age, 50 }, { mode, 1 }, { duck, 70 }, { width, 150 },
            { mix, 45 } } },

        // ---- Creative / FX
        { "Self-Oscillate", "FX", { { sync, 1 }, { division, 8 }, { feedback, 112 }, { drive, 40 }, { tone, 4500 },
            { lowCut, 250 }, { wobble, 30 }, { flutter, 20 }, { age, 40 }, { mode, 1 }, { mix, 30 }, { output, -3 } } },
        { "Siren Swell", "FX", { { sync, 1 }, { division, 5 }, { feedback, 106 }, { drive, 55 }, { tone, 6000 },
            { lowCut, 500 }, { wobble, 15 }, { flutter, 10 }, { age, 30 }, { buckets, 1 }, { mode, 2 }, { mix, 28 },
            { output, -3 } } },
        { "Stutter 32", "FX", { { sync, 1 }, { division, 0 }, { feedback, 72 }, { drive, 35 }, { tone, 7000 },
            { lowCut, 300 }, { wobble, 5 }, { flutter, 5 }, { age, 20 }, { buckets, 1 }, { mode, 0 }, { mix, 30 } } },
        { "Metal Pipe", "FX", { { sync, 0 }, { time, 22 }, { feedback, 85 }, { drive, 30 }, { tone, 9000 },
            { lowCut, 400 }, { wobble, 3 }, { flutter, 3 }, { age, 15 }, { buckets, 0 }, { mode, 0 }, { mix, 28 } } },
        { "Tape Stop Throw", "FX", { { sync, 1 }, { division, 9 }, { feedback, 50 }, { drive, 30 }, { tone, 5000 },
            { lowCut, 250 }, { wobble, 100 }, { flutter, 60 }, { age, 55 }, { buckets, 0 }, { mode, 2 }, { duck, 40 },
            { mix, 34 } } },

        // ---- Clean
        { "Clean Hi-Fi", "Clean", { { sync, 1 }, { division, 8 }, { feedback, 35 }, { drive, 0 }, { tone, 14000 },
            { lowCut, 100 }, { wobble, 0 }, { flutter, 0 }, { age, 0 }, { buckets, 3 }, { mode, 1 }, { mix, 30 } } },
        { "Soft Quarter", "Clean", { { sync, 1 }, { division, 8 }, { feedback, 30 }, { drive, 10 }, { tone, 8000 },
            { lowCut, 200 }, { wobble, 8 }, { flutter, 6 }, { age, 10 }, { buckets, 3 }, { mode, 2 }, { duck, 40 },
            { mix, 28 } } },
    };
    return presets;
}

void applyPreset (juce::AudioProcessorValueTreeState& state, const Preset& preset)
{
    for (auto* p : state.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());

    for (const auto& [id, value] : preset.values)
        if (auto* rp = state.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

} // namespace haze
