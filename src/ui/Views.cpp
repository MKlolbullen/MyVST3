#include "Views.h"

namespace
{
    constexpr int titleHeight = 26;

    void layoutKnobRow (juce::Rectangle<int> row, juce::OwnedArray<LabeledKnob>& knobs)
    {
        if (knobs.isEmpty())
            return;

        const auto w = row.getWidth() / knobs.size();
        for (auto* knob : knobs)
            knob->setBounds (row.removeFromLeft (w).reduced (2));
    }

    void drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> bounds,
                           const juce::String& name, juce::Colour accent)
    {
        auto title = bounds.reduced (12, 8).removeFromTop (titleHeight - 8);
        g.setColour (accent);
        g.fillRect (title.removeFromLeft (4));
        title.removeFromLeft (8);
        g.setColour (theme::text);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (name, title, juce::Justification::centredLeft);
    }

    void setupBypass (juce::Component& parent, juce::ToggleButton& button,
                      juce::AudioProcessorValueTreeState& apvts, const char* paramID,
                      std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& attachment)
    {
        parent.addAndMakeVisible (button);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            apvts, paramID, button);
    }

    float frequencyToX (double freq, float width)
    {
        return width * (float) (std::log (freq / 20.0) / std::log (1000.0));
    }
}

//==============================================================================
// EQ

void EqCurve::resized()
{
    responseDirty = true;
    spectrumLevels.assign ((size_t) juce::jmax (1, getWidth()), 0.0f);
}

void EqCurve::refresh()
{
    auto& apvts = proc.apvts;
    const std::array<float, 12> snapshot {
        apvts.getRawParameterValue (ParamIDs::hpfFreq)->load(),
        apvts.getRawParameterValue (ParamIDs::lsFreq)->load(),
        apvts.getRawParameterValue (ParamIDs::lsGain)->load(),
        apvts.getRawParameterValue (ParamIDs::p1Freq)->load(),
        apvts.getRawParameterValue (ParamIDs::p1Gain)->load(),
        apvts.getRawParameterValue (ParamIDs::p1Q)->load(),
        apvts.getRawParameterValue (ParamIDs::p2Freq)->load(),
        apvts.getRawParameterValue (ParamIDs::p2Gain)->load(),
        apvts.getRawParameterValue (ParamIDs::p2Q)->load(),
        apvts.getRawParameterValue (ParamIDs::hsFreq)->load(),
        apvts.getRawParameterValue (ParamIDs::hsGain)->load(),
        apvts.getRawParameterValue (ParamIDs::eqBypass)->load(),
    };

    auto needsRepaint = false;

    if (responseDirty || snapshot != lastSnapshot)
    {
        lastSnapshot = snapshot;
        bypassed = snapshot.back() >= 0.5f;
        responseDirty = false;
        rebuildResponsePath();
        needsRepaint = true;
    }

    if (updateSpectrum())
        needsRepaint = true;

    if (needsRepaint)
        repaint();
}

