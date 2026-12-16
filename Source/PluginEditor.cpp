#include "PluginEditor.h"
#include "Presets.h"

namespace haze::ui
{

//==============================================================================
Knob::Knob (const juce::String& name, juce::Colour accent)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 18);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.setMouseDragSensitivity (220);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (slider);

    label.setText (name.toUpperCase(), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, Colours::textDim);
    label.setFont (font (11.5f, true, 0.08f));
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);
}

void Knob::attach (juce::AudioProcessorValueTreeState& state, const juce::String& paramID)
{
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramID, slider);
    if (auto* p = state.getParameter (paramID))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (15));
    slider.setBounds (r);
}

//==============================================================================
ChainDisplay::ChainDisplay (PurpleHazeAudioProcessor& p) : proc (p) {}

void ChainDisplay::tick()
{
    for (size_t i = 0; i < levels.size(); ++i)
    {
        const float v = proc.engine.chainPicture[i].load();
        levels[i] = juce::jmax (v, levels[i] * 0.82f);
    }
    phase += 0.03f + 0.12f * (float) proc.apvts.getRawParameterValue (IDs::wobble)->load() * 0.01f;
    repaint();
}

void ChainDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colours::well);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (Colours::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);

    auto inner = r.reduced (18.0f, 14.0f);
    auto labels = inner.removeFromBottom (18.0f);
    auto top = inner.removeFromTop (18.0f);

    // Readouts
    const double delayMs = proc.engine.currentDelayMs.load();
    const double clock = proc.engine.tickRate.load();
    const int nb = bucketCount ((int) proc.apvts.getRawParameterValue (IDs::buckets)->load());
    const bool sync = proc.apvts.getRawParameterValue (IDs::sync)->load() > 0.5f;
    const int div = (int) proc.apvts.getRawParameterValue (IDs::division)->load();

    g.setFont (font (12.0f, true, 0.08f));
    g.setColour (Colours::textDim);
    juce::String left = juce::String (juce::roundToInt (delayMs)) + " MS";
    if (sync) left << "  /  " << divisions()[(size_t) juce::jlimit (0, 13, div)].name;
    g.drawText (left, top, juce::Justification::centredLeft);
    g.drawText ("CLOCK " + juce::String (clock / 1000.0, clock < 10000.0 ? 2 : 1) + " kHz   |   "
                    + juce::String (nb) + " BUCKETS",
                top, juce::Justification::centredRight);

    // The chain
    const int n = (int) levels.size();
    const float cellW = inner.getWidth() / (float) n;
    const float midY = inner.getCentreY();
    const float wob = (float) proc.apvts.getRawParameterValue (IDs::wobble)->load() * 0.01f;
    const float age = (float) proc.apvts.getRawParameterValue (IDs::age)->load() * 0.01f;

    for (int i = 0; i < n; ++i)
    {
        const float vDb = 20.0f * std::log10 (levels[(size_t) i] + 1.0e-6f);
        const float lvl = juce::jlimit (0.0f, 1.0f, (vDb + 26.0f) / 20.0f);
        const float x = inner.getX() + cellW * ((float) i + 0.5f);
        const float y = midY + std::sin (phase + (float) i * 0.18f) * wob * 6.0f;
        const float h = 8.0f + lvl * (inner.getHeight() - 14.0f);
        const float w = juce::jmax (2.0f, cellW * 0.58f);
        const float fade = 1.0f - 0.35f * (float) i / (float) n * (0.5f + age);
        auto cell = juce::Rectangle<float> (w, h).withCentre ({ x, y });

        const auto col = Colours::violet.interpolatedWith (Colours::magenta, lvl).withMultipliedBrightness (fade);
        if (lvl > 0.05f)
        {
            g.setColour (col.withAlpha (0.18f * lvl));
            g.fillRoundedRectangle (cell.expanded (3.0f, 5.0f), w);
        }
        g.setColour (lvl > 0.02f ? col.withAlpha (0.35f + 0.65f * lvl) : juce::Colour (0xff241838));
        g.fillRoundedRectangle (cell, w * 0.5f);
    }

    g.setFont (font (11.0f, true, 0.1f));
    g.setColour (Colours::textFaint);
    g.drawText ("IN", labels, juce::Justification::centredLeft);
    g.drawText ("OUT", labels, juce::Justification::centredRight);
    const float duckDb = proc.engine.duckDb.load();
    g.drawText (duckDb < -0.5f ? "DUCK " + juce::String (duckDb, 1) + " dB" : juce::String ("BUCKET BRIGADE"),
                labels, juce::Justification::centred);
}

} // namespace haze::ui

