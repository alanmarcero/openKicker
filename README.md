# openKicker

Tuned kick drum synthesizer plugin with 15 body models, six transient click sources, a mud-clearing box cut filter, two-stage pitch dive, dual-collar note-snapped 3-band EQ, drive/compression/gated-reverb/filter/reverse effects, and 144 factory presets.

[Download latest release](https://github.com/alanmarcero/openKicker/releases/latest) | [Install with OpenVST Manager](https://github.com/alanmarcero/alan-m-OpenVSTManager/releases/latest) | [All plugins](https://alanmarcero.com/plugins)

![openKicker main kick editor and waveform view](docs/screenshots/preview.png)

## Features

- **Tuned Kick Synthesis (`Kick` page):** MIDI note 60 (C3 in most DAWs) plays the untransposed kick at its 65.41 Hz reference pitch, and other notes transpose it by key tracking. Tracks incoming MIDI pitch and velocity with **Pitch dive** (dive range, dive time, key tracking, plus advanced sweep curve and snap range/time), **Body & sub** (sub level, knock boost/frequency, `Box cut` 240-720 Hz mud carve up to 18 dB, harmonics, tone filter, sub octave, start phase), **Transient** (`Beater`, `Noise`, `Tick`, `Analog`, `Acoustic`, or `Hard Tok` source with level, tone up to 14 kHz, length, and punch), **One-shot tail** (attack, hold, decay up to 2.5 s, decay curve, sub tail up to 2.5 s, low cut), and a live waveform of the whole hit with its length in ms.
- **15 Body Models:** Six primary models (`Classic`, `Resonant`, `FM`, `Wave morph`, `Membrane`, `Analog blend`) plus nine extended models under `More models` (`Wavetable`, `Cross FM`, `Coupled head`, `Twin-T`, `Modal drum`, `808/909 mix`, `Hard Tok`, `Acoustic shell`, `Sub impact`), with `Advanced controls` exposing body color, detail, fold, and damping. See [kick synthesis research](docs/kick-techniques.md) for model notes.
- **Held-Note Synth & Mono Mode:** Enabling **Hold MIDI notes** replaces the one-shot tail with an Attack, Decay, Sustain, and Release synthesizer envelope, paired with a **Mono mode** toggle to prevent low-end voice stacking while `Audition C3` continues triggering reference hits.
- **Output Stage & Note-Snapped EQ:** Dual-layer 3-band EQ (`Low EQ`, `Mid EQ`, `High EQ`, `+/-12 dB` with chromatic note-snapped frequency collars), `Top width`, `Output` gain, `Ceiling`, lookahead brickwall `Limiter` (switchable to 0-sample **Zero-Latency** mode in `Setup`), and peak hold meter.
- **Effects & Performance MIDI (`Effects` page):** Multi-mode distortion/drive, parallel compressor, gated stereo reverb, high-pass and low-pass filters with per-filter **velocity assignment** and optional host-tempo sync sweeps, host-synced reverse swell, and performance MIDI activations (`CC 7` volume, `CC 11` expression, `CC 20` reverse, `CC 21/22` HP/LP filter sweeps, `CC 74` brightness, `CC 120/123` panic, `CC 121` reset, pitch bend, and sustain).
- **144 Presets & Studio Suite:** 144 factory kicks across 17 styles (Uplifting, Rolling, Progressive, Psy, Tech, Classic, House, Garage, Breaks, Electro, Dub, Minimal, Hard Dance, Hard Tok, Dubstep, Acoustic, and Synthwave), searchable preset browser and multi-bank `Library` overlay, `Setup` / Extended Settings, `Drag hit` WAV export, Undo/Redo, A/B compare, right-click / Alt-click `Lock Param` / `MIDI CC` / `Value` menus on every control and action button, and backward-compatible recall of `openEDMKick` sessions.

## Installation

Recommended: install and keep the plugin updated with [OpenVST Manager](https://github.com/alanmarcero/alan-m-OpenVSTManager/releases/latest).

Manual install on Windows x64:

1. Download `openKicker-Windows.zip` from the [latest release](https://github.com/alanmarcero/openKicker/releases/latest).
2. Extract `openKicker.vst3` into `C:\Program Files\Common Files\VST3\`.
3. Optionally extract the CLAP (`C:\Program Files\Common Files\CLAP\`) or LV2 (`C:\Program Files\Common Files\LV2\`) bundle, or run the standalone executable directly.
4. Rescan plugins in your DAW.

Standard plugin folders if building or installing on other platforms:

| Platform | Format | Default folder |
| --- | --- | --- |
| Windows | VST3 | `C:\Program Files\Common Files\VST3\` |
| macOS | VST3 | `~/Library/Audio/Plug-Ins/VST3/` |
| macOS | AU | `~/Library/Audio/Plug-Ins/Components/` |
| Linux | VST3 | `~/.vst3/` |
| Linux | LV2 | `~/.lv2/` |

## Formats and platforms

| Platform | CMake targets | Prebuilt GitHub release |
| --- | --- | --- |
| Windows x64 | VST3, CLAP, LV2, Standalone | `openKicker-Windows.zip` |
| macOS 11+ | VST3, Audio Unit (AU), CLAP, LV2, Standalone | Build from source |
| Linux | VST3, CLAP, LV2, Standalone | Build from source |

All plugins in this suite are in beta. macOS and Linux release builds are not kept up to date yet, so the Windows x64 build is the current prebuilt download. Features and UI layouts can change between releases.

## Build from source

Requires CMake 3.22 or newer and a C++20 compiler. CMake fetches JUCE 8.0.9 and Catch2 v3.9.1 automatically via `FetchContent`.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

To build only the DSP core library and Catch2 unit tests without JUCE:

```sh
cmake -B build-core -DCMAKE_BUILD_TYPE=Release -DOEK_BUILD_PLUGIN=OFF
cmake --build build-core --parallel
ctest --test-dir build-core --output-on-failure
```

## License

GNU Affero General Public License v3.0 (AGPL-3.0). See [LICENSE](LICENSE) and [THIRD_PARTY.md](THIRD_PARTY.md) for full terms. JUCE and Catch2 remain under their respective licenses.
