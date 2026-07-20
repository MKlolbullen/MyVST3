#include "GenView.h"

namespace
{
    constexpr auto kAnthropicEndpoint = "https://api.anthropic.com/v1/messages";
    constexpr auto kAnthropicModel    = "claude-opus-4-8";
    constexpr auto kOpenAiEndpoint    = "https://api.openai.com/v1/chat/completions";
    constexpr auto kOpenAiModel       = "gpt-4o";

    juce::PropertiesFile::Options makeSettingsOptions()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "MyVST3";
        options.filenameSuffix = "settings";
        options.folderName = "MyVST3";
        options.osxLibrarySubFolder = "Application Support";
        return options;
    }
}

//==============================================================================

void PianoRollPreview::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panelDark);
    g.fillRoundedRectangle (bounds, 5.0f);

    if (notes.empty())
    {
        g.setColour (theme::dimText);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("Generate, or double-click a library file", bounds, juce::Justification::centred);
        return;
    }

    auto lowPitch = 127, highPitch = 0;
    auto endBeat = 1.0;
    for (const auto& n : notes)
    {
        lowPitch = juce::jmin (lowPitch, n.pitch);
        highPitch = juce::jmax (highPitch, n.pitch);
        endBeat = juce::jmax (endBeat, n.startBeats + n.lengthBeats);
    }
    const auto pitchRange = juce::jmax (12, highPitch - lowPitch + 1);
    lowPitch = juce::jmax (0, lowPitch - (pitchRange - (highPitch - lowPitch + 1)) / 2);

    auto area = bounds.reduced (4.0f);

    // Beat grid.
    g.setColour (theme::outline.withAlpha (0.4f));
    for (int beat = 0; beat <= (int) endBeat; beat += 4)
        g.drawVerticalLine ((int) (area.getX() + area.getWidth() * beat / endBeat),
                            area.getY(), area.getBottom());

    const auto noteHeight = juce::jmax (2.0f, area.getHeight() / (float) pitchRange);
    for (const auto& n : notes)
    {
        const auto x = area.getX() + area.getWidth() * (float) (n.startBeats / endBeat);
        const auto width = juce::jmax (2.0f, area.getWidth() * (float) (n.lengthBeats / endBeat) - 1.0f);
        const auto y = area.getBottom() - noteHeight * (float) (n.pitch - lowPitch + 1);

        g.setColour (theme::gen.withAlpha (0.35f + 0.6f * (float) n.velocity / 127.0f));
        g.fillRoundedRectangle (x, y, width, juce::jmax (2.0f, noteHeight - 1.0f), 1.5f);
    }
}

//==============================================================================

void MidiDragSource::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const auto enabled = file.existsAsFile();

    g.setColour (enabled ? theme::gen.withAlpha (0.12f) : theme::panelDark);
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (enabled ? theme::gen : theme::outline);

    const float dashes[] = { 5.0f, 4.0f };
    juce::Path outline;
    outline.addRoundedRectangle (bounds, 6.0f);
    juce::PathStrokeType (1.4f).createDashedStroke (outline, outline, dashes, 2);
    g.fillPath (outline);

    g.setColour (enabled ? theme::text : theme::dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (enabled ? "Drag MIDI\nto REAPER" : "No MIDI yet",
                      getLocalBounds().reduced (6), juce::Justification::centred, 3);
}

void MidiDragSource::mouseDrag (const juce::MouseEvent&)
{
    if (dragStarted || ! file.existsAsFile())
        return;

    dragStarted = true;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

//==============================================================================

juce::File GenView::libraryDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("MyVST3-MIDI");
}

