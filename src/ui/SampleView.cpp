#include "SampleView.h"

#include <algorithm>

namespace
{
    constexpr int kPeakSlots = 2048;
    constexpr float kHandleRadius = 5.0f;
    constexpr float kGrabRadius = 9.0f;
}

//==============================================================================
// VolumeCurveEditor

void VolumeCurveEditor::setWaveform (const juce::AudioBuffer<float>* bufferToView)
{
    peaks.assign (kPeakSlots, { 0.0f, 0.0f });
    hasAudio = bufferToView != nullptr && bufferToView->getNumSamples() > 0;

    if (hasAudio)
    {
        const auto numSamples = bufferToView->getNumSamples();
        for (int slot = 0; slot < kPeakSlots; ++slot)
        {
            const auto start = (int) ((juce::int64) slot * numSamples / kPeakSlots);
            const auto end = juce::jmax (start + 1, (int) ((juce::int64) (slot + 1) * numSamples / kPeakSlots));

            auto lo = 0.0f, hi = 0.0f;
            for (int ch = 0; ch < bufferToView->getNumChannels(); ++ch)
            {
                const auto range = bufferToView->findMinMax (ch, start, end - start);
                lo = juce::jmin (lo, range.getStart());
                hi = juce::jmax (hi, range.getEnd());
            }
            peaks[(size_t) slot] = { lo, hi };
        }
    }
    repaint();
}

void VolumeCurveEditor::resetCurve()
{
    points = { { 0.0f, 1.0f }, { 1.0f, 1.0f } };
    repaint();
    notifyChange();
}

float VolumeCurveEditor::gainAt (float x) const
{
    x = juce::jlimit (0.0f, 1.0f, x);
    for (size_t i = 1; i < points.size(); ++i)
    {
        if (x <= points[i].x)
        {
            const auto& a = points[i - 1];
            const auto& b = points[i];
            const auto span = juce::jmax (1.0e-6f, b.x - a.x);
            return juce::jmap ((x - a.x) / span, a.y, b.y);
        }
    }
    return points.back().y;
}

juce::Point<float> VolumeCurveEditor::toPixels (juce::Point<float> n) const
{
    auto area = getLocalBounds().toFloat().reduced (6.0f);
    return { area.getX() + n.x * area.getWidth(),
             area.getY() + (1.0f - n.y) * area.getHeight() };
}

juce::Point<float> VolumeCurveEditor::toNormalized (juce::Point<float> px) const
{
    auto area = getLocalBounds().toFloat().reduced (6.0f);
    return { juce::jlimit (0.0f, 1.0f, (px.x - area.getX()) / area.getWidth()),
             juce::jlimit (0.0f, 1.0f, 1.0f - (px.y - area.getY()) / area.getHeight()) };
}

int VolumeCurveEditor::findPointAt (juce::Point<float> position) const
{
    for (size_t i = 0; i < points.size(); ++i)
        if (toPixels (points[i]).getDistanceFrom (position) < kGrabRadius)
            return (int) i;
    return -1;
}

void VolumeCurveEditor::notifyChange()
{
    if (onCurveChanged)
        onCurveChanged();
}

void VolumeCurveEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto hit = findPointAt (e.position);

    if (e.mods.isRightButtonDown())
    {
        // Remove an interior breakpoint.
        if (hit > 0 && hit < (int) points.size() - 1)
        {
            points.erase (points.begin() + hit);
            repaint();
            notifyChange();
        }
        return;
    }
    draggedIndex = hit;
}

void VolumeCurveEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (draggedIndex < 0)
        return;

    auto n = toNormalized (e.position);

    // Endpoints stay pinned horizontally; interior points stay ordered.
    if (draggedIndex == 0)
        n.x = 0.0f;
    else if (draggedIndex == (int) points.size() - 1)
        n.x = 1.0f;
    else
        n.x = juce::jlimit (points[(size_t) draggedIndex - 1].x + 0.005f,
                            points[(size_t) draggedIndex + 1].x - 0.005f, n.x);

    points[(size_t) draggedIndex] = n;
    repaint();
}

