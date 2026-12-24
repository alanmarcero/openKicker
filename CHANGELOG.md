# Changelog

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
