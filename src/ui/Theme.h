#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace theme
{
    inline const juce::Colour background { 0xff1b1b22 };
    inline const juce::Colour header     { 0xff14141b };
    inline const juce::Colour panel      { 0xff232330 };
    inline const juce::Colour panelDark  { 0xff1a1a24 };
    inline const juce::Colour outline    { 0xff343442 };
    inline const juce::Colour text       { 0xffe8e8ee };
    inline const juce::Colour dimText    { 0xff9a9aa8 };

    inline const juce::Colour eq     { 0xff4ecdc4 }; // teal
    inline const juce::Colour comp   { 0xffffa94d }; // orange
    inline const juce::Colour rev    { 0xffb197fc }; // purple
    inline const juce::Colour master { 0xff5c9dff }; // blue
    inline const juce::Colour danger { 0xffff6b6b }; // red
}

// Dark theme with arc-style rotary knobs. The value arc takes its colour
// from the slider's rotarySliderFillColourId, so each section can tint
// its knobs with its accent colour.
class StripLookAndFeel : public juce::LookAndFeel_V4
{
public:
    StripLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, theme::background);
        setColour (juce::Label::textColourId, theme::text);
        setColour (juce::Slider::textBoxTextColourId, theme::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::ToggleButton::textColourId, theme::text);
        setColour (juce::ToggleButton::tickColourId, theme::danger);
        setColour (juce::ToggleButton::tickDisabledColourId, theme::dimText);
        setColour (juce::TabbedButtonBar::tabTextColourId, theme::dimText);
        setColour (juce::TabbedButtonBar::frontTextColourId, theme::text);
        setColour (juce::TabbedComponent::backgroundColourId, theme::background);
        setColour (juce::TabbedComponent::outlineColourId, juce::Colours::transparentBlack);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (4.0f);
        auto size   = juce::jmin (bounds.getWidth(), bounds.getHeight());
        auto area   = bounds.withSizeKeepingCentre (size, size);
        auto radius = size * 0.5f - 4.0f;
        auto centre = area.getCentre();
        auto angle  = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
        const juce::PathStrokeType stroke (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                             rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (theme::outline);
        g.strokePath (track, stroke);

        juce::Path value;
        value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                             rotaryStartAngle, angle, true);
        g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId));
        g.strokePath (value, stroke);

        juce::Path pointer;
        pointer.addRoundedRectangle (-1.5f, -radius + 3.0f, 3.0f, radius * 0.4f, 1.5f);
        pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre));
        g.setColour (theme::text);
        g.fillPath (pointer);
    }
};

// Rotary knob + caption, bound to an APVTS parameter.
class LabeledKnob : public juce::Component
{
public:
    LabeledKnob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID,
                 const juce::String& caption, juce::Colour accent)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 68, 16);
        slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
        addAndMakeVisible (slider);

        label.setText (caption, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (juce::FontOptions (12.0f));
        label.setColour (juce::Label::textColourId, theme::dimText);
        addAndMakeVisible (label);

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            apvts, paramID, slider);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        label.setBounds (area.removeFromTop (16));
        slider.setBounds (area);
    }

    juce::Slider slider;

private:
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Simple vertical RMS meter, refreshed by the editor's timer.
class LevelMeter : public juce::Component
{
public:
    void setLevel (float newLevel)
    {
        if (std::abs (newLevel - level) > 0.001f)
        {
            level = newLevel;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();

        g.setColour (theme::panelDark);
        g.fillRoundedRectangle (bounds, 3.0f);

        auto db = juce::Decibels::gainToDecibels (level, -60.0f);
        auto proportion = juce::jlimit (0.0f, 1.0f, juce::jmap (db, -60.0f, 0.0f, 0.0f, 1.0f));

        auto fill = bounds.removeFromBottom (bounds.getHeight() * proportion);
        g.setColour (db > -6.0f ? theme::comp : juce::Colours::limegreen);
        g.fillRoundedRectangle (fill, 3.0f);
    }

private:
    float level = 0.0f;
};
