#pragma once

#include "PluginProcessor.h"

// Simple vertical RMS meter, refreshed by the editor's timer.
class LevelMeter : public juce::Component
{
public:
    void setLevel (float newLevel) { level = newLevel; repaint(); }
    void paint (juce::Graphics& g) override;

private:
    float level = 0.0f;
};

// The "main view" of the plugin. The editor only owns and resizes this,
// so adding more views later (tabs, settings page, ...) stays trivial.
class MainView : public juce::Component
{
public:
    explicit MainView (MyVST3Processor& processor);

    void paint (juce::Graphics& g) override;
    void resized() override;

    void updateMeter (float rms) { meter.setLevel (rms); }

private:
    MyVST3Processor& proc;

    juce::Slider gainSlider;
    juce::Label gainLabel;
    juce::ToggleButton bypassButton { "Bypass" };
    LevelMeter meter;

    juce::AudioProcessorValueTreeState::SliderAttachment gainAttachment;
    juce::AudioProcessorValueTreeState::ButtonAttachment bypassAttachment;
};

class MyVST3Editor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    explicit MyVST3Editor (MyVST3Processor& processor);

    void resized() override;

private:
    void timerCallback() override;

    MyVST3Processor& proc;
    MainView mainView;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MyVST3Editor)
};