void VolumeCurveEditor::mouseUp (const juce::MouseEvent&)
{
    if (draggedIndex >= 0)
        notifyChange();
    draggedIndex = -1;
}

void VolumeCurveEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (findPointAt (e.position) >= 0)
        return;

    const auto n = toNormalized (e.position);
    const auto insertAt = std::upper_bound (points.begin(), points.end(), n,
                                            [] (const auto& a, const auto& b) { return a.x < b.x; });
    points.insert (insertAt, n);
    repaint();
    notifyChange();
}

void VolumeCurveEditor::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panelDark);
    g.fillRoundedRectangle (bounds, 5.0f);

    auto area = bounds.reduced (6.0f);
    const auto midY = area.getCentreY();
    const auto halfHeight = area.getHeight() * 0.5f;

    if (! hasAudio)
    {
        g.setColour (theme::dimText);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("Import a sample, or double-click one in the list",
                    bounds, juce::Justification::centred);
        return;
    }

    // Original waveform (dim) and curve-shaped waveform (bright).
    const auto slotsPerPixel = (float) kPeakSlots / juce::jmax (1.0f, area.getWidth());
    for (int x = 0; x < (int) area.getWidth(); ++x)
    {
        const auto slot = juce::jlimit (0, kPeakSlots - 1, (int) (x * slotsPerPixel));
        const auto [lo, hi] = peaks[(size_t) slot];
        const auto px = area.getX() + (float) x;

        g.setColour (theme::dimText.withAlpha (0.25f));
        g.drawVerticalLine ((int) px, midY - hi * halfHeight, midY - lo * halfHeight);

        const auto gain = gainAt ((float) x / area.getWidth());
        g.setColour (theme::eq.withAlpha (0.85f));
        g.drawVerticalLine ((int) px, midY - hi * gain * halfHeight, midY - lo * gain * halfHeight);
    }

    // The curve itself.
    juce::Path curve;
    for (size_t i = 0; i < points.size(); ++i)
    {
        const auto p = toPixels (points[i]);
        if (i == 0)
            curve.startNewSubPath (p);
        else
            curve.lineTo (p);
    }
    g.setColour (theme::gen.withAlpha (0.3f));
    g.strokePath (curve, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
    g.setColour (theme::gen);
    g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    for (const auto& point : points)
    {
        const auto p = toPixels (point);
        g.setColour (theme::panelDark);
        g.fillEllipse (p.x - kHandleRadius, p.y - kHandleRadius, kHandleRadius * 2, kHandleRadius * 2);
        g.setColour (theme::gen);
        g.drawEllipse (p.x - kHandleRadius, p.y - kHandleRadius, kHandleRadius * 2, kHandleRadius * 2, 1.6f);
    }
}

//==============================================================================
// SampleView

juce::File SampleView::sampleDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("MyVST3-Samples");
}

