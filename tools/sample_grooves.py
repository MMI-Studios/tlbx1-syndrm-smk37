#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Sample-lane parts for the SynDRM factory grooves (Banks 2-4).

Imported by tools/genre_patches.py. Each groove gets a kit from the built-in
sample bank (tools/sample_kits.json, written by tools/sample_bank.py) and parts
for the seven sample lanes that sit around its synth parts rather than double
them, then a few step locks on those lanes. Lanes are the kits' fixed roles:

   7 kick  8 snare  9 closed hat  10 open hat / cymbal  11 low drum
  12 percussion  13 extra (an effect on even kits, a second percussion sound on odd)

Industrial layers its accents with sampled kicks and snares, adds off-grid ghost
hats, metallic percussion on euclidean rhythms and tom fills. Ambient keeps the
synth kick alone and adds a low drum on the phrase, sparse ticks, a cymbal swell,
pitched percussion and effects. Techno/Trance layers every kick and clap, fills
the sixteenths with ghost hats, opens a hat every other bar and rolls the snare
into risers. The closed hat chokes the open hat (cut group 1) on every groove.
"""
import json, math, pathlib
from genre_songs import SONGS, events, TONIC

ROOT = pathlib.Path(__file__).resolve().parents[1]
BANK = json.loads((ROOT / 'tools/sample_kits.json').read_text())
KICK, SNARE, CHAT, OHAT, LOW, PERC, EXTRA = range(7, 14)
V0, V1, V2, V3, V4, LEVEL, PROB, ON, FTYPE, CUTOFF, RES, PRE, GROUP, CUTBY = range(14)
SYN_KICK, SYN_SNARE, SYN_CLAP, SYN_HAT = 0, 1, 2, 3
# kits per genre (0-based, ordered dark to bright in the bank)
KITS = ([6, 7, 8, 9, 10, 11], [0, 1, 2, 3, 4, 5], [10, 11, 12, 13, 14, 15])
LEVELS = ({KICK: .9, SNARE: .85, CHAT: .7, OHAT: .7, LOW: .85, PERC: .75, EXTRA: .7},
          {KICK: .8, SNARE: .6, CHAT: .6, OHAT: .6, LOW: .85, PERC: .7, EXTRA: .7},
          {KICK: .85, SNARE: .85, CHAT: .65, OHAT: .7, LOW: .8, PERC: .7, EXTRA: .7})
RISERS = {'rise', 'euphoric', 'uplift', 'ascent', 'anthem'}


def kit_for(genre, idx):
    return KITS[genre][(idx * 5 + genre) % 6]


def euclid(k, n, rot):
    return [((i + rot) * k) % n < k for i in range(n)]


def sample_parts(genre, idx, synth):
    """Seven lanes of 128 velocity codes (0 off, 1 ghost, 2 normal, 3 accent)."""
    feel = SONGS[genre][idx]['feel']
    out = [[0] * 128 for _ in range(7)]
    lane = lambda n: out[n - 7]
    for s in range(128):
        bar, p = divmod(s, 16)
        kick, snare, clap, hat = (synth[x][s] for x in (SYN_KICK, SYN_SNARE, SYN_CLAP, SYN_HAT))
        fill = bar == 7
        if genre == 0:  # Industrial
            if kick == 3:
                lane(KICK)[s] = 3
            if (snare >= 2 or clap >= 2) and p in (4, 12):
                lane(SNARE)[s] = 2
            if p % 2 and not hat and bar % 2:
                lane(CHAT)[s] = 1
            if p == 14 and bar in (3, 7):
                lane(OHAT)[s] = 2
            if fill and p in (8, 10, 12, 14) or (bar == 3 and p == 14):
                lane(LOW)[s] = 2 if p < 14 else 3
            if euclid(3, 8, idx % 8)[p % 8] and not kick:
                lane(PERC)[s] = 2 if p % 8 == 0 else 1
            if p == 0 and bar in (0, 4):
                lane(EXTRA)[s] = 2
        elif genre == 1:  # Ambient
            if p == 12 and bar in (3, 7):
                lane(SNARE)[s] = 1
            if euclid(3, 16, idx)[p]:
                lane(CHAT)[s] = 1
            if p == 8 and bar in (0, 4):
                lane(OHAT)[s] = 1
            if (p == 0 and bar in (0, 4)) or (fill and p in (12, 14)):
                lane(LOW)[s] = 2 if p == 0 else 1
            if euclid(5, 16, idx + 3)[p] and bar % 2 == idx % 2 or (bar % 2 != idx % 2 and euclid(3, 16, idx)[p]):
                lane(PERC)[s] = 1 if p % 4 else 2
            if (bar == 0 and p == 0) or (bar == 4 and p == 4):
                lane(EXTRA)[s] = 2
        else:  # Techno / Trance
            if kick:
                lane(KICK)[s] = 2
            if clap >= 2 and p in (4, 12):
                lane(SNARE)[s] = 2
            if p % 2 and not hat:
                lane(CHAT)[s] = 1
            if p == 14 and bar % 2:
                lane(OHAT)[s] = 2
            if fill and p >= 12:
                lane(LOW)[s] = 2
            if euclid(5, 16, idx)[p] and not kick:
                lane(PERC)[s] = 1 if p % 4 else 2
            if (bar == 0 and p == 0) or (fill and p == 8):
                lane(EXTRA)[s] = 2
            if feel in RISERS and fill and p >= 8:
                lane(SNARE)[s] = 1 if p < 12 else 2
    return out


def sample_mix(genre):
    """Patch edits for the sample lanes: levels, an open filter, a short closed-hat
    decay, and the closed hat choking the open hat."""
    e = [(l, LEVEL, v) for l, v in LEVELS[genre].items()]
    # High-pass at cutoff 0 lets a sample through unfiltered. (Before BUILD 6 the
    # default low-pass, even fully open, dulled bright samples by 5-20 dB; it is now
    # bypassed too, and these grooves keep the high-pass setting.)
    e += [(l, k, v) for l in range(KICK, EXTRA + 1) for k, v in ((FTYPE, 2), (CUTOFF, 0))]
    return e + [(CHAT, V2, .35), (CHAT, GROUP, 1), (OHAT, CUTBY, 1)]  # short, choking closed hats


def pitch_raw(semis):
    """Sample PITCH knob (0.5 = as recorded, +-1 octave) for a shift in semitones."""
    return max(0, min(200, round((.5 + semis / 24) * 200)))


def sample_locks(genre, idx, steps, kit_index):
    """Locks on the sample lanes: (step, lane, kind, raw) and the gestures used."""
    song = SONGS[genre][idx]
    kit = BANK['kits'][kit_index]['sounds']
    sounds = BANK['sounds']
    locks, used = {}, []
    hits = lambda lane, bars=range(8): [s for s in range(128) if steps[lane][s] and s // 16 in bars]
    # pitched percussion: follow the song's arpeggio, as intervals from the key
    arp = events(genre, song, 'arp', 4)
    if hits(PERC):
        for s in hits(PERC):
            note = next((n for t, n, _a, _h in reversed(arp) if t <= s), arp[0][1])
            semis = (note - TONIC[genre]) % 12
            semis = semis - 12 if semis > 6 else semis
            locks[(s, PERC, V0)] = pitch_raw(semis)
        used.append('pitched percussion')
    # call and answer: every third percussion hit plays the kit's other percussion sound
    other = kit[6] if sounds[kit[6] - 1]['role'] != 'FX' else None
    if other is None:
        same = [i + 1 for i, x in enumerate(sounds) if x['role'] == sounds[kit[5] - 1]['role'] and i + 1 != kit[5]]
        other = same[(idx + genre) % len(same)] if same else None
    if other:
        for n, s in enumerate(hits(PERC)):
            if n % 3 == 2:
                locks[(s, PERC, V4)] = other
        used.append('percussion call and answer')
    # tom fill falling in pitch
    fill = hits(LOW, [7])
    if len(fill) >= 2:
        for n, s in enumerate(fill):
            locks[(s, LOW, V0)] = pitch_raw(5 - 9 * n / (len(fill) - 1))
        used.append('falling tom fill')
    # effects rise through the phrase
    fx = hits(EXTRA)
    if len(fx) >= 2:
        for n, s in enumerate(fx):
            locks[(s, EXTRA, V0)] = pitch_raw(-4 + 8 * n / (len(fx) - 1))
        used.append('rising effects')
    return sorted((s, l, k, v) for (s, l, k), v in locks.items()), used
