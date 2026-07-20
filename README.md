# MyVST3

A Linux-compatible all-in-one channel strip / mastering VST3 for REAPER, built with [JUCE 8](https://juce.com) and CMake.

The signal chain is **Input Gain → EQ → Compressor → Reverb → Limiter → Output Gain**, presented as a tabbed UI with per-section visualizations:

- **EQ** — 5 bands (high-pass, low shelf, two peaks, high shelf) with a real-time FFT spectrum analyser behind the frequency-response curve
- **Compressor** — custom soft-knee, stereo-linked compressor with a transfer-curve display and animated gain-reduction meter
- **Reverb** — size, damping, width, mix
- **Master** — input/output gain, brickwall limiter (ceiling + release), LED-segment in/out meters, and a momentary LUFS readout (K-weighted per ITU-R BS.1770)
- **Generate** — an AI MIDI generator: describe what you want ("a moody 8-bar lo-fi progression in F minor"), and it produces a `.mid` file you drag straight onto a REAPER track. Bring your own LLM API key — Anthropic (default, `claude-opus-4-8`) or any OpenAI-compatible endpoint.

Every section has its own bypass, all parameters are host-automatable, and the full state saves/restores with the REAPER project via the `AudioProcessorValueTreeState`.

## Project layout

```
CMakeLists.txt            # build config; JUCE is fetched automatically
src/
  PluginProcessor.*       # signal chain, parameters, state save/load
  PluginEditor.*          # editor shell: header bar + tabs
  dsp/GRCompressor.h      # custom compressor exposing gain reduction for the meter
  dsp/SpectrumSource.h    # audio-thread FFT block collector for the analyser
  dsp/LoudnessMeter.h     # K-weighted momentary LUFS
  ai/MidiGenerator.*      # background-thread LLM call -> .mid file
  ui/Theme.h              # colors, LookAndFeel (glossy knobs, pill toggles), LedMeter
  ui/Views.*              # EqView, CompressorView, ReverbView, MasterView
  ui/GenView.*            # AI MIDI generator tab (piano roll preview, drag source)
```

## AI MIDI generation notes

- The API key is stored (plain text) in `~/.config/MyVST3/MyVST3.settings` on Linux — machine-local, never in the plugin state or your REAPER project files.
- Generated files land in `~/Documents/MyVST3-MIDI/`; drag the dashed zone onto a REAPER track, or use "Save As...".
- The Anthropic path uses structured outputs (a JSON schema) so responses are guaranteed parseable; OpenAI-compatible endpoints (including local servers like Ollama with an OpenAI facade) are prompted for strict JSON and parsed defensively.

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
- **Better analysers**: the EQ curve and GR meter show the pattern — the processor publishes atomics, the UI polls them on a timer. A spectrum analyser (FFT of the output) drops into the same structure.
- **More formats**: add `LV2` to `FORMATS` in CMakeLists.txt (REAPER also loads LV2 on Linux), or CLAP via [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions). macOS/Windows builds need no code changes — JUCE handles the platform layer.
- **REAPER-specific integration**: VST3 plugins can access REAPER's extension API for embedded UI, FX param naming, etc. — see JUCE's `VST3ClientExtensions` and REAPER's [reaper_plugin_fx_embed.h](https://github.com/justinfrankel/reaper-sdk).

## License note

JUCE is dual-licensed (AGPLv3 / commercial). Under the free tier this project should remain open source (AGPLv3-compatible) unless you get a JUCE license.