SampleView::SampleView()
{
    formatManager.registerBasicFormats();

    editor.onCurveChanged = [this]
    {
        renderedFile = juce::File();
        dragSource.setFile ({});
    };
    addAndMakeVisible (editor);

    samplesLabel.setText ("SAMPLES", juce::dontSendNotification);
    samplesLabel.setFont (juce::FontOptions (12.0f));
    samplesLabel.setColour (juce::Label::textColourId, theme::dimText);
    addAndMakeVisible (samplesLabel);

    hintLabel.setText ("Double-click: add point / load file. Right-click: remove point.",
                       juce::dontSendNotification);
    hintLabel.setFont (juce::FontOptions (11.0f));
    hintLabel.setColour (juce::Label::textColourId, theme::dimText);
    hintLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (hintLabel);

    statusLabel.setFont (juce::FontOptions (12.0f));
    statusLabel.setColour (juce::Label::textColourId, theme::dimText);
    addAndMakeVisible (statusLabel);

    sampleList.setRowHeight (22);
    sampleList.setColour (juce::ListBox::backgroundColourId, theme::panelDark);
    sampleList.setColour (juce::ListBox::outlineColourId, theme::outline);
    sampleList.setOutlineThickness (1);
    addAndMakeVisible (sampleList);

    importButton.onClick = [this] { importSample(); };
    addAndMakeVisible (importButton);

    renderButton.setColour (juce::TextButton::buttonColourId, theme::gen.withAlpha (0.18f));
    renderButton.setColour (juce::TextButton::textColourOffId, theme::gen);
    renderButton.onClick = [this] { renderSample(); };
    addAndMakeVisible (renderButton);

    resetButton.onClick = [this] { editor.resetCurve(); };
    addAndMakeVisible (resetButton);

    normalizeToggle.setColour (juce::ToggleButton::textColourId, theme::dimText);
    reverseToggle.setColour (juce::ToggleButton::textColourId, theme::dimText);
    addAndMakeVisible (normalizeToggle);
    addAndMakeVisible (reverseToggle);

    dragSource.setCaption ("Drag WAV\nto REAPER");
    addAndMakeVisible (dragSource);

    saveAsButton.onClick = [this]
    {
        if (! renderedFile.existsAsFile())
            return;

        fileChooser = std::make_unique<juce::FileChooser> ("Save sample", renderedFile, "*.wav");
        fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                      | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& chooser)
                                  {
                                      auto target = chooser.getResult();
                                      if (target != juce::File())
                                          renderedFile.copyFileTo (target);
                                  });
    };
    addAndMakeVisible (saveAsButton);

    refreshList();
}

void SampleView::visibilityChanged()
{
    if (isVisible())
        refreshList();
}

void SampleView::setStatus (const juce::String& text, juce::Colour colour)
{
    statusLabel.setColour (juce::Label::textColourId, colour);
    statusLabel.setText (text, juce::dontSendNotification);
}

void SampleView::refreshList()
{
    sampleFiles.clear();
    auto found = sampleDirectory().findChildFiles (juce::File::findFiles, false,
                                                   "*.wav;*.aif;*.aiff;*.flac;*.ogg");
    found.sort();
    for (const auto& f : found)
        sampleFiles.push_back (f);
    sampleList.updateContent();
    sampleList.repaint();
}

void SampleView::paintListBoxItem (int row, juce::Graphics& g, int width, int height,
                                   bool rowIsSelected)
{
    if (row < 0 || row >= (int) sampleFiles.size())
        return;

    if (rowIsSelected)
        g.fillAll (theme::gen.withAlpha (0.15f));

    g.setColour (rowIsSelected ? theme::text : theme::dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (sampleFiles[(size_t) row].getFileName(),
                6, 0, width - 10, height, juce::Justification::centredLeft);
}

void SampleView::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < (int) sampleFiles.size())
        loadSample (sampleFiles[(size_t) row]);
}

void SampleView::importSample()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Import audio file",
        juce::File::getSpecialLocation (juce::File::userHomeDirectory),
        "*.wav;*.aif;*.aiff;*.flac;*.ogg");

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                  | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& chooser)
                              {
                                  auto source = chooser.getResult();
                                  if (! source.existsAsFile())
                                      return;

                                  auto target = sampleDirectory().getChildFile (source.getFileName())
                                                    .getNonexistentSibling();
                                  sampleDirectory().createDirectory();
                                  source.copyFileTo (target);
                                  refreshList();
                                  loadSample (target);
                              });
}

bool SampleView::loadSample (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr)
    {
        setStatus ("Could not read " + file.getFileName(), theme::danger);
        return false;
    }

    // Cap at 5 minutes to keep memory bounded.
    const auto numSamples = (int) juce::jmin (reader->lengthInSamples,
                                              (juce::int64) (reader->sampleRate * 300));
    sourceBuffer.setSize ((int) reader->numChannels, numSamples);
    reader->read (&sourceBuffer, 0, numSamples, 0, true, true);
    sourceSampleRate = reader->sampleRate;
    sourceFile = file;
    renderedFile = juce::File();

    editor.setWaveform (&sourceBuffer);
    dragSource.setFile ({});
    setStatus (file.getFileName() + "  (" + juce::String (numSamples / reader->sampleRate, 1)
                   + "s, " + juce::String ((int) reader->numChannels) + " ch)",
               theme::dimText);
    return true;
}

