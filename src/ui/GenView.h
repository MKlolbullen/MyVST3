#pragma once

#include "Theme.h"
#include "../ai/MidiGenerator.h"

// Mini piano-roll rendering of the generated notes.
class PianoRollPreview : public juce::Component
{
public:
    void setNotes (std::vector<GeneratedNote> newNotes)
    {
        notes = std::move (newNotes);
        repaint();
    }

    void paint (juce::Graphics& g) override;

private:
    std::vector<GeneratedNote> notes;
};

// Drag this onto a REAPER track to drop the generated .mid file.
class MidiDragSource : public juce::Component
{
public:
    void setFile (juce::File f) { file = std::move (f); repaint(); }

    void paint (juce::Graphics& g) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    juce::File file;
    bool dragStarted = false;

    void mouseUp (const juce::MouseEvent&) override { dragStarted = false; }
};

// The "AI MIDI generator" tab: describe what you want, bring your own LLM
// API key, get a draggable MIDI file back.
class GenView : public juce::Component
{
public:
    GenView();
    ~GenView() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void providerChanged();
    void startGeneration();
    void finishGeneration (const MidiGenerator::Result& result);
    void saveSettings();

    juce::PropertiesFile settings;
    MidiGenerator generator;

    juce::ComboBox providerBox;
    juce::TextEditor modelEditor, endpointEditor, apiKeyEditor, promptEditor;
    juce::Label modelLabel, endpointLabel, apiKeyLabel;
    juce::TextButton generateButton { "Generate" }, saveAsButton { "Save As..." };
    juce::Label statusLabel;
    PianoRollPreview preview;
    MidiDragSource dragSource;

    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::File lastMidiFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GenView)
};
