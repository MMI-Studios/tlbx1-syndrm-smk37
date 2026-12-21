# Changelog

User-visible changes for the standalone SynDRM firmware for SMK-37 Pro. SMK-37_986 is the update identity, not a semantic release version.

## [0.3.1] - 2026-12-19

- Added a two-pass restore that checks the backup before writing, verifies each sector and commits bank ownership last. Retry an interrupted restore with the updated updater and matching firmware.
- Protected legacy saves during setup. The updater now saves persistent audio with the running instrument’s patches and settings. Complete restores reproduce every audio slot. Older patch-only backups leave audio unchanged.
- Improved USB MIDI recovery and updater port selection during reconnects.
- Fixed G8 smoothing so bypass returns to unity gain.

## [0.3.0] - 2026-12-19

- Added hardware user sample overrides for sounds 1–16, including sample locks, and individual user patch transfers over USB MIDI.
- Added shared SMK-37 storage and verified backup and restore in the updater. Compatible updates keep saves. Confirming an instrument switch erases the previous banks and settings. Back up each instrument before switching.
- Added automatic vectorscope zoom up to 16× for quiet signals while preserving stereo balance and audio levels.
- Added `npm run version:sync` for package.json, the README badge and the hosted release version. Hardware and simulator About screens, installer metadata and release assets now use the package version.

## [0.2.0] - 2026-12-17

- Added a live Granulator and 64-step G8 gate to the fourteen-lane mix. Both start bypassed on existing kits. GLOBE → Audio selects the grain budget and G8 placement before or after FX. The renderer skips unused grain slots and computes stereo gains once per grain.
- Saved device settings with user kits and browser projects. Existing 224-byte kits still load. Older firmware cannot read newly saved 232-byte kits.
- Added Tape-Deck MIDI port recognition to the browser updater.
- The browser updater now stops if another updater conflicts with the selected keyboard. During the switch to update mode, it checks that the selected output disconnects, other keyboards stay connected and only one matching updater appears. Before installation, it rechecks the device identity and requires both MIDI ports to remain connected with matching IDs.
- When resuming an update, the browser rechecks the MIDI ports after the keyboard replies. It stops if another SMK appears or an original updater port changes.
- **Connect and check** now explains when it clears a verified connection and how to enable installation again with **Start device updater**.

## [0.1.0] - 2026-12-13

- Added a fourteen-lane drum machine adapted from desktop TLBX-1 SynDRM: kick, snare, clap, hat, perc 1 (plucked), perc 2 (FM) and crash synth lanes, plus seven sample lanes whose controls are in place but which are silent until a sample source is added.
- Added per-lane voice, level, probability, sequencer on/off, four filter types with cutoff/resonance and pre/post drive, and fourteen choke groups.
- Added a 14 × 128-step sequencer with per-step velocity, a drum pads view, lane picker, mixer, randomization masks, shared effects and MIDI clock/transport.
- Added 64 factory patches: sixteen synth kits, and Industrial, Ambient and Techno/Trance kits with eight-bar grooves that share tempo with the matching patches of the other TLBX-1 firmwares. Added 64 user patches in SynDRM's own device storage area.
- Added the hardware-layout simulator, browser projects, storage setup and SMK-37_986 updater packaging. Not tested on hardware.