GenView::GenView() : settings (makeSettingsOptions())
{
    providerBox.addItem ("Anthropic (Claude)", 1);
    providerBox.addItem ("OpenAI-compatible", 2);
    providerBox.onChange = [this] { providerChanged(); };
    addAndMakeVisible (providerBox);

    auto setupLabel = [this] (juce::Label& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (juce::FontOptions (12.0f));
        label.setColour (juce::Label::textColourId, theme::dimText);
        addAndMakeVisible (label);
    };
    setupLabel (modelLabel, "Model");
    setupLabel (endpointLabel, "Endpoint");
    setupLabel (apiKeyLabel, "API Key");
    setupLabel (libraryLabel, "LIBRARY");
    setupLabel (humanizeLabel, "Humanize");
    humanizeLabel.setJustificationType (juce::Justification::centred);

    for (auto* editor : { &modelEditor, &endpointEditor, &apiKeyEditor })
    {
        editor->setFont (juce::FontOptions (13.0f));
        editor->onFocusLost = [this] { saveSettings(); };
        addAndMakeVisible (editor);
    }
    apiKeyEditor.setPasswordCharacter (juce::juce_wchar (0x2022));

    promptEditor.setMultiLine (true, true);
    promptEditor.setReturnKeyStartsNewLine (true);
    promptEditor.setFont (juce::FontOptions (13.0f));
    promptEditor.setTextToShowWhenEmpty (
        "Describe the MIDI you want, e.g. \"a moody 8-bar lo-fi chord progression "
        "in F minor with a slow melody on top, 72 BPM\"", theme::dimText);
    addAndMakeVisible (promptEditor);

    generateButton.setColour (juce::TextButton::buttonColourId, theme::gen.withAlpha (0.18f));
    generateButton.setColour (juce::TextButton::textColourOffId, theme::gen);
    generateButton.onClick = [this] { startGeneration (false); };
    addAndMakeVisible (generateButton);

    variationButton.onClick = [this] { startGeneration (true); };
    variationButton.setEnabled (false);
    variationButton.setTooltip ("Regenerate using the last prompt and the current notes as context");
    addAndMakeVisible (variationButton);

    contextToggle.setTooltip ("Send the current notes with your prompt so the model "
                              "writes a complementary part that fits them");
    contextToggle.setColour (juce::ToggleButton::textColourId, theme::dimText);
    addAndMakeVisible (contextToggle);

    statusLabel.setFont (juce::FontOptions (12.0f));
    statusLabel.setColour (juce::Label::textColourId, theme::dimText);
    addAndMakeVisible (statusLabel);

    humanizeSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    humanizeSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 52, 14);
    humanizeSlider.setRange (0.0, 100.0, 1.0);
    humanizeSlider.setTextValueSuffix ("%");
    humanizeSlider.setColour (juce::Slider::rotarySliderFillColourId, theme::gen);
    humanizeSlider.onValueChange = [this] { applyHumanize (true); saveSettings(); };
    addAndMakeVisible (humanizeSlider);

    libraryList.setRowHeight (22);
    libraryList.setColour (juce::ListBox::backgroundColourId, theme::panelDark);
    libraryList.setColour (juce::ListBox::outlineColourId, theme::outline);
    libraryList.setOutlineThickness (1);
    addAndMakeVisible (libraryList);

    importButton.onClick = [this] { importMidiFile(); };
    addAndMakeVisible (importButton);

    saveAsButton.onClick = [this]
    {
        if (! workingFile.existsAsFile())
            return;

        fileChooser = std::make_unique<juce::FileChooser> ("Save MIDI file", workingFile, "*.mid");
        fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                      | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& chooser)
                                  {
                                      auto target = chooser.getResult();
                                      if (target != juce::File())
                                      {
                                          workingFile.copyFileTo (target);
                                          refreshLibrary();
                                      }
                                  });
    };
    addAndMakeVisible (saveAsButton);

    addAndMakeVisible (preview);
    addAndMakeVisible (dragSource);

    // Restore saved settings.
    providerBox.setSelectedId (settings.getIntValue ("provider", 1), juce::dontSendNotification);
    const auto useAnthropic = providerBox.getSelectedId() != 2;
    modelEditor.setText (settings.getValue ("model", useAnthropic ? kAnthropicModel : kOpenAiModel));
    endpointEditor.setText (settings.getValue ("endpoint", useAnthropic ? kAnthropicEndpoint : kOpenAiEndpoint));
    apiKeyEditor.setText (settings.getValue ("apiKey"));
    lastPrompt = settings.getValue ("lastPrompt");
    humanizeSlider.setValue (settings.getDoubleValue ("humanize", 0.0), juce::dontSendNotification);

    refreshLibrary();
}

