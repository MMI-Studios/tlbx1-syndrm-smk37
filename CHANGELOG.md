# Changelog

User-visible changes for the standalone SynDRM firmware for SMK-37 Pro.
SMK-37_986 is the update identity, not a semantic release version.

## [Unreleased]

- The browser updater now stops if another updater conflicts with the selected keyboard. During the switch to update mode, it checks that the selected output disconnects, other keyboards stay connected and only one matching updater appears. Before installation, it rechecks the device identity and requires both MIDI ports to remain connected with matching IDs.
- When resuming an update, the browser rechecks the MIDI ports after the keyboard replies. It stops if another SMK appears or an original updater port changes.
- **Connect and check** now explains when it clears a verified connection and how to enable installation again with **Start device updater**.

## [0.1.0] - 2026-12-13

- Added a fourteen-lane drum machine adapted from desktop TLBX-1 SynDRM: kick, snare, clap, hat, perc 1 (plucked), perc 2 (FM) and crash synth lanes, plus seven sample lanes whose controls are in place but which are silent until a sample source is added.
- Added per-lane voice, level, probability, sequencer on/off, four filter types with cutoff/resonance and pre/post drive, and fourteen choke groups.
- Added a 14 × 128-step sequencer with per-step velocity, a drum pads view, lane picker, mixer, randomization masks, shared effects and MIDI clock/transport.
- Added 64 factory patches: sixteen synth kits, and Industrial, Ambient and Techno/Trance kits with eight-bar grooves that share tempo with the matching patches of the other TLBX-1 firmwares. Added 64 user patches in SynDRM's own device storage area.
- Added the hardware-layout simulator, browser projects, storage setup and SMK-37_986 updater packaging. Not tested on hardware.
