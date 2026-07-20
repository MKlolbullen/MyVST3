#include "TapView.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr TapArticulation kPads[] = {
        { "Kick",    36 }, { "Snare",  38 }, { "Rimshot", 37 }, { "Clap",   39 },
        { "Cl Hat",  42 }, { "Op Hat", 46 }, { "Ride",    51 }, { "Crash",  49 },
        { "Lo Tom",  45 }, { "Hi Tom", 50 },
    };
    constexpr int kNumPads = (int) std::size (kPads);
    constexpr double kRenderRate = 44100.0;

    int rowForPitch (int pitch)
    {
        for (int i = 0; i < kNumPads; ++i)
            if (kPads[i].pitch == pitch)
                return i;
        return -1;
    }

    juce::Colour rowColour (int row)
    {
        const juce::Colour palette[] = { theme::comp, theme::eq, theme::gen, theme::rev,
                                         theme::master, theme::danger };
        return palette[row % (int) std::size (palette)];
    }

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
// TapPatternView

void TapPatternView::setPattern (const std::vector<GeneratedNote>* notes, double beats,
                                 int armedPitch)
{
    pattern = notes;
    patternBeats = juce::jmax (4.0, beats);
    armed = armedPitch;
    repaint();
}

void TapPatternView::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panelDark);
    g.fillRoundedRectangle (bounds, 5.0f);

    auto area = bounds.reduced (4.0f);
    auto labelColumn = area.removeFromLeft (52.0f);
    const auto rowHeight = area.getHeight() / kNumPads;

    // Row labels + lanes.
    for (int row = 0; row < kNumPads; ++row)
    {
        const auto y = area.getY() + row * rowHeight;
        const auto isArmed = kPads[row].pitch == armed;

        if (isArmed)
        {
            g.setColour (rowColour (row).withAlpha (0.10f));
            g.fillRect (area.getX(), y, area.getWidth(), rowHeight);
        }

        g.setColour (isArmed ? theme::text : theme::dimText);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (kPads[row].name, (int) labelColumn.getX(), (int) y,
                    (int) labelColumn.getWidth() - 4, (int) rowHeight,
                    juce::Justification::centredRight);

        g.setColour (theme::outline.withAlpha (0.35f));
        g.drawHorizontalLine ((int) y, area.getX(), area.getRight());
    }

    // Beat grid (bars strong, beats light).
    for (int beat = 0; beat <= (int) patternBeats; ++beat)
    {
        const auto x = area.getX() + area.getWidth() * beat / (float) patternBeats;
        g.setColour (theme::outline.withAlpha (beat % 4 == 0 ? 0.8f : 0.3f));
        g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
    }

    if (pattern == nullptr || pattern->empty())
    {
        g.setColour (theme::dimText);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("Arm a pad, hit Record, tap your pattern (pad click or Space)",
                    area, juce::Justification::centred);
        return;
    }

    const auto hitWidth = juce::jmax (3.0f, area.getWidth() / (float) (patternBeats * 4) - 2.0f);
    for (const auto& note : *pattern)
    {
        const auto row = rowForPitch (note.pitch);
        if (row < 0)
            continue;

        const auto x = area.getX() + area.getWidth() * (float) (note.startBeats / patternBeats);
        const auto y = area.getY() + row * rowHeight + rowHeight * 0.15f;
        g.setColour (rowColour (row).withAlpha (0.35f + 0.6f * (float) note.velocity / 127.0f));
        g.fillRoundedRectangle (x, y, hitWidth, rowHeight * 0.7f, 2.0f);
    }
}

//==============================================================================
// TapView

juce::File TapView::libraryDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("MyVST3-MIDI");
}

