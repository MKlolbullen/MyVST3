#include "TracksView.h"

namespace
{
    juce::PropertiesFile::Options makeSettingsOptions()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "MyVST3";
        options.filenameSuffix = "settings";
        options.folderName = "MyVST3";
        options.osxLibrarySubFolder = "Application Support";
        return options;
    }

    struct InstrumentChoice
    {
        const char* label;
        const char* promptName;
        int gmProgram;
        bool isDrums;
    };

    constexpr InstrumentChoice kInstruments[] = {
        { "Drums",            "drum kit (GM drum map)", 0,  true  },
        { "Bass",             "bass",                   33, false },
        { "Guitar (picking)", "fingerpicked guitar",    25, false },
        { "Chords / Keys",    "chords on keys",         0,  false },
        { "Melody / Lead",    "lead melody",            80, false },
        { "Pads / Strings",   "sustained pads",         48, false },
    };
}

juce::File TracksView::libraryDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("MyVST3-MIDI");
}

juce::String TracksView::sanitizeName (const juce::String& name)
{
    auto safe = name.trim().toLowerCase().retainCharacters (
        "abcdefghijklmnopqrstuvwxyz0123456789 -_");
    return safe.replaceCharacter (' ', '-').substring (0, 24);
}

TracksView::TracksView() : settings (makeSettingsOptions())
{
    promptEditor.setMultiLine (true, true);
    promptEditor.setReturnKeyStartsNewLine (true);
    promptEditor.setFont (juce::FontOptions (13.0f));
    promptEditor.setTextToShowWhenEmpty (
        "Describe the arrangement, e.g. \"an upbeat 8-bar indie folk groove in G major, "
        "100 BPM - drums, warm bass, fingerpicked guitar and a simple hook\"", theme::dimText);
    addAndMakeVisible (promptEditor);

    generateAllButton.setColour (juce::TextButton::buttonColourId, theme::gen.withAlpha (0.18f));
    generateAllButton.setColour (juce::TextButton::textColourOffId, theme::gen);
    generateAllButton.onClick = [this] { generateArrangement(); };
    addAndMakeVisible (generateAllButton);

    for (int i = 0; i < (int) std::size (kInstruments); ++i)
        instrumentBox.addItem (kInstruments[i].label, i + 1);
    instrumentBox.setSelectedId (1, juce::dontSendNotification);
    addAndMakeVisible (instrumentBox);

    createTrackButton.setTooltip ("Generate one new track of the chosen instrument "
                                  "that complements the tracks below");
    createTrackButton.onClick = [this] { createTrack(); };
    addAndMakeVisible (createTrackButton);

    statusLabel.setFont (juce::FontOptions (12.0f));
    statusLabel.setColour (juce::Label::textColourId, theme::dimText);
    addAndMakeVisible (statusLabel);

    tracksLabel.setText ("TRACKS", juce::dontSendNotification);
    tracksLabel.setFont (juce::FontOptions (12.0f));
    tracksLabel.setColour (juce::Label::textColourId, theme::dimText);
    addAndMakeVisible (tracksLabel);

    hintLabel.setText ("API settings: Generate tab", juce::dontSendNotification);
    hintLabel.setFont (juce::FontOptions (11.0f));
    hintLabel.setColour (juce::Label::textColourId, theme::dimText);
    hintLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (hintLabel);

    trackList.setRowHeight (26);
    trackList.setColour (juce::ListBox::backgroundColourId, theme::panelDark);
    trackList.setColour (juce::ListBox::outlineColourId, theme::outline);
    trackList.setOutlineThickness (1);
    addAndMakeVisible (trackList);

    removeButton.onClick = [this] { removeSelectedTrack(); };
    addAndMakeVisible (removeButton);

    saveAsButton.onClick = [this]
    {
        const auto row = trackList.getSelectedRow();
        if (row < 0 || row >= (int) entries.size())
            return;
        auto source = entries[(size_t) row].file;

        fileChooser = std::make_unique<juce::FileChooser> ("Save track", source, "*.mid");
        fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                      | juce::FileBrowserComponent::canSelectFiles,
                                  [source] (const juce::FileChooser& chooser)
                                  {
                                      auto target = chooser.getResult();
                                      if (target != juce::File())
                                          source.copyFileTo (target);
                                  });
    };
    addAndMakeVisible (saveAsButton);

    trackDrag.setCaption ("Drag track\nto REAPER");
    allDrag.setCaption ("Drag ALL\ntracks");
    addAndMakeVisible (trackDrag);
    addAndMakeVisible (allDrag);
    addAndMakeVisible (preview);
}

//==============================================================================
// Track list

