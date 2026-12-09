# Music by DSK

**Type a prompt, get a piece of music that fits your project: a full instrumental track, or a loop to build on, generated 100 % on your own computer.**

Free VST3 / AU / Standalone AI music generator by [DSK Music](https://www.dskmusic.com). No cloud, no subscription, no account.
Made for producers: it follows your DAW's tempo and time signature, works in bars, and lets you drag the result straight into your project.

**[Download](#download)** · [Latest release](https://github.com/dskmusic/music-by-dsk/releases/latest) · [Español](README.es.md)

[![build](https://github.com/dskmusic/music-by-dsk/actions/workflows/build.yml/badge.svg)](https://github.com/dskmusic/music-by-dsk/actions/workflows/build.yml)
[![release](https://img.shields.io/github/v/release/dskmusic/music-by-dsk?include_prereleases)](https://github.com/dskmusic/music-by-dsk/releases/latest)
[![downloads](https://img.shields.io/github/downloads/dskmusic/music-by-dsk/total)](https://github.com/dskmusic/music-by-dsk/releases)
![license](https://img.shields.io/badge/license-GPLv3-blue)

![Music by DSK](docs/screenshots/result.png)

![SFX mode](docs/screenshots/sfx.png)

> **Status: v1.1.0.** Windows is the tested platform. The macOS and Linux builds pass the CI checks (pluginval, and `auval` on macOS) but have **not** been tested on real machines yet.

## Features

- **Prompt to music, instrumental by default.** Describe style, mood, instruments and production. Vocals and lyrics are **optional and off by default** (only on models that support them).
- **Two ways to work:** *Full track* or *Loop / phrase*, measured in **bars**. Need a bass line under your chords, a drum loop, or an arrangement idea? Ask for 4 bars and drop it on a track.
- **Locked to your DAW:** tempo and time signature come from the host (plugin) or from a tempo selector (standalone). The result is analysed, stretched onto the grid and trimmed to whole bars; loops are crossfaded so they repeat seamlessly.
- **Runs on modest computers.** A light model (about 1.3 GB) works on a GTX 1650 or on CPU only; heavier, higher-quality models are available for stronger machines. The engine uses the GPU when it fits and **falls back to the CPU automatically**.
- **Models download on first use**, and you choose:
  - which model (the app shows disk space, RAM, VRAM, speed and licence **before** downloading),
  - the destination folder (the plugin/standalone folder is suggested, but you can change it before the download starts),
  - downloads resume and are verified with SHA256.
- **Every knob that matters:** steps, seed, variations (several takes in a row), creativity, top-p / top-k, repetition penalty, sampler, shift, negative prompt, language, compute backend, tempo lock and loop crossfade.
- **SFX (new in 1.1.0):** a mode that makes sound effects, noises, animals and ambiences from a text prompt (Stable Audio 3 Small SFX). You set the length in seconds, and an optional continuous loop blends the end into the start so steady sounds (an engine, rain) repeat seamlessly.
- **Samples and loops:** a SAMPLE mode for short, isolated loops and sounds (drum loop, 808 bass, arpeggio, texture) with Stable Audio 3, which follows your tempo precisely.
- **Layers over your clip (experimental):** with ACE-Step, pick a track (bass, drums, guitar, keyboard, synth, strings...) and it writes a new line of the same length and tempo to play along with your clip.
- **Stems and MIDI (beta):** split a clip into 6 stems (drums, bass, vocals, other, guitar, piano) with a tiny 41 MB model, drag each into your DAW, and get a quantised .mid with the bass, the chords and the drums (beta).
- **Prompt guide** with building blocks and full examples, a *Surprise me* button and **My prompts** and **My lyrics** (save, load, edit, delete, import, export), with a large lyrics editor and section tags ([verse], [chorus]...).
- **Results you can use:** drag the waveform (24-bit WAV) into your DAW; the generated clip is also stored inside your project. Click the waveform to play from that point, Space = play/pause. Playback is beat-locked to the host transport.
- **A moving screen while you wait:** a light CPU-drawn animation, so the GPU stays free for the model.
- English / Español interface.

Built-in help (English / Español), a maximisable window, and a *Restore defaults* button in Settings.

## Screenshots

| Generating | Models | Prompt guide |
|---|---|---|
| ![generating](docs/screenshots/generating.png) | ![models](docs/screenshots/models.png) | ![guide](docs/screenshots/guide.png) |

## Models

| Model | Type | Download | Needs | Licence |
|---|---|---|---|---|
| **Magenta RealTime 2 Small** | light, instrumental | 1.3 GB | 4 GB RAM, any GPU or CPU | CC-BY-4.0 (Google Magenta) |
| **Magenta RealTime 2 Base** | balanced, instrumental | 3.7 GB | 8 GB RAM | CC-BY-4.0 |
| **Stable Audio 3 Small SFX** | sound effects (SFX mode) | 1.6 GB | 4 GB RAM, any GPU or CPU | Stability AI Community License |
| **Stable Audio 3 Small** | light, instrumental, loops and samples | 1.6 GB | 4 GB RAM, any GPU or CPU | Stability AI Community License |
| **Stable Audio 3 Medium** | instrumental, more detail | 3.4 GB | 8 GB RAM | Stability AI Community License |
| **ACE-Step 1.5 Turbo** (q8) | high quality, optional vocals | 6.2 GB | 12 GB RAM; 8 GB VRAM for GPU, otherwise CPU | MIT |
| **YuE2 3B** | full songs with vocals (needs lyrics) | 2.8 GB | 8 GB RAM; runs on CPU on small GPUs | CC-BY-NC-4.0 |
| **ACE-Step 1.5 Turbo** (bf16) | maximum quality | 10.1 GB | 16 GB RAM | MIT |

Measured on a GTX 1650 (4 GB) with an i5-9400F (your numbers will differ):

| | GPU | CPU |
|---|---|---|
| Magenta RealTime 2 Small | **faster than real time** (16 s of music in 9.6 s) | about 2.8x the music length |
| Stable Audio 3 Small | **about real time** (10.9 s of music in 11.9 s, exact tempo) | about 1.5x the music length |
| ACE-Step 1.5 Turbo q8 | does not fit in 4 GB of VRAM, falls back to CPU | about 6.5x the music length (12 s of music in 78 s) |
| Stem separation (6 stems) | 8 s clip in about 16 s | not measured |

ACE-Step follows the requested BPM exactly when the app sends tempo, key and time signature together (it does), and the DAW-grid fitting corrects the other models, which drift 6-17 % from the tempo you ask for.

Models are downloaded from [Hugging Face](https://huggingface.co/audio-cpp) and run by [audio.cpp](https://github.com/0xShug0/audio.cpp) (Apache-2.0), which the app downloads once as a separate worker process.

## Download

| System | Recommended | Other formats |
|---|---|---|
| **Windows** 10/11 (64-bit) | [Installer (.exe)](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-win-x64-setup.exe) | [VST3 (zip)](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-win-x64-vst3.zip) · [Standalone (zip)](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-win-x64-standalone.zip) |
| **macOS** 11+ (Universal) | [Installer (.pkg)](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-macos-universal-installer.pkg) | [VST3](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-macos-universal-vst3.zip) · [AU](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-macos-universal-au.zip) · [Standalone](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-macos-universal-standalone.zip) |
| **Linux** x86_64 | [VST3 (tar.gz)](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-linux-x64-vst3.tar.gz) | [Standalone (tar.gz)](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-linux-x64-standalone.tar.gz) |

These links work as soon as the first Release is published (the download counter badge above counts them). All files and release notes: [latest release](https://github.com/dskmusic/music-by-dsk/releases/latest) · checksums: [SHA256SUMS.txt](https://github.com/dskmusic/music-by-dsk/releases/latest/download/SHA256SUMS.txt)

The binaries are not code-signed. **Windows:** SmartScreen may appear, click *More info* → *Run anyway*.
**macOS:** if the installer "can't be opened" or is "damaged", right-click it → *Open*, or run `xattr -dr com.apple.quarantine <file>` in Terminal.

### Quick start

1. Open **Music by DSK** (plugin as an instrument, or the Standalone). The first time, pick a model and a download folder.
2. Write a prompt (or press **Prompt guide** / **Surprise me**), choose *Loop* or *Full track*, set the number of bars.
3. Press **GENERATE**. Watch the progress; the result appears with the bar grid.
4. Press play (or start your DAW) to hear it locked to the tempo, and **drag the waveform** into your project.

Notes: the first generation loads the model (10-60 s). Everything stays on your machine. The downloader uses the `curl` that ships with Windows 10+, macOS and Linux.

## Build from source

Requirements: CMake 3.22+, a C++20 compiler (Visual Studio 2022, Xcode 15 or GCC 11+), Ninja. JUCE 8 is downloaded automatically.

```bash
./build_local.sh Release            # macOS / Linux
build_local.bat Release             # Windows
```

`MusicTool` (built alongside) runs the tests (`test`) and generates the icon and screenshots.

## Credits and licence

GPLv3, see [LICENSE](LICENSE) and [licenses/](licenses/). Built with [JUCE](https://juce.com) and the Orbitron font (OFL).
Stable Audio 3 is *Powered by Stability AI* and used under the [Stability AI Community License](https://stability.ai/license) (free for individuals and organisations below 1 M$ annual revenue; registration is required above that).
Engine: [audio.cpp](https://github.com/0xShug0/audio.cpp) by ShugoAI LLC (Apache-2.0). Models: [ACE-Step 1.5](https://github.com/ace-step/ACE-Step-1.5) (MIT) and Google [Magenta RealTime 2](https://huggingface.co/google/magenta-realtime-2) (CC-BY-4.0, attribution required).
The music you generate is yours, but check each model's licence before releasing it commercially.
