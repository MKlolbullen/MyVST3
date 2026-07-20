#include "SampleView.h"
#include "../dsp/GRCompressor.h"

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

void VolumeCurveEditor::setSliceMarkers (std::vector<float> markers)
{
    sliceMarkers = std::move (markers);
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

    // Slice markers.
    if (! sliceMarkers.empty())
    {
        g.setColour (theme::comp.withAlpha (0.8f));
        const float dashes[] = { 4.0f, 4.0f };
        for (auto marker : sliceMarkers)
        {
            const auto x = area.getX() + marker * area.getWidth();
            g.drawDashedLine (juce::Line<float> (x, area.getY(), x, area.getBottom()), dashes, 2, 1.2f);
        }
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

SampleView::SampleView (MyVST3Processor& processor) : proc (processor)
{
    formatManager.registerBasicFormats();

    editor.onCurveChanged = [this]
    {
        renderedFile = juce::File();
        dragSource.setFile (juce::File());
    };
    addAndMakeVisible (editor);

    auto setupCaption = [this] (juce::Label& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (juce::FontOptions (12.0f));
        label.setColour (juce::Label::textColourId, theme::dimText);
        addAndMakeVisible (label);
    };
    setupCaption (samplesLabel, "SAMPLES");
    setupCaption (stretchLabel, "Stretch");
    setupCaption (squashLabel, "Squash");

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

    playButton.setColour (juce::TextButton::buttonColourId, theme::eq.withAlpha (0.15f));
    playButton.setColour (juce::TextButton::textColourOffId, theme::eq);
    playButton.onClick = [this] { toggleAudition(); };
    addAndMakeVisible (playButton);

    normalizeToggle.setColour (juce::ToggleButton::textColourId, theme::dimText);
    reverseToggle.setColour (juce::ToggleButton::textColourId, theme::dimText);
    addAndMakeVisible (normalizeToggle);
    addAndMakeVisible (reverseToggle);

    // Stretch: output length multiplier. 2.0 drags the sample out to twice
    // the length (pitch drops, tape-style); 0.5 compresses it to half.
    stretchSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    stretchSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 18);
    stretchSlider.setRange (0.25, 4.0, 0.01);
    stretchSlider.setSkewFactorFromMidPoint (1.0);
    stretchSlider.setValue (1.0, juce::dontSendNotification);
    stretchSlider.setTextValueSuffix ("x");
    stretchSlider.setColour (juce::Slider::trackColourId, theme::gen.withAlpha (0.5f));
    stretchSlider.setColour (juce::Slider::thumbColourId, theme::gen);
    addAndMakeVisible (stretchSlider);

    // Squash: one-knob compressor (threshold/ratio scale with the amount).
    squashSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    squashSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 18);
    squashSlider.setRange (0.0, 100.0, 1.0);
    squashSlider.setTextValueSuffix ("%");
    squashSlider.setColour (juce::Slider::trackColourId, theme::comp.withAlpha (0.5f));
    squashSlider.setColour (juce::Slider::thumbColourId, theme::comp);
    addAndMakeVisible (squashSlider);

    sliceBox.addItem ("No slices", 1);
    sliceBox.addItem ("2 slices", 2);
    sliceBox.addItem ("4 slices", 3);
    sliceBox.addItem ("8 slices", 4);
    sliceBox.addItem ("16 slices", 5);
    sliceBox.addItem ("Transient slices", 6);
    sliceBox.setSelectedId (1, juce::dontSendNotification);
    sliceBox.onChange = [this] { updateSliceMarkers(); };
    addAndMakeVisible (sliceBox);

    dragSource.setCaption ("Drag WAV\nto REAPER");
    sliceDrag.setCaption ("Drag all\nslices");
    addAndMakeVisible (dragSource);
    addAndMakeVisible (sliceDrag);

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
    startTimerHz (5);
}

SampleView::~SampleView()
{
    proc.stopAudition();
}

void SampleView::visibilityChanged()
{
    if (isVisible())
        refreshList();
}

void SampleView::timerCallback()
{
    playButton.setButtonText (proc.isAuditioning() ? "Stop" : "Play");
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
    sliceFiles.clear();

    editor.setWaveform (&sourceBuffer);
    updateSliceMarkers();
    dragSource.setFile (juce::File());
    sliceDrag.setFiles ({});
    setStatus (file.getFileName() + "  (" + juce::String (numSamples / reader->sampleRate, 1)
                   + "s, " + juce::String ((int) reader->numChannels) + " ch)",
               theme::dimText);
    return true;
}

//==============================================================================
// Processing

