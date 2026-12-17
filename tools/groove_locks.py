#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Step parameter locks for the SynDRM factory grooves (Banks 2-4).

Imported by tools/genre_patches.py. Every groove gets a lock layer built from
small "gestures" chosen by its song's feel. Locks only sit on steps that play,
and use the song plan in tools/genre_songs.py, so pitched drums follow the same
chords, bass and arpeggios that Animate, Void-Seed, FMMI and MonoMI play at the
same bank and patch:

  root kick      kick pitch follows each bar's chord root
  pluck arp      Perc 1 (plucked string) plays the song's arpeggio or lead notes
  fm line        Perc 2 (FM) doubles the bass line, with tone and filter moves
  acid sweep     Perc 2 filter opens over the eight bars, accents bite harder
  clang          Perc 2 metallic hits tuned to chord tones, index varies per hit
  tom fill       bar 8 kicks fall in pitch like a tom roll, with longer decay
  boom           the last kick of bars 4 and 8 rings out
  riser          bar 8 snares rise in tone, brightness and level
  ghost brush    ghost snares become short band-passed brushes
  call/answer    the second clap of each bar is darker and longer
  open hats      the last hat of every other bar opens
  hat roll       hat decay opens gradually across the eight bars
  hat build      bar 8 hats thin out through a rising high-pass
  breathing hats hat brightness drifts slowly with the phrase
  shimmer        hat pitch wanders per hit
  tick/tock      alternate hats change pitch and length
  drive accents  accented snares push their drive, after the filter
  stutter        snare double hits pitch up and go high-pass
  glitch         Perc 2 and hat hits jump between filter types and cutoffs
  swell          crash hits ring long and open up over the phrase
  room snare     the beat-3 snare of every fourth bar rings out