TapView::TapView (MyVST3Processor& processor)
    : proc (processor), settings (makeSettingsOptions())
{
    setWantsKeyboardFocus (true);

    for (int i = 0; i < kNumPads; ++i)
    {
        auto* pad = pads.add (new juce::TextButton (
            juce::String ((i + 1) % 10) + "  " + kPads[i].name));
        pad->setWantsKeyboardFocus (false);
        pad->onClick = [this, i] { padHit (i); };
        addAndMakeVisible (pad);
    }

    bpmLabel.setText ("BPM", juce::dontSendNotification);
    bpmLabel.setFont (juce::FontOptions (12.0f));
    bpmLabel.setColour (juce::Label::textColourId, theme::dimText);
    addAndMakeVisible (bpmLabel);

    bpmEditor.setFont (juce::FontOptions (13.0f));
    bpmEditor.setInputRestrictions (5, "0123456789.");
    bpmEditor.setText ("100");
    bpmEditor.setWantsKeyboardFocus (true);
    addAndMakeVisible (bpmEditor);

    barsBox.addItem ("1 bar", 1);
    barsBox.addItem ("2 bars", 2);
    barsBox.addItem ("4 bars", 3);
    barsBox.setSelectedId (2, juce::dontSendNotification);
    barsBox.onChange = [this]
    {
        const int beats[] = { 4, 8, 16 };
        patternBeats = juce::jmax ((double) beats[barsBox.getSelectedId() - 1], patternBeats
            * (pattern.empty() ? 0.0 : 1.0));
        if (pattern.empty())
            patternBeats = beats[barsBox.getSelectedId() - 1];
        patternChanged();
    };
    addAndMakeVisible (barsBox);

    quantizeBox.addItem ("No quantize", 1);
    quantizeBox.addItem ("1/8", 2);
    quantizeBox.addItem ("1/16", 3);
    quantizeBox.addItem ("1/32", 4);
    quantizeBox.setSelectedId (3, juce::dontSendNotification);
    addAndMakeVisible (quantizeBox);

    recordButton.setColour (juce::TextButton::buttonColourId, theme::danger.withAlpha (0.18f));
    recordButton.setColour (juce::TextButton::textColourOffId, theme::danger);
    recordButton.setWantsKeyboardFocus (false);
    recordButton.onClick = [this] { toggleRecording(); };
    addAndMakeVisible (recordButton);

    playButton.setColour (juce::TextButton::buttonColourId, theme::eq.withAlpha (0.15f));
    playButton.setColour (juce::TextButton::textColourOffId, theme::eq);
    playButton.setWantsKeyboardFocus (false);
    playButton.onClick = [this] { playPattern(); };
    addAndMakeVisible (playButton);

    clearButton.setWantsKeyboardFocus (false);
    clearButton.onClick = [this] { clearArmed(); };
    addAndMakeVisible (clearButton);

    clearAllButton.setWantsKeyboardFocus (false);
    clearAllButton.onClick = [this] { clearAll(); };
    addAndMakeVisible (clearAllButton);

    expandButton.setColour (juce::TextButton::buttonColourId, theme::gen.withAlpha (0.18f));
    expandButton.setColour (juce::TextButton::textColourOffId, theme::gen);
    expandButton.setWantsKeyboardFocus (false);
    expandButton.onClick = [this] { expandPattern(); };
    addAndMakeVisible (expandButton);

    hintLabel.setText ("Keys: 1-0 arm a pad, Space taps it", juce::dontSendNotification);
    hintLabel.setFont (juce::FontOptions (11.0f));
    hintLabel.setColour (juce::Label::textColourId, theme::dimText);
    hintLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (hintLabel);

    statusLabel.setFont (juce::FontOptions (12.0f));
    statusLabel.setColour (juce::Label::textColourId, theme::dimText);
    addAndMakeVisible (statusLabel);

    addAndMakeVisible (patternView);
    dragSource.setCaption ("Drag MIDI\nto REAPER");
    addAndMakeVisible (dragSource);

    armPad (0);
    startTimerHz (12);
}

TapView::~TapView()
{
    proc.stopAudition();
}

void TapView::visibilityChanged()
{
    if (isVisible())
        grabKeyboardFocus();
}

double TapView::currentBpm() const
{
    return juce::jlimit (30.0, 260.0, bpmEditor.getText().getDoubleValue());
}

double TapView::quantizeStep() const
{
    switch (quantizeBox.getSelectedId())
    {
        case 2: return 0.5;
        case 3: return 0.25;
        case 4: return 0.125;
        default: return 0.0;
    }
}

void TapView::setStatus (const juce::String& text, juce::Colour colour)
{
    statusLabel.setColour (juce::Label::textColourId, colour);
    statusLabel.setText (text, juce::dontSendNotification);
}

bool TapView::keyPressed (const juce::KeyPress& key)
{
    if (key.getKeyCode() == juce::KeyPress::spaceKey)
    {
        padHit (armedPad);
        return true;
    }

    const auto c = key.getTextCharacter();
    if (c >= '0' && c <= '9')
    {
        armPad (c == '0' ? 9 : (int) (c - '1'));
        return true;
    }
    return false;
}

void TapView::armPad (int index)
{
    armedPad = juce::jlimit (0, kNumPads - 1, index);
    for (int i = 0; i < pads.size(); ++i)
    {
        const auto isArmed = i == armedPad;
        pads[i]->setColour (juce::TextButton::buttonColourId,
                            isArmed ? rowColour (i).withAlpha (0.30f) : theme::panelDark);
        pads[i]->setColour (juce::TextButton::textColourOffId,
                            isArmed ? theme::text : theme::dimText);
    }
    patternChanged();
}