bool EqCurve::updateSpectrum()
{
    const auto w = (size_t) spectrumLevels.size();
    if (w < 2)
        return false;

    const auto haveNewBlock = proc.spectrum.pull (fftData.data());

    if (haveNewBlock)
    {
        window.multiplyWithWindowingTable (fftData.data(), SpectrumSource::fftSize);
        std::fill (fftData.begin() + SpectrumSource::fftSize, fftData.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (fftData.data());
    }

    auto sr = proc.getSampleRate();
    if (sr <= 0.0)
        sr = 48000.0;
    const auto binWidth = sr / SpectrumSource::fftSize;

    auto changed = false;
    for (size_t x = 0; x < w; ++x)
    {
        auto target = spectrumLevels[x] - 0.025f;   // decay when no new data

        if (haveNewBlock)
        {
            const auto freq = 20.0 * std::pow (1000.0, (double) x / (double) (w - 1));
            const auto bin = juce::jlimit (0, SpectrumSource::fftSize / 2 - 1, (int) (freq / binWidth));
            const auto magnitude = fftData[(size_t) bin] / (0.25f * (float) SpectrumSource::fftSize);
            const auto db = juce::Decibels::gainToDecibels (magnitude, -90.0f);
            target = juce::jmax (target, juce::jmap (db, -90.0f, 0.0f, 0.0f, 1.0f));
        }

        target = juce::jlimit (0.0f, 1.0f, target);
        if (std::abs (target - spectrumLevels[x]) > 0.002f)
        {
            spectrumLevels[x] = target;
            changed = true;
        }
    }
    return changed;
}

void EqCurve::rebuildResponsePath()
{
    responsePath.clear();

    const auto w = getWidth();
    const auto h = (float) getHeight();
    if (w < 2 || h < 2.0f)
        return;

    auto sr = proc.getSampleRate();
    if (sr <= 0.0)
        sr = 48000.0;

    using Coeffs = juce::dsp::IIR::Coefficients<float>;
    const auto& v = lastSnapshot;
    const auto gainFactor = [] (float db) { return juce::Decibels::decibelsToGain (db); };

    const std::array<Coeffs::Ptr, 5> bands {
        Coeffs::makeHighPass  (sr, v[0]),
        Coeffs::makeLowShelf  (sr, v[1], 0.707f, gainFactor (v[2])),
        Coeffs::makePeakFilter (sr, v[3], v[5], gainFactor (v[4])),
        Coeffs::makePeakFilter (sr, v[6], v[8], gainFactor (v[7])),
        Coeffs::makeHighShelf (sr, v[9], 0.707f, gainFactor (v[10])),
    };

    const auto maxFreq = juce::jmin (20000.0, sr * 0.45);

    for (int x = 0; x < w; ++x)
    {
        const auto freq = juce::jmin (maxFreq, 20.0 * std::pow (1000.0, x / (double) (w - 1)));

        auto magnitude = 1.0;
        for (const auto& band : bands)
            magnitude *= band->getMagnitudeForFrequency (freq, sr);

        const auto db = juce::Decibels::gainToDecibels (magnitude, -30.0);
        const auto y  = juce::jlimit (0.0f, h, juce::jmap ((float) db, -18.0f, 18.0f, h, 0.0f));

        if (x == 0)
            responsePath.startNewSubPath (0.0f, y);
        else
            responsePath.lineTo ((float) x, y);
    }
}

void EqCurve::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panelDark);
    g.fillRoundedRectangle (bounds, 5.0f);

    const auto w = bounds.getWidth();
    const auto h = bounds.getHeight();

    // Grid: decade frequencies with labels, plus the 0 dB midline.
    g.setColour (theme::outline.withAlpha (0.55f));
    for (auto freq : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
        g.drawVerticalLine ((int) frequencyToX (freq, w), 2.0f, h - 2.0f);
    g.drawHorizontalLine (getHeight() / 2, 2.0f, w - 2.0f);

    g.setColour (theme::dimText.withAlpha (0.7f));
    g.setFont (juce::FontOptions (9.5f));
    for (auto [freq, name] : { std::pair { 100.0, "100" }, { 1000.0, "1k" }, { 10000.0, "10k" } })
        g.drawText (name, (int) frequencyToX (freq, w) + 3, (int) h - 14, 30, 12,
                    juce::Justification::centredLeft);

    // Live spectrum: filled area with a vertical mint gradient.
    if (spectrumLevels.size() >= 2)
    {
        juce::Path spectrumPath;
        spectrumPath.startNewSubPath (0.0f, h);
        for (size_t x = 0; x < spectrumLevels.size(); ++x)
            spectrumPath.lineTo ((float) x, h * (1.0f - spectrumLevels[x]));
        spectrumPath.lineTo (w, h);
        spectrumPath.closeSubPath();

        juce::ColourGradient gradient (theme::eq.withAlpha (0.45f), 0.0f, 0.0f,
                                       theme::eq.withAlpha (0.04f), 0.0f, h, false);
        g.setGradientFill (gradient);
        g.fillPath (spectrumPath);

        g.setColour (theme::eq.withAlpha (0.8f));
        g.strokePath (spectrumPath, juce::PathStrokeType (1.2f));
    }

    // EQ response curve on top.
    g.setColour (bypassed ? theme::dimText.withAlpha (0.5f) : theme::text);
    g.strokePath (responsePath, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
}

EqView::EqView (MyVST3Processor& processor) : curve (processor)
{
    addAndMakeVisible (curve);

    auto& apvts = processor.apvts;
    auto addKnob = [&apvts] (juce::OwnedArray<LabeledKnob>& row, const char* id, const juce::String& caption)
    {
        row.add (new LabeledKnob (apvts, id, caption, theme::eq));
    };

    addKnob (row1, ParamIDs::hpfFreq, "HPF");
    addKnob (row1, ParamIDs::lsFreq,  "LS Freq");
    addKnob (row1, ParamIDs::lsGain,  "LS Gain");
    addKnob (row1, ParamIDs::hsFreq,  "HS Freq");
    addKnob (row1, ParamIDs::hsGain,  "HS Gain");

    addKnob (row2, ParamIDs::p1Freq, "P1 Freq");
    addKnob (row2, ParamIDs::p1Gain, "P1 Gain");
    addKnob (row2, ParamIDs::p1Q,    "P1 Q");
    addKnob (row2, ParamIDs::p2Freq, "P2 Freq");
    addKnob (row2, ParamIDs::p2Gain, "P2 Gain");
    addKnob (row2, ParamIDs::p2Q,    "P2 Q");

    for (auto* row : { &row1, &row2 })
        for (auto* knob : *row)
            addAndMakeVisible (knob);

    setupBypass (*this, bypassButton, apvts, ParamIDs::eqBypass, bypassAttachment);
}

void EqView::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);
    drawSectionTitle (g, getLocalBounds(), "EQUALIZER", theme::eq);
}

