#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace theme
{
    inline const juce::Colour background { 0xff0c0f16 };
    inline const juce::Colour header     { 0xff090b11 };
    inline const juce::Colour panel      { 0xff10141d };
    inline const juce::Colour panelDark  { 0xff070a10 };
    inline const juce::Colour outline    { 0xff222a37 };
    inline const juce::Colour text       { 0xffe6edf3 };
    inline const juce::Colour dimText    { 0xff8a94a3 };

    inline const juce::Colour eq     { 0xff4fe3a1 }; // mint
    inline const juce::Colour comp   { 0xffff9f43 }; // orange
    inline const juce::Colour rev    { 0xffb197fc }; // purple
    inline const juce::Colour master { 0xff58a6ff }; // blue
    inline const juce::Colour gen    { 0xffe9c46a }; // gold
    inline const juce::Colour danger { 0xffff6b6b }; // red
}

// Dark near-black theme with glossy arc-style rotary knobs and pill-style
// toggle switches. The value arc takes its colour from the slider's
// rotarySliderFillColourId, so each section tints its own controls.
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
        setColour (juce::TabbedButtonBar::tabTextColourId, theme::dimText);
        setColour (juce::TabbedButtonBar::frontTextColourId, theme::text);
        setColour (juce::TabbedComponent::backgroundColourId, theme::background);
        setColour (juce::TabbedComponent::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::backgroundColourId, theme::panelDark);
        setColour (juce::TextEditor::textColourId, theme::text);
        setColour (juce::TextEditor::outlineColourId, theme::outline);
        setColour (juce::TextEditor::focusedOutlineColourId, theme::gen);
        setColour (juce::TextButton::buttonColourId, theme::panelDark);
        setColour (juce::TextButton::textColourOffId, theme::text);
        setColour (juce::ComboBox::backgroundColourId, theme::panelDark);
        setColour (juce::ComboBox::textColourId, theme::text);
        setColour (juce::ComboBox::outlineColourId, theme::outline);
        setColour (juce::ComboBox::arrowColourId, theme::dimText);
        setColour (juce::PopupMenu::backgroundColourId, theme::panel);
        setColour (juce::PopupMenu::textColourId, theme::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::outline);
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
        auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
        const juce::PathStrokeType stroke (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        // Outer arcs: dim track plus glowing value arc.
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                             rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (theme::outline);
        g.strokePath (track, stroke);

        juce::Path value;
        value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                             rotaryStartAngle, angle, true);
        g.setColour (accent.withAlpha (0.25f));
        g.strokePath (value, juce::PathStrokeType (6.5f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (value, stroke);

        // Glossy knob face.
        auto faceRadius = radius - 6.0f;
        if (faceRadius > 4.0f)
        {
            auto face = juce::Rectangle<float> (faceRadius * 2.0f, faceRadius * 2.0f).withCentre (centre);
            juce::ColourGradient gradient (juce::Colour (0xff2a3341), face.getX(), face.getY(),
                                           juce::Colour (0xff121822), face.getRight(), face.getBottom(), false);
            g.setGradientFill (gradient);
            g.fillEllipse (face);
            g.setColour (juce::Colour (0xff3a4454));
            g.drawEllipse (face, 1.0f);

            juce::Path pointer;
            pointer.addRoundedRectangle (-1.5f, -faceRadius + 3.0f, 3.0f, faceRadius * 0.45f, 1.5f);
            pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre));
            g.setColour (theme::text);
            g.fillPath (pointer);
        }
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                           bool /*highlighted*/, bool /*down*/) override
    {
        auto bounds = button.getLocalBounds().toFloat();
        const auto on = button.getToggleState();
        auto accent = on ? theme::danger : theme::dimText;

        // Pill switch on the right, label on the left.
        auto pill = bounds.removeFromRight (32.0f).withSizeKeepingCentre (30.0f, 16.0f);
        g.setColour (on ? theme::danger.withAlpha (0.3f) : theme::panelDark);
        g.fillRoundedRectangle (pill, 8.0f);
        g.setColour (on ? theme::danger : theme::outline);
        g.drawRoundedRectangle (pill, 8.0f, 1.2f);

        auto knob = juce::Rectangle<float> (12.0f, 12.0f)
                        .withCentre ({ on ? pill.getRight() - 8.0f : pill.getX() + 8.0f,
                                       pill.getCentreY() });
        g.setColour (accent);
        g.fillEllipse (knob);

        g.setColour (button.findColour (juce::ToggleButton::textColourId));
        g.setFont (juce::FontOptions (12.5f));
        g.drawText (button.getButtonText(), bounds.withTrimmedRight (4.0f),
                    juce::Justification::centredRight);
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

// Segmented LED-style level meter (green -> orange -> red), fed with a
// linear gain level by the editor's timer.
class LedMeter : public juce::Component
{
public:
    void setLevel (float linearLevel)
    {
        auto db = juce::Decibels::gainToDecibels (linearLevel, -60.0f);
        if (std::abs (db - levelDb) > 0.3f)
        {
            levelDb = db;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        g.setColour (theme::panelDark);
        g.fillRoundedRectangle (bounds, 3.0f);

        constexpr int numSegments = 24;
        auto area = bounds.reduced (3.0f);
        const auto segmentHeight = area.getHeight() / numSegments;

        for (int i = 0; i < numSegments; ++i)
        {
            const auto segmentDb = juce::jmap ((float) i, 0.0f, (float) (numSegments - 1), -48.0f, 0.0f);
            auto segment = juce::Rectangle<float> (area.getX(),
                                                   area.getBottom() - (i + 1) * segmentHeight,
                                                   area.getWidth(), segmentHeight)
                               .reduced (0.5f, segmentHeight * 0.2f);

            auto colour = segmentDb > -6.0f ? theme::danger
                        : segmentDb > -16.0f ? theme::comp
                                             : theme::eq;
            g.setColour (levelDb >= segmentDb ? colour : colour.withAlpha (0.10f));
            g.fillRoundedRectangle (segment, 1.5f);
        }
    }

private:
    float levelDb = -60.0f;
};