//==============================================================================
using namespace haze::ui;

PurpleHazeAudioProcessorEditor::PurpleHazeAudioProcessorEditor (PurpleHazeAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), chain (p)
{
    setLookAndFeel (&lnf);
    auto& s = proc.apvts;

    addAndMakeVisible (chain);

    struct K { Knob* k; const juce::String& id; };
    for (auto [k, id] : std::initializer_list<K> {
             { &time, haze::IDs::time }, { &division, haze::IDs::division }, { &feedback, haze::IDs::feedback },
             { &mix, haze::IDs::mix }, { &drive, haze::IDs::drive }, { &tone, haze::IDs::tone },
             { &lowCut, haze::IDs::lowCut }, { &wobble, haze::IDs::wobble }, { &flutter, haze::IDs::flutter },
             { &age, haze::IDs::age }, { &duck, haze::IDs::duck }, { &width, haze::IDs::width },
             { &output, haze::IDs::output } })
    {
        k->attach (s, id);
        addAndMakeVisible (*k);
    }

    addAndMakeVisible (sync);
    syncAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, haze::IDs::sync, sync);

    mode.addItemList (haze::modeNames(), 1);
    buckets.addItemList (haze::bucketNames(), 1);
    addAndMakeVisible (mode);
    addAndMakeVisible (buckets);
    modeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, haze::IDs::mode, mode);
    bucketsAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, haze::IDs::buckets, buckets);

    for (auto [l, t] : { std::pair<juce::Label*, const char*> { &modeLabel, "MODE" }, { &bucketsLabel, "BUCKETS" } })
    {
        l->setText (t, juce::dontSendNotification);
        l->setFont (font (11.5f, true, 0.08f));
        l->setColour (juce::Label::textColourId, Colours::textDim);
        addAndMakeVisible (*l);
    }

    // Presets, grouped by category.
    {
        juce::String lastCat;
        const auto& presets = haze::factoryPresets();
        for (int i = 0; i < (int) presets.size(); ++i)
        {
            if (presets[(size_t) i].category != lastCat)
            {
                lastCat = presets[(size_t) i].category;
                presetBox.addSectionHeading (lastCat);
            }
            presetBox.addItem (presets[(size_t) i].name, i + 1);
        }
        presetBox.onChange = [this]
        {
            const int idx = presetBox.getSelectedId() - 1;
            if (idx >= 0 && idx != proc.getCurrentProgram())
                proc.setCurrentProgram (idx);
        };
        addAndMakeVisible (presetBox);
        prevPreset.onClick = [this] { stepPreset (-1); };
        nextPreset.onClick = [this] { stepPreset (1); };
        addAndMakeVisible (prevPreset);
        addAndMakeVisible (nextPreset);
        refreshPresetBox();
    }

    setResizable (true, true);
    setResizeLimits (660, 420, 1760, 1120);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (880.0 / 560.0);
    setSize (880, 560);
    startTimerHz (30);
    timerCallback();
}

PurpleHazeAudioProcessorEditor::~PurpleHazeAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PurpleHazeAudioProcessorEditor::refreshPresetBox()
{
    shownPreset = proc.getCurrentProgram();
    presetBox.setSelectedId (shownPreset + 1, juce::dontSendNotification);
}

void PurpleHazeAudioProcessorEditor::stepPreset (int delta)
{
    const int n = proc.getNumPrograms();
    proc.setCurrentProgram ((proc.getCurrentProgram() + delta + n) % n);
    refreshPresetBox();
}

void PurpleHazeAudioProcessorEditor::timerCallback()
{
    const bool synced = proc.apvts.getRawParameterValue (haze::IDs::sync)->load() > 0.5f;
    time.setVisible (! synced);
    division.setVisible (synced);
    if (shownPreset != proc.getCurrentProgram())
        refreshPresetBox();
    chain.tick();
}

void PurpleHazeAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / 880.0f));
    const auto b = juce::Rectangle<float> (880.0f, 560.0f);
    g.setGradientFill (juce::ColourGradient (Colours::bgTop, 0.0f, 0.0f, Colours::bgBottom, 0.0f, b.getHeight(), false));
    g.fillAll();

    // Purple haze in the corner
    g.setGradientFill (juce::ColourGradient (Colours::violet.withAlpha (0.16f), b.getWidth() * 0.2f, 0.0f,
                                             juce::Colours::transparentBlack, b.getWidth() * 0.2f, 320.0f, true));
    g.fillRect (b);

    // Wordmark
    juce::GlyphArrangement ga;
    auto titleArea = juce::Rectangle<float> (22.0f, 14.0f, 360.0f, 32.0f);
    g.setFont (font (27.0f, true, 0.12f));
    juce::Path title;
    ga.addLineOfText (font (27.0f, true, 0.12f), "PURPLE HAZE", titleArea.getX(), titleArea.getBottom() - 6.0f);
    ga.createPath (title);
    g.setGradientFill (juce::ColourGradient (Colours::lilac, titleArea.getX(), 0.0f,
                                             Colours::magenta, titleArea.getX() + 220.0f, 0.0f, false));
    g.fillPath (title);
    g.setColour (Colours::textFaint);
    g.setFont (font (11.0f, true, 0.14f));
    g.drawText ("BUCKET-BRIGADE DELAY  /  CIRCUIT MODEL", 24, 44, 360, 14, juce::Justification::centredLeft);

    // Panels
    auto panel = [&g] (juce::Rectangle<int> r)
    {
        g.setColour (Colours::panel.withAlpha (0.7f));
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (Colours::panelEdge);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
    };
    panel ({ 20, 262, 840, 160 });
    panel ({ 20, 432, 840, 112 });

    g.setColour (Colours::textFaint);
    g.setFont (font (10.5f, true, 0.12f));
    g.drawText ("NOLAN AUDIO", 880 - 140, 50, 120, 14, juce::Justification::centredRight);
}

void PurpleHazeAudioProcessorEditor::resized()
{
    // Header
    auto header = juce::Rectangle<int> (880 - 360, 18, 340, 30);
    nextPreset.setBounds (header.removeFromRight (30));
    header.removeFromRight (4);
    prevPreset.setBounds (header.removeFromLeft (30));
    header.removeFromLeft (4);
    presetBox.setBounds (header);

    chain.setBounds (20, 70, 840, 180);

    // Big row
    auto big = juce::Rectangle<int> (30, 270, 820, 145);
    auto bigKnob = [] (juce::Rectangle<int>& row, int w) { return row.removeFromLeft (w).reduced (6, 0); };
    auto tArea = bigKnob (big, 150);
    time.setBounds (tArea);
    division.setBounds (tArea);
    feedback.setBounds (bigKnob (big, 150));
    mix.setBounds (bigKnob (big, 150));
    drive.setBounds (bigKnob (big, 150));

    auto col = big.reduced (16, 14);
    sync.setBounds (col.removeFromTop (30));
    col.removeFromTop (8);
    auto row1 = col.removeFromTop (28);
    modeLabel.setBounds (row1.removeFromLeft (70));
    mode.setBounds (row1);
    col.removeFromTop (8);
    auto row2 = col.removeFromTop (28);
    bucketsLabel.setBounds (row2.removeFromLeft (70));
    buckets.setBounds (row2);

    // Small row
    auto small = juce::Rectangle<int> (30, 440, 820, 98);
    const int w = small.getWidth() / 8;
    for (auto* k : { &tone, &lowCut, &wobble, &flutter, &age, &duck, &width, &output })
        k->setBounds (small.removeFromLeft (w).reduced (8, 0));

    // Everything is laid out at 880x560 and scaled to the window.
    const auto t = juce::AffineTransform::scale ((float) getWidth() / 880.0f);
    for (auto* c : getChildren())
        c->setTransform (t);
}
