# Licensing

This firmware is GPL-3.0-only; see LICENSE.
TLBX supplies the SynDRM C drum-synthesis port (from desktop TLBX-1 SynDRM),
controls, sequencing and integration. The generated sample bank contains
encoded audio. Confirm redistribution rights for those sounds before publication.

Board, loader, USB, display and packaging sources derive from Melodee/Felucca,
credited to Leo Kuroshita (@kurogedelic), Hügelton Instruments, Kerem Kilic
(Ellic Studio), and SMK adaptations by Chance Roth / ChanceTheMaker.
Original source notices are retained. Effects reuse Animate/Melodee algorithms;
the space-delay-derived code retains Charles Vestal's MIT notice at
vendor/melodee/LICENSES/MIT-schwung-space-delay.txt.

vendor/melodee/LICENSING.md describes the larger upstream project; its other
synth engines and sample assets are not included here. Official stock V016 is
user-supplied and is not distributed.

The TLBX-1 splash (src/splash.c), screen layout and output visualizer
(src/visual.c, vendor/tlbx-display/visual.*) are copied from the TLBX Animate
firmware. vendor/melodee/firmware/src/audio_worker.h is Melodee's CPU1 mailbox,
copied unchanged with its notices.