void TapView::padHit (int index)
{
    armPad (index);

    if (! recording)
        return;

    const auto elapsedSeconds = (juce::Time::getMillisecondCounterHiRes() - recordStartMs) / 1000.0;
    const auto beat = elapsedSeconds * recordBpm / 60.0 - recordCountInBeats;

    if (beat >= -0.15 && beat < recordLoopBeats + 0.15)
        captured.push_back ({ kPads[armedPad].pitch, beat });
}

//==============================================================================
// Recording

void TapView::toggleRecording()
{
    if (recording)
    {
        proc.stopAudition();
        finalizeRecording();
        return;
    }

    recordBpm = currentBpm();
    recordCountInBeats = 4.0;
    recordLoopBeats = patternBeats;
    captured.clear();

    proc.startAudition (renderLoopAudio (true, 1), kRenderRate);
    recordStartMs = juce::Time::getMillisecondCounterHiRes();
    recording = true;
    recordButton.setButtonText ("Stop");
    grabKeyboardFocus();
}

void TapView::finalizeRecording()
{
    recording = false;
    recordButton.setButtonText ("Record");

    const auto step = quantizeStep();
    auto added = 0;

    for (const auto& hit : captured)
    {
        auto beat = hit.beat;
        if (step > 0.0)
            beat = std::round (beat / step) * step;

        // Taps just past the loop end wrap back to the downbeat.
        if (beat >= recordLoopBeats)
            beat -= recordLoopBeats;
        beat = juce::jlimit (0.0, recordLoopBeats - 0.01, beat);

        // Skip duplicates of the same articulation on the same grid slot.
        const auto duplicate = std::any_of (pattern.begin(), pattern.end(),
            [&] (const GeneratedNote& n)
            { return n.pitch == hit.pitch && std::abs (n.startBeats - beat) < 0.06; });

        if (! duplicate)
        {
            pattern.push_back ({ hit.pitch, beat, 0.25, 100 });
            ++added;
        }
    }
    captured.clear();

    std::sort (pattern.begin(), pattern.end(),
               [] (const auto& a, const auto& b) { return a.startBeats < b.startBeats; });

    setStatus (juce::String (added) + " hits added (" + juce::String ((int) pattern.size())
                   + " total)", theme::eq);
    patternChanged();
}

void TapView::timerCallback()
{
    playButton.setButtonText (! recording && proc.isAuditioning() ? "Stop" : "Play");

    if (! recording)
        return;

    const auto elapsedSeconds = (juce::Time::getMillisecondCounterHiRes() - recordStartMs) / 1000.0;
    const auto elapsedBeats = elapsedSeconds * recordBpm / 60.0;

    if (elapsedBeats < recordCountInBeats)
        setStatus ("Count-in: " + juce::String ((int) (recordCountInBeats - elapsedBeats) + 1)
                       + "...", theme::comp);
    else if (elapsedBeats < recordCountInBeats + recordLoopBeats)
        setStatus ("TAP!  (" + juce::String (kPads[armedPad].name) + ", "
                       + juce::String ((int) captured.size()) + " hits)", theme::danger);
    else
        finalizeRecording();
}

void TapView::playPattern()
{
    if (proc.isAuditioning())
    {
        proc.stopAudition();
        return;
    }
    if (pattern.empty())
    {
        setStatus ("Nothing to play yet - tap something first.", theme::dimText);
        return;
    }
    proc.startAudition (renderLoopAudio (false, 0), kRenderRate);
}

void TapView::clearArmed()
{
    const auto pitch = kPads[armedPad].pitch;
    pattern.erase (std::remove_if (pattern.begin(), pattern.end(),
                                   [pitch] (const GeneratedNote& n) { return n.pitch == pitch; }),
                   pattern.end());
    setStatus (juce::String (kPads[armedPad].name) + " cleared", theme::dimText);
    patternChanged();
}

void TapView::clearAll()
{
    pattern.clear();
    setStatus ("Pattern cleared", theme::dimText);
    patternChanged();
}

