#pragma once

#include "GenView.h"   // PianoRollPreview, MidiDragSource

// Multi-track arrangement tab: one prompt -> a full arrangement (drums, bass,
// harmony, melody...) as separate .mid files, or add single tracks that
// complement the existing ones via the instrument dropdown + Create Track.
// API connection settings are shared with the Generate tab (same properties
// file, reloaded before each request).
class TracksView : public juce::Component,
                   private juce::ListBoxModel
{
public:
    TracksView();

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    struct TrackEntry
    {
        GeneratedTrack track;
        juce::File file;
    };

    // ListBoxModel
    int getNumRows() override { return (int) entries.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height,
                           bool rowIsSelected) override;
    void selectedRowsChanged (int lastRowSelected) override;

    void generateArrangement();
    void createTrack();
    void removeSelectedTrack();
    void adoptArrangement (const MidiGenerator::Result& result);
    void adoptSingleTrack (const MidiGenerator::Result& result);
    void writeTrackFiles();
    void updateSelection();
    bool buildRequestBase (MidiGenerator::Request& request);
    void setStatus (const juce::String& text, juce::Colour colour);
    void setBusy (bool busy);

    static juce::File libraryDirectory();
    static juce::String sanitizeName (const juce::String& name);

    juce::PropertiesFile settings;
    MidiGenerator generator;

    juce::TextEditor promptEditor;
    juce::TextButton generateAllButton { "Generate All" }, createTrackButton { "Create Track" };
    juce::ComboBox instrumentBox;
    juce::TextButton removeButton { "Remove" }, saveAsButton { "Save As..." };
    juce::Label statusLabel, tracksLabel, hintLabel;
    juce::ListBox trackList { "tracks", this };
    PianoRollPreview preview;
    MidiDragSource trackDrag, allDrag;

    std::unique_ptr<juce::FileChooser> fileChooser;

    std::vector<TrackEntry> entries;
    double tempoBpm = 120.0;
    juce::String baseName;
    juce::File fullMixFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TracksView)
};
