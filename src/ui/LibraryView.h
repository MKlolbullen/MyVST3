#pragma once

#include "GenView.h"   // PianoRollPreview, MidiDragSource

// Browses every saved MIDI file, grouped by instrument. The instrument is
// detected from the file's contents (channel 10 -> drums, GM program numbers
// for pitched parts, multiple note tracks -> arrangement), with filename
// keywords as a fallback.
class LibraryView : public juce::Component,
                    private juce::ListBoxModel
{
public:
    LibraryView();

    void visibilityChanged() override;   // refresh whenever the tab is shown
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    struct FileInfo
    {
        juce::File file;
        juce::String category;
        int noteCount = 0, numTracks = 0;
        juce::Time modTime;
    };

    struct Row
    {
        bool isHeader = false;
        juce::String text;
        int fileIndex = -1;
    };

    // ListBoxModel
    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height,
                           bool rowIsSelected) override;
    void selectedRowsChanged (int lastRowSelected) override;

    void refresh();
    void rebuildRows();
    void deleteSelected();

    static FileInfo analyzeFile (const juce::File& file);
    static juce::Colour categoryColour (const juce::String& category);

    juce::ComboBox sortBox;
    juce::Label countLabel;
    juce::ListBox list { "library-files", this };
    PianoRollPreview preview;
    MidiDragSource dragSource;
    juce::TextButton deleteButton { "Delete" }, folderButton { "Open Folder" };

    std::vector<FileInfo> files;
    std::vector<Row> rows;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LibraryView)
};
