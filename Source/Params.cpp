#include "Params.h"

namespace haze
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using Range = juce::NormalisableRange<float>;

static juce::AudioParameterFloatAttributes pct()
{
    return juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + "%"; })
        .withLabel ("%");
}

static juce::AudioParameterFloatAttributes hz()
{
    return juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int)
        {
            return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz"
                                : juce::String (juce::roundToInt (v)) + " Hz";
        })
        .withLabel ("Hz");
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    const auto pid = [] (const juce::String& id) { return juce::ParameterID { id, 1 }; };

    Range timeRange (kMinTimeMs, kMaxTimeMs);
    timeRange.setSkewForCentre (400.0f);
    l.add (std::make_unique<APF> (pid (IDs::time), "Time", timeRange, 375.0f,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int)
            {
                return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (juce::roundToInt (v)) + " ms";
            })
            .withLabel ("ms")));

    l.add (std::make_unique<APB> (pid (IDs::sync), "Sync", true));
    l.add (std::make_unique<APC> (pid (IDs::division), "Division", divisionNames(), 8)); // 1/4

    l.add (std::make_unique<APF> (pid (IDs::feedback), "Feedback", Range (0.0f, 115.0f, 0.1f), 35.0f, pct()));
    l.add (std::make_unique<APF> (pid (IDs::drive), "Drive", Range (0.0f, 100.0f, 0.1f), 25.0f, pct()));

    Range toneRange (800.0f, 16000.0f);
    toneRange.setSkewForCentre (4000.0f);
    l.add (std::make_unique<APF> (pid (IDs::tone), "Tone", toneRange, 9000.0f, hz()));

    Range cutRange (20.0f, 1000.0f);
    cutRange.setSkewForCentre (180.0f);
    l.add (std::make_unique<APF> (pid (IDs::lowCut), "Low Cut", cutRange, 150.0f, hz()));

    l.add (std::make_unique<APF> (pid (IDs::wobble), "Wobble", Range (0.0f, 100.0f, 0.1f), 20.0f, pct()));
    l.add (std::make_unique<APF> (pid (IDs::flutter), "Flutter", Range (0.0f, 100.0f, 0.1f), 15.0f, pct()));
    l.add (std::make_unique<APF> (pid (IDs::age), "Age", Range (0.0f, 100.0f, 0.1f), 30.0f, pct()));
    l.add (std::make_unique<APC> (pid (IDs::buckets), "Buckets", bucketNames(), 2));
    l.add (std::make_unique<APC> (pid (IDs::mode), "Mode", modeNames(), 1));
    l.add (std::make_unique<APF> (pid (IDs::duck), "Duck", Range (0.0f, 100.0f, 0.1f), 0.0f, pct()));
    l.add (std::make_unique<APF> (pid (IDs::width), "Width", Range (0.0f, 150.0f, 0.1f), 100.0f, pct()));
    l.add (std::make_unique<APF> (pid (IDs::mix), "Mix", Range (0.0f, 100.0f, 0.1f), 30.0f, pct()));
    l.add (std::make_unique<APF> (pid (IDs::output), "Output", Range (-18.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB"; })
            .withLabel ("dB")));
    return l;
}

} // namespace haze