void EqView::resized()
{
    auto area = getLocalBounds().reduced (12, 8);
    auto title = area.removeFromTop (titleHeight);
    bypassButton.setBounds (title.removeFromRight (90));

    curve.setBounds (area.removeFromTop (juce::jmax (60, area.getHeight() * 45 / 100)));
    area.removeFromTop (6);

    const auto rowHeight = area.getHeight() / 2;
    layoutKnobRow (area.removeFromTop (rowHeight), row1);
    layoutKnobRow (area, row2);
}

//==============================================================================
// Compressor

void CompCurve::set (float newThresholdDb, float newRatio)
{
    if (std::abs (newThresholdDb - thresholdDb) > 0.05f || std::abs (newRatio - ratio) > 0.05f)
    {
        thresholdDb = newThresholdDb;
        ratio = newRatio;
        repaint();
    }
}

void CompCurve::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panelDark);
    g.fillRoundedRectangle (bounds, 5.0f);

    const auto w = bounds.getWidth();
    const auto h = bounds.getHeight();
    const auto toX = [w] (float db) { return juce::jmap (db, -60.0f, 0.0f, 0.0f, w); };
    const auto toY = [h] (float db) { return juce::jmap (db, -60.0f, 0.0f, h, 0.0f); };

    // Unity (1:1) reference line.
    g.setColour (theme::outline);
    g.drawLine (0.0f, h, w, 0.0f, 1.0f);

    // Threshold marker.
    g.setColour (theme::comp.withAlpha (0.35f));
    const auto tx = toX (thresholdDb);
    g.drawLine (tx, 0.0f, tx, h, 1.0f);

    // Transfer curve with a soft glow.
    juce::Path curve;
    for (int px = 0; px <= (int) w; ++px)
    {
        const auto inDb  = juce::jmap ((float) px, 0.0f, w, -60.0f, 0.0f);
        const auto outDb = inDb - GRCompressor::gainReductionFor (inDb, thresholdDb, ratio);
        const auto point = juce::Point<float> ((float) px, toY (outDb));

        if (px == 0)
            curve.startNewSubPath (point);
        else
            curve.lineTo (point);
    }
    g.setColour (theme::comp.withAlpha (0.25f));
    g.strokePath (curve, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
    g.setColour (theme::comp);
    g.strokePath (curve, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
}

void GrMeter::setGr (float grDb)
{
    if (std::abs (grDb - gr) > 0.05f)
    {
        gr = grDb;
        repaint();
    }
}

void GrMeter::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panelDark);
    g.fillRoundedRectangle (bounds, 3.0f);

    const auto proportion = juce::jlimit (0.0f, 1.0f, gr / 24.0f);
    auto fill = bounds.removeFromTop (bounds.getHeight() * proportion);
    g.setColour (gr > 12.0f ? theme::danger : theme::comp);
    g.fillRoundedRectangle (fill, 3.0f);
}

