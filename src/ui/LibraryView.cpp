#include "LibraryView.h"

#include <algorithm>
#include <numeric>

namespace
{
    // Grouping order for the by-instrument sort.
    const juce::StringArray kCategoryOrder {
        "Arrangements", "Drums", "Bass", "Guitar", "Keys", "Lead", "Pads & Strings", "Other"
    };

    juce::File libraryDirectory()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
            .getChildFile ("MyVST3-MIDI");
    }

    juce::String categoryForProgram (int program)
    {
        if (program >= 32 && program <= 39)   return "Bass";
        if (program >= 24 && program <= 31)   return "Guitar";
        if (program <= 23)                    return "Keys";
        if (program >= 80 && program <= 103)  return "Lead";
        if (program >= 40 && program <= 55)   return "Pads & Strings";
        return "Other";
    }

    juce::String categoryFromFilename (const juce::String& name)
    {
        const auto lower = name.toLowerCase();
        if (lower.contains ("full") || lower.contains ("mix"))                return "Arrangements";
        if (lower.contains ("drum") || lower.contains ("beat"))               return "Drums";
        if (lower.contains ("bass"))                                          return "Bass";
        if (lower.contains ("guit"))                                          return "Guitar";
        if (lower.contains ("key") || lower.contains ("chord")
            || lower.contains ("piano"))                                      return "Keys";
        if (lower.contains ("melod") || lower.contains ("lead"))              return "Lead";
        if (lower.contains ("pad") || lower.contains ("string"))              return "Pads & Strings";
        return "Other";
    }
}

LibraryView::LibraryView()
{
    sortBox.addItem ("By instrument", 1);
    sortBox.addItem ("Newest first", 2);
    sortBox.addItem ("By name", 3);
    sortBox.setSelectedId (1, juce::dontSendNotification);
    sortBox.onChange = [this] { rebuildRows(); };
    addAndMakeVisible (sortBox);

    countLabel.setFont (juce::FontOptions (12.0f));
    countLabel.setColour (juce::Label::textColourId, theme::dimText);
    countLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (countLabel);

    list.setRowHeight (24);
    list.setColour (juce::ListBox::backgroundColourId, theme::panelDark);
    list.setColour (juce::ListBox::outlineColourId, theme::outline);
    list.setOutlineThickness (1);
    addAndMakeVisible (list);

    addAndMakeVisible (preview);
    dragSource.setCaption ("Drag MIDI\nto REAPER");
    addAndMakeVisible (dragSource);

    deleteButton.onClick = [this] { deleteSelected(); };
    addAndMakeVisible (deleteButton);

    folderButton.onClick = [] { libraryDirectory().revealToUser(); };
    addAndMakeVisible (folderButton);
}

void LibraryView::visibilityChanged()
{
    if (isVisible())
        refresh();
}

//==============================================================================

LibraryView::FileInfo LibraryView::analyzeFile (const juce::File& file)
{
    FileInfo info;
    info.file = file;
    info.modTime = file.getLastModificationTime();

    juce::FileInputStream in (file);
    juce::MidiFile midiFile;

    auto drumNotes = 0, firstProgram = -1;

    if (in.openedOk() && midiFile.readFrom (in))
    {
        for (int t = 0; t < midiFile.getNumTracks(); ++t)
        {
            const auto& sequence = *midiFile.getTrack (t);
            auto trackHasNotes = false;

            for (int i = 0; i < sequence.getNumEvents(); ++i)
            {
                const auto& msg = sequence.getEventPointer (i)->message;

                if (msg.isProgramChange() && firstProgram < 0)
                    firstProgram = msg.getProgramChangeNumber();

                if (msg.isNoteOn())
                {
                    ++info.noteCount;
                    trackHasNotes = true;
                    if (msg.getChannel() == 10)
                        ++drumNotes;
                }
            }

            if (trackHasNotes)
                ++info.numTracks;
        }
    }

    if (info.numTracks >= 3)
        info.category = "Arrangements";
    else if (info.noteCount > 0 && drumNotes * 2 > info.noteCount)
        info.category = "Drums";
    else if (firstProgram >= 0)
        info.category = categoryForProgram (firstProgram);
    else
        info.category = categoryFromFilename (file.getFileName());

    if (info.category == "Other")
        info.category = categoryFromFilename (file.getFileName());

    return info;
}

juce::Colour LibraryView::categoryColour (const juce::String& category)
{
    if (category == "Drums")          return theme::comp;
    if (category == "Bass")           return theme::master;
    if (category == "Guitar")         return theme::gen;
    if (category == "Keys")           return theme::eq;
    if (category == "Lead")           return theme::rev;
    if (category == "Pads & Strings") return theme::rev.brighter (0.4f);
    if (category == "Arrangements")   return theme::text;
    return theme::dimText;
}

void LibraryView::refresh()
{
    files.clear();
    auto found = libraryDirectory().findChildFiles (juce::File::findFiles, false, "*.mid");
    for (const auto& f : found)
        files.push_back (analyzeFile (f));

    countLabel.setText (juce::String ((int) files.size()) + " files", juce::dontSendNotification);
    rebuildRows();
}

