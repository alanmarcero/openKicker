# Changelog

## v3.16.1

- Fixed headless Linux X11 `BadAtom` crash in `MidiActionButton` unit tests by testing visible button interaction without `addToDesktop(0)`, enabling complete Windows, macOS, and Linux release builds.

## v3.16.0

- Rebuilt the entire factory bank into 128 sample-calibrated club, trance, uplifting, and psy kicks across 8 styles (`Uplifting`, `Trance`, `Club`, `Psy`, `Progressive`, `Rolling`, `Classic Trance`, and `Sub & Impact`), matched directly against real club/trance kick samples while exercising all 15 body models (`Hard Tok`, `Acoustic shell`, `Sub impact`, etc.), all 6 transient click sources up to 14 kHz, `Box cut`, and extended `Sub tail`, and removing harder dance banks (`Hard Dance`, `Hard Tok`, `Dubstep`).
- Bumped `presetCatalogVersion` to 10 so existing sessions from earlier releases preserve their saved sounds as custom patches.

## v3.15.0

- Added three kick body models under `More models` (`Hard Tok`, `Acoustic shell`, and `Sub impact`, bringing the engine to 15 body models), two transient click sources (`Acoustic` and `Hard Tok` with rate-invariant top-octave snap up to 14 kHz), a 0 to 18 dB `Box cut` mud filter centered across 240-720 Hz, and extended one-shot `Decay` and `Sub tail` ranges to 2.5 s (3.0 s max hit render).
- Expanded the factory preset bank from 112 to 144 kicks across `Hard Tok`, `Dubstep`, `Acoustic`, and `Synthwave` categories while keeping slots 0-111 unchanged for existing projects.

## v3.14.0

- MIDI note 60 (C3 in the 60 = C3 naming most DAWs use) is now the base key: it plays the untransposed kick at the 65.41 Hz reference pitch that MIDI note 36 played before. Notes above and below 60 transpose by key tracking, so note 48 plays an octave lower. Audition, MIDI-learned audition, and the waveform preview now play note 60.
- The MIDI note readout, the Audition button (`Audition C3`), exported hit file names, and key-zone note-name entry use the 60 = C3 naming. The readout's frequency is the kick fundamental for the played note.
- Sessions that trigger the kick from MIDI note 36 now sound two octaves lower; move those notes up to 60 (C3).

## v3.13.6

- Moved the plugin version readout from the top-left header to the bottom-right corner of the docked hover info bar, clear of hover text and the resize grip.

## v3.13.5

- Raised polyphonic voice capacity to 24 voices for both held kick notes and click sample playback while preserving mono, retrigger, and audition slot behavior.
- Excluded Python host processes (`python`, `python3`, `pythonw`) from overwriting saved last-session state.
- Hardened the Windows CI workflow to verify the built Release VST3 binary exists and is non-empty before `pluginval` validation and packaging.

## v3.13.4

- Preserved sub-millisecond `0.15 ms` attack precision and `L40`/`R40` pan parsing in parameter text entry, and fixed enharmonic octave-crossing note parsing (`Cb2` -> `B1`, `B#1` -> `C2`).
- Exposed `Enter Value...` on `ParameterControl` and `DualEqKnob` frequency readouts, widened `A>B` to 42 px, and truncated existing temporary WAV files before drag export.
- Cleared active MIDI CC overrides when resetting a parameter whose host value is already at default, and guarded keyboard shortcuts while a text field has focus.

## v3.13.3

- Headless right-click and Alt-click toolbar verification keeps its test buttons inside the visible window bounds.

## v3.13.2

- The README lists the four transient sources and the real waveform view span, and no longer names an openEDMKick zip that no release holds.
- The Standalone WAV recorder records a mono output bus on both channels. It crashed the audio thread.
- With Host Sync on, reverse hits play while the host is stopped. At the default Reverse Mix they were silent.
- The preset browser keeps its selection on the same preset after a search, a star click or a Favs change, so Delete removes the preset that the name box shows.
- The saved state no longer grows on every save and load, and a session that holds several extended settings blocks loads the newest one.
- pluginval, auval and the VST3 test host no longer write the last-session file.
- Switch parameters restore as fully on or off when a session loads.
- Standalone crash recovery reads the settings file the app writes.
- The kick keeps the reported 64-sample delay with the limiter off. It started 64 samples early, and switching the limiter dropped or repeated 64 samples.
- The reverb gate opens again on every hit. With Gate above 0 the reverb was heard only after the plugin loaded.
- Top width fades in and out of the 250 Hz band split instead of stepping, so a change near 0 does not click.
- A reversed hit keeps its top end at host rates above 48 kHz. At 96 kHz it had nothing above 8 kHz.
- EQ note entry keeps the octave when an accidental crosses it: Cb2 is B1 and B#1 is C2.
- The high shelf reaches A6 (1760 Hz).
- A dragged WAV and the waveform view start on the first sample of the hit. They started with 64 silent samples.
- Low cut stays lit with Hold MIDI notes on, since it filters in both modes.
- With Host Sync on, the Drag hit renders at the host tempo. It used the internal tempo.
- An Alt-click on Audition or the preset arrows opens the MIDI menu without running the action.
- Extended Settings hides the tuning file, Reset to 12-TET and CC profile buttons, which did nothing in openKicker.
- Output level, MIDI volume and expression changes ramp over 5 ms instead of stepping, so a CC 7 move does not click.
- The Settings Guide lists the file types that drag and drop imports (.oekpreset, .fxp, .zip), the Drag hit button, the four right-click items, and Esc as a close key.
- Extended Settings hides the controls that openKicker does not use, and the Post-FX tab.