void SampleView::renderSample()
{
    if (sourceBuffer.getNumSamples() == 0)
    {
        setStatus ("Load a sample first.", theme::dimText);
        return;
    }

    const auto numSamples = sourceBuffer.getNumSamples();
    const auto numChannels = sourceBuffer.getNumChannels();
    juce::AudioBuffer<float> processed (numChannels, numSamples);

    for (int ch = 0; ch < numChannels; ++ch)
    {
        const auto* in = sourceBuffer.getReadPointer (ch);
        auto* out = processed.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
            out[i] = in[i] * editor.gainAt ((float) i / (float) juce::jmax (1, numSamples - 1));
    }

    if (reverseToggle.getToggleState())
        processed.reverse (0, numSamples);

    if (normalizeToggle.getToggleState())
    {
        const auto peak = processed.getMagnitude (0, numSamples);
        if (peak > 1.0e-6f)
            processed.applyGain (0.98f / peak);
    }

    sampleDirectory().createDirectory();
    renderedFile = sampleDirectory().getChildFile (
        sourceFile.getFileNameWithoutExtension() + "-curve.wav").getNonexistentSibling();

    juce::WavAudioFormat wavFormat;
    auto stream = std::make_unique<juce::FileOutputStream> (renderedFile);
    if (! stream->openedOk())
    {
        setStatus ("Could not write " + renderedFile.getFileName(), theme::danger);
        return;
    }

    std::unique_ptr<juce::AudioFormatWriter> writer (
        wavFormat.createWriterFor (stream.get(), sourceSampleRate,
                                   (unsigned int) numChannels, 24, {}, 0));
    if (writer == nullptr)
    {
        setStatus ("Could not create WAV writer.", theme::danger);
        return;
    }
    stream.release();   // writer owns the stream now

    writer->writeFromAudioSampleBuffer (processed, 0, numSamples);
    writer.reset();

    dragSource.setFile (renderedFile);
    refreshList();
    setStatus ("Rendered " + renderedFile.getFileName(), theme::eq);
}

//==============================================================================

void SampleView::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);

    auto title = getLocalBounds().reduced (12, 8).removeFromTop (18);
    g.setColour (theme::gen);
    g.fillRect (title.removeFromLeft (4));
    title.removeFromLeft (8);
    g.setColour (theme::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("SAMPLE SHAPER", title, juce::Justification::centredLeft);
}

void SampleView::resized()
{
    auto area = getLocalBounds().reduced (12, 8);
    auto titleRow = area.removeFromTop (26);
    hintLabel.setBounds (titleRow.removeFromRight (330));

    auto actions = area.removeFromTop (26);
    importButton.setBounds (actions.removeFromLeft (86));
    actions.removeFromLeft (8);
    renderButton.setBounds (actions.removeFromLeft (86));
    actions.removeFromLeft (8);
    resetButton.setBounds (actions.removeFromLeft (94));
    actions.removeFromLeft (10);
    normalizeToggle.setBounds (actions.removeFromLeft (108));
    actions.removeFromLeft (4);
    reverseToggle.setBounds (actions.removeFromLeft (96));
    actions.removeFromLeft (8);
    statusLabel.setBounds (actions);
    area.removeFromTop (7);

    auto listColumn = area.removeFromLeft (180);
    samplesLabel.setBounds (listColumn.removeFromTop (16));
    listColumn.removeFromBottom (0);
    sampleList.setBounds (listColumn);
    area.removeFromLeft (8);

    auto toolsColumn = area.removeFromRight (104);
    saveAsButton.setBounds (toolsColumn.removeFromBottom (24));
    toolsColumn.removeFromBottom (5);
    dragSource.setBounds (toolsColumn);
    area.removeFromRight (8);

    editor.setBounds (area);
}
