# SynDRM controls

Common navigation, effects and physical LEDs follow Animate, Void-Seed, FMMI and
MonoMI (see ../../CONTROL_CONTRACT.md).

## Devices

Press FX to return to the original effects. Left and Right cycle between
Effects, G8, Granulator and Grain Bus. Device edits are live during playback.

| Page | Controls |
|---|---|
| GLOBE → Audio | K3 grain budget (8, 12, 16 or 24, default 12), K4 G8 position (PRE or POST FX) |
| G8 (Shift + FX) | K1 enable, K2 gate steps per sixteenth (1, 2, 4, 8, 16), K3 smoothing (0–100 ms), K4 select step, K5 amplitude (0–15), K6 page |
| G8 pads | Toggle the selected page’s 16 steps. Shift + arrows also changes page. K4 selects a step without toggling it. |
| Granulator | K1 enable, K2 dry/wet, K3 rate (1–64 Hz), K4 size (8–450 ms), K5 pitch (±36 semitones), K6 contour, K7 spray, K8 freeze |
| Grain Bus | K1 timing jitter, K2 size variation, K3 stereo width, K4 feedback, K5 read position (0 is newest), K6 reverse |

SynDRM captures about 372 ms of the mono mix of all fourteen lanes and returns stereo grains.
Freeze holds that buffer. When recalled on an empty buffer, it captures the
first loop of new sound. Bypassing the Granulator clears the capture.
Full wet keeps feeding the buffer. Reducing the budget lets active grains finish.
G8 gates the blend before FX in PRE, or the complete mix in POST. Delay
and reverb continue internally while POST is closed. Both devices start
bypassed on older sounds. Lane locks remain per hit. Device settings apply to the whole kit.

## Lanes

| Lane | Sound | Voice knobs (K1–K5) |
|---|---|---|
| 1 Kick | Sine with pitch envelope | Pitch (40–160 Hz), Decay, Attack, Pitch env, Drive |
| 2 Snare | Tone plus noise | Tone (180–600 Hz), Decay, Snappy (noise mix), Attack, Drive |
| 3 Clap | Four noise bursts | Pitch (filter scale), Decay, Tone (burst length), Drive |
| 4 Hat | Six square oscillators, FM, high-pass | Pitch, Decay, Tone, Drive |
| 5 Perc 1 | Plucked string (Karplus-Strong) | Pitch (80–6080 Hz), Decay, Tone, Drive |
| 6 Perc 2 | Two-operator FM | Pitch (60–580 Hz), Decay, Tone (FM index), Drive |
| 7 Crash | Hat model, longer and lower | Pitch, Decay, Tone, Drive |
| 8–14 Sample 1–7 | One sound from the built-in bank each | Pitch (±12 semitones), Attack, Decay, Drive, Sample |

The sample lanes play sounds from the built-in bank (51 sounds, see
[SAMPLE_BANK.md](SAMPLE_BANK.md)). Each sample lane's K5 (SAMPLE) picks any sound in
the bank, or NONE, and plays it as you turn. GLOBE → Engine, K1, loads one of 16
kits: a sound for each of lanes 8–14. Kit 1 is loaded at power-on. Factory 2–4 grooves
load their own kit; Factory 1 kits keep the sample lanes' sounds; user patches save and
restore them.

On sample lanes the filter is bypassed when it would be fully open: a low-pass
(MOOG LP or LOWPASS) at CUTOFF 100, the default, or a HIGHPASS at CUTOFF 0. A sample
then plays at full brightness; any other setting filters it (BUILD 6). Synth lanes
always filter, as on the desktop.

Vintage playback (GLOBE → Engine, K2): SMOOTH interpolates between a sample's stored
frames; VINTAGE holds each frame (no interpolation), like the SP-1200 and Amiga, so
sounds pitched down with PITCH alias and crunch. It applies to all seven sample lanes
and is saved with user patches. Factory grooves set SMOOTH; Factory 1 kits keep the
current mode.

## Navigation

| Control | Action |
|---|---|
| Shift + GLOBE | Home |
| Home pads | 1 Sound, 2 Drum Pads, 3 Lanes, 7 Mixer, 8 Sequencer, 9 Patches, 10 Global, 11 Masks, 13 FX, 16 Visualizer |
| PARA | Sound page of the selected lane |
| Shift + Left / Right | Previous / next lane, in any view |
| Shift + Pad 1 | Lane picker (pads 1–14) |
| SEQ / Shift + Pad 2 | Sequencer |
| Shift + Pad 3 | Sound |
| Shift + Pad 4 | Mixer |
| Shift + Pad 6 | Randomization mask |
| Shift + ARP | Randomize the included parameters of the selected lane |
| Shift + Pad 16 | Visualizer; arrows select scope/spectrum/vectorscope |
| PLAY | Start/stop from step 1 |
| PATCH | Patch browser (shared PATCH/bank behaviour) |
| GLOBE | Audio, Timing, Engine, MIDI, About, Overload pages |