CompressorView::CompressorView (MyVST3Processor& processor) : proc (processor)
{
    addAndMakeVisible (curve);
    addAndMakeVisible (meter);

    grLabel.setJustificationType (juce::Justification::centred);
    grLabel.setFont (juce::FontOptions (11.0f));
    grLabel.setColour (juce::Label::textColourId, theme::dimText);
    grLabel.setText ("GR", juce::dontSendNotification);
    addAndMakeVisible (grLabel);

    auto& apvts = proc.apvts;
    for (const auto& [id, caption] : {
             std::pair { ParamIDs::compThreshold, "Threshold" },
             std::pair { ParamIDs::compRatio,     "Ratio" },
             std::pair { ParamIDs::compAttack,    "Attack" },
             std::pair { ParamIDs::compRelease,   "Release" },
             std::pair { ParamIDs::compMakeup,    "Makeup" } })
    {
        auto* knob = knobs.add (new LabeledKnob (apvts, id, caption, theme::comp));
        addAndMakeVisible (knob);
    }

    setupBypass (*this, bypassButton, apvts, ParamIDs::compBypass, bypassAttachment);
}

void CompressorView::update()
{
    curve.set (proc.apvts.getRawParameterValue (ParamIDs::compThreshold)->load(),
               proc.apvts.getRawParameterValue (ParamIDs::compRatio)->load());

    const auto gr = proc.getGainReductionDb();
    meter.setGr (gr);
    grLabel.setText ("GR " + juce::String (gr, 1) + " dB", juce::dontSendNotification);
}

void CompressorView::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);
    drawSectionTitle (g, getLocalBounds(), "COMPRESSOR", theme::comp);
}

void CompressorView::resized()
{
    auto area = getLocalBounds().reduced (12, 8);
    auto title = area.removeFromTop (titleHeight);
    bypassButton.setBounds (title.removeFromRight (90));

    auto top = area.removeFromTop (juce::jmax (80, area.getHeight() * 55 / 100));
    auto meterColumn = top.removeFromRight (54);
    grLabel.setBounds (meterColumn.removeFromBottom (16));
    meter.setBounds (meterColumn.reduced (16, 2));
    curve.setBounds (top);

    area.removeFromTop (6);
    layoutKnobRow (area, knobs);
}

//==============================================================================
// Reverb

ReverbView::ReverbView (MyVST3Processor& processor)
{
    auto& apvts = processor.apvts;
    for (const auto& [id, caption] : {
             std::pair { ParamIDs::revSize,  "Size" },
             std::pair { ParamIDs::revDamp,  "Damping" },
             std::pair { ParamIDs::revWidth, "Width" },
             std::pair { ParamIDs::revMix,   "Mix" } })
    {
        auto* knob = knobs.add (new LabeledKnob (apvts, id, caption, theme::rev));
        addAndMakeVisible (knob);
    }

    setupBypass (*this, bypassButton, apvts, ParamIDs::revBypass, bypassAttachment);
}

