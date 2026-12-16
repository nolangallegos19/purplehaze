#pragma once

#include <atomic>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/HazeEngine.h"
#include "Params.h"

class PurpleHazeAudioProcessor final : public juce::AudioProcessor
{
public:
    PurpleHazeAudioProcessor();
    ~PurpleHazeAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Delay time in ms the engine is aiming for (resolves tempo sync). */
    double resolveDelayMs() const;

    juce::AudioProcessorValueTreeState apvts;
    haze::HazeEngine engine;
    std::atomic<int> currentPreset { 0 };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<float> inputLevel { 0.0f }, outputLevel { 0.0f };

private:
    void pushSettings();
    std::atomic<float>* raw (const juce::String& id) { return apvts.getRawParameterValue (id); }

    int maxBlock = 512;
    std::vector<float> monoScratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PurpleHazeAudioProcessor)
};