GenView::~GenView()
{
    saveSettings();
}

void GenView::providerChanged()
{
    const auto useAnthropic = providerBox.getSelectedId() != 2;
    modelEditor.setText (useAnthropic ? kAnthropicModel : kOpenAiModel);
    endpointEditor.setText (useAnthropic ? kAnthropicEndpoint : kOpenAiEndpoint);
    saveSettings();
}

void GenView::saveSettings()
{
    settings.setValue ("provider", providerBox.getSelectedId());
    settings.setValue ("model", modelEditor.getText());
    settings.setValue ("endpoint", endpointEditor.getText());
    settings.setValue ("apiKey", apiKeyEditor.getText());
    settings.setValue ("lastPrompt", lastPrompt);
    settings.setValue ("humanize", humanizeSlider.getValue());
    settings.saveIfNeeded();
}

//==============================================================================
// Library

void GenView::refreshLibrary()
{
    libraryFiles.clear();
    auto found = libraryDirectory().findChildFiles (juce::File::findFiles, false, "*.mid");
    found.sort();
    for (const auto& f : found)
        libraryFiles.push_back (f);
    libraryList.updateContent();
    libraryList.repaint();
}

void GenView::paintListBoxItem (int row, juce::Graphics& g, int width, int height,
                                bool rowIsSelected)
{
    if (row < 0 || row >= (int) libraryFiles.size())
        return;

    if (rowIsSelected)
        g.fillAll (theme::gen.withAlpha (0.15f));

    g.setColour (rowIsSelected ? theme::text : theme::dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (libraryFiles[(size_t) row].getFileNameWithoutExtension(),
                6, 0, width - 10, height, juce::Justification::centredLeft);
}

void GenView::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (row < 0 || row >= (int) libraryFiles.size())
        return;

    const auto& file = libraryFiles[(size_t) row];
    std::vector<GeneratedNote> notes;
    double tempo = 120.0;

    if (MidiGenerator::loadMidiFile (file, notes, tempo))
    {
        // Files we generated are safe to rewrite in place when humanizing;
        // anything else gets an "-edit" working copy so the source survives.
        const auto ours = file.getFileName().startsWith ("generated-");
        setMaterial (std::move (notes), tempo, file, ours);
        statusLabel.setColour (juce::Label::textColourId, theme::dimText);
        statusLabel.setText ("Loaded " + file.getFileName(), juce::dontSendNotification);
    }
    else
    {
        statusLabel.setColour (juce::Label::textColourId, theme::danger);
        statusLabel.setText ("Could not read " + file.getFileName(), juce::dontSendNotification);
    }
}

void GenView::importMidiFile()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Import MIDI file",
        juce::File::getSpecialLocation (juce::File::userHomeDirectory), "*.mid;*.midi");

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                  | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& chooser)
                              {
                                  auto source = chooser.getResult();
                                  if (! source.existsAsFile())
                                      return;

                                  // Copy into the library, then load it.
                                  auto target = libraryDirectory().getChildFile (source.getFileName())
                                                    .getNonexistentSibling();
                                  libraryDirectory().createDirectory();
                                  source.copyFileTo (target);
                                  refreshLibrary();

                                  std::vector<GeneratedNote> notes;
                                  double tempo = 120.0;
                                  if (MidiGenerator::loadMidiFile (target, notes, tempo))
                                  {
                                      setMaterial (std::move (notes), tempo, target, false);
                                      statusLabel.setColour (juce::Label::textColourId, theme::dimText);
                                      statusLabel.setText ("Imported " + target.getFileName(),
                                                           juce::dontSendNotification);
                                  }
                              });
}

