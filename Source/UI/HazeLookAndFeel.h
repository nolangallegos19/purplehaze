#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace haze::ui
{

namespace Colours
{
    inline const juce::Colour bgTop     { 0xff120a20 };
    inline const juce::Colour bgBottom  { 0xff07040d };
    inline const juce::Colour panel     { 0xff1b1030 };
    inline const juce::Colour panelEdge { 0x22e6d0ff };
    inline const juce::Colour well      { 0xff0a0614 };
    inline const juce::Colour text      { 0xfff1e8ff };
    inline const juce::Colour textDim   { 0xffa995c9 };
    inline const juce::Colour textFaint { 0xff615079 };
    inline const juce::Colour violet    { 0xffa66bff };
    inline const juce::Colour magenta   { 0xffff5fc8 };
    inline const juce::Colour lilac     { 0xffd7b8ff };
    inline const juce::Colour amber     { 0xffffb86b }; // drive / heat
}

inline juce::Font font (float height, bool bold = false, float tracking = 0.0f)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain).withKerningFactor (tracking));
}

class HazeLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    HazeLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.5f, true); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    juce::Font getPopupMenuFont() override { return font (14.0f); }
};

} // namespace haze::ui
