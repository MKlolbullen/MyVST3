#pragma once

#include "GenView.h"   // MidiDragSource
#include "../PluginProcessor.h"

struct TapArticulation
{
    const char* name;
    int pitch;   // GM drum map
};

// Drum-grid display of the tapped pattern: one row per articulation,
// columns are beats, hits are blocks colored by row.
class TapPatternView : public juce::Component
{
public:
    void setPattern (const std::vector<GeneratedNote>* notes, double beats, int armedPitch);
    void paint (juce::Graphics& g) override;

private:
    const std::vector<GeneratedNote>* pattern = nullptr;
    double patternBeats = 8.0;
    int armed = 36;
};

// Superior-Drummer-style tap input: arm an articulation (click a pad or
// press its number key), hit Record - a click counts you in and any layers
// you already tapped play back - then tap the pattern with the pad or the
// spacebar. Taps are quantized onto the grid. Layer by layer a groove
// builds up, exports as a channel-10 .mid, and can be expanded by the AI.
class TapView : public juce::Component,
                private juce::Timer
{
public:
    explicit TapView (MyVST3Processor& processor);
    ~TapView() override;

    bool keyPressed (const juce::KeyPress& key) override;
    void visibilityChanged() override;
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;

    void armPad (int index);
    void padHit (int index);
    void toggleRecording();
    void finalizeRecording();
    void playPattern();
    void clearArmed();
    void clearAll();
    void expandPattern();
    void patternChanged();   // refresh display + rewrite the drag file

    double currentBpm() const;
    double quantizeStep() const;
    juce::AudioBuffer<float> renderLoopAudio (bool withClick, int countInBars) const;
    static void synthHit (juce::AudioBuffer<float>& buffer, int startSample,
                          int pitch, float velocity01, juce::Random& rng);
    void setStatus (const juce::String& text, juce::Colour colour);

    static juce::File libraryDirectory();

    MyVST3Processor& proc;
    juce::PropertiesFile settings;
    MidiGenerator generator;

    juce::OwnedArray<juce::TextButton> pads;
    int armedPad = 0;

    juce::Label bpmLabel, hintLabel, statusLabel;
    juce::TextEditor bpmEditor;
    juce::ComboBox barsBox, quantizeBox;
    juce::TextButton recordButton { "Record" }, playButton { "Play" },
                     clearButton { "Clear pad" }, clearAllButton { "Clear all" },
                     expandButton { "Expand (AI)" };
    TapPatternView patternView;
    MidiDragSource dragSource;

    std::vector<GeneratedNote> pattern;
    double patternBeats = 8.0;

    struct CapturedHit { int pitch; double beat; };
    std::vector<CapturedHit> captured;
    bool recording = false;
    double recordStartMs = 0.0, recordCountInBeats = 4.0, recordLoopBeats = 8.0, recordBpm = 100.0;

    juce::File patternFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TapView)
};
