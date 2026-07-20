#pragma once

#include "Theme.h"
#include "../ai/MidiGenerator.h"

// Mini piano-roll rendering of the current notes.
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

// Drag this onto a REAPER track to drop the current .mid file.
class MidiDragSource : public juce::Component
{
public:
    void setFile (const juce::File& f)
    {
        filePaths.clear();
        if (f.existsAsFile())
            filePaths.add (f.getFullPathName());
        repaint();
    }

    void setFiles (const juce::Array<juce::File>& fs)
    {
        filePaths.clear();
        for (const auto& f : fs)
            if (f.existsAsFile())
                filePaths.add (f.getFullPathName());
        repaint();
    }

    void setCaption (juce::String text) { caption = std::move (text); repaint(); }

    void paint (juce::Graphics& g) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    juce::StringArray filePaths;
    juce::String caption { "Drag MIDI\nto REAPER" };
    bool dragStarted = false;

    void mouseUp (const juce::MouseEvent&) override { dragStarted = false; }
};

// The "AI MIDI generator" tab: describe what you want, bring your own LLM
// API key, get a draggable MIDI file back. Also hosts the MIDI library
// (generated results + imported files) and the humanize control.
class GenView : public juce::Component,
                private juce::ListBoxModel
{
public:
    GenView();
    ~GenView() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    // ListBoxModel (library panel)
    int getNumRows() override { return (int) libraryFiles.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height,
                           bool rowIsSelected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;

    void providerChanged();
    void startGeneration (bool asVariation);
    void finishGeneration (const MidiGenerator::Result& result);
    void setMaterial (std::vector<GeneratedNote> notes, double tempoBpm,
                      const juce::File& sourceFile, bool sourceIsOurs);
    void applyHumanize (bool writeFile);
    void importMidiFile();
    void refreshLibrary();
    void saveSettings();

    static juce::File libraryDirectory();

    juce::PropertiesFile settings;
    MidiGenerator generator;

    // Connection settings
    juce::ComboBox providerBox;
    juce::TextEditor modelEditor, endpointEditor, apiKeyEditor, promptEditor;
    juce::Label modelLabel, endpointLabel, apiKeyLabel;

    // Actions
    juce::TextButton generateButton { "Generate" }, variationButton { "Variation" };
    juce::ToggleButton contextToggle { "Send as context" };
    juce::Label statusLabel;

    // Material + library
    PianoRollPreview preview;
    MidiDragSource dragSource;
    juce::Slider humanizeSlider;
    juce::Label humanizeLabel;
    juce::ListBox libraryList { "library", this };
    juce::Label libraryLabel;
    juce::TextButton importButton { "Import..." }, saveAsButton { "Save As..." };
    std::vector<juce::File> libraryFiles;

    std::unique_ptr<juce::FileChooser> fileChooser;

    // Current material. baseNotes stays untouched by the humanize knob, so
    // turning it back to 0 restores the original performance.
    std::vector<GeneratedNote> baseNotes, displayNotes;
    double materialTempo = 120.0;
    juce::int64 humanizeSeed = 1;
    juce::File materialSource;    // generated file, or an imported/loaded file
    bool materialSourceIsOurs = false;  // safe to overwrite in place?
    juce::File workingFile;       // what the drag source / Save As points at
    juce::String lastPrompt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GenView)
};
