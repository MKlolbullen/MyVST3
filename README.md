# MyVST3

A Linux-compatible all-in-one channel strip / mastering VST3 for REAPER, built with [JUCE 8](https://juce.com) and CMake — with an AI MIDI generator built in.

The signal chain is **Input Gain → EQ → Compressor → Reverb → Limiter → Output Gain**, presented as a tabbed UI. Every section has its own bypass, all parameters are host-automatable, and the full state saves/restores with the REAPER project via the `AudioProcessorValueTreeState`.

## The sections

### Equalizer

![EQ tab](docs/images/eq.png)

Five bands — high-pass, low shelf, two parametric peaks, high shelf — with a real-time FFT spectrum analyser (2048-point, peak-hold with decay) rendered behind the combined frequency-response curve. The white curve recomputes live as you turn knobs, so you see your EQ moves against the actual signal.

### Compressor

![Compressor tab](docs/images/compressor.png)

A custom soft-knee, stereo-linked compressor (written from scratch in `dsp/GRCompressor.h` so it can expose its gain reduction for metering). The display shows the transfer curve with the threshold marker and knee, next to an animated gain-reduction meter with a numeric readout.

### Reverb

![Reverb tab](docs/images/reverb.png)

Room size, damping, stereo width, and dry/wet mix.

### Master

![Master tab](docs/images/master.png)

Input/output gain, a brickwall limiter (ceiling + release), LED-segment stereo in/out meters, and a momentary **LUFS** readout (K-weighted per ITU-R BS.1770).

### AI MIDI generator

![Generate tab](docs/images/generate.png)

Describe what you want — *"a moody 8-bar lo-fi chord progression in F minor with a slow melody on top"* — and the plugin asks an LLM to compose it, previews the result on a piano roll, and writes a standard `.mid` file you **drag straight onto a REAPER track**. Bring your own API key: Anthropic (default, `claude-opus-4-8`) or any OpenAI-compatible endpoint (which includes local servers such as Ollama).

- **Variation** — regenerates using the last prompt with the current notes sent as context: same character and harmony, new rhythm/voicings/details.
- **Send as context** — flips the Generate button into "complementary part" mode: the current material goes along with your prompt, and the model writes a part that fits it (e.g. load a chord progression, ask for a bassline).
- **Humanize** — non-destructive timing/length/velocity jitter, plus sustain-pedal (CC64) events whose pressure varies per bar. Turn it back to 0 and the original performance returns.
- **Library** — every result lands in `~/Documents/MyVST3-MIDI/` and shows up in the list; double-click to reload one. **Import...** copies an external `.mid` into the library so you can humanize it or use it as context. Imported files are never overwritten — edits go to an `-edit` sibling.

Notes on keys and files: the API key is stored (plain text) in `~/.config/MyVST3/MyVST3.settings` — machine-local, never in the plugin state or your REAPER project files. The Anthropic path uses structured outputs (a JSON schema) so responses are guaranteed parseable; OpenAI-compatible endpoints are prompted for strict JSON and parsed defensively.

### Multi-track arranger

![Tracks tab](docs/images/tracks.png)

One prompt, a whole arrangement. **Generate All** asks the model for a coherent set of parts (typically drums + bass + chords/picking + melody), each landing as its own `.mid` file in the library — drums on MIDI channel 10 with GM drum-map pitches, pitched tracks with fitting General MIDI program numbers. The track list shows each part with a colored role chip; select one to preview it and drag just that part to a REAPER track, or use **Drag ALL tracks** for the combined format-1 file (one REAPER track per part).

**Create Track** grows an arrangement one part at a time: pick an instrument from the dropdown (Drums, Bass, Guitar picking, Chords/Keys, Melody, Pads) and the model writes one new track that complements what's already in the list — same key and tempo, rhythmically interlocking, sent the existing tracks as context. It also works from an empty list if you just want a single drum groove or bassline. **Remove** drops a part and rewrites the full mix. API settings are shared with the Generate tab.

### Tap pattern

![Tap tab](docs/images/tap.png)

Got a beat in your head? Tap it in, Superior-Drummer-style. Arm an articulation — Kick, Snare, Rimshot, Clap, Hats, Ride, Crash, Toms — by clicking its pad or pressing its number key (**1–0**), hit **Record**, and after a one-bar click count-in, tap your pattern with the pad or the **spacebar**. While you record, any layers you've already tapped play back through the plugin (synthesized drum voicings), so you build the groove layer by layer: kick first, snare over it, hats on top. Taps snap to the quantize grid (1/8, 1/16, 1/32, or off), the pattern shows on a drum-grid display, and every change rewrites a channel-10 `.mid` ready to drag into REAPER (it shows up in the Library too).

Then **Expand (AI)** sends your tapped groove to the model with instructions to keep it as the core and grow it into a full 8-bar performance — ghost notes, hi-hat detail, velocity dynamics, a fill at the end. The screenshot above is exactly that: a tapped quarter-note kick + backbeat snare, expanded into a 101-note performance. **Play** auditions the pattern through the plugin output at any point.

### MIDI library

![Library tab](docs/images/library.png)

Everything you've saved, in one browsable view. The default sort groups files **by instrument** — and the instrument isn't guessed from the filename: each `.mid` is parsed, so drum parts are recognized by channel-10 notes, pitched parts by their General MIDI program number (bass 32–39, guitar 24–31, keys 0–23, leads 80+, pads/strings 40–55), and files with three or more note tracks land under *Arrangements*. Filename keywords are only the fallback. Alternative sorts: newest first, or by name. Select a file to preview its notes and drag it to REAPER; Delete and Open Folder do what they say. The list refreshes itself every time you switch to the tab.

### Sample shaper

![Sample tab](docs/images/sample.png)

The audio mangling workbench. Import a WAV/AIFF/FLAC/OGG (or double-click one from the `~/Documents/MyVST3-Samples` list), then sculpt:

- **Volume curve** — double-click adds a breakpoint, drag to shape, right-click removes. With enough points you can draw genuinely unusual envelopes — gates, swells, tremolo ramps. The dim shape is the original audio and the bright shape is the audio *after* the curve, so edits read instantly.
- **Stretch** (0.25×–4×) — drag the file out longer or compress it shorter, resampler-style (pitch follows, like tape speed).
- **Squash** — a one-knob compressor (built on the plugin's own compressor DSP, run offline) that flattens dynamics progressively, with automatic makeup gain and clip protection.
- **Slicing** — cut into 2/4/8/16 equal slices or auto-detected **transient slices**; markers show as dashed lines on the waveform. Render writes each slice as its own WAV, and the **Drag all slices** zone drops the whole set onto REAPER in one gesture.
- **Play/Stop** — audition the fully processed result through the plugin's output *before* rendering, so you hear the curve, stretch and squash without touching disk.
- **Normalize** and **Reverse** round out the chain (slice markers mirror correctly when reversed).

**Render** writes a new 24-bit WAV (plus slices) next to the original — sources are never overwritten. More mini-effects (pitch envelopes, filter curves, stutter) can hang off this same editor pattern later.

## Project layout

```
CMakeLists.txt            # build config; JUCE is fetched automatically
src/
  PluginProcessor.*       # signal chain, parameters, state save/load
  PluginEditor.*          # editor shell: header bar + tabs
  dsp/GRCompressor.h      # custom compressor exposing gain reduction for the meter
  dsp/SpectrumSource.h    # audio-thread FFT block collector for the analyser
  dsp/LoudnessMeter.h     # K-weighted momentary LUFS
  ai/MidiGenerator.*      # background-thread LLM call + MIDI file I/O + humanize
  ui/Theme.h              # colors, LookAndFeel (glossy knobs, pill toggles), LedMeter
  ui/Views.*              # EqView, CompressorView, ReverbView, MasterView
  ui/GenView.*            # AI MIDI generator tab (library, piano roll, drag source)
```

## Building on Linux

Install the toolchain and JUCE's Linux dependencies (Debian/Ubuntu names):

```bash
sudo apt update
sudo apt install build-essential cmake git pkg-config \
    libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev \
    libxcursor-dev libfreetype-dev libfontconfig1-dev libcurl4-openssl-dev \
    libwebkit2gtk-4.1-dev libgtk-3-dev
```

Then:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

The first configure downloads JUCE (pinned to a release tag), so it takes a few minutes once.

## Installing into REAPER

`COPY_PLUGIN_AFTER_BUILD` is enabled, so the build automatically copies the plugin to `~/.vst3/MyVST3.vst3` — REAPER's default Linux VST3 location. In REAPER: **Options → Preferences → Plug-ins → VST → Re-scan**, then insert "MyVST3" on a track.

To install manually instead:

```bash
cp -r build/MyVST3_artefacts/Release/VST3/MyVST3.vst3 ~/.vst3/
```

A standalone app is also built (`build/MyVST3_artefacts/Release/Standalone/MyVST3`) — handy for quick UI iteration without launching REAPER.

## Where to extend

- **New parameters**: add them in `createParameterLayout()` (PluginProcessor.cpp), give them an ID in `ParamIDs`, attach a control in the relevant view. State saving comes for free via the APVTS.
- **New sections**: add a module to the chain in `processBlock()`, create a view in `src/ui/Views.*`, and register it as a tab in `PluginEditor.cpp`; `juce::dsp` (already linked) has more building blocks (convolution, oscillators, waveshapers, delay lines).
- **Better analysers**: the spectrum, GR meter, and LUFS readout show the pattern — the processor publishes lock-free data, the UI polls it on a timer.
- **More formats**: add `LV2` to `FORMATS` in CMakeLists.txt (REAPER also loads LV2 on Linux), or CLAP via [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions). macOS/Windows builds need no code changes — JUCE handles the platform layer.
- **REAPER-specific integration**: VST3 plugins can access REAPER's extension API for embedded UI, FX param naming, etc. — see JUCE's `VST3ClientExtensions` and REAPER's [reaper_plugin_fx_embed.h](https://github.com/justinfrankel/reaper-sdk).

## License note

JUCE is dual-licensed (AGPLv3 / commercial). Under the free tier this project should remain open source (AGPLv3-compatible) unless you get a JUCE license.
