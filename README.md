# openKicker

Tuned kick drum and layered percussion synthesizer plugin with 12 body models, four voice layers, a 4-scene pattern sequencer, beat-synced glitch effects, and 112 factory presets.

[Download latest release](https://github.com/alanmarcero/openKicker-releases/releases/latest) | [Install with OpenVST Manager](https://github.com/alanmarcero/alan-m-OpenVSTManager-releases/releases/latest) | [All plugins](https://alanmarcero.com/plugins)

![openKicker main kick editor and waveform view](docs/screenshots/preview.png)

## Features

- Tuned kick synthesis following MIDI note pitch and velocity, with Pitch dive (range, time, key tracking), Body & sub (sub level, knock boost, harmonics), Transient (Beater, Tick, Wood, Snap, or custom short WAV click sample stored in project state), One-shot tail (hold and decay), and live millisecond waveform display.
- Twelve body synthesis models: six primary models (Classic, Resonant, FM, Wave morph, Membrane, Analog blend) plus six extended models under More models (Wavetable, Cross FM, Coupled head, Twin-T, Modal drum, and 808/909 mix). Advanced controls expose body color, detail, fold, damping, and separate sub tail decay. See [kick synthesis research](docs/kick-techniques.md) for model notes.
- Hold MIDI notes mode turns openKicker into a pitched synthesizer with Attack, Decay, Sustain, and Release envelopes and Mono mode toggle, while Audition C2 and the internal pattern sequencer continue triggering one-shots.
- Output stage with dual-layer 3-band EQ (+/-12 dB gain with note-snapped frequency collars), Top width, Output gain, Ceiling, Limiter, Bypass, and Output peak meter.
- Four drum layers (A-D) configurable as Kick, Snare, Clap, or Hat voices with per-layer pitch, decay, high-pass/low-pass filters, pan, solo, polarity invert, velocity curve/timbre response, and MIDI key/velocity zones.
- Four-scene pattern sequencer (A-D) with shared ALL lane and per-layer lanes, up to 8 ratchets per step, host tempo/playhead sync or internal clock, and 28 built-in trance fill presets.
- Beat-synced Effects page with Reverse, Bitcrusher, Stutter, Gate, Filter pump, and High-pass/Low-pass sweeps, plus built-in MIDI CC bindings (CC 7 volume, CC 11 expression, CC 20 reverse, CC 21/22 filter sweeps, CC 74 brightness, CC 120 all sound off, CC 121 reset) and right-click MIDI CC learning for parameters and button actions.
- 112 factory presets across 13 styles (Uplifting, Rolling, Progressive, Psy, Tech, Classic, House, Garage, Breaks, Electro, Dub, Minimal, and Hard Dance), plus Drag hit WAV export, Undo/Redo, A/B comparison slots, per-section and per-parameter locks, and user preset storage in `Documents/Alan Marcero/openEDMKick/Presets`. Older `openEDMKick` sessions recall their saved sound.

## Screenshots

Held-note ADSR synthesizer mode:

![openKicker held-note MIDI envelope controls](assets/openKicker-held.png)

Drum layers A-D mixer, filters, response, and MIDI zones:

![openKicker layers mixer and MIDI zone controls](assets/openKicker-layers.png)

Four-scene pattern sequencer with per-layer lanes and step ratchets:

![openKicker pattern sequencer lanes](assets/openKicker-pattern.png)

Effects page with beat-synced reverse, bitcrusher, stutter, gate, pump, and MIDI CC bindings:

![openKicker effects and MIDI CC controls](assets/openKicker-fx.png)

## Formats and platforms

| Platform | CMake targets | Prebuilt GitHub release |
| --- | --- | --- |
| Windows x64 | VST3, LV2, Standalone | `openKicker-Windows.zip` (plus legacy `openEDMKick-Windows.zip` alias) |
| macOS 11+ | VST3, Audio Unit (AU), LV2, Standalone | Build from source |
| Linux | VST3, LV2, Standalone | Build from source |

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

GNU Affero General Public License v3.0 (AGPL-3.0). See [LICENSE](LICENSE) for full terms. JUCE and Catch2 remain under their respective licenses.
