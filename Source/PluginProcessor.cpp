#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

PurpleHazeAudioProcessor::PurpleHazeAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PurpleHaze", haze::createParameterLayout())
{
}

bool PurpleHazeAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void PurpleHazeAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlock = juce::jmax (32, samplesPerBlock);
    engine.prepare (sampleRate, maxBlock);
    monoScratch.assign ((size_t) maxBlock, 0.0f);
    pushSettings();
    setLatencySamples (0);
}

double PurpleHazeAudioProcessor::resolveDelayMs() const
{
    const bool sync = apvts.getRawParameterValue (haze::IDs::sync)->load() > 0.5f;
    if (sync)
    {
        const int idx = juce::jlimit (0, (int) haze::divisions().size() - 1,
                                      (int) apvts.getRawParameterValue (haze::IDs::division)->load());
        const double bpm = juce::jlimit (20.0, 400.0, hostBpm.load());
        return juce::jlimit ((double) haze::kMinTimeMs, (double) haze::kMaxTimeMs,
                             60000.0 / bpm * haze::divisions()[(size_t) idx].quarters);
    }
    return apvts.getRawParameterValue (haze::IDs::time)->load();
}

void PurpleHazeAudioProcessor::pushSettings()
{
    haze::EngineSettings s;
    s.delayMs  = resolveDelayMs();
    s.feedback = raw (haze::IDs::feedback)->load() * 0.01;
    s.drive    = raw (haze::IDs::drive)->load() * 0.01;
    s.toneHz   = raw (haze::IDs::tone)->load();
    s.lowCutHz = raw (haze::IDs::lowCut)->load();
    s.wobble   = raw (haze::IDs::wobble)->load() * 0.01;
    s.flutter  = raw (haze::IDs::flutter)->load() * 0.01;
    s.age      = raw (haze::IDs::age)->load() * 0.01;
    s.buckets  = haze::bucketCount ((int) raw (haze::IDs::buckets)->load());
    s.mode     = (int) raw (haze::IDs::mode)->load();
    s.duck     = raw (haze::IDs::duck)->load() * 0.01;
    s.width    = raw (haze::IDs::width)->load() * 0.01;
    s.mix      = raw (haze::IDs::mix)->load() * 0.01;
    s.outputDb = raw (haze::IDs::output)->load();
    engine.setSettings (s);
}

void PurpleHazeAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                if (*bpm > 1.0)
                    hostBpm.store (*bpm);

    pushSettings();

    const int numIn = getTotalNumInputChannels();
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 1 || n == 0)
        return;

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    // Mono input into a stereo output: copy so both chips get the signal.
    if (r != nullptr && numIn < 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);

    inputLevel.store (juce::jmax (inputLevel.load() * 0.8f, buffer.getMagnitude (0, n)));

    for (int pos = 0; pos < n; pos += maxBlock)
    {
        const int len = juce::jmin (maxBlock, n - pos);
        if (r != nullptr)
        {
            engine.process (l + pos, r + pos, len);
        }
        else
        {
            // Mono output: run a scratch right channel and fold down.
            float* s = monoScratch.data();
            std::copy (l + pos, l + pos + len, s);
            engine.process (l + pos, s, len);
            for (int i = 0; i < len; ++i)
                l[pos + i] = 0.5f * (l[pos + i] + s[i]);
        }
    }

    outputLevel.store (juce::jmax (outputLevel.load() * 0.8f, buffer.getMagnitude (0, n)));
}

int PurpleHazeAudioProcessor::getNumPrograms() { return (int) haze::factoryPresets().size(); }

const juce::String PurpleHazeAudioProcessor::getProgramName (int index)
{
    const auto& p = haze::factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? p[(size_t) index].name : juce::String();
}

void PurpleHazeAudioProcessor::setCurrentProgram (int index)
{
    const auto& p = haze::factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) p.size()))
        return;
    currentPreset.store (index);
    haze::applyPreset (apvts, p[(size_t) index]);
}

void PurpleHazeAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PurpleHazeAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentPreset.store ((int) tree.getProperty ("preset", 0));
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* PurpleHazeAudioProcessor::createEditor()
{
    return new PurpleHazeAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PurpleHazeAudioProcessor();
}