void ReverbView::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);
    drawSectionTitle (g, getLocalBounds(), "REVERB", theme::rev);
}

void ReverbView::resized()
{
    auto area = getLocalBounds().reduced (12, 8);
    auto title = area.removeFromTop (titleHeight);
    bypassButton.setBounds (title.removeFromRight (90));

    layoutKnobRow (area.withSizeKeepingCentre (area.getWidth(), juce::jmin (area.getHeight(), 160)),
                   knobs);
}

//==============================================================================
// Master

MasterView::MasterView (MyVST3Processor& processor) : proc (processor)
{
    auto& apvts = proc.apvts;
    for (const auto& [id, caption] : {
             std::pair { ParamIDs::gain,         "Input" },
             std::pair { ParamIDs::outGain,      "Output" },
             std::pair { ParamIDs::limThreshold, "Ceiling" },
             std::pair { ParamIDs::limRelease,   "Lim Release" } })
    {
        auto* knob = knobs.add (new LabeledKnob (apvts, id, caption, theme::master));
        addAndMakeVisible (knob);
    }

    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);

    lufsValue.setJustificationType (juce::Justification::centredRight);
    lufsValue.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    lufsValue.setColour (juce::Label::textColourId, theme::eq);
    addAndMakeVisible (lufsValue);

    lufsCaption.setText ("OUTPUT (LUFS)", juce::dontSendNotification);
    lufsCaption.setJustificationType (juce::Justification::centredRight);
    lufsCaption.setFont (juce::FontOptions (10.5f));
    lufsCaption.setColour (juce::Label::textColourId, theme::dimText);
    addAndMakeVisible (lufsCaption);

    setupBypass (*this, limBypassButton, apvts, ParamIDs::limBypass, limBypassAttachment);
}

void MasterView::update()
{
    inMeter.setLevel (proc.getInLevel());
    outMeter.setLevel (proc.getOutLevel());

    const auto lufs = proc.getMomentaryLufs();
    lufsValue.setText (lufs <= -69.0f ? juce::String ("-inf")
                                      : juce::String (lufs, 1),
                       juce::dontSendNotification);
}

void MasterView::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);
    drawSectionTitle (g, getLocalBounds(), "MASTER", theme::master);

    g.setColour (theme::dimText);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("IN",  inMeter.getX() - 4,  inMeter.getBottom() + 2, inMeter.getWidth() + 8,  14, juce::Justification::centred);
    g.drawText ("OUT", outMeter.getX() - 4, outMeter.getBottom() + 2, outMeter.getWidth() + 8, 14, juce::Justification::centred);

    // LUFS readout box.
    auto lufsBox = lufsValue.getBounds().getUnion (lufsCaption.getBounds()).expanded (10, 6).toFloat();
    g.setColour (theme::panelDark);
    g.fillRoundedRectangle (lufsBox, 5.0f);
    g.setColour (theme::outline);
    g.drawRoundedRectangle (lufsBox, 5.0f, 1.0f);
}

void MasterView::resized()
{
    auto area = getLocalBounds().reduced (12, 8);
    auto title = area.removeFromTop (titleHeight);
    limBypassButton.setBounds (title.removeFromRight (140));

    auto meterColumn = area.removeFromRight (76).reduced (0, 8);
    meterColumn.removeFromBottom (18); // room for IN/OUT captions
    const auto meterWidth = meterColumn.getWidth() / 2;
    inMeter.setBounds (meterColumn.removeFromLeft (meterWidth).reduced (6, 0));
    outMeter.setBounds (meterColumn.reduced (6, 0));

    auto lufsArea = area.removeFromBottom (54).reduced (16, 4);
    lufsCaption.setBounds (lufsArea.removeFromTop (14));
    lufsValue.setBounds (lufsArea);

    layoutKnobRow (area.withSizeKeepingCentre (area.getWidth(), juce::jmin (area.getHeight(), 150)),
                   knobs);
}