Values are what the engine stores: continuous knobs in 1/200 steps (0-200),
switches as whole numbers.
"""
import math
from genre_songs import SONGS, events, degree_note

LANES = ('KICK', 'SNARE', 'CLAP', 'HAT', 'PERC1', 'PERC2', 'CRASH')
KICK, SNARE, CLAP, HAT, PERC1, PERC2, CRASH = range(7)
V0, V1, V2, V3, V4, LEVEL, PROB, ON, FTYPE, CUTOFF, RES, PRE, GROUP, CUTBY = range(14)
MOOG, LP, HP, BP = range(4)
LOCKABLE = {V0, V1, V2, V3, V4, LEVEL, FTYPE, CUTOFF, RES, PRE}
DISCRETE = {FTYPE: 3, PRE: 1}
BUDGET = 256  # half the 512-lock pool, leaving room for the player's own locks
RATE = 44100

# Engine defaults (src/engine.c me_params) per synth lane.
DEFAULTS = [
    {V0: .5, V1: .5, V2: 0, V3: 0, V4: 0, LEVEL: 1, FTYPE: 0, CUTOFF: .6, RES: .2, PRE: 1},
    {V0: .5, V1: .4, V2: .6, V3: 0, V4: 0, LEVEL: .8, FTYPE: 0, CUTOFF: .6, RES: .2, PRE: 1},
    {V0: .5, V1: .25, V2: .5, V3: 0, V4: 0, LEVEL: .8, FTYPE: 0, CUTOFF: .6, RES: .2, PRE: 1},
    {V0: .664, V1: .048, V2: .5, V3: 0, V4: 0, LEVEL: 1, FTYPE: 1, CUTOFF: 1, RES: .667, PRE: 1},
    {V0: .5, V1: .5, V2: .5, V3: 0, V4: 0, LEVEL: .8, FTYPE: 1, CUTOFF: .7, RES: .2, PRE: 1},
    {V0: .5, V1: .25, V2: .65, V3: 0, V4: 0, LEVEL: .8, FTYPE: 0, CUTOFF: .6, RES: .2, PRE: 1},
    {V0: .7, V1: .7, V2: .5, V3: 0, V4: 0, LEVEL: .8, FTYPE: 1, CUTOFF: 1, RES: .5, PRE: 1},
]


def hz(note):
    return 440.0 * 2 ** ((note - 69) / 12)


def cents(a, b):
    return 1200 * math.log2(a / b)


def fold(f, lo, hi):
    while f < lo:
        f *= 2
    while f >= hi:
        f /= 2
    return f


def kick_raw(f):
    return round(max(0, min(1, (f - 40) / 120)) * 200)


def perc2_raw(f):
    return round(max(0, min(1, (f - 60) / 520)) * 200)


def perc1_raw(f):
    """Perc 1 is a Karplus-Strong string: 80 + pitch*6000 Hz sets an integer delay
    line, and the averaging loop adds half a sample. Pick the stored value whose
    played pitch is closest to the target."""
    def played(r):
        n = max(2, min(1023, int(RATE / (80 + r / 200 * 6000) + .5)))
        return RATE / (n + .5)
    return min(range(201), key=lambda r: abs(cents(played(r), f)))


def perc1_played(r):
    n = max(2, min(1023, int(RATE / (80 + r / 200 * 6000) + .5)))
    return RATE / (n + .5)


class Layer:
    def __init__(self, genre, idx, steps, kit):
        self.g, self.i, self.steps = genre, idx, steps
        self.song = SONGS[genre][idx]
        self.kit = [dict(d) for d in DEFAULTS]
        for lane, kind, v in kit:
            if lane in LANES:
                self.kit[LANES.index(lane)][kind] = v
        self.locks = {}
        self.used = []
        self.seed = (genre * 1009 + idx * 7919 + 17) & 0xffffffff
        self.pitch_errors = []

    def rand(self):
        self.seed = (self.seed * 1103515245 + 12345) & 0x7fffffff
        return self.seed / 0x7fffffff

    def hits(self, lane, bars=range(8)):
        return [s for s in range(128) if self.steps[lane][s] and s // 16 in bars]

    def knob(self, lane, kind):
        return self.kit[lane][kind]

    def set(self, step, lane, kind, value):
        assert kind in LOCKABLE and self.steps[lane][step], (lane, kind, step)
        if kind in DISCRETE:
            raw = int(value)
            assert 0 <= raw <= DISCRETE[kind]
        else:
            raw = max(0, min(200, round(value * 200)))
        self.locks[(step, lane, kind)] = raw

    def set_raw(self, step, lane, kind, raw):
        assert kind in LOCKABLE and kind not in DISCRETE and 0 <= raw <= 200 and self.steps[lane][step]
        self.locks[(step, lane, kind)] = raw

    def note_at(self, part, step, octave):
        last = None
        for s, n, _a, _h in events(self.g, self.song, part, octave):
            if s > step:
                break
            last = n
        if last is None:
            last = degree_note(self.g, self.song['prog'][step // 16], octave)
        return last

    # ---- gestures ----------------------------------------------------------
    def root_kick(self):
        base = 40 + self.knob(KICK, V0) * 120
        for s in self.hits(KICK):
            note = degree_note(self.g, self.song['prog'][s // 16], 1)
            cands = [hz(note + 12 * k) for k in range(-1, 3)]
            f = min((c for c in cands if 40.5 <= c <= 160), key=lambda c: abs(cents(c, base)))
            raw = kick_raw(f)
            self.pitch_errors.append(abs(cents(40 + raw / 200 * 120, f)))
            self.set_raw(s, KICK, V0, raw)
        self.used.append('root kick')

    def pluck(self, part='arp', lo=500, hi=2600, decay=None):
        for s in self.hits(PERC1):
            # Of the octaves in range, use the one the string can tune best.
            base = fold(hz(self.note_at(part, s, 5)), lo, lo * 2)
            f = min((base * 2 ** k for k in range(4) if base * 2 ** k < hi),
                    key=lambda c: abs(cents(perc1_played(perc1_raw(c)), c)))
            raw = perc1_raw(f)
            self.pitch_errors.append(abs(cents(perc1_played(raw), f)))
            self.set_raw(s, PERC1, V0, raw)
            if decay is not None:
                d = decay(s)
                if d is not None:
                    self.set(s, PERC1, V1, d)
        self.used.append('pluck ' + part)

    def fm_line(self, part='bass', lo=110, hi=440, tone=True, only=None):
        for s in self.hits(PERC2):
            if only and not only(s):
                continue
            f = fold(hz(self.note_at(part, s, 3)), lo, hi)
            raw = perc2_raw(f)
            self.pitch_errors.append(abs(cents(60 + raw / 200 * 520, f)))
            self.set_raw(s, PERC2, V0, raw)
            v = self.steps[PERC2][s]
            if tone and v != 2:  # ghosts go soft, accents bite; normal hits keep the knob
                self.set(s, PERC2, V2, {1: .35, 3: .95}[v])
        self.used.append('fm line')

    def acid(self, res=.72):
        for s in self.hits(PERC2):
            if self.steps[PERC2][s] == 1:
                continue  # ghosts stay at the knob cutoff, under the sweep
            bar = s // 16
            accent = self.steps[PERC2][s] == 3
            self.set(s, PERC2, CUTOFF, .38 + bar * .055 + (.12 if accent else 0))
            if accent:
                self.set(s, PERC2, RES, res)
        self.used.append('acid sweep')

    def clang(self):
        for s in self.hits(PERC2):
            root = self.song['prog'][s // 16]
            note = degree_note(self.g, root + (0, 2, 4)[int(self.rand() * 3)], 2)
            f = fold(hz(note), 90, 260)
            raw = perc2_raw(f)
            self.set_raw(s, PERC2, V0, raw)
            if self.rand() < .5:
                self.set(s, PERC2, V2, .7 + self.rand() * .3)
        self.used.append('clang')

    def tom_fill(self):
        fill = self.hits(KICK, [7])
        if len(fill) < 2:
            return
        base = 40 + self.knob(KICK, V0) * 120
        for n, s in enumerate(fill):
            f = base * 2 ** ((len(fill) - 1 - n) / len(fill) * 1.5)
            self.set_raw(s, KICK, V0, kick_raw(min(160, f)))
            self.set(s, KICK, V1, min(1, self.knob(KICK, V1) + .2))
        self.used.append('tom fill')

    def boom(self):
        for bar in (3, 7):
            h = self.hits(KICK, [bar])
            if h:
                self.set(h[-1], KICK, V1, min(1, self.knob(KICK, V1) + .4))
                self.set(h[-1], KICK, V3, min(1, self.knob(KICK, V3) + .25))
        self.used.append('boom')

    def riser(self):
        fill = self.hits(SNARE, [7])
        if len(fill) < 3:
            return
        for n, s in enumerate(fill):
            t = n / (len(fill) - 1)
            self.set(s, SNARE, V0, .3 + .65 * t)
            self.set(s, SNARE, CUTOFF, .5 + .5 * t)
            self.set(s, SNARE, LEVEL, min(1, self.knob(SNARE, LEVEL) * (.55 + .45 * t)))
        self.used.append('riser')

    def ghost_brush(self):
        ghosts = [s for s in self.hits(SNARE) if self.steps[SNARE][s] == 1]
        for s in ghosts:
            self.set(s, SNARE, FTYPE, BP)
            self.set(s, SNARE, CUTOFF, .68 + self.rand() * .1)
            self.set(s, SNARE, V1, .15)
            self.set(s, SNARE, V2, .95)
        if ghosts:
            self.used.append('ghost brush')

    def call_answer(self):
        done = False
        for bar in range(8):
            h = self.hits(CLAP, [bar])
            if len(h) >= 2:
                self.set(h[-1], CLAP, V1, min(1, self.knob(CLAP, V1) + .2))
                self.set(h[-1], CLAP, CUTOFF, max(0, self.knob(CLAP, CUTOFF) - .15))
                done = True
        if done:
            self.used.append('call/answer')

    def open_hats(self):
        for bar in range(1, 8, 2):
            h = self.hits(HAT, [bar])
            if h:
                self.set(h[-1], HAT, V1, .28)
        self.used.append('open hats')

    def hat_roll(self):
        for s in self.hits(HAT):
            self.set(s, HAT, V1, .03 + .27 * (s / 127) ** 1.5)
        self.used.append('hat roll')

    def hat_build(self):
        h = self.hits(HAT, [7])
        for n, s in enumerate(h):
            self.set(s, HAT, FTYPE, HP)
            self.set(s, HAT, CUTOFF, .45 + .45 * n / max(1, len(h) - 1))
        if h:
            self.used.append('hat build')

    def breathing(self, lo=.55, hi=.95):
        for s in self.hits(HAT):
            self.set(s, HAT, CUTOFF, lo + (hi - lo) * (.5 - .5 * math.cos(2 * math.pi * s / 64)))
        self.used.append('breathing hats')

    def shimmer(self):
        p = self.knob(HAT, V0)
        for s in self.hits(HAT):
            p = max(.45, min(.95, p + (self.rand() - .5) * .12))
            self.set(s, HAT, V0, p)
        self.used.append('shimmer')

    def tick_tock(self):
        for n, s in enumerate(self.hits(HAT)):
            if n % 2:
                self.set(s, HAT, V0, max(0, self.knob(HAT, V0) - .12))
                self.set(s, HAT, V1, self.knob(HAT, V1) * 2)
        self.used.append('tick/tock')

    def drive_accents(self):
        for s in self.hits(SNARE):
            if self.steps[SNARE][s] == 3:
                self.set(s, SNARE, V4, min(1, self.knob(SNARE, V4) + .35))
                self.set(s, SNARE, PRE, 0)
        self.used.append('drive accents')

    def stutter(self):
        h = self.hits(SNARE)
        for a, b in zip(h, h[1:]):
            if b - a == 1:
                self.set(b, SNARE, FTYPE, HP)
                self.set(b, SNARE, CUTOFF, .7)
                self.set(b, SNARE, V0, min(1, self.knob(SNARE, V0) + .25))
        self.used.append('stutter')

    def glitch(self, lanes=(PERC2, HAT)):
        for lane in lanes:
            for s in self.hits(lane):
                if self.rand() < .3:
                    self.set(s, lane, FTYPE, (BP, HP, LP)[int(self.rand() * 3)])
                    self.set(s, lane, CUTOFF, .35 + self.rand() * .6)
        self.used.append('glitch')

    def swell(self):
        for s in self.hits(CRASH):
            self.set(s, CRASH, V1, 1)
            self.set(s, CRASH, CUTOFF, .5 + .5 * s / 127)
        self.used.append('swell')

    def room_snare(self):
        for bar in (3, 7):
            h = [s for s in self.hits(SNARE, [bar]) if s % 16 in (4, 8, 12)]
            if h:
                self.set(h[0], SNARE, V1, min(1, self.knob(SNARE, V1) + .35))
        self.used.append('room snare')


def drum_locks(genre, idx, steps, kit):
    """Return (locks, gestures, worst pitch error in cents). locks: sorted list
    of (step, lane, kind, raw value)."""
    L = Layer(genre, idx, steps, kit)
    feel = L.song['feel']
    G = {
        # Industrial
        'march': ('tom_fill', 'drive_accents', 'clang', 'open_hats'),
        'gallop': ('pluck', 'open_hats', 'tom_fill'),
        'halftime': ('root_kick', 'room_snare', 'clang'),
        'acid': ('fm_line', 'acid', 'open_hats'),
        'pound': ('tom_fill', 'riser', 'clang', 'drive_accents'),
        'mechanical': ('pluck', 'tick_tock'),
        'stutter': ('stutter', 'drive_accents', 'tom_fill'),
        'walk': ('root_kick', 'pluck', 'open_hats'),
        'drive': ('hat_roll', 'tom_fill', 'clang'),
        'bounce': ('root_kick', 'clang', 'open_hats'),
        'choir': ('root_kick', 'swell', 'room_snare'),
        'offbeat': ('pluck', 'open_hats', 'clang'),
        'relay': ('root_kick', 'pluck', 'tick_tock'),
        'triplet': ('root_kick', 'shimmer', 'clang'),
        'glitch': ('glitch', 'fm_line_lead', 'stutter'),
        'anthem': ('riser', 'tom_fill', 'swell', 'open_hats'),
        # Ambient
        'sway': ('root_kick', 'pluck', 'breathing'),
        'bells': ('root_kick', 'pluck', 'shimmer'),
        'tide': ('root_kick', 'pluck', 'breathing'),
        'reed': ('root_kick', 'fm_soft', 'breathing'),
        'pulse': ('root_kick', 'pluck', 'breathing'),
        'open': ('root_kick', 'pluck_ring', 'breathing'),
        'orbit': ('root_kick', 'fm_soft', 'pluck', 'breathing'),
        'horizon': ('root_kick', 'pluck_lead', 'swell'),
        'sparkle': ('root_kick', 'shimmer', 'pluck'),
        'chorale': ('root_kick', 'pluck_lead', 'breathing'),
        'ripple': ('root_kick', 'fm_soft', 'pluck'),
        'undertow': ('root_kick', 'boom', 'pluck', 'breathing'),
        'drops': ('root_kick', 'pluck_lead', 'breathing'),
        'shimmer': ('root_kick', 'shimmer', 'pluck'),
        'swell': ('root_kick', 'swell', 'pluck'),
        'farewell': ('root_kick', 'pluck_fading', 'swell'),
        # Techno / Trance
        'roll': ('hat_roll', 'boom', 'clang'),
        'acid_t': ('fm_line', 'acid', 'boom', 'open_hats'),
        'drive_t': ('hat_roll', 'boom', 'hat_build'),
        'berlin': ('fm_tone_sweep', 'pluck', 'boom'),
        'rise': ('riser', 'hat_build', 'boom'),
        'syncopated': ('pluck', 'open_hats', 'boom'),
        'euphoric': ('riser', 'hat_build', 'swell'),
        'arp': ('fm_line_arp', 'acid', 'boom'),
        'dub': ('root_kick', 'pluck_ring', 'boom'),
        'gate': ('fm_line_plain', 'boom', 'open_hats'),
        'hypnotic': ('pluck', 'tick_tock', 'boom'),
        'anthem_t': ('riser', 'boom', 'hat_build', 'swell'),
        'sub': ('root_kick', 'boom', 'open_hats'),
        'phase': ('root_kick', 'pluck', 'breathing'),
        'uplift': ('riser', 'hat_build', 'boom'),
        'ascent': ('riser', 'hat_build', 'swell', 'boom'),
    }
    key = feel + ('_t' if genre == 2 and feel in ('acid', 'drive', 'anthem') else '')
    extra = {
        'pluck_lead': lambda: L.pluck('lead'),
        'pluck_ring': lambda: L.pluck('arp', decay=lambda s: .9 if s % 32 == 0 else None),
        'pluck_fading': lambda: L.pluck('lead', decay=lambda s: .35 + .6 * s / 127),
        'fm_soft': lambda: L.fm_line('arp', 220, 580, tone=False),
        'fm_line_lead': lambda: L.fm_line('lead', 110, 580),
        'fm_line_arp': lambda: L.fm_line('arp', 220, 580, tone=False),
        'fm_line_plain': lambda: L.fm_line('bass', 110, 440, tone=False),
        'fm_tone_sweep': lambda: [L.set(s, PERC2, V2, .3 + .5 * (.5 - .5 * math.cos(2 * math.pi * s / 128)))
                                  for s in L.hits(PERC2)] and L.used.append('fm tone sweep'),
    }
    for name in G[key]:
        (extra[name] if name in extra else getattr(L, name))()
    # Every groove: ghost snares become brushes; claps answer themselves.
    L.ghost_brush()
    if genre != 1:
        L.call_answer()
    locks = sorted((s, l, k, v) for (s, l, k), v in L.locks.items())
    assert 0 < len(locks) <= BUDGET, (genre, idx, feel, len(locks))
    return locks, L.used, max(L.pitch_errors, default=0)