void TapView::patternChanged()
{
    // Grow the visible loop if hits (e.g. from AI expansion) run past it.
    for (const auto& n : pattern)
        patternBeats = juce::jmax (patternBeats, std::ceil ((n.startBeats + 0.01) / 4.0) * 4.0);

    patternView.setPattern (&pattern, patternBeats, kPads[armedPad].pitch);

    if (pattern.empty())
    {
        dragSource.setFile (juce::File());
        return;
    }

    if (patternFile == juce::File())
        patternFile = libraryDirectory().getChildFile (
            "tap-" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S") + ".mid");

    MidiGenerator::writeMidiFile (pattern, currentBpm(), 0.0f, 0, patternFile, 10, -1);
    dragSource.setFile (patternFile);
}

//==============================================================================
// Audio rendering (click + synthesized drums for tap feedback)

void TapView::synthHit (juce::AudioBuffer<float>& buffer, int startSample,
                        int pitch, float velocity01, juce::Random& rng)
{
    // Rough per-articulation voicings: tone + noise with an exponential decay.
    auto toneHz = 0.0, toneAmp = 0.0, noiseAmp = 0.0, decaySeconds = 0.1;
    switch (pitch)
    {
        case 36: toneHz = 55;   toneAmp = 0.9;  noiseAmp = 0.08; decaySeconds = 0.16; break;
        case 37: toneHz = 850;  toneAmp = 0.35; noiseAmp = 0.35; decaySeconds = 0.05; break;
        case 38: toneHz = 190;  toneAmp = 0.3;  noiseAmp = 0.7;  decaySeconds = 0.14; break;
        case 39: toneAmp = 0.0; noiseAmp = 0.8;  decaySeconds = 0.09; break;
        case 42: noiseAmp = 0.5;  decaySeconds = 0.035; break;
        case 46: noiseAmp = 0.5;  decaySeconds = 0.28; break;
        case 49: noiseAmp = 0.6;  decaySeconds = 0.8;  break;
        case 51: toneHz = 5200; toneAmp = 0.15; noiseAmp = 0.3; decaySeconds = 0.45; break;
        case 45: toneHz = 105;  toneAmp = 0.8;  noiseAmp = 0.06; decaySeconds = 0.18; break;
        case 50: toneHz = 170;  toneAmp = 0.8;  noiseAmp = 0.06; decaySeconds = 0.16; break;
        default: toneHz = 300;  toneAmp = 0.4;  noiseAmp = 0.2;  decaySeconds = 0.1;  break;
    }

    const auto length = juce::jmin ((int) (decaySeconds * 2.5 * kRenderRate),
                                    buffer.getNumSamples() - startSample);
    for (int i = 0; i < length; ++i)
    {
        const auto t = i / kRenderRate;
        const auto env = (float) std::exp (-4.0 * t / decaySeconds);
        auto frequency = toneHz;
        if (pitch == 36)   // kick pitch sweep
            frequency = 45.0 + 70.0 * std::exp (-t * 30.0);

        const auto sample = velocity01 * env
            * ((float) (toneAmp * std::sin (juce::MathConstants<double>::twoPi * frequency * t))
               + (float) noiseAmp * (rng.nextFloat() * 2.0f - 1.0f));

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.addSample (ch, startSample + i, sample * 0.7f);
    }
}

juce::AudioBuffer<float> TapView::renderLoopAudio (bool withClick, int countInBars) const
{
    const auto bpm = recording ? recordBpm : currentBpm();
    const auto secondsPerBeat = 60.0 / bpm;
    const auto countInBeats = countInBars * 4.0;
    const auto totalBeats = countInBeats + patternBeats;
    const auto totalSamples = (int) (totalBeats * secondsPerBeat * kRenderRate) + (int) (0.5 * kRenderRate);

    juce::AudioBuffer<float> buffer (2, totalSamples);
    buffer.clear();
    juce::Random rng (0x7A9);

    if (withClick)
    {
        for (int beat = 0; beat < (int) totalBeats; ++beat)
        {
            const auto start = (int) (beat * secondsPerBeat * kRenderRate);
            const auto accent = beat % 4 == 0;
            const auto inCountIn = beat < (int) countInBeats;
            const auto frequency = accent ? 1500.0 : 1000.0;
            const auto level = (inCountIn ? 0.5f : 0.28f) * (accent ? 1.3f : 1.0f);

            for (int i = 0; i < (int) (0.025 * kRenderRate); ++i)
            {
                const auto t = i / kRenderRate;
                const auto sample = level * (float) std::exp (-t * 120.0)
                                    * (float) std::sin (juce::MathConstants<double>::twoPi * frequency * t);
                for (int ch = 0; ch < 2; ++ch)
                    buffer.addSample (ch, start + i, sample);
            }
        }
    }

    for (const auto& note : pattern)
    {
        const auto start = (int) ((countInBeats + note.startBeats) * secondsPerBeat * kRenderRate);
        if (start < totalSamples - 64)
            synthHit (buffer, start, note.pitch, note.velocity / 127.0f, rng);
    }

    return buffer;
}

//==============================================================================
// AI expansion

void TapView::expandPattern()
{
    if (generator.isBusy() || pattern.empty())
        return;

    settings.reload();
    MidiGenerator::Request request;
    request.useAnthropic = settings.getIntValue ("provider", 1) != 2;
    request.model = settings.getValue ("model", request.useAnthropic ? "claude-opus-4-8" : "gpt-4o");
    request.endpoint = settings.getValue ("endpoint",
        request.useAnthropic ? "https://api.anthropic.com/v1/messages"
                             : "https://api.openai.com/v1/chat/completions");
    request.apiKey = settings.getValue ("apiKey");

    if (request.apiKey.trim().isEmpty())
    {
        setStatus ("Set your API key on the Generate tab first.", theme::danger);
        return;
    }

    request.prompt = "Here is a tapped drum pattern as JSON ("
                     + juce::String ((int) (patternBeats / 4.0)) + " bars at "
                     + juce::String (currentBpm(), 1) + " BPM):\n"
                     + MidiGenerator::notesToJson (pattern, currentBpm())
                     + "\n\nExpand this tapped drum pattern into a full 8-bar performance. "
                       "Keep the tapped hits as the core groove and accents, add fitting "
                       "ghost notes, hi-hat detail, velocity dynamics and a fill near the "
                       "end. Use General MIDI drum-map pitches only "
                       "(36 kick, 38 snare, 37 rimshot, 39 clap, 42/46 hats, 45/50 toms, "
                       "49 crash, 51 ride).";

    expandButton.setEnabled (false);
    setStatus ("Expanding... (this can take a minute)", theme::dimText);

    generator.generate (std::move (request),
                        [safeThis = juce::Component::SafePointer<TapView> (this)] (MidiGenerator::Result result)
                        {
                            if (safeThis == nullptr)
                                return;

                            safeThis->expandButton.setEnabled (true);
                            safeThis->setStatus (result.message,
                                                 result.success ? theme::eq : theme::danger);
                            if (result.success)
                            {
                                safeThis->pattern = result.notes;
                                std::sort (safeThis->pattern.begin(), safeThis->pattern.end(),
                                           [] (const auto& a, const auto& b)
                                           { return a.startBeats < b.startBeats; });
                                safeThis->patternChanged();
                            }
                        });
}

//==============================================================================

void TapView::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);

    auto title = getLocalBounds().reduced (12, 8).removeFromTop (18);
    g.setColour (theme::gen);
    g.fillRect (title.removeFromLeft (4));
    title.removeFromLeft (8);
    g.setColour (theme::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("TAP PATTERN", title, juce::Justification::centredLeft);
}

