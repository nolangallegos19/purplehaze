#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/HazeLookAndFeel.h"

namespace haze::ui
{

/** Rotary knob with its name above and value below. */
class Knob final : public juce::Component
{
public:
    explicit Knob (const juce::String& name, juce::Colour accent = Colours::violet);
    void attach (juce::AudioProcessorValueTreeState&, const juce::String& paramID);
    void resized() override;

    juce::Slider slider;
    juce::Label label;

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

/** Live picture of the bucket chain: each capsule is a slice of the BBD's
    buckets, newest on the left, lit by the charge it's holding. */
class ChainDisplay final : public juce::Component
{
public:
    explicit ChainDisplay (PurpleHazeAudioProcessor&);
    void paint (juce::Graphics&) override;
    void tick();

private:
    PurpleHazeAudioProcessor& proc;
    std::array<float, HazeEngine::snapshotBins> levels {};
    float phase = 0.0f;
};

} // namespace haze::ui

class PurpleHazeAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                             private juce::Timer
{
public:
    explicit PurpleHazeAudioProcessorEditor (PurpleHazeAudioProcessor&);
    ~PurpleHazeAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetBox();
    void stepPreset (int delta);

    PurpleHazeAudioProcessor& proc;
    haze::ui::HazeLookAndFeel lnf;

    haze::ui::ChainDisplay chain;
    haze::ui::Knob time { "Time" }, division { "Time" }, feedback { "Feedback", haze::ui::Colours::magenta },
                   mix { "Mix", haze::ui::Colours::lilac }, drive { "Drive", haze::ui::Colours::amber };
    haze::ui::Knob tone { "Tone" }, lowCut { "Low Cut" }, wobble { "Wobble" }, flutter { "Flutter" },
                   age { "Age" }, duck { "Duck" }, width { "Width" }, output { "Output" };

    juce::ToggleButton sync { "SYNC" };
    juce::ComboBox mode, buckets, presetBox;
    juce::TextButton prevPreset { "<" }, nextPreset { ">" };
    juce::Label modeLabel, bucketsLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttach, bucketsAttach;

    juce::String readout;
    int shownPreset = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PurpleHazeAudioProcessorEditor)
};