Shift + PARA (modulation), Shift + REPEAT (Hold), REC, SCALE and CHORD are
inactive: SynDRM has no modulation page, hold or recording yet. The wheels are not
used.

## Sound (PARA)

Pads 1–14 select a lane and play it. Left/Right switch between two knob banks:

| Knob | Voice / Mix | Filter / Choke |
|---|---|---|
| K1–K5 | Voice knobs (table above) | — |
| K1 | | Filter: Moog LP, Lowpass, Highpass, Bandpass |
| K2 | | Cutoff (20 Hz–12 kHz) |
| K3 | | Resonance |
| K4 | | Pre drive / post drive |
| K5 | | Cut group (none, 1–14) |
| K6 | Level | Cut by (none, 1–14) |
| K7 | Probability | — |
| K8 | Sequencer on/off | — |

Values are shown 0–100. Knobs move in 1% steps, or 0.5% with Shift. Triggering a
lane with a cut group silences every lane whose Cut by matches it (for example
open/closed hats). Faders are inactive in the Sound view.

## Drum Pads and keys

Home Pad 2 opens Drum Pads: pads 1–14 play lanes 1–14 (fixed velocity 100).
Keys C3–C#4 play lanes 1–14 with key velocity; the fourteen-lane map repeats every
fourteen semitones in both directions, and the octave buttons shift it. Incoming
MIDI notes use the same map; all-notes-off / all-sound-off stop every lane.

## Sequencer

128 steps per lane on eight pages. Left/Right change the page; Shift + Left/Right
change the lane (shown as L1–L14 in the header). Pressing an empty step pad turns
the step on (velocity 100). Pressing an active step turns it off when the pad is
released, unless the step was edited while held. All lanes loop the full 128 steps
at 1/16. A lane's Probability and Sequencer on/off apply to its steps.

### Step parameter locks (all fourteen lanes)

Hold a step pad to edit that step. The screen shows the step's values and marks
locked ones with `*`.

| Control while a step is held | Action |
|---|---|
| K1–K7 | Lock the parameter the Sound page shows on that knob in the current bank |
| K8 | Step velocity (steps of 4, or 1 with Shift) |
| Left / Right | Switch bank: Voice/Mix or Filter/Choke |
| REC | Clear the step's locks (the step stays on) |
| Shift | Finer knob steps (0.5%) |

Lockable: Voice/Mix bank K1–K5 voice knobs and K6 level; Filter/Choke bank K1
filter type, K2 cutoff, K3 resonance, K4 pre/post drive. On a sample lane K5 is
SAMPLE, so a step can play any sound in the bank (or NONE) instead of the lane's own. Probability, sequencer
on/off and the cut groups are not lockable. A lock starts from the lane's current
knob value. Turning a lock knob on an empty step turns the step on.

A locked step plays with its locked values; the lane goes back to its knob values
at its next unlocked hit. Pads, keys and MIDI notes always play the knob values,
and locks never change the knobs or the saved patch.

Up to 512 locks per pattern (all lanes together); the sequencer page shows how many
are used, and steps with locks are drawn in white. Turning a step off clears its
locks, and loading a factory groove (Banks 2–4) replaces the pattern and
its locks with the groove's own (see FACTORY_BANKS.md). Patches store the kit and effects only, so the pattern and its locks
are kept in memory until power-off; browser projects save them.

## Mixer (Shift + Pad 4)

K1–K7 set the levels of lanes 1–7 or, after Left/Right, lanes 8–14. K8 and F1 set
the track level. Pads 1–14 switch each lane's sequencer on or off.

## Masks and randomization

Shift + Pad 6 shows the selected lane's parameter kinds in the same two banks as
the Sound view. Turn a knob right to include that kind, left to exclude it.
Shift + ARP randomizes the included kinds on the selected lane. The default mask
includes the voice knobs, cutoff and resonance.

## Effects

FX: K1 distortion, K2 chorus, K3 delay send, K4 reverb send, K5 track level,
K6 track pan, K7 glide (no effect on drums). Amounts are 0–127.

## Global

| Page | Contents |
|---|---|
| Audio | K1 master; active lanes, audio CPU %, late buffers |
| Timing | K1 tempo 30–300 BPM; length; render/IRQ/other microseconds |
| Engine | K1 kit (1–16 with its name, loads lanes 8–14), K2 sample playback SMOOTH / VINTAGE, lanes loaded, bank size |
| MIDI | K1 MIDI CHANNEL, K2 MIDI CLOCK (INT / MIDI IN), K3 TRANSPORT (OFF / ON); not saved |
| About | TLBX-1 SynDRM, version, build, firmware ID SMK-37_986, credits, licence, website |
| Overload | First audio buffer over budget since power-on (read-only) |

From Audio, Left once reaches Overload, twice About and three times MIDI.
