#include "PluginEditor.h"

void LevelMeter::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (bounds, 3.0f);

    // Map RMS to dB so the meter feels natural.
    auto db = juce::Decibels::gainToDecibels (level, -60.0f);
    auto proportion = juce::jmap (db, -60.0f, 0.0f, 0.0f, 1.0f);
    proportion = juce::jlimit (0.0f, 1.0f, proportion);

    auto fill = bounds.removeFromBottom (bounds.getHeight() * proportion);
    g.setColour (db > -6.0f ? juce::Colours::orange : juce::Colours::limegreen);
    g.fillRoundedRectangle (fill, 3.0f);
}

MainView::MainView (MyVST3Processor& processor)
    : proc (processor),
      gainAttachment (proc.apvts, ParamIDs::gain, gainSlider),
      bypassAttachment (proc.apvts, ParamIDs::bypass, bypassButton)
{
    gainSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    gainSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 22);
    gainSlider.setTextValueSuffix (" dB");
    addAndMakeVisible (gainSlider);

    gainLabel.setText ("Gain", juce::dontSendNotification);
    gainLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (gainLabel);

    addAndMakeVisible (bypassButton);
    addAndMakeVisible (meter);
}

void MainView::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff2a2a35));

    auto header = getLocalBounds().removeFromTop (36).toFloat();
    g.setColour (juce::Colour (0xff1c1c24));
    g.fillRect (header);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("MyVST3", header.reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

void MainView::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (36); // header
    area.reduce (16, 16);

    meter.setBounds (area.removeFromRight (28));
    area.removeFromRight (12);

    bypassButton.setBounds (area.removeFromBottom (28));
    gainLabel.setBounds (area.removeFromTop (24));
    gainSlider.setBounds (area.reduced (10));
}

MyVST3Editor::MyVST3Editor (MyVST3Processor& processor)
    : AudioProcessorEditor (processor),
      proc (processor),
      mainView (processor)
{
    addAndMakeVisible (mainView);

    setResizable (true, true);
    setResizeLimits (260, 220, 800, 600);
    setSize (320, 280);

    startTimerHz (30);
}

void MyVST3Editor::resized()
{
    mainView.setBounds (getLocalBounds());
}

void MyVST3Editor::timerCallback()
{
    mainView.updateMeter (proc.getRmsLevel());
}
