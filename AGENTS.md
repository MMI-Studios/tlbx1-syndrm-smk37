# SynDRM firmware instructions

Read README.md, HANDOFF.md, docs/STATUS.md and docs/CONTROLS.md before work.
Required source dependencies stay local; do not bundle stock firmware or introduce
dependencies on sibling project sources. Git operations, publication and flashing
are not authorized unless the owner asks. Preserve the shared control contract
(../CONTROL_CONTRACT.md): navigation, FX and LED meanings are not engine-specific.
Sequencer edits apply during playback. Keep hot code/tables in SRAM, use bounded
allocation-free DSP, and do not add automatic voice shedding. Regenerate
src/genre_presets.h with tools/genre_patches.py rather than editing it. Document
approximations and actual validation; compilation is not hardware acceptance.
