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
        g.drawText ("Generated notes appear here", bounds, juce::Justification::centred);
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
    generateButton.onClick = [this] { startGeneration(); };
    addAndMakeVisible (generateButton);

    saveAsButton.onClick = [this]
    {
        if (! lastMidiFile.existsAsFile())
            return;

        fileChooser = std::make_unique<juce::FileChooser> ("Save MIDI file",
                                                           lastMidiFile, "*.mid");
        fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                      | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& chooser)
                                  {
                                      auto target = chooser.getResult();
                                      if (target != juce::File())
                                          lastMidiFile.copyFileTo (target);
                                  });
    };
    addAndMakeVisible (saveAsButton);

    statusLabel.setFont (juce::FontOptions (12.0f));
    statusLabel.setColour (juce::Label::textColourId, theme::dimText);
    addAndMakeVisible (statusLabel);

    addAndMakeVisible (preview);
    addAndMakeVisible (dragSource);

    // Restore saved settings.
    providerBox.setSelectedId (settings.getIntValue ("provider", 1), juce::dontSendNotification);
    const auto useAnthropic = providerBox.getSelectedId() != 2;
    modelEditor.setText (settings.getValue ("model", useAnthropic ? kAnthropicModel : kOpenAiModel));
    endpointEditor.setText (settings.getValue ("endpoint", useAnthropic ? kAnthropicEndpoint : kOpenAiEndpoint));
    apiKeyEditor.setText (settings.getValue ("apiKey"));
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
    settings.saveIfNeeded();
}

void GenView::startGeneration()
{
    if (generator.isBusy())
        return;

    if (apiKeyEditor.getText().trim().isEmpty())
    {
        statusLabel.setText ("Enter your API key first.", juce::dontSendNotification);
        return;
    }
    if (promptEditor.getText().trim().isEmpty())
    {
        statusLabel.setText ("Describe what you want to generate.", juce::dontSendNotification);
        return;
    }

    saveSettings();

    MidiGenerator::Request request;
    request.useAnthropic = providerBox.getSelectedId() != 2;
    request.endpoint = endpointEditor.getText().trim();
    request.model = modelEditor.getText().trim();
    request.apiKey = apiKeyEditor.getText().trim();
    request.prompt = promptEditor.getText();

    generateButton.setEnabled (false);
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
    statusLabel.setColour (juce::Label::textColourId, result.success ? theme::eq : theme::danger);
    statusLabel.setText (result.message, juce::dontSendNotification);

    if (result.success)
    {
        lastMidiFile = result.midiFile;
        preview.setNotes (result.notes);
        dragSource.setFile (result.midiFile);
    }
}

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

    promptEditor.setBounds (area.removeFromTop (52));
    area.removeFromTop (7);

    auto rowD = area.removeFromTop (26);
    generateButton.setBounds (rowD.removeFromLeft (110));
    rowD.removeFromLeft (10);
    statusLabel.setBounds (rowD);
    area.removeFromTop (7);

    auto sideColumn = area.removeFromRight (110);
    dragSource.setBounds (sideColumn.removeFromTop (juce::jmax (40, sideColumn.getHeight() - 32)));
    sideColumn.removeFromTop (6);
    saveAsButton.setBounds (sideColumn);

    area.removeFromRight (8);
    preview.setBounds (area);
}
