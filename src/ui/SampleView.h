#pragma once

#include "GenView.h"   // MidiDragSource (generic file drag)

// Waveform display with an editable volume curve on top. Double-click to add
// a breakpoint, drag points to shape the curve, right-click a point to remove
// it. The dim shape is the original audio; the bright shape is the audio
// after the curve, so edits read instantly.
class VolumeCurveEditor : public juce::Component
{
public:
    std::function<void()> onCurveChanged;

    void setWaveform (const juce::AudioBuffer<float>* bufferToView);
    void resetCurve();

    // x is the normalized position 0..1; returns the gain 0..1.
    float gainAt (float x) const;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    int findPointAt (juce::Point<float> position) const;
    juce::Point<float> toPixels (juce::Point<float> normalized) const;
    juce::Point<float> toNormalized (juce::Point<float> pixels) const;
    void notifyChange();

    std::vector<juce::Point<float>> points { { 0.0f, 1.0f }, { 1.0f, 1.0f } };
    std::vector<std::pair<float, float>> peaks;   // per-slot min/max of the source
    int draggedIndex = -1;
    bool hasAudio = false;
};

// The "Sample" tab: import audio, shape it with the volume curve (plus
// normalize / reverse), render to a new WAV, drag it into REAPER.
class SampleView : public juce::Component,
                   private juce::ListBoxModel
{
public:
    SampleView();

    void visibilityChanged() override;
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    // ListBoxModel (sample folder)
    int getNumRows() override { return (int) sampleFiles.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height,
                           bool rowIsSelected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;

    void refreshList();
    void importSample();
    bool loadSample (const juce::File& file);
    void renderSample();
    void setStatus (const juce::String& text, juce::Colour colour);

    static juce::File sampleDirectory();

    juce::AudioFormatManager formatManager;

    VolumeCurveEditor editor;
    juce::ListBox sampleList { "samples", this };
    juce::Label samplesLabel, statusLabel, hintLabel;
    juce::TextButton importButton { "Import..." }, renderButton { "Render" },
                     resetButton { "Reset curve" }, saveAsButton { "Save As..." };
    juce::ToggleButton normalizeToggle { "Normalize" }, reverseToggle { "Reverse" };
    MidiDragSource dragSource;

    std::unique_ptr<juce::FileChooser> fileChooser;
    std::vector<juce::File> sampleFiles;

    juce::AudioBuffer<float> sourceBuffer;
    double sourceSampleRate = 44100.0;
    juce::File sourceFile, renderedFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleView)
};
