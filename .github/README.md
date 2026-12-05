# 808YURO VST3EffektsMax – Windows x64

JUCE 8 / VST3 project for Windows 10/11 and FL Studio. The plugin keeps the original START/STOP mixer capture workflow, automatically loads the captured WAV into the effect editor, and supports WAV export plus native file drag-out to the FL Studio Playlist.

## Features
- START / STOP capture of the incoming FL mixer signal
- Captured audio is transferred into the editor for processing
- 16 transition/effect presets in the editor
- Global Reverb, Delay, Stereo Width and FX Mix controls
- Drag rendered WAV into FL Studio via the **IN FL STUDIO ZIEHEN** control
- Save WAV fallback
- Windows x64 VST3 build via GitHub Actions

## Build
1. Upload the repository contents to GitHub (keep `.github/workflows/build.yml`).
2. Open **Actions** and run **Build 808YURO VST3 Windows x64**.
3. Download artifact `808YURO-VST3-WINDOWS-x64`.
4. Install the `.vst3` bundle in `C:\Program Files\Common Files\VST3\` and rescan plugins in FL Studio.

The repository contains source code, not a precompiled plugin. Build and test the VST3 on Windows before using it in a production session.