juce::AudioBuffer<float> SampleView::processChain() const
{
    const auto numChannels = sourceBuffer.getNumChannels();
    const auto sourceLength = sourceBuffer.getNumSamples();
    juce::AudioBuffer<float> processed;
    if (sourceLength < 2)
        return processed;

    // 1. Stretch/compress the timeline (resampler-style: pitch follows).
    const auto stretch = stretchSlider.getValue();
    const auto outLength = juce::jmax (2, (int) (sourceLength * stretch));
    processed.setSize (numChannels, outLength);

    for (int ch = 0; ch < numChannels; ++ch)
    {
        const auto* in = sourceBuffer.getReadPointer (ch);
        auto* out = processed.getWritePointer (ch);
        for (int i = 0; i < outLength; ++i)
        {
            const auto position = juce::jmin ((double) sourceLength - 1.001,
                                              i / stretch);
            const auto index = (int) position;
            const auto frac = (float) (position - index);
            out[i] = in[index] + frac * (in[index + 1] - in[index]);
        }
    }

    // 2. Volume curve over the (stretched) timeline.
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* out = processed.getWritePointer (ch);
        for (int i = 0; i < outLength; ++i)
            out[i] *= editor.gainAt ((float) i / (float) (outLength - 1));
    }

    // 3. Squash: one-knob compression via our own compressor, offline.
    const auto squash = (float) (squashSlider.getValue() / 100.0);
    if (squash > 0.01f)
    {
        const auto threshold = -40.0f * squash;
        const auto ratio = 3.0f + 5.0f * squash;
        const auto makeup = -threshold * (1.0f - 1.0f / ratio) * 0.7f;

        GRCompressor squasher;
        squasher.prepare (sourceSampleRate);
        squasher.setParameters (threshold, ratio, 4.0f, 80.0f, makeup);
        squasher.process (processed);

        // The auto-makeup can push peaks past full scale; pull back rather
        // than letting the 24-bit write clip.
        const auto peak = processed.getMagnitude (0, outLength);
        if (peak > 0.985f)
            processed.applyGain (0.985f / peak);
    }

    // 4/5. Reverse and normalize.
    if (reverseToggle.getToggleState())
        processed.reverse (0, outLength);

    if (normalizeToggle.getToggleState())
    {
        const auto peak = processed.getMagnitude (0, outLength);
        if (peak > 1.0e-6f)
            processed.applyGain (0.98f / peak);
    }

    return processed;
}

std::vector<float> SampleView::detectTransients (const juce::AudioBuffer<float>& buffer,
                                                 double sampleRate)
{
    constexpr int window = 512;
    const auto numSamples = buffer.getNumSamples();
    if (numSamples < window * 4)
        return {};

    std::vector<float> energy;
    for (int start = 0; start + window <= numSamples; start += window)
    {
        auto sum = 0.0f;
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            const auto* data = buffer.getReadPointer (ch);
            for (int i = start; i < start + window; ++i)
                sum += data[i] * data[i];
        }
        energy.push_back (sum);
    }

    const auto maxEnergy = *std::max_element (energy.begin(), energy.end());
    if (maxEnergy <= 0.0f)
        return {};

    const auto minGap = juce::jmax (1, (int) (0.05 * sampleRate / window));
    std::vector<float> markers;
    auto lastOnset = -minGap;

    for (int i = 1; i < (int) energy.size(); ++i)
    {
        if (energy[(size_t) i] > 1.6f * energy[(size_t) i - 1]
            && energy[(size_t) i] > 0.05f * maxEnergy
            && i - lastOnset >= minGap)
        {
            const auto position = (float) i * window / (float) numSamples;
            if (position > 0.01f && position < 0.99f)
                markers.push_back (position);
            lastOnset = i;

            if (markers.size() >= 32)
                break;
        }
    }
    return markers;
}

void SampleView::updateSliceMarkers()
{
    std::vector<float> markers;
    const auto mode = sliceBox.getSelectedId();

    if (sourceBuffer.getNumSamples() > 0)
    {
        if (mode >= 2 && mode <= 5)
        {
            const int counts[] = { 2, 4, 8, 16 };
            const auto count = counts[mode - 2];
            for (int i = 1; i < count; ++i)
                markers.push_back ((float) i / (float) count);
        }
        else if (mode == 6)
        {
            markers = detectTransients (sourceBuffer, sourceSampleRate);
        }
    }

    editor.setSliceMarkers (markers);
    sliceFiles.clear();
    sliceDrag.setFiles ({});
}

std::vector<float> SampleView::currentSliceBoundaries() const
{
    std::vector<float> boundaries { 0.0f };
    const auto mode = sliceBox.getSelectedId();

    if (mode >= 2 && mode <= 5)
    {
        const int counts[] = { 2, 4, 8, 16 };
        const auto count = counts[mode - 2];
        for (int i = 1; i < count; ++i)
            boundaries.push_back ((float) i / (float) count);
    }
    else if (mode == 6)
    {
        for (auto m : detectTransients (sourceBuffer, sourceSampleRate))
            boundaries.push_back (m);
    }

    boundaries.push_back (1.0f);

    // Reversing flips the timeline; mirror the boundaries to match.
    if (reverseToggle.getToggleState())
    {
        for (auto& b : boundaries)
            b = 1.0f - b;
        std::sort (boundaries.begin(), boundaries.end());
    }
    return boundaries;
}

