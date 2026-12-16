#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace haze
{
namespace IDs
{
    inline const juce::String time     { "time" };
    inline const juce::String sync     { "sync" };
    inline const juce::String division { "division" };
    inline const juce::String feedback { "feedback" };
    inline const juce::String drive    { "drive" };
    inline const juce::String tone     { "tone" };
    inline const juce::String lowCut   { "lowcut" };
    inline const juce::String wobble   { "wobble" };
    inline const juce::String flutter  { "flutter" };
    inline const juce::String age      { "age" };
    inline const juce::String buckets  { "buckets" };
    inline const juce::String mode     { "mode" };
    inline const juce::String duck     { "duck" };
    inline const juce::String width    { "width" };
    inline const juce::String mix      { "mix" };
    inline const juce::String output   { "output" };
}

struct Division { const char* name; double quarters; };

inline const std::array<Division, 14>& divisions()
{
    static const std::array<Division, 14> d { {
        { "1/32",  0.125 }, { "1/16T", 1.0 / 6.0 }, { "1/16", 0.25 }, { "1/16D", 0.375 },
        { "1/8T",  1.0 / 3.0 }, { "1/8", 0.5 }, { "1/8D", 0.75 }, { "1/4T", 2.0 / 3.0 },
        { "1/4",   1.0 }, { "1/4D", 1.5 }, { "1/2T", 4.0 / 3.0 }, { "1/2", 2.0 },
        { "1/2D",  3.0 }, { "1 bar", 4.0 } } };
    return d;
}

inline juce::StringArray divisionNames()
{
    juce::StringArray s;
    for (auto& d : divisions()) s.add (d.name);
    return s;
}

inline const juce::StringArray& bucketNames()
{
    static const juce::StringArray n { "1024", "2048", "4096", "8192" };
    return n;
}

inline int bucketCount (int index) { return 1024 << juce::jlimit (0, 3, index); }

inline const juce::StringArray& modeNames()
{
    static const juce::StringArray n { "Stereo", "Wide", "Ping-Pong" };
    return n;
}

constexpr float kMinTimeMs = 20.0f, kMaxTimeMs = 2500.0f;

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

} // namespace haze