//==============================================================================
// Material handling

void GenView::setMaterial (std::vector<GeneratedNote> notes, double tempoBpm,
                           const juce::File& sourceFile, bool sourceIsOurs)
{
    baseNotes = std::move (notes);
    materialTempo = tempoBpm;
    materialSource = sourceFile;
    materialSourceIsOurs = sourceIsOurs;
    humanizeSeed = juce::Random::getSystemRandom().nextInt64();
    variationButton.setEnabled (! baseNotes.empty());

    applyHumanize (true);
}

void GenView::applyHumanize (bool writeFile)
{
    if (baseNotes.empty())
        return;

    const auto amount = (float) (humanizeSlider.getValue() / 100.0);
    displayNotes = MidiGenerator::humanize (baseNotes, amount, humanizeSeed);
    preview.setNotes (displayNotes);

    if (! writeFile)
        return;

    if (amount <= 0.001f && materialSource.existsAsFile())
    {
        // Untouched material: point the drag source at the file itself.
        workingFile = materialSource;
    }
    else
    {
        // Humanized: write a working file. Our own generated files are
        // rewritten in place; imported files get an "-edit" sibling.
        workingFile = materialSourceIsOurs
            ? materialSource
            : libraryDirectory().getChildFile (
                  materialSource.getFileNameWithoutExtension() + "-edit.mid");

        MidiGenerator::writeMidiFile (displayNotes, materialTempo, amount, humanizeSeed, workingFile);
        if (! materialSourceIsOurs)
            refreshLibrary();
    }

    dragSource.setFile (workingFile);
}

//==============================================================================
// Generation

void GenView::startGeneration (bool asVariation)
{
    if (generator.isBusy())
        return;

    if (apiKeyEditor.getText().trim().isEmpty())
    {
        statusLabel.setText ("Enter your API key first.", juce::dontSendNotification);
        return;
    }

    auto promptText = promptEditor.getText().trim();
    juce::String fullPrompt;

    if (asVariation)
    {
        if (baseNotes.empty())
            return;
        if (promptText.isEmpty())
            promptText = lastPrompt;

        fullPrompt = "Here is existing MIDI material as JSON:\n"
                     + MidiGenerator::notesToJson (displayNotes, materialTempo)
                     + (promptText.isNotEmpty() ? "\n\nOriginal brief: " + promptText : "")
                     + "\n\nGenerate a VARIATION of this material: keep its character, key, "
                       "harmony and overall structure, but vary the rhythm, voicings and "
                       "melodic details.";
    }
    else if (contextToggle.getToggleState() && ! baseNotes.empty())
    {
        if (promptText.isEmpty())
        {
            statusLabel.setText ("Describe the part you want to add.", juce::dontSendNotification);
            return;
        }
        fullPrompt = "Here is existing MIDI material as JSON (do NOT repeat or double it):\n"
                     + MidiGenerator::notesToJson (displayNotes, materialTempo)
                     + "\n\nWrite a COMPLEMENTARY part that fits this material - same key, "
                       "same tempo, rhythmically interlocking: " + promptText;
    }
    else
    {
        if (promptText.isEmpty())
        {
            statusLabel.setText ("Describe what you want to generate.", juce::dontSendNotification);
            return;
        }
        fullPrompt = promptText;
    }

    if (promptText.isNotEmpty())
        lastPrompt = promptText;
    saveSettings();

    MidiGenerator::Request request;
    request.useAnthropic = providerBox.getSelectedId() != 2;
    request.endpoint = endpointEditor.getText().trim();
    request.model = modelEditor.getText().trim();
    request.apiKey = apiKeyEditor.getText().trim();
    request.prompt = fullPrompt;

    generateButton.setEnabled (false);
    variationButton.setEnabled (false);
    statusLabel.setColour (juce::Label::textColourId, theme::dimText);
    statusLabel.setText ("Generating... (this can take a minute)", juce::dontSendNotification);

    generator.generate (std::move (request),
                        [safeThis = juce::Component::SafePointer<GenView> (this)] (MidiGenerator::Result result)
                        {
                            if (safeThis != nullptr)
                                safeThis->finishGeneration (result);
                        });
}

