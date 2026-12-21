# TLBX SynDRM for SMK-37 Pro

![Static Badge](https://img.shields.io/badge/Version-0.3.1-orange)

## Switching SMK instruments

Library Manager transfers individual user patches to and from keyboard slots over USB MIDI. Keep audio separately. Hardware sounds 1–16 accept user overrides of 2–4096 mono signed 8-bit frames at 11,025 Hz. U01–U16 identify replacements in every kit and step lock using those sounds. Deleting an override restores its built-in sound.

All seven instruments share one hardware bank. Compatible updates preserve it. Before switching or migrating, use **Back up saved data** with the original firmware running. A `-complete-` file includes all persistent user audio for Animate, SynDRM, HexR or Tape-Deck. Other instruments save patches and settings only. Unsaved edits, live Tape-Deck recordings and browser projects are excluded. Confirming a switch erases previous banks, settings and user audio.

Use the [updater](web/update.html) with one keyboard connected. After restart, use **Finish storage setup** if needed. Restore a matching backup with the updated browser and firmware. The updater checks the file and restores the bank, then restores and verifies audio in the original slots. Empty slots in a complete backup clear the corresponding overrides. Older patch-only files leave audio untouched. If interrupted, keep the file and retry the full restore. Restart to reload settings.

A standalone fourteen-lane drum machine adapted from desktop TLBX-1 SynDRM, with locally owned SMK platform sources and the shared firmware controls.

- Seven synthesized drum lanes ported from the desktop voice models: kick, snare, clap, hat, perc 1 (plucked/Karplus-Strong), perc 2 (FM) and crash.
- Seven sample lanes playing a built-in bank of 51 sounds (4-bit ADPCM at 11 and 22 kHz, about 164 KiB) chosen from `assets/samples-22k16/`, with 16 kits. Any lane can load any sound, with smooth or VINTAGE (no interpolation) playback. See [the sample bank](docs/SAMPLE_BANK.md) and [flash space](docs/FLASH_SPACE.md).
- Per lane: voice parameters, level, probability, sequencer on/off, filter (Moog low-pass, low-pass, high-pass, band-pass) with cutoff/resonance and pre/post drive, and choke groups (cut group / cut by, 14 groups).
- 14 lanes × 128 steps with per-step velocity and parameter locks on every lane, drum pads view, mixer, randomization masks, shared distortion/chorus/delay/reverb, MIDI clock and transport.
- 64 factory patches: Bank 1 sixteen synth kits; Banks 2–4 Industrial, Ambient and Techno/Trance kits with eight-bar grooves on all fourteen lanes, a sample kit each, and step locks that follow each song's harmony, sharing tempo with the matching patches of the other four TLBX-1 firmwares. 64 user patches.
- Hardware-layout simulator, browser project files and dedicated 986 packaging.
- Saved-data backup and restore over USB from the updater page (see [INSTALL.md](docs/INSTALL.md)).

The C filters approximate the desktop FunDSP filters. This is not a claim of sound parity or hardware acceptance. See [status](docs/STATUS.md), [controls](docs/CONTROLS.md), [factory banks](docs/FACTORY_BANKS.md) and [installation](docs/INSTALL.md).

## Build

Use Linux/WSL with Python 3, a C compiler, Node.js, Zig 0.13.0 and the JieLi pi32v2 Linux toolchain. Compiler binaries and official stock firmware are external prerequisites; all source dependencies are included here.

```sh
python3 tools/genre_patches.py            # regenerate src/genre_presets.h
python3 tools/build.py test
ZIG=/path/to/zig python3 tools/build.py wasm
JIELI_TOOLCHAIN=/path/to/toolchain python3 tools/build.py smk
node tools/package.mjs --stock '/path/to/SMK-37 Pro_016.fwsc'
```

Node checks: `node tests/genre_presets_test.mjs`, `node tests/worklet_test.mjs`,
`node tests/loader_entry_test.mjs`, `node tests/discovery_test.mjs`,
`node tests/provision_test.mjs`, and `node tests/saved_data_test.mjs` (after
`python3 tools/build.py test`, which builds the storage simulator it drives).

From this directory, `python -m http.server 8800 --bind 127.0.0.1` serves the simulator at http://127.0.0.1:8800/web/ and updater at http://127.0.0.1:8800/web/update.html. Click Enable audio in the simulator.

GPL-3.0-only; retain [attribution](LICENSING.md). See [repository boundaries](docs/REPOSITORY.md). Build outputs and stock inputs are ignored.

## Patch banks and saving

PATCH (or Home Pad 9) opens the selected bank without changing the kit. Pad 1 loads, Pad 2 returns Home, Pad 3 saves, and Pad 4 selects a bank. On the bank screen, Pads 1–4 select Factory 1–4 and Pads 9–12 select User 1–4. Pad 1 or PARA confirms a load/save; Pad 2 or Left cancels.

Factory banks are read-only. Bank 1 kits replace the sound only and keep the sequence and tempo. Banks 2–4 replace kit, effects, all fourteen lanes of steps and tempo after confirmation; transport keeps running or stays stopped.

User patches store all 196 kit parameters, the seven FX settings, both devices and the randomization mask (232 bytes per patch, with legacy 224-byte patches still readable). They never replace the sequence. Device saves use the shared SMK bank.

## Release version

Run `npm run version:sync` to increment the patch version or
`npm run version:sync -- X.Y.Z` to set a specific version. The command
updates package.json, the README badge and, inside the TLBX-1 workspace,
the expected docs release version. Run `npm run version:sync -- --check`
to check these values without changing them.

The hardware and WASM builds read package.json for **GLOBE → About**.
Rebuild both after a version change, then package the firmware and refresh
the docs snapshot. The hosted installer checks the downloaded version.
Use matching `release/X.Y.Z` and `vX.Y.Z` refs for release builds.