void SampleView::renderSample()
{
    auto processed = processChain();
    if (processed.getNumSamples() == 0)
    {
        setStatus ("Load a sample first.", theme::dimText);
        return;
    }

    sampleDirectory().createDirectory();
    juce::WavAudioFormat wavFormat;

    auto writeRegion = [this, &wavFormat, &processed] (const juce::File& target,
                                                       int start, int length) -> bool
    {
        target.deleteFile();
        auto stream = std::make_unique<juce::FileOutputStream> (target);
        if (! stream->openedOk())
            return false;

        std::unique_ptr<juce::AudioFormatWriter> writer (
            wavFormat.createWriterFor (stream.get(), sourceSampleRate,
                                       (unsigned int) processed.getNumChannels(), 24, {}, 0));
        if (writer == nullptr)
            return false;
        stream.release();   // writer owns the stream now

        juce::AudioBuffer<float> region (processed.getNumChannels(), length);
        for (int ch = 0; ch < processed.getNumChannels(); ++ch)
            region.copyFrom (ch, 0, processed, ch, start, length);
        writer->writeFromAudioSampleBuffer (region, 0, length);
        return true;
    };

    const auto stem = sourceFile.getFileNameWithoutExtension();
    renderedFile = sampleDirectory().getChildFile (stem + "-curve.wav").getNonexistentSibling();

    if (! writeRegion (renderedFile, 0, processed.getNumSamples()))
    {
        setStatus ("Could not write " + renderedFile.getFileName(), theme::danger);
        return;
    }

    // Slices of the processed audio.
    sliceFiles.clear();
    const auto boundaries = currentSliceBoundaries();
    if (boundaries.size() > 2)
    {
        const auto total = processed.getNumSamples();
        for (size_t i = 0; i + 1 < boundaries.size(); ++i)
        {
            const auto start = (int) (boundaries[i] * total);
            const auto length = juce::jmax (1, (int) (boundaries[i + 1] * total) - start);
            auto sliceFile = sampleDirectory().getChildFile (
                stem + "-slice" + juce::String ((int) i + 1).paddedLeft ('0', 2) + ".wav")
                .getNonexistentSibling();

            if (writeRegion (sliceFile, start, length))
                sliceFiles.add (sliceFile);
        }
    }

    dragSource.setFile (renderedFile);
    sliceDrag.setFiles (sliceFiles);
    refreshList();

    auto message = "Rendered " + renderedFile.getFileName();
    if (! sliceFiles.isEmpty())
        message += " + " + juce::String (sliceFiles.size()) + " slices";
    setStatus (message, theme::eq);
}

void SampleView::toggleAudition()
{
    if (proc.isAuditioning())
    {
        proc.stopAudition();
        return;
    }

    auto processed = processChain();
    if (processed.getNumSamples() == 0)
    {
        setStatus ("Load a sample first.", theme::dimText);
        return;
    }
    proc.startAudition (std::move (processed), sourceSampleRate);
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

    auto row1 = area.removeFromTop (26);
    importButton.setBounds (row1.removeFromLeft (86));
    row1.removeFromLeft (8);
    renderButton.setBounds (row1.removeFromLeft (86));
    row1.removeFromLeft (8);
    resetButton.setBounds (row1.removeFromLeft (94));
    row1.removeFromLeft (10);
    normalizeToggle.setBounds (row1.removeFromLeft (108));
    row1.removeFromLeft (4);
    reverseToggle.setBounds (row1.removeFromLeft (96));
    row1.removeFromLeft (8);
    statusLabel.setBounds (row1);
    area.removeFromTop (5);

    auto row2 = area.removeFromTop (26);
    playButton.setBounds (row2.removeFromLeft (64));
    row2.removeFromLeft (10);
    stretchLabel.setBounds (row2.removeFromLeft (48));
    stretchSlider.setBounds (row2.removeFromLeft (160));
    row2.removeFromLeft (10);
    squashLabel.setBounds (row2.removeFromLeft (48));
    squashSlider.setBounds (row2.removeFromLeft (160));
    row2.removeFromLeft (10);
    sliceBox.setBounds (row2.removeFromLeft (130));
    area.removeFromTop (7);

    auto listColumn = area.removeFromLeft (170);
    samplesLabel.setBounds (listColumn.removeFromTop (16));
    sampleList.setBounds (listColumn);
    area.removeFromLeft (8);

    auto toolsColumn = area.removeFromRight (104);
    saveAsButton.setBounds (toolsColumn.removeFromBottom (24));
    toolsColumn.removeFromBottom (5);
    const auto dragHeight = (toolsColumn.getHeight() - 6) / 2;
    dragSource.setBounds (toolsColumn.removeFromTop (dragHeight));
    toolsColumn.removeFromTop (6);
    sliceDrag.setBounds (toolsColumn);
    area.removeFromRight (8);

    editor.setBounds (area);
}
