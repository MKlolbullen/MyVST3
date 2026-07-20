#pragma once

#include "../PluginProcessor.h"
#include "Theme.h"

// Live EQ frequency-response curve (20 Hz .. 20 kHz, ±18 dB).
class EqCurve : public juce::Component
{
public:
    explicit EqCurve (MyVST3Processor& processor) : proc (processor) {}

    void refresh();          // rebuilds the path only when parameters changed
    void paint (juce::Graphics& g) override;
    void resized() override { dirty = true; }

private:
    void rebuildPath();

    MyVST3Processor& proc;
    juce::Path responsePath;
    std::array<float, 12> lastSnapshot {};
    bool dirty = true;
    bool bypassed = false;
};

class EqView : public juce::Component
{
public:
    explicit EqView (MyVST3Processor& processor);

    void update() { curve.refresh(); }
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    EqCurve curve;
    juce::OwnedArray<LabeledKnob> row1, row2;
    juce::ToggleButton bypassButton { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
};

// Static compressor transfer curve (in dB in → dB out) with threshold marker.
class CompCurve : public juce::Component
{
public:
    void set (float newThresholdDb, float newRatio);
    void paint (juce::Graphics& g) override;

private:
    float thresholdDb = -18.0f, ratio = 3.0f;
};

// Downward gain-reduction meter (0 .. 24 dB of reduction).
class GrMeter : public juce::Component
{
public:
    void setGr (float grDb);
    void paint (juce::Graphics& g) override;

private:
    float gr = 0.0f;
};

class CompressorView : public juce::Component
{
public:
    explicit CompressorView (MyVST3Processor& processor);

    void update();
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    MyVST3Processor& proc;
    CompCurve curve;
    GrMeter meter;
    juce::Label grLabel;
    juce::OwnedArray<LabeledKnob> knobs;
    juce::ToggleButton bypassButton { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
};

class ReverbView : public juce::Component
{
public:
    explicit ReverbView (MyVST3Processor& processor);

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    juce::OwnedArray<LabeledKnob> knobs;
    juce::ToggleButton bypassButton { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
};

class MasterView : public juce::Component
{
public:
    explicit MasterView (MyVST3Processor& processor);

    void update();
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    MyVST3Processor& proc;
    juce::OwnedArray<LabeledKnob> knobs;
    LevelMeter inMeter, outMeter;
    juce::ToggleButton limBypassButton { "Limiter Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> limBypassAttachment;
};