void TracksView::paintListBoxItem (int row, juce::Graphics& g, int width, int height,
                                   bool rowIsSelected)
{
    if (row < 0 || row >= (int) entries.size())
        return;

    const auto& entry = entries[(size_t) row];

    if (rowIsSelected)
        g.fillAll (theme::gen.withAlpha (0.15f));

    // Colour chip per role.
    auto chipColour = entry.track.isDrums ? theme::comp
                    : entry.track.gmProgram >= 80 ? theme::rev
                    : entry.track.gmProgram >= 24 && entry.track.gmProgram < 40 ? theme::master
                                                                                : theme::eq;
    g.setColour (chipColour);
    g.fillRoundedRectangle (6.0f, height / 2.0f - 4.0f, 8.0f, 8.0f, 2.0f);

    g.setColour (rowIsSelected ? theme::text : theme::dimText);
    g.setFont (juce::FontOptions (12.5f));
    auto name = entry.track.name.isNotEmpty() ? entry.track.name : entry.track.instrument;
    g.drawText (name, 20, 0, width - 76, height, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (11.0f));
    g.setColour (theme::dimText);
    g.drawText (juce::String (entry.track.notes.size()) + " n",
                width - 54, 0, 48, height, juce::Justification::centredRight);
}

void TracksView::selectedRowsChanged (int) { updateSelection(); }

void TracksView::updateSelection()
{
    const auto row = trackList.getSelectedRow();
    if (row >= 0 && row < (int) entries.size())
    {
        preview.setNotes (entries[(size_t) row].track.notes);
        trackDrag.setFile (entries[(size_t) row].file);
    }
    else
    {
        preview.setNotes ({});
        trackDrag.setFile ({});
    }
    allDrag.setFile (fullMixFile);
}

void TracksView::removeSelectedTrack()
{
    const auto row = trackList.getSelectedRow();
    if (row < 0 || row >= (int) entries.size())
        return;

    entries[(size_t) row].file.deleteFile();
    entries.erase (entries.begin() + row);
    writeTrackFiles();   // refresh the full-mix file
    trackList.updateContent();
    trackList.selectRow (juce::jmin (row, (int) entries.size() - 1));
    updateSelection();
}

//==============================================================================
// Generation

bool TracksView::buildRequestBase (MidiGenerator::Request& request)
{
    settings.reload();   // pick up whatever the Generate tab saved

    request.useAnthropic = settings.getIntValue ("provider", 1) != 2;
    request.model = settings.getValue ("model",
        request.useAnthropic ? "claude-opus-4-8" : "gpt-4o");
    request.endpoint = settings.getValue ("endpoint",
        request.useAnthropic ? "https://api.anthropic.com/v1/messages"
                             : "https://api.openai.com/v1/chat/completions");
    request.apiKey = settings.getValue ("apiKey");

    if (request.apiKey.trim().isEmpty())
    {
        setStatus ("Set your API key on the Generate tab first.", theme::danger);
        return false;
    }
    return true;
}

void TracksView::setStatus (const juce::String& text, juce::Colour colour)
{
    statusLabel.setColour (juce::Label::textColourId, colour);
    statusLabel.setText (text, juce::dontSendNotification);
}

void TracksView::setBusy (bool busy)
{
    generateAllButton.setEnabled (! busy);
    createTrackButton.setEnabled (! busy);
    if (busy)
        setStatus ("Generating... (this can take a minute)", theme::dimText);
}

void TracksView::generateArrangement()
{
    if (generator.isBusy())
        return;

    const auto promptText = promptEditor.getText().trim();
    if (promptText.isEmpty())
    {
        setStatus ("Describe the arrangement first.", theme::dimText);
        return;
    }

    MidiGenerator::Request request;
    if (! buildRequestBase (request))
        return;

    request.multiTrack = true;
    request.prompt = promptText;

    setBusy (true);
    generator.generate (std::move (request),
                        [safeThis = juce::Component::SafePointer<TracksView> (this)] (MidiGenerator::Result result)
                        {
                            if (safeThis != nullptr)
                                safeThis->adoptArrangement (result);
                        });
}

void TracksView::createTrack()
{
    if (generator.isBusy())
        return;

    MidiGenerator::Request request;
    if (! buildRequestBase (request))
        return;

    const auto& instrument = kInstruments[juce::jlimit (0, (int) std::size (kInstruments) - 1,
                                                        instrumentBox.getSelectedId() - 1)];
    const auto promptText = promptEditor.getText().trim();

    if (! entries.empty())
    {
        std::vector<GeneratedTrack> tracks;
        for (const auto& e : entries)
            tracks.push_back (e.track);

        request.prompt = "Here is the existing arrangement as JSON:\n"
                         + MidiGenerator::tracksToJson (tracks, tempoBpm)
                         + "\n\nWrite ONE new " + instrument.promptName
                         + " track that complements this arrangement - same key, same tempo ("
                         + juce::String (tempoBpm, 1) + " BPM), rhythmically interlocking, "
                           "no doubling of existing lines."
                         + (promptText.isNotEmpty() ? " Additional direction: " + promptText : "");
    }
    else
    {
        if (promptText.isEmpty())
        {
            setStatus ("Describe what to compose first.", theme::dimText);
            return;
        }
        request.prompt = "Compose a " + juce::String (instrument.promptName)
                         + " track: " + promptText
                         + (instrument.isDrums ? " Use General MIDI drum-map pitches." : "");
    }

    setBusy (true);
    generator.generate (std::move (request),
                        [safeThis = juce::Component::SafePointer<TracksView> (this)] (MidiGenerator::Result result)
                        {
                            if (safeThis != nullptr)
                                safeThis->adoptSingleTrack (result);
                        });
}

