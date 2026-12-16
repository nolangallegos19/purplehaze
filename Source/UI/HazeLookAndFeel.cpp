#include "HazeLookAndFeel.h"

namespace haze::ui
{

HazeLookAndFeel::HazeLookAndFeel()
{
    setColour (juce::Slider::rotarySliderFillColourId, Colours::violet);
    setColour (juce::Slider::textBoxTextColourId, Colours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::textColourId, Colours::text);
    setColour (juce::ComboBox::arrowColourId, Colours::lilac);
    setColour (juce::PopupMenu::backgroundColourId, Colours::panel);
    setColour (juce::PopupMenu::textColourId, Colours::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colours::violet.withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::PopupMenu::headerTextColourId, Colours::lilac);
    setColour (juce::TextButton::textColourOffId, Colours::text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::Label::textColourId, Colours::text);
}

void HazeLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                                        float startAngle, float endAngle, juce::Slider& slider)
{
    const auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (4.0f);
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const float radius = size * 0.5f;
    const float ringW = juce::jmax (3.0f, radius * 0.12f);
    const float arcR = radius - ringW * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    // Track
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff22163a));
    g.strokePath (track, juce::PathStrokeType (ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Value arc with a soft glow
    if (pos > 0.001f)
    {
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (accent.withAlpha (0.07f * (float) (4 - i)));
            g.strokePath (arc, juce::PathStrokeType (ringW + (float) i * 4.0f, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }
        juce::ColourGradient grad (accent.brighter (0.3f), centre.x - radius, centre.y + radius,
                                   Colours::magenta, centre.x + radius, centre.y - radius, false);
        g.setGradientFill (grad);
        g.strokePath (arc, juce::PathStrokeType (ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Body
    const float bodyR = arcR - ringW * 1.1f;
    juce::ColourGradient body (juce::Colour (0xff2e2048), centre.x, centre.y - bodyR,
                               juce::Colour (0xff130b21), centre.x, centre.y + bodyR, false);
    g.setGradientFill (body);
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

    // Pointer
    const float pLen = bodyR * 0.72f;
    juce::Path ptr;
    ptr.addRoundedRectangle (-1.6f, -bodyR + 3.0f, 3.2f, pLen * 0.55f, 1.6f);
    g.setColour (Colours::text);
    g.fillPath (ptr, juce::AffineTransform::rotation (angle).translated (centre));
}

void HazeLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? Colours::violet.withAlpha (0.28f) : Colours::well);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? Colours::violet : Colours::panelEdge.withAlpha (over ? 0.5f : 0.3f));
    g.drawRoundedRectangle (r, 6.0f, 1.2f);

    auto led = r.removeFromLeft (r.getHeight()).reduced (r.getHeight() * 0.34f);
    if (on)
    {
        g.setColour (Colours::magenta.withAlpha (0.35f));
        g.fillEllipse (led.expanded (3.0f));
    }
    g.setColour (on ? Colours::magenta : Colours::textFaint);
    g.fillEllipse (led);

    g.setColour (on ? Colours::text : Colours::textDim);
    g.setFont (font (12.5f, true, 0.06f));
    g.drawText (b.getButtonText(), r.withTrimmedRight (6.0f), juce::Justification::centred);
}

void HazeLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (down ? Colours::violet.withAlpha (0.3f) : (over ? juce::Colour (0xff2a1b44) : Colours::well));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (Colours::panelEdge.withAlpha (0.4f));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

void HazeLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setColour (Colours::lilac);
    g.setFont (font (14.0f, true));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

void HazeLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (1.0f);
    g.setColour (Colours::well);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (box.hasKeyboardFocus (false) ? Colours::violet : Colours::panelEdge.withAlpha (0.45f));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    const float ax = (float) width - 16.0f, ay = (float) height * 0.5f;
    juce::Path arrow;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (Colours::lilac);
    g.fillPath (arrow);
}

void HazeLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 30, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
}

juce::Label* HazeLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (12.5f, true));
    l->setColour (juce::Label::textColourId, Colours::text);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineWhenEditingColourId, Colours::violet);
    l->setColour (juce::TextEditor::backgroundColourId, Colours::well);
    l->setJustificationType (juce::Justification::centred);
    return l;
}

void HazeLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (Colours::panel);
    g.setColour (Colours::panelEdge);
    g.drawRect (0, 0, width, height);
}

} // namespace haze::ui