void TapView::resized()
{
    auto area = getLocalBounds().reduced (12, 8);
    auto titleRow = area.removeFromTop (26);
    hintLabel.setBounds (titleRow.removeFromRight (240));

    auto controls = area.removeFromTop (26);
    bpmLabel.setBounds (controls.removeFromLeft (32));
    bpmEditor.setBounds (controls.removeFromLeft (48));
    controls.removeFromLeft (8);
    barsBox.setBounds (controls.removeFromLeft (78));
    controls.removeFromLeft (8);
    quantizeBox.setBounds (controls.removeFromLeft (104));
    controls.removeFromLeft (8);
    recordButton.setBounds (controls.removeFromLeft (76));
    controls.removeFromLeft (6);
    playButton.setBounds (controls.removeFromLeft (64));
    controls.removeFromLeft (6);
    clearButton.setBounds (controls.removeFromLeft (78));
    controls.removeFromLeft (6);
    clearAllButton.setBounds (controls.removeFromLeft (74));
    controls.removeFromLeft (8);
    statusLabel.setBounds (controls);
    area.removeFromTop (7);

    auto padColumn = area.removeFromLeft (120);
    const auto padHeight = padColumn.getHeight() / kNumPads;
    for (auto* pad : pads)
        pad->setBounds (padColumn.removeFromTop (padHeight).reduced (0, 2));
    area.removeFromLeft (8);

    auto toolsColumn = area.removeFromRight (104);
    expandButton.setBounds (toolsColumn.removeFromBottom (24));
    toolsColumn.removeFromBottom (5);
    dragSource.setBounds (toolsColumn);
    area.removeFromRight (8);

    patternView.setBounds (area);
}
