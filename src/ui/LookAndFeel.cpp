#include "LookAndFeel.h"

#include "Theme.h"

namespace cv
{
ChordViewLookAndFeel::ChordViewLookAndFeel()
{
    setColourScheme ({ theme::background, theme::raised, theme::raised, theme::outline, theme::text, theme::accent,
                       theme::background, theme::accent, theme::text });

    setColour (juce::ResizableWindow::backgroundColourId, theme::background);
    setColour (juce::TextButton::buttonColourId, theme::raised);
    setColour (juce::TextButton::buttonOnColourId, theme::accent.withAlpha (0.25f));
    setColour (juce::TextButton::textColourOffId, theme::text);
    setColour (juce::TextButton::textColourOnId, theme::accent);
    setColour (juce::ToggleButton::textColourId, theme::text);
    setColour (juce::ToggleButton::tickColourId, theme::accent);
    setColour (juce::ComboBox::backgroundColourId, theme::raised);
    setColour (juce::ComboBox::textColourId, theme::text);
    setColour (juce::ComboBox::outlineColourId, theme::outline);
    setColour (juce::ComboBox::arrowColourId, theme::textDim);
    setColour (juce::PopupMenu::backgroundColourId, theme::raised);
    setColour (juce::PopupMenu::textColourId, theme::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent.withAlpha (0.2f));
    setColour (juce::PopupMenu::highlightedTextColourId, theme::text);
    setColour (juce::Label::textColourId, theme::text);
    setColour (juce::Slider::backgroundColourId, theme::raised);
    setColour (juce::Slider::trackColourId, theme::accent);
    setColour (juce::Slider::thumbColourId, theme::text);
    setColour (juce::Slider::textBoxTextColourId, theme::text);
    setColour (juce::Slider::textBoxBackgroundColourId, theme::raised);
    setColour (juce::Slider::textBoxOutlineColourId, theme::outline);
    setColour (juce::TooltipWindow::backgroundColourId, theme::raised);
    setColour (juce::TooltipWindow::textColourId, theme::text);
    setColour (juce::TooltipWindow::outlineColourId, theme::outline);
}

juce::Font ChordViewLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return theme::font (juce::jmin (14.0f, (float) buttonHeight * 0.55f));
}

void ChordViewLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                                 bool highlighted, bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = button.getToggleState();

    auto fill = on ? theme::accent.withAlpha (0.18f) : theme::raised;

    if (highlighted)
        fill = fill.brighter (0.08f);

    if (down)
        fill = fill.brighter (0.15f);

    g.setColour (fill);
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (on ? theme::accent.withAlpha (0.7f) : theme::outline);
    g.drawRoundedRectangle (bounds, 6.0f, 1.0f);
}

void ChordViewLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool highlighted, bool)
{
    // A small switch followed by the label
    const auto bounds = button.getLocalBounds().toFloat();
    const float h = juce::jmin (16.0f, bounds.getHeight() - 4.0f);
    const auto track = juce::Rectangle<float> (bounds.getX() + 2.0f, bounds.getCentreY() - h * 0.5f, h * 1.8f, h);
    const bool on = button.getToggleState();

    g.setColour (on ? theme::accent.withAlpha (highlighted ? 0.85f : 0.7f) : (highlighted ? theme::raisedHover : theme::raised));
    g.fillRoundedRectangle (track, h * 0.5f);
    g.setColour (on ? theme::accent : theme::outline);
    g.drawRoundedRectangle (track, h * 0.5f, 1.0f);

    const float knob = h - 4.0f;
    const float knobX = on ? track.getRight() - knob - 2.0f : track.getX() + 2.0f;
    g.setColour (on ? theme::background : theme::textDim);
    g.fillEllipse (knobX, track.getY() + 2.0f, knob, knob);

    g.setColour (button.isEnabled() ? theme::text : theme::textFaint);
    g.setFont (theme::font (14.0f));
    g.drawText (button.getButtonText(), bounds.withLeft (track.getRight() + 8.0f), juce::Justification::centredLeft, true);
}

void ChordViewLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
    g.setColour (box.isMouseOver (true) ? theme::raisedHover : theme::raised);
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (box.hasKeyboardFocus (true) ? theme::accent.withAlpha (0.6f) : theme::outline);
    g.drawRoundedRectangle (bounds, 6.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) width - 15.0f, ay = (float) height * 0.5f;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.5f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (theme::textDim);
    g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font ChordViewLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return theme::font (juce::jmin (14.0f, (float) box.getHeight() * 0.55f));
}

void ChordViewLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (4, 1, box.getWidth() - 26, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

juce::Font ChordViewLookAndFeel::getPopupMenuFont()
{
    return theme::font (14.0f);
}

void ChordViewLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (theme::raised);
    g.setColour (theme::outline);
    g.drawRect (0, 0, width, height);
}

juce::Font ChordViewLookAndFeel::getLabelFont (juce::Label& label)
{
    return theme::font (juce::jmin (14.0f, (float) label.getHeight() * 0.7f));
}

void ChordViewLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                             float, float, juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
        return;
    }

    const float cy = (float) y + (float) height * 0.5f;
    const auto track = juce::Rectangle<float> ((float) x, cy - 2.0f, (float) width, 4.0f);
    g.setColour (theme::raised.brighter (0.1f));
    g.fillRoundedRectangle (track, 2.0f);
    g.setColour (slider.isEnabled() ? theme::accent : theme::textFaint);
    g.fillRoundedRectangle (track.withRight (sliderPos), 2.0f);
    g.setColour (theme::text);
    g.fillEllipse (sliderPos - 6.0f, cy - 6.0f, 12.0f, 12.0f);
}

juce::Label* ChordViewLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox (slider);
    label->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    label->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    label->setFont (theme::font (13.0f));
    return label;
}

void ChordViewLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    g.setColour (theme::raised);
    g.fillRoundedRectangle (0.0f, 0.0f, (float) width, (float) height, 5.0f);
    g.setColour (theme::outline);
    g.drawRoundedRectangle (0.5f, 0.5f, (float) width - 1.0f, (float) height - 1.0f, 5.0f, 1.0f);
    g.setColour (theme::text);
    g.setFont (theme::font (13.0f));
    g.drawFittedText (text, juce::Rectangle<int> (width, height).reduced (8, 4), juce::Justification::centredLeft, 4);
}

juce::Rectangle<int> ChordViewLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                                             juce::Rectangle<int> parentArea)
{
    const auto f = theme::font (13.0f);
    const int w = juce::jmin (320, (int) theme::textWidth (f, tipText) + 18);
    const int lines = juce::jmax (1, (int) std::ceil (theme::textWidth (f, tipText) / 300.0f));
    const int h = 10 + lines * 17;
    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6, w, h)
        .constrainedWithin (parentArea);
}
} // namespace cv