void LibraryView::rebuildRows()
{
    rows.clear();
    const auto mode = sortBox.getSelectedId();

    std::vector<int> order ((size_t) files.size());
    std::iota (order.begin(), order.end(), 0);

    if (mode == 2)          // newest first
    {
        std::sort (order.begin(), order.end(), [this] (int a, int b)
                   { return files[(size_t) a].modTime > files[(size_t) b].modTime; });
        for (auto i : order)
            rows.push_back ({ false, {}, i });
    }
    else if (mode == 3)     // by name
    {
        std::sort (order.begin(), order.end(), [this] (int a, int b)
                   { return files[(size_t) a].file.getFileName()
                               .compareIgnoreCase (files[(size_t) b].file.getFileName()) < 0; });
        for (auto i : order)
            rows.push_back ({ false, {}, i });
    }
    else                    // by instrument, grouped with headers
    {
        for (const auto& category : kCategoryOrder)
        {
            std::vector<int> group;
            for (int i = 0; i < (int) files.size(); ++i)
                if (files[(size_t) i].category == category)
                    group.push_back (i);

            if (group.empty())
                continue;

            std::sort (group.begin(), group.end(), [this] (int a, int b)
                       { return files[(size_t) a].modTime > files[(size_t) b].modTime; });

            rows.push_back ({ true, category.toUpperCase(), -1 });
            for (auto i : group)
                rows.push_back ({ false, {}, i });
        }
    }

    list.updateContent();
    list.deselectAllRows();
    preview.setNotes ({});
    dragSource.setFile ({});
    list.repaint();
}

//==============================================================================

void LibraryView::paintListBoxItem (int row, juce::Graphics& g, int width, int height,
                                    bool rowIsSelected)
{
    if (row < 0 || row >= (int) rows.size())
        return;

    const auto& r = rows[(size_t) row];

    if (r.isHeader)
    {
        g.setColour (theme::panel);
        g.fillRect (0, 0, width, height);
        g.setColour (theme::dimText);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (r.text, 8, 0, width - 12, height, juce::Justification::centredLeft);
        return;
    }

    const auto& info = files[(size_t) r.fileIndex];

    if (rowIsSelected)
        g.fillAll (theme::gen.withAlpha (0.15f));

    g.setColour (categoryColour (info.category));
    g.fillRoundedRectangle (8.0f, height / 2.0f - 4.0f, 8.0f, 8.0f, 2.0f);

    g.setColour (rowIsSelected ? theme::text : theme::dimText);
    g.setFont (juce::FontOptions (12.5f));
    g.drawText (info.file.getFileNameWithoutExtension(),
                24, 0, width - 130, height, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (11.0f));
    g.setColour (theme::dimText);
    const auto detail = sortBox.getSelectedId() == 2
        ? info.modTime.formatted ("%d %b %H:%M")
        : juce::String (info.noteCount) + " n"
              + (info.numTracks > 1 ? " / " + juce::String (info.numTracks) + " trk" : "");
    g.drawText (detail, width - 104, 0, 98, height, juce::Justification::centredRight);
}

void LibraryView::selectedRowsChanged (int lastRowSelected)
{
    if (lastRowSelected < 0 || lastRowSelected >= (int) rows.size()
        || rows[(size_t) lastRowSelected].isHeader)
    {
        preview.setNotes ({});
        dragSource.setFile ({});
        return;
    }

    const auto& info = files[(size_t) rows[(size_t) lastRowSelected].fileIndex];

    std::vector<GeneratedNote> notes;
    double tempo = 120.0;
    MidiGenerator::loadMidiFile (info.file, notes, tempo);
    preview.setNotes (std::move (notes));
    dragSource.setFile (info.file);
}

void LibraryView::deleteSelected()
{
    const auto row = list.getSelectedRow();
    if (row < 0 || row >= (int) rows.size() || rows[(size_t) row].isHeader)
        return;

    files[(size_t) rows[(size_t) row].fileIndex].file.deleteFile();
    refresh();
}

//==============================================================================

void LibraryView::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);

    auto title = getLocalBounds().reduced (12, 8).removeFromTop (18);
    g.setColour (theme::gen);
    g.fillRect (title.removeFromLeft (4));
    title.removeFromLeft (8);
    g.setColour (theme::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("MIDI LIBRARY", title, juce::Justification::centredLeft);
}

void LibraryView::resized()
{
    auto area = getLocalBounds().reduced (12, 8);
    area.removeFromTop (26);

    auto controls = area.removeFromTop (26);
    sortBox.setBounds (controls.removeFromLeft (150));
    controls.removeFromLeft (10);
    countLabel.setBounds (controls);
    area.removeFromTop (7);

    auto listColumn = area.removeFromLeft (juce::jmax (240, area.getWidth() * 45 / 100));
    auto listButtons = listColumn.removeFromBottom (24);
    deleteButton.setBounds (listButtons.removeFromLeft (listButtons.getWidth() / 2 - 3));
    folderButton.setBounds (listButtons.withTrimmedLeft (6));
    listColumn.removeFromBottom (5);
    list.setBounds (listColumn);
    area.removeFromLeft (8);

    auto toolsColumn = area.removeFromRight (104);
    dragSource.setBounds (toolsColumn);
    area.removeFromRight (8);

    preview.setBounds (area);
}