## v3.13.1

- Moves the high-pass and low-pass filters to their own `Filters` card on the `Effects` page, shown without `Advanced controls`, and adds `High pass velocity` and `Low pass velocity` controls that move each cutoff with MIDI velocity.
- Adds an app icon to the Windows and macOS builds.
- Fixes the Windows build by defining `NOMINMAX` and `NOGDI` before `windows.h`.

## v3.13.0

- Upgrades with zero-latency PDC, MIDI completeness, shared commercial suite, and CLAP plugin format.
- Preserves locked master section across state/preset recall and fixes temp WAV overwrite and Linux standalone config path.

## v3.12.3

- Standardizes the plugin product name, UI header, temporary hit WAV exports, CI packaging, and release scripts to `openKicker`.
- Refreshes the README and updates the preview screenshot wordmark to `openKicker`.

## v3.12.2

- Unifies parameter locking across all parameters under a single Right/Alt-click `Lock Param` menu item (checked when enabled) and removes separate lock icons and section locks.
- Adds a Value submenu alongside MIDI CC in knob/control right-click menus.

## v3.12.1

- Fix the MIDI playback toggle layout so Hold MIDI notes and Mono mode render at full height with side-by-side lock icons instead of being clipped.

## v3.12.0

- Add Mono mode in the MIDI playback panel so kick voices never stack across consecutive or overlapping notes.

## v3.11.0

- Retune 32 factory kicks for their named attacks, tails, room reflections, and drive character.

- Add 56 factory kicks in seven new styles, bringing the bank to 112.

- Add project-saved MIDI CC assignments for action buttons and locks, and prevent clipped control labels and model names at smaller window sizes.

- Redesign all 56 factory kicks around the expanded body engines, with tuned low ends, longer sub tails, and per-sound drive.

- Add wavetable, cross-FM, coupled head, twin-T, modal drum, and dual 808/909-style kick models, plus an independent sub tail.

- Add resonant, FM, wave-morph, membrane, and analog-blend kick bodies, with body color, folding, and damping controls.

## v3.10.5

- Right-click an EQ note to pick a note in that band.

## v3.10.4

- Completes the openKicker rename and aligns the suite controls and tests.
- Aligns the JUCE 8 license and hardens CI.

## v3.10.3

- **Note-Snapped EQ:** Snap all three EQ bands to chromatic notes (A-G with sharps) across two-octave ranges (`E1` to `E3`, `B4` to `B6`, `A#7` to `A#9`), with octave markers on the outer ring and note names in the EQ readouts.

## v3.10.2

- **Parameter Locking:** Add per-parameter locking across every plugin parameter, persisted in session state and preserved across preset loads and randomization.

## v3.10.1

- **UI & Suite Fixes:** UI polish, full-size kick knobs, truncated preset saves, double-click resets, unit formatting and typed-value entry, per-slot A/B undo, dBFS post-limiter meter, and screen-reader titles.

## v3.10.0 — 2026-11-20

- **Zero-Delay Feedback SVF Voice & Tone Filters**: Replaced RBJ biquads with TPT/ZDF state-variable filters so fast cutoff modulation preserves steady DC state.
- **Analytic Pitch Integration & Phase-Locked Sub**: Analytic cycle integration keeps fast snap pitch sweeps phase-accurate across sample rates while keeping the sub oscillator phase-locked through the sweep transition.
- **Oversampled ADAA Body Saturation**: Added antiderivative anti-aliased saturation on driven kick bodies for warm low-mid even harmonics.
- **Modal Beater Transient & Causal Reverse Cache**: Upgraded the beater click to multi-partial inharmonic modal synthesis and renders causal forward filters into a reverse playback cache.
- **Coupled Snare & Irrational-Ratio Hat Layers**: Synthesizes coupled dual-membrane snare modes with comb wire rattle and irrational square-ring hat sidebands without phase-wrap clicks.
- **Lookahead True-Peak Limiter (64 samples) & Band-Limited Bitcrusher**: Added 4x polyphase inter-sample-peak detection with adaptive dual-stage release and pre-filtered bitcrusher anti-aliasing.
- **Mid/Side Allpass Stereo Widener**: 4-stage Thiran-interpolated Schroeder allpass decorrelation on the Side channel with sub-bass mono coherence.
