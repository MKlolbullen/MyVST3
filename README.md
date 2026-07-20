# MyVST3

A Linux-compatible VST3 audio plugin for REAPER, built with [JUCE 8](https://juce.com) and CMake.

The starter plugin is a stereo gain effect with a custom UI (rotary gain knob, bypass, live RMS meter). It is deliberately small but structured so it can grow: parameters live in an `AudioProcessorValueTreeState`, the UI is a self-contained `MainView` component, and the build can export more formats later.

## Project layout

```
CMakeLists.txt          # build config; JUCE is fetched automatically
src/
  PluginProcessor.*     # audio/DSP side: parameters, processBlock, state save/load
  PluginEditor.*        # UI side: MainView (knob, bypass, meter)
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

- **New parameters**: add them in `createParameterLayout()` (PluginProcessor.cpp), give them an ID in `ParamIDs`, attach a control in `MainView`. State saving comes for free via the APVTS.
- **DSP**: `processBlock()` is the audio entry point; `juce::dsp` (already linked) has filters, convolution, oscillators, compressors, etc.
- **More views**: `MainView` is a plain component owned by the editor — swap it for a `TabbedComponent` or add sibling views when the UI grows.
- **More formats**: add `LV2` to `FORMATS` in CMakeLists.txt (REAPER also loads LV2 on Linux), or CLAP via [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions). macOS/Windows builds need no code changes — JUCE handles the platform layer.
- **REAPER-specific integration**: VST3 plugins can access REAPER's extension API for embedded UI, FX param naming, etc. — see JUCE's `VST3ClientExtensions` and REAPER's [reaper_plugin_fx_embed.h](https://github.com/justinfrankel/reaper-sdk).

## License note

JUCE is dual-licensed (AGPLv3 / commercial). Under the free tier this project should remain open source (AGPLv3-compatible) unless you get a JUCE license.
