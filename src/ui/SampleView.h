#pragma once

#include "GenView.h"   // MidiDragSource (generic file drag)
#include "../PluginProcessor.h"

// Waveform display with an editable volume curve on top. Double-click to add
// a breakpoint, drag points to shape the curve, right-click a point to remove
// it. The dim shape is the original audio; the bright shape is the audio
// after the curve, so edits read instantly. Slice markers are drawn as
// dashed lines when slicing is active.
class VolumeCurveEditor : public juce::Component
{
public:
    std::function<void()> onCurveChanged;

    void setWaveform (const juce::AudioBuffer<float>* bufferToView);
    void setSliceMarkers (std::vector<float> markers);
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
    std::vector<float> sliceMarkers;              // normalized positions
    int draggedIndex = -1;
    bool hasAudio = false;
};

// The "Sample" tab: import audio, shape it with the volume curve, stretch or
// compress its length, squash its dynamics, slice it, audition the result
// through the plugin output, then render to WAV(s) and drag into REAPER.
class SampleView : public juce::Component,
                   private juce::ListBoxModel,
                   private juce::Timer
{
public:
    explicit SampleView (MyVST3Processor& processor);
    ~SampleView() override;

    void visibilityChanged() override;
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    // ListBoxModel (sample folder)
    int getNumRows() override { return (int) sampleFiles.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height,
                           bool rowIsSelected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;

    void timerCallback() override;   // keeps the Play button in sync

    void refreshList();
    void importSample();
    bool loadSample (const juce::File& file);
    void renderSample();
    void toggleAudition();
    void updateSliceMarkers();
    juce::AudioBuffer<float> processChain() const;
    std::vector<float> currentSliceBoundaries() const;
    void setStatus (const juce::String& text, juce::Colour colour);

    static juce::File sampleDirectory();
    static std::vector<float> detectTransients (const juce::AudioBuffer<float>& buffer,
                                                double sampleRate);

    MyVST3Processor& proc;
    juce::AudioFormatManager formatManager;

    VolumeCurveEditor editor;
    juce::ListBox sampleList { "samples", this };
    juce::Label samplesLabel, statusLabel, hintLabel, stretchLabel, squashLabel;
    juce::TextButton importButton { "Import..." }, renderButton { "Render" },
                     resetButton { "Reset curve" }, saveAsButton { "Save As..." },
                     playButton { "Play" };
    juce::ToggleButton normalizeToggle { "Normalize" }, reverseToggle { "Reverse" };
    juce::Slider stretchSlider, squashSlider;
    juce::ComboBox sliceBox;
    MidiDragSource dragSource, sliceDrag;

    std::unique_ptr<juce::FileChooser> fileChooser;
    std::vector<juce::File> sampleFiles;

    juce::AudioBuffer<float> sourceBuffer;
    double sourceSampleRate = 44100.0;
    juce::File sourceFile, renderedFile;
    juce::Array<juce::File> sliceFiles;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleView)
};
