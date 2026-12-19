# Install SynDRM

## Candidate 2026-12-16: SynDRM 0.1, BUILD 8 (USB MIDI to the computer)

USB-MIDI moves from endpoint 1 to bulk endpoint 4 (0x84 / 0x04), the layout M-VAVE's
stock firmware uses. On endpoint 1 nothing the keyboard sent ever reached the computer
(see [Animate USB MIDI investigation](https://github.com/MMI-Studios/tlbx1-animate-smk37/blob/9dffe1b176f1a22e2e00da14377b0fd5c2a80dfe/docs/USB_MIDI_OUT_INVESTIGATION.md));
the same change in Animate's MIDI-only diagnostic BUILD 3H fixed it on the owner's
SMK-37 Pro. With it, keys and controls reach a DAW, the updater's identity check
answers, and **Back up saved data** / **Restore** (BUILD 7) can work. USB audio Out/In
stay on endpoints 2 and 3; bcdDevice is 3.07 so Windows rereads the descriptors. The
RAM updater is unchanged (`smk37-loader.bin` `d2756596…`, still endpoint 1).
About → BUILD 8. Reproducible; all tests pass. **Owner hardware check 2026-12-16:
passed**: MIDI into a DAW and Connect and check with USB audio on, and BUILD 7's saved-data
backup and restore (back up, overwrite a user patch, restore, patch returns). Observation:
the keyboard's USB audio input, added to an ASIO4ALL device set, slows everything else
down; with it switched off in ASIO4ALL all is well (not caused by this change; see STATUS).

| File | SHA-256 |
| --- | --- |
| `syndrm-candidate.bin` (350,600 bytes) | `aa2e692184e6095e70ad0017179717e31fe2d32dbbe69ae6ba7e7d2e63ce1741` |
| `syndrm-update.bin` (627,712 bytes) | `c0bb591f83b74753c6749c2b0945e1ee6f529d7c09c86f98d0b325e520d20393` |
| `SynDRM-SMK-37-Pro_986.fwsc` | `5fef368494a7c68d228f8f14534054789019a94ec99e8265fe7b3d354e7d23c7` |
| `SynDRM-SMK-37_986.fwsc` | `5b4584ea7986546bf3efac82c49acb23920c721f844719a182705423bfa95f8a` |

## Previous candidate 2026-12-16: SynDRM 0.1, BUILD 7

Adds restore of saved data over USB (storage commands 5 and 6), and Back up / Restore
to this updater page. About → BUILD 7 shows it is installed. Reproducible; tests pass
(including the browser client against the firmware's storage code on simulated
flash). Owner hardware test 2026-12-16: installs and runs, but **Back up saved data**
fails: the keyboard never answers over USB (all storage probes time out), the same
keyboard -> PC USB MIDI fault as in
[Animate USB MIDI investigation](https://github.com/MMI-Studios/tlbx1-animate-smk37/blob/9dffe1b176f1a22e2e00da14377b0fd5c2a80dfe/docs/USB_MIDI_OUT_INVESTIGATION.md).
Restore is untested for the same reason. Until that is fixed, installing another
firmware may lose saved data.

| File | SHA-256 |
| --- | --- |
| `syndrm-candidate.bin` (350,592 bytes) | `96aa69eda7593e32fc961ce2963ae0eee872ecf7e467edf08a22ce0c5b9b3bd8` |
| `syndrm-update.bin` (627,712 bytes) | `5f25fdd855b8b6cceb28bb4041c0e5b5d45d19eb1cef5c2f92662c1552610756` |
| `SynDRM-SMK-37-Pro_986.fwsc` | `eaeced544aae647053bf864ab7b8df13152bd25bb8808062fcc122bf601822b6` |
| `SynDRM-SMK-37_986.fwsc` | `2c1837bf4ea3dae8b15cc74845596ecc675da554e2606b39b62f1f3d21eee712` |

## Back up and restore saved data

The updater page's **Back up saved data** reads what the running TLBX-1 firmware has
saved (Animate, Void-Seed, FMMI, MonoMI or SynDRM: user patches and settings) and
downloads it as `<Firmware>-saved-<date>.bin`, checked against the keyboard. It only
reads. Do it before installing another firmware: installs do not erase other
firmwares' save areas today, but a firmware from another developer, or a future
layout change, may.

**Restore** (after installing, with SynDRM running): choose a SynDRM backup, tick the
confirmation and press **Restore to keyboard**. It replaces all SynDRM user patches and
settings. The page refuses other firmwares' backups; the keyboard receives the
backup's ownership sector first and refuses anything that is not a SynDRM layout
before writing, then writes and reads back each 4 KiB sector, so an interrupted
restore can simply be run again. Backups move between keyboards (the device ID in
each record is rewritten). Restoring other firmwares' backups needs their own
firmware support (planned).

## Previous candidate 2026-12-15: SynDRM 0.1, BUILD 6

Sample lanes bypass a fully open filter (low-pass at 100, the default, or high-pass at
0), and GLOBE → Engine, K2 adds VINTAGE sample playback (no interpolation), saved with
user patches. About → BUILD 6 shows it is installed. Reproducible; tests pass. Not yet
tested on hardware (BUILD 5, which this extends, passed the owner's test).

| File | SHA-256 |
| --- | --- |
| `syndrm-candidate.bin` (348,660 bytes) | `0836d3b98478567ae574d7b3e9d7baad53b9e8bb90499e5cf1c307e2b97608de` |
| `syndrm-update.bin` (627,712 bytes) | `380a7bebe5bcfbede990524f7e1b1fcff82b4e0a6ac491027eb34b3c885cfb8b` |
| `SynDRM-SMK-37-Pro_986.fwsc` | `cb56c11ff31878d22c464951e91c10ce804497d9a99a3b6bdce174c2fa6862cf` |
| `SynDRM-SMK-37_986.fwsc` | `2fb61ac76f7eae76da41a1cea7a1cec05041bd383367f12461912b506e863d30` |

## Previous candidate 2026-12-15: SynDRM 0.1, BUILD 5

The sample bank is stored as 4-bit ADPCM (same 51 sounds and 16 kits, about 164 KiB),
step locks work on the sample lanes too (including SAMPLE per step), and the Factory
2–4 grooves now use all fourteen lanes with a sample kit each. About → BUILD 5 shows
it is installed. Reproducible; tests pass.

**Owner hardware test (2026-12-15): passed.** Installed with SynDRM's own updater
(after the updater port fix), About showed BUILD 5, busy grooves (for example ACID
DRUMS and NEON KICKS) ran with no late buffers on GLOBE → Audio, and the grooves'
sample parts, the 16 kits and sample-lane locks (SAMPLE per step) all worked.

| File | SHA-256 |
| --- | --- |
| `syndrm-candidate.bin` (348,184 bytes) | `babd39abeb2848d0b4d513b53e6896984b908ebe56fb9326b994c4d3f21a6b90` |
| `syndrm-update.bin` (627,712 bytes) | `0201e7d844440be4affed17218eb9747c033b53b77419aae4a90bbbe9ff4649d` |
| `SynDRM-SMK-37-Pro_986.fwsc` | `a74990dfbea800869e9fef1c44c3dfa720ba09144a6a5e813082b0b089012701` |
| `SynDRM-SMK-37_986.fwsc` | `0e66fc797b673bfbc09281e485f6827589a149d1d8b71c4eb84acae22753816d` |

## Previous candidate 2026-12-15: SynDRM 0.1, BUILD 4

Added the built-in sample bank as 12-bit and 8-bit PCM (superseded by BUILD 5).
User patches saved before BUILD 4 load with empty sample lanes.

| File | SHA-256 |
| --- | --- |
| `syndrm-candidate.bin` (572,896 bytes) | `f814272ae77b5407b56a061ad2f47f3181130e045a52b338296267060ab9a9bc` |
| `syndrm-update.bin` (627,712 bytes) | `cc4b0e07c506da5a7665e8a0baafcb8862995f42415126222ec9cdb6bd2938f5` |
| `SynDRM-SMK-37-Pro_986.fwsc` | `f9240dc4da5b092f4392f0eb6a545a3631460c2ad11f83b110fd9a07abb4660d` |
| `SynDRM-SMK-37_986.fwsc` | `839cd31f4b467ea36cc5a7521e5bfd9f813d55fb8b1fce2c70348336696746f6` |

## Previous candidate 2026-12-13: SynDRM 0.1, BUILD 3

Factory 2–4 grooves load with step parameter locks; Ambient's track level is
lower (superseded by BUILD 4).

| File | SHA-256 |
| --- | --- |
| `syndrm-candidate.bin` (147,488 bytes) | `2a55c2359b5fca68db2d9d80511e545d343d9fcc41c5647ab945092c6d110a78` |
| `syndrm-update.bin` (627,712 bytes) | `ce72628c0c820fd261f7385ee809a3b248dd9dbe4a4a23d99394fda75b2e532c` |
| `SynDRM-SMK-37-Pro_986.fwsc` | `8eeed1b62163e0ad799ee4bae067ab5e8cfde584919af73dbe226133e9663664` |
| `SynDRM-SMK-37_986.fwsc` | `abcd2f99850a2063d4046cd9476fa5ccd2c88165c1253dfefffd8819ae4f08fe` |

## Previous candidate 2026-12-13: SynDRM 0.1, BUILD 2

Adds step parameter locks on the synth lanes (superseded by BUILD 3).

| File | SHA-256 |
| --- | --- |
| `syndrm-candidate.bin` (128,696 bytes) | `fbbf551deccec4fbe01f18b9810b803dfd50a7f2dda7425d0a882bc593a71815` |
| `syndrm-update.bin` (627,712 bytes) | `b8b4bd2963fefff2a35b51c192c3f4b6753d9b194c67dbf9554432f302cacaa9` |
| `SynDRM-SMK-37-Pro_986.fwsc` | `be63e0d3ccc124fd97b23014acedb230e01f6317bc767992bfa113f10e5ce6f2` |
| `SynDRM-SMK-37_986.fwsc` | `39eb569c902308a42759432a521a41fb1bcc50680430f729c60943ec5f48f641` |

## Previous candidate 2026-12-13: SynDRM 0.1, BUILD 1

First SynDRM build (superseded by BUILD 2; its package is no longer in `build/`).

| File | SHA-256 |
| --- | --- |
| `syndrm-candidate.bin` (125,336 bytes) | `c3367b918be608f7763fe816f6095416b9250485bd6860284f294f4d712120ed` |
| `syndrm-update.bin` | `8daeda6729830c628b7b37103728338d690d5f27a7f4ae0afdb08fd5e093f3ab` |
| `SynDRM-SMK-37-Pro_986.fwsc` | `48e208b04e1827ba20ae9db3d459b14eb38f90ef6e0ee59ce8691264db579ec8` |
| `SynDRM-SMK-37_986.fwsc` | `294895332db7a1c276a3de23ad5fabb4383e306a6823ee5e36d50736c6322586` |

Build/package first. Use `build/smk/syndrm-update.bin` with this firmware's
browser updater, never `syndrm-candidate.bin` (raw application). Packaging requires
an unchanged, user-supplied official SMK-37 Pro V016 file; see assets/stock/README.md.

1. Export any browser project and save work on the currently installed synth.
2. Start the local server described in README.md and open `/web/update.html`.
3. Select the packaged `syndrm-update.bin`; let its hash/format checks complete.
4. Connect the SMK; close competing MIDI clients and use one browser window only.
5. Tick the saved-state confirmation and click **Start device updater** (grant Web
   MIDI/SysEx access). The page finds the SMK output (TLBX-1 … SMK37, Melodee or
   SMK-37), switches to the built-in updater (sound stops) and waits for its
   identity; several outputs → choose under **Other options**. Then click
   **Install / resume SynDRM 986**.
6. Keep power/USB connected through programming, readback and restart.
7. Start the physical output at a low listening level.

USB names: **TLBX-1 SynDRM SMK37** (audio Out/In, updater **TLBX-1 SynDRM SMK37
Update**), manufacturer MMI Studios.

**Known limitation:** the Animate, Void-Seed, FMMI and MonoMI updaters (and the
copies bundled in the docs site) only accept the four older TLBX-1 names, so they
will not find a keyboard running SynDRM. Add `SynDRM` to the port-name patterns in
their `web/discovery.js` and `web/loader-entry.js` before installing SynDRM on a
keyboard you will want to switch back. SynDRM's own updater already accepts all
five names.

User patches live in SynDRM's own area (0xf5000–0xfe000). If Save reports a
storage error, use `/web/provision.html` to back up and initialize it; it erases
only SynDRM's area (36 KiB backup).
