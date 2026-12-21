# Flash space (2026-12-17 device build)

Measured from the SynDRM 0.1 BUILD 5 build (`build/smk/manifest.json`, `app.ld`) and
the flash ranges used by the five TLBX-1 firmwares' storage code. The SMK-37's
flash is 1 MiB (0x000000–0x100000).

**Correction (2026-12-15):** earlier versions of this file measured free space
against the 619,704-byte official application slot. The real limit is the linker's
XIP region in `app.ld`: **581,564 bytes** (0x8DFBC from 0x02000120). Free space was
therefore 434,076 bytes (423.9 KiB) at BUILD 3, not 472,216 (461.1 KiB). Raising
the linker limit towards the slot size might add about 37 KiB but has not been
checked against the updater and boot code.

## Summary (BUILD 8)

| Where | Size | Use |
| --- | ---: | --- |
| Firmware image | 357,080 of 581,564 bytes | Code, factory patches, grooves and locks, sample bank |
| Built-in sample bank | 167,644 bytes (163.7 KiB) | 51 sounds, 16 kits, 4-bit ADPCM ([SAMPLE_BANK.md](SAMPLE_BANK.md)) |
| Left in the image | **224,484 bytes (219.2 KiB)** | Kept free for features; more samples later |
| DSPHOT SRAM (audio code, 48 KiB) | 6,104 bytes free in BUILD 8 | Engine and effects code and their constants |
| Free runtime-writable flash (0xbd000–0xc0000) | **12,288 bytes (12 KiB)** | Too small for a useful sample area |
| Spare RAM | 19,684 bytes (19.2 KiB) after static data (BUILD 7 adds a 4 KiB restore buffer) | Samples play straight from flash |

## Application area (0x4000–0x9d000, written by the updater)

- The update image covers 0x4000–0x9d000. The application starts at 0x4120; the
  official V016 application is 619,704 bytes, but SynDRM's linker allows 581,564.
- BUILD 3 used 147,488 bytes (code, 64 factory patches and grooves and their 6,199
  step locks). BUILD 4 added the sample bank as 12-bit and 8-bit PCM (422,670 bytes)
  for 572,896. BUILD 5 stores the same 51 sounds as 4-bit ADPCM (167,644 bytes),
  moves the engine's parameter table out of DSPHOT, adds sample-lane locks and
  fourteen-lane factory grooves with sample kits and 8,452 locks: 348,184 bytes.
  BUILD 6 (sample-lane filter bypass, vintage playback): 348,660 bytes. BUILD 7
  (saved-data restore): 350,592 bytes. BUILD 8 (USB MIDI on endpoint 4): 350,600 bytes.
- The packager replaces only the application's own length; the rest of the slot
  keeps official-firmware bytes.

How the bank fits (see `tools/sample_bank.py`): kicks and low drums are stored at
11,025 Hz, everything else at 22,050 Hz, all as 4-bit IMA ADPCM in blocks of 256
frames; every sound is trimmed to a per-role length and stored at full scale with
a playback gain. The engine plays each at its stored rate, so pitch is unchanged.
ADPCM was chosen after a listening comparison against the 12/8-bit versions.

For reference, 228 KiB of 4-bit ADPCM holds about 21 s at 22,050 Hz or 42 s at
11,025 Hz.

## Runtime-writable flash (patches and settings)

The shared storage policy lets firmware write only 0x9d000–0xc0000 and
0xc2000–0xff000 (384 KiB; 0xc0000–0xc2000 holds calibration, 0xff000 the device
key). Current SynDRM uses 0x9d000–0xa5000 for patches and 0xfe000 for its marker.
Confirming an instrument switch replaces the shared bank and erases user audio.
Make a complete backup before switching or migrating. Legacy patch-only files exclude samples.

### Legacy areas for migration only

| Firmware | Patch area | Marker sector | Total |
| --- | --- | --- | ---: |
| Animate | 0x9d000–0xbd000 | 0xfe000 | 132 KiB |
| Void-Seed | 0xc2000–0xd2000 | 0xf2000 | 68 KiB |
| FMMI | 0xd2000–0xe2000 | 0xf3000 | 68 KiB |
| MonoMI | 0xe2000–0xf2000 | 0xf4000 | 68 KiB |
| SynDRM | 0xf5000–0xfd000 | 0xfd000 | 36 KiB |

SynDRM fits its 64 user patches into 36 KiB by storing each patch in 232 bytes
(packed lane fields and device settings) and sixteen patches per A/B sector pair.

## RAM

The device build leaves 18,948 bytes after static data and 156,992 audio resource bytes after reserving 32 KiB for grain capture.

Static data ends at 0x1c1a2fc of the 96 KiB RAM region at BUILD 5 (23,812 bytes,
about 23.3 KiB, free; BUILD 1 ended at 0x1c1936c with 27,796 bytes free: step locks
on all lanes, the sample slots and each voice's ADPCM decoder use the difference), and the pool and audio
resource area (189,760 bytes) hold the effect buffers. Samples
therefore need to play straight from flash rather than being copied to RAM.

## Historical sample storage options (BUILD 5)

Current firmware supports user overrides for sounds 1–16 through Library Manager.

1. **Built-in kits only** (done in BUILD 4): sample data generated into the
   firmware image. No new write paths; changing kits means a firmware update.
2. **Let SynDRM write its own unused application area**: a browser sample loader
   (USB MIDI SysEx, like the storage setup page) writes samples into the
   space after the application (about 228 KiB at BUILD 5, or about 265 KiB if the
   linker limit can safely move to the slot size). This needs the flash write policy
   extended to that range, and every firmware install (including reinstalling
   SynDRM) erases the loaded samples.
3. **Rebalance the shared data area**: for example shrink Animate's 132 KiB patch
   area. This changes another firmware's storage layout and needs a migration.

BUILD 5 implemented option 1. Reading samples from USB storage, discussed separately,
would avoid these limits.