void TracksView::adoptArrangement (const MidiGenerator::Result& result)
{
    setBusy (false);
    setStatus (result.message, result.success ? theme::eq : theme::danger);
    if (! result.success)
        return;

    // A fresh arrangement replaces the roster (previous files stay in the
    // library on disk).
    entries.clear();
    tempoBpm = result.tempoBpm;
    baseName = "arr-" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S");

    for (const auto& track : result.tracks)
        entries.push_back ({ track, {} });

    writeTrackFiles();
    trackList.updateContent();
    trackList.selectRow (0);
    updateSelection();
}

void TracksView::adoptSingleTrack (const MidiGenerator::Result& result)
{
    setBusy (false);
    setStatus (result.message, result.success ? theme::eq : theme::danger);
    if (! result.success)
        return;

    const auto& instrument = kInstruments[juce::jlimit (0, (int) std::size (kInstruments) - 1,
                                                        instrumentBox.getSelectedId() - 1)];

    if (entries.empty())
    {
        tempoBpm = result.tempoBpm;
        baseName = "arr-" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S");
    }

    GeneratedTrack track;
    track.name = instrument.label;
    track.instrument = instrument.promptName;
    track.gmProgram = instrument.gmProgram;
    track.isDrums = instrument.isDrums;
    track.notes = result.notes;

    entries.push_back ({ std::move (track), {} });
    writeTrackFiles();
    trackList.updateContent();
    trackList.selectRow ((int) entries.size() - 1);
    updateSelection();
}

void TracksView::writeTrackFiles()
{
    if (baseName.isEmpty())
        return;

    const auto dir = libraryDirectory();

    for (size_t i = 0; i < entries.size(); ++i)
    {
        auto& entry = entries[i];
        auto stem = sanitizeName (entry.track.name.isNotEmpty() ? entry.track.name
                                                                : entry.track.instrument);
        if (stem.isEmpty())
            stem = "track" + juce::String ((int) i + 1);

        entry.file = dir.getChildFile (baseName + "-" + stem + ".mid");
        MidiGenerator::writeMidiFile (entry.track.notes, tempoBpm, 0.0f, 0, entry.file,
                                      entry.track.isDrums ? 10 : 1,
                                      entry.track.isDrums ? -1 : entry.track.gmProgram);
    }

    std::vector<GeneratedTrack> tracks;
    for (const auto& e : entries)
        tracks.push_back (e.track);

    fullMixFile = dir.getChildFile (baseName + "-full.mid");
    if (! tracks.empty())
        MidiGenerator::writeMultiTrackFile (tracks, tempoBpm, fullMixFile);
    else
        fullMixFile = juce::File();
}

//==============================================================================

void TracksView::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);

    auto title = getLocalBounds().reduced (12, 8).removeFromTop (18);
    g.setColour (theme::gen);
    g.fillRect (title.removeFromLeft (4));
    title.removeFromLeft (8);
    g.setColour (theme::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("MULTI-TRACK ARRANGER", title, juce::Justification::centredLeft);
}

void TracksView::resized()
{
    auto area = getLocalBounds().reduced (12, 8);
    auto titleRow = area.removeFromTop (26);
    hintLabel.setBounds (titleRow.removeFromRight (180));

    promptEditor.setBounds (area.removeFromTop (48));
    area.removeFromTop (7);

    auto actions = area.removeFromTop (26);
    generateAllButton.setBounds (actions.removeFromLeft (106));
    actions.removeFromLeft (10);
    instrumentBox.setBounds (actions.removeFromLeft (140));
    actions.removeFromLeft (6);
    createTrackButton.setBounds (actions.removeFromLeft (100));
    actions.removeFromLeft (10);
    statusLabel.setBounds (actions);
    area.removeFromTop (7);

    auto listColumn = area.removeFromLeft (200);
    tracksLabel.setBounds (listColumn.removeFromTop (16));
    removeButton.setBounds (listColumn.removeFromBottom (24));
    listColumn.removeFromBottom (5);
    trackList.setBounds (listColumn);
    area.removeFromLeft (8);

    auto toolsColumn = area.removeFromRight (104);
    saveAsButton.setBounds (toolsColumn.removeFromBottom (24));
    toolsColumn.removeFromBottom (5);
    const auto dragHeight = (toolsColumn.getHeight() - 6) / 2;
    trackDrag.setBounds (toolsColumn.removeFromTop (dragHeight));
    toolsColumn.removeFromTop (6);
    allDrag.setBounds (toolsColumn);
    area.removeFromRight (8);

    preview.setBounds (area);
}