void GenView::finishGeneration (const MidiGenerator::Result& result)
{
    generateButton.setEnabled (true);
    variationButton.setEnabled (! baseNotes.empty() || result.success);
    statusLabel.setColour (juce::Label::textColourId, result.success ? theme::eq : theme::danger);
    statusLabel.setText (result.message, juce::dontSendNotification);

    if (! result.success)
        return;

    auto file = libraryDirectory().getChildFile (
        "generated-" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S") + ".mid");

    setMaterial (result.notes, result.tempoBpm, file, true);

    // setMaterial only writes when humanize > 0; make sure the raw take
    // exists on disk either way.
    if (! file.existsAsFile())
        MidiGenerator::writeMidiFile (displayNotes, materialTempo, 0.0f, humanizeSeed, file);
    dragSource.setFile (workingFile = file);

    refreshLibrary();
}

//==============================================================================

void GenView::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);

    auto title = getLocalBounds().reduced (12, 8).removeFromTop (18);
    g.setColour (theme::gen);
    g.fillRect (title.removeFromLeft (4));
    title.removeFromLeft (8);
    g.setColour (theme::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("AI MIDI GENERATOR", title, juce::Justification::centredLeft);
}

void GenView::resized()
{
    auto area = getLocalBounds().reduced (12, 8);
    area.removeFromTop (26);

    auto rowA = area.removeFromTop (26);
    providerBox.setBounds (rowA.removeFromLeft (170));
    rowA.removeFromLeft (10);
    modelLabel.setBounds (rowA.removeFromLeft (42));
    modelEditor.setBounds (rowA);
    area.removeFromTop (5);

    auto rowB = area.removeFromTop (26);
    endpointLabel.setBounds (rowB.removeFromLeft (60));
    endpointEditor.setBounds (rowB);
    area.removeFromTop (5);

    auto rowC = area.removeFromTop (26);
    apiKeyLabel.setBounds (rowC.removeFromLeft (60));
    apiKeyEditor.setBounds (rowC);
    area.removeFromTop (7);

    promptEditor.setBounds (area.removeFromTop (48));
    area.removeFromTop (7);

    auto rowD = area.removeFromTop (26);
    generateButton.setBounds (rowD.removeFromLeft (96));
    rowD.removeFromLeft (8);
    variationButton.setBounds (rowD.removeFromLeft (96));
    rowD.removeFromLeft (8);
    contextToggle.setBounds (rowD.removeFromLeft (150));
    rowD.removeFromLeft (8);
    statusLabel.setBounds (rowD);
    area.removeFromTop (7);

    // Bottom: library | preview | tools column.
    auto libraryColumn = area.removeFromLeft (160);
    libraryLabel.setBounds (libraryColumn.removeFromTop (16));
    importButton.setBounds (libraryColumn.removeFromBottom (24));
    libraryColumn.removeFromBottom (5);
    libraryList.setBounds (libraryColumn);
    area.removeFromLeft (8);

    auto toolsColumn = area.removeFromRight (104);
    humanizeLabel.setBounds (toolsColumn.removeFromTop (14));
    humanizeSlider.setBounds (toolsColumn.removeFromTop (76));
    toolsColumn.removeFromTop (4);
    saveAsButton.setBounds (toolsColumn.removeFromBottom (24));
    toolsColumn.removeFromBottom (5);
    dragSource.setBounds (toolsColumn);
    area.removeFromRight (8);

    preview.setBounds (area);
}
