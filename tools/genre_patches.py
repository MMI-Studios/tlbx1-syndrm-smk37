#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""SynDRM factory patches: Bank 1 synth kits and Banks 2-4 genre grooves.

Writes src/genre_presets.h. Banks 2-4 follow tools/genre_songs.py (shared
with the other four SMK firmwares): every patch uses its song's tempo and
"feel", and the kick is tuned to the song's key. Grooves use only the seven
synth lanes, plus a kit from the built-in sample bank with parts and locks for
the seven sample lanes (tools/sample_grooves.py). Each groove also carries step
parameter locks built by tools/groove_locks.py from the same song plan.

Groove notation, one character per sixteenth: '.' off, 'g' ghost,
'x' normal, 'X' accent. Each lane is (bar A, bar B, fill bar 8).

Run: python3 tools/genre_patches.py  (from syndrm-firmware)
"""
import pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from genre_songs import GENRES, TONIC, TEMPOS, SONGS
from groove_locks import drum_locks
from sample_grooves import kit_for, sample_parts, sample_mix, sample_locks, BANK

ROOT = pathlib.Path(__file__).resolve().parents[1]
LANES = ('KICK', 'SNARE', 'CLAP', 'HAT', 'PERC1', 'PERC2', 'CRASH')
KINDS = 14
V0, V1, V2, V3, V4, LEVEL, PROB, ON, FTYPE, CUTOFF, RES, PRE, GROUP, CUTBY = range(14)
MOOG, LP, HP, BP = range(4)


def P(lane, kind):
    return LANES.index(lane) * KINDS + kind


def kick_pitch(freq):
    """Kick PITCH for a base frequency: base = 40 + pitch * 120 Hz."""
    return max(0.0, min(1.0, (freq - 40.0) / 120.0))


def key_freq(genre, octave):
    return 440.0 * 2 ** ((12 * (octave + 1) + TONIC[genre] - 69) / 12)


# ---- Bank 1: sixteen synth kits ---------------------------------------------
# Each kit lists (lane, kind, value). Unlisted values keep the defaults.
KITS = [
 ('INIT KIT', []),
 ('BOOM BOX', [('KICK', V0, .12), ('KICK', V1, .55), ('KICK', V3, .45), ('KICK', CUTOFF, .7), ('SNARE', V0, .35), ('SNARE', V2, .55),
               ('HAT', V1, .04), ('CLAP', V1, .3), ('CRASH', V1, .55)]),
 ('TIGHT CLUB', [('KICK', V0, .2), ('KICK', V1, .3), ('KICK', V3, .55), ('KICK', V4, .25), ('CLAP', V1, .2), ('CLAP', V2, .7),
                 ('HAT', V0, .72), ('HAT', V1, .03), ('PERC2', V0, .8), ('PERC2', V1, .03), ('PERC2', LEVEL, .45)]),
 ('DUSTY LOFI', [('KICK', V1, .35), ('KICK', V3, .3), ('KICK', CUTOFF, .45), ('SNARE', V2, .45), ('SNARE', CUTOFF, .5), ('HAT', CUTOFF, .7),
                 ('HAT', FTYPE, LP), ('HAT', V1, .035), ('CLAP', CUTOFF, .5), ('PERC1', V0, .05), ('PERC1', V2, .3)]),
 ('ELECTRO', [('KICK', V0, .25), ('KICK', V1, .4), ('KICK', V3, .8), ('SNARE', V0, .7), ('SNARE', V2, .8), ('SNARE', V4, .3),
              ('HAT', V0, .85), ('HAT', V2, .9), ('PERC2', V0, .4), ('PERC2', V2, .9)]),
 ('HOUSE BASIC', [('KICK', V0, .15), ('KICK', V1, .42), ('KICK', V3, .5), ('KICK', V4, .15), ('CLAP', V1, .3), ('HAT', V1, .06),
                  ('HAT', V0, .7), ('CRASH', V1, .5), ('PERC2', V0, .6), ('PERC2', V1, .05)]),
 ('DEEP DUB', [('KICK', V0, .1), ('KICK', V1, .7), ('KICK', V3, .25), ('KICK', CUTOFF, .5), ('SNARE', V1, .6), ('SNARE', V2, .4),
               ('PERC1', V0, .03), ('PERC1', V1, .7), ('PERC1', V2, .7), ('HAT', V1, .02)]),
 ('METAL SHOP', [('KICK', V4, .6), ('KICK', V3, .6), ('SNARE', V4, .6), ('SNARE', V2, .85), ('CLAP', V3, .5), ('HAT', V2, 1),
                 ('HAT', V3, .4), ('PERC1', V0, .35), ('PERC1', V2, .9), ('PERC2', V2, 1), ('CRASH', V2, .9)]),
 ('PERC GARDEN', [('PERC1', V0, .06), ('PERC1', V1, .6), ('PERC1', V2, .6), ('PERC2', V0, .3), ('PERC2', V1, .2), ('PERC2', V2, .3),
                  ('KICK', V1, .35), ('HAT', V1, .025), ('CLAP', V1, .15)]),
 ('MINIMAL', [('KICK', V1, .25), ('KICK', V3, .4), ('HAT', V1, .02), ('HAT', V0, .8), ('PERC2', V0, .9), ('PERC2', V1, .015),
              ('PERC2', LEVEL, .5), ('CLAP', V1, .12), ('SNARE', LEVEL, .5)]),
 ('ROOM KIT', [('KICK', V1, .45), ('KICK', V3, .35), ('SNARE', V1, .55), ('SNARE', V2, .7), ('HAT', V1, .08), ('CRASH', V1, .8),
               ('CRASH', LEVEL, .6), ('PERC1', V0, .02), ('PERC1', V1, .45)]),
 ('FM TOYS', [('PERC2', V0, .15), ('PERC2', V1, .3), ('PERC2', V2, .2), ('PERC2', LEVEL, .9), ('KICK', V0, .3), ('KICK', V3, .9),
              ('HAT', V2, .1), ('SNARE', V0, .9), ('SNARE', V2, .3)]),
 ('NOISE STORM', [('SNARE', V2, 1), ('SNARE', V1, .7), ('CLAP', V1, .6), ('CLAP', V3, .6), ('HAT', V1, .25), ('HAT', V3, .5),
                  ('CRASH', V1, .9), ('CRASH', V3, .4), ('KICK', V4, .5)]),
 ('SUB HEAVY', [('KICK', V0, .05), ('KICK', V1, .85), ('KICK', V3, .2), ('KICK', CUTOFF, .4), ('SNARE', LEVEL, .6), ('HAT', LEVEL, .7),
                ('CLAP', V1, .2)]),
 ('CRISP TRAP', [('KICK', V0, .08), ('KICK', V1, .9), ('KICK', V3, .3), ('SNARE', V0, .6), ('SNARE', V1, .25), ('SNARE', V2, .7),
                 ('HAT', V0, .9), ('HAT', V1, .02), ('CLAP', V1, .2), ('CLAP', V2, .9)]),
 ('SOFT BRUSH', [('SNARE', V2, .95), ('SNARE', V1, .35), ('SNARE', CUTOFF, .55), ('SNARE', LEVEL, .5), ('KICK', V3, .15), ('KICK', CUTOFF, .4),
                 ('HAT', V1, .03), ('HAT', LEVEL, .5), ('HAT', CUTOFF, .8), ('HAT', FTYPE, LP)]),
]
assert len(KITS) == 16 and all(len(n) <= 12 for n, _ in KITS)

# ---- Banks 2-4 ---------------------------------------------------------------
NAMES = [
 ['FORGE MARCH', 'RIVET RUN', 'GHOST BEAT', 'ACID STEP', 'BLACK PULSE', 'COLD GEARS', 'ARC WELD', 'COIL WALK',
  'FOUNDRY', 'RIVET BOUNCE', 'SLAG DRUMS', 'PRESSURE', 'RELAY CLICK', 'DUST ROLL', 'BURNT GRID', 'FINAL SHIFT'],
 ['MIST BRUSH', 'GLASS TICKS', 'TIDE DRUMS', 'REED PULSE', 'ECLIPSE BEAT', 'PAPER STEPS', 'ORBIT PERC', 'HORIZON',
  'CANOPY TAPS', 'CHORALE TOM', 'MOON DROPS', 'CURRENT', 'RAIN DRUMS', 'AURORA TICK', 'BLOOM PULSE', 'LAST STEPS'],
 ['NEON KICKS', 'ACID DRUMS', 'SUBWAY BEAT', 'BERLIN LOOP', 'PLASMA RISE', 'LIQUID GRID', 'HYPER DRIVE', 'CHROME BEAT',
  'DUB TRANSIT', 'ION STREAM', 'MIRAGE LOOP', 'SKYLINE PEAK', 'LOW FREQ KIT', 'PHASE RUN', 'SUNRISE BEAT', 'FINAL ASCENT'],
]
assert all(len(n) <= 12 for g in NAMES for n in g) and len({n for g in NAMES for n in g} | {k for k, _ in KITS}) == 64

# Base grooves per genre: lane -> (A, B, fill). Feels below override lanes.
BASE = [
 dict(KICK=('X...x...X...x...', 'X...x...X..xx...', 'X...x...X.X.X.X.'),
      SNARE=('....X.......X...', '....X.......X..g', '....X.......XxXX'),
      CLAP=('....x.......x...', '....x.......x...', '....x.......x...'),
      HAT=('..x...x...x...x.', '..x...x...x.x.x.', '..x...x...xxxxxx'),
      PERC1=('......g.......x.', '..g...g.......x.', '......g...x...x.'),
      PERC2=('.g......g.......', '.g......g.....g.', '.g..g...g...g...'),
      CRASH=('X...............', '................', '................')),
 dict(KICK=('X.........x.....', 'X.........x.....', 'X.....x...x.....'),
      SNARE=('........g.......', '........g.....g.', '........g...g.g.'),
      CLAP=('................', '................', '................'),
      HAT=('..g...g...g...g.', '..g...g...g.g.g.', '..g...g...g...g.'),
      PERC1=('......x.......g.', '...g..x.......g.', '......x...g...x.'),
      PERC2=('.......g...x....', '.......g...x..g.', '...g...g...x....'),
      CRASH=('x...............', '................', '................')),
 dict(KICK=('X...X...X...X...', 'X...X...X...X...', 'X...X...X...X.x.'),
      SNARE=('................', '...............g', '........gxgxXxXX'),
      CLAP=('....X.......X...', '....X.......X...', '....X.......X...'),
      HAT=('..X...X...X...X.', '..X...X...X...X.', '..X...X...X.X.X.'),
      PERC1=('................', '..........g.....', '................'),
      PERC2=('g.g.g.g.g.g.g.g.', 'g.g.g.g.g.g.g.gg', 'g.g.g.g.g.g.g.g.'),
      CRASH=('X...............', '................', '................')),
]
FEELS = {
 # Industrial
 'march': dict(KICK=('X...X...X...X...', 'X...X...X...X...', 'X...X...X.X.XXXX'), HAT=('gxgxgxgxgxgxgxgx', 'gxgxgxgxgxgxgxgx', 'gxgxgxgxgxgxxxxx')),
 'gallop': dict(KICK=('X..xX..xX..xX..x', 'X..xX..xX..xX.xx', 'X..xX..xX.xxXxxx'), HAT=('x.xxx.xxx.xxx.xx', 'x.xxx.xxx.xxx.xx', 'xxxxxxxxxxxxxxxx')),
 'halftime': dict(KICK=('X.......x.x.....', 'X.......x.x...x.', 'X.......x.x.x.xx'), SNARE=('........X.......', '........X......g', '........X...XxXX'),
                  CLAP=('........x.......', '........x.......', '........x.......')),
 'acid': dict(KICK=('X...X...X...X...', 'X...X...X...X...', 'X...X...X..xX.X.'), PERC2=('x.gx.g.x..gx.g.x', 'x.gx.g.x..gx.gxx', 'xxgxxgxxxxgxxgxx')),
 'pound': dict(KICK=('X.x.X.x.X.x.X.x.', 'X.x.X.x.X.x.X.xx', 'XxXxXxXxXxXxXXXX'), SNARE=('....X..g....X...', '....X..g....X..g', '....X..g....XXXX')),
 'mechanical': dict(KICK=('X...X...X...X...', 'X...X...X...X...', 'X...X...X...X.X.'), HAT=('xgxgxgxgxgxgxgxg', 'xgxgxgxgxgxgxgxg', 'xgxgxgxgxxxxxxxx'),
                    PERC1=('..x...x...x...x.', '..x...x...x...x.', '..x.x.x.x.x.x.x.')),
 'stutter': dict(KICK=('XX..X...XX..X...', 'XX..X...XX..X.x.', 'XX..X...XXXXXXXX'), SNARE=('....X.......X.xx', '....X.......X.xx', '....X...XxXxXXXX')),
 'walk': dict(KICK=('X.....x.X.....x.', 'X.....x.X...x.x.', 'X.....x.X.x.x.x.')),
 'drive': dict(KICK=('X...X...X...X...', 'X...X...X...X...', 'X...X...X.X.XXXX'), HAT=('xgxgxgxgxgxgxgxg', 'xgxgxgxgxgxgxgxg', 'xxxxxxxxxxxxxxxx')),
 'bounce': dict(KICK=('X..x..X...X..x..', 'X..x..X...X..x.x', 'X..x..X.X.X.X.XX')),
 'choir': dict(KICK=('X.......X.......', 'X.......X.....x.', 'X.......X...x.x.'), SNARE=('........X.......', '........X.......', '........X...XxXX'),
               HAT=('....x.......x...', '....x.......x...', '....x...x...x...'), CRASH=('X...............', '........x.......', '................')),
 'offbeat': dict(KICK=('X...X...X...X...', 'X...X...X...X...', 'X...X...X...XXXX'), PERC1=('..x...x...x...x.', '..x...x...x...x.', '..x...x...xxxxxx')),
 'relay': dict(KICK=('X..X..X...X..X..', 'X..X..X...X..X..', 'X..X..X.X.X.X.XX'), PERC1=('x..x..x...x..x..', '.x..x..x..x..x..', 'x..x..x.x.x.x.x.')),
 'triplet': dict(KICK=('X..x..X..x..X...', 'X..x..X..x..X..x', 'X..x..X..x..XxXx'), HAT=('x..x..x..x..x..x', 'x..x..x..x..x..x', 'x..x..x..x..xxxx')),
 'glitch': dict(KICK=('X...X.X.X...X.X.', 'X...X.X.X..xX.X.', 'X.X.X.X.XxXxXXXX'), PERC2=('g.x.gg..x.g..gx.', 'g.x.gg..x.g.ggx.', 'gxxxggxxxxggxgxx')),
 'anthem': dict(KICK=('X...X...X...X...', 'X...X...X...X...', 'X...X...X.X.XXXX'), CRASH=('X...............', '................', '................')),
 # Ambient
 'sway': dict(KICK=('X.........x.....', 'X.........x.....', 'X.....x...x.....')),
 'bells': dict(KICK=('X...............', '........x.......', 'X.......x.......'), HAT=('g.g.g.g.g.g.g.g.', 'g.g.g.g.g.g.g.g.', 'g.g.g.g.gggggggg')),
 'tide': dict(KICK=('X.....x.........', 'X.....x.....x...', 'X.....x...x.x...'), PERC1=('x.....x.....x...', '..x.....x.....x.', 'x...x...x...x...')),
 'reed': dict(KICK=('X...............', 'X...............', 'X.......x.......'), HAT=('....g.......g...', '....g.......g...', '....g...g...g...')),
 'pulse': dict(KICK=('X.......X.......', 'X.......X.......', 'X.......X...x...'), SNARE=('....g.......g...', '....g.......g...', '....g.......g.g.')),
 'open': dict(PERC1=('x.......x.......', '....x.......x...', 'x...x...x...x...')),
 'orbit': dict(PERC2=('..g...g...g...g.', '..g...g...g...g.', 'g.g.g.g.g.g.g.g.')),
 'horizon': dict(KICK=('X...............', '................', 'X.......x.......'), HAT=('................', '........g.......', '....g.......g...')),
 'sparkle': dict(HAT=('g.g.g.g.g.g.g.g.', 'g.g.g.g.g.gggg.g', 'gggggggggggggggg'), KICK=('X.......x.......', 'X.......x.......', 'X.....x.x.......')),
 'chorale': dict(PERC1=('x...........x...', 'x.......x.......', 'x...x...x...x...'), KICK=('X...............', 'X.......x.......', 'X.......x.......')),
 'ripple': dict(PERC2=('.g.g.g.g.g.g.g.g', '.g.g.g.g.g.g.g.g', 'gggggggggggggggg')),
 'undertow': dict(KICK=('X.....x.X.......', 'X.....x.X.......', 'X.....x.X...x...')),
 'drops': dict(PERC1=('x.....x.........', '....x.....x.....', 'x...x...x...x...'), HAT=('................', '..g.............', '..g.......g.....')),
 'shimmer': dict(HAT=('gg.ggg.ggg.ggg.g', 'gg.ggg.ggg.ggg.g', 'gggggggggggggggg')),
 'swell': dict(CRASH=('x...............', '........g.......', 'g...g...g...g...'), KICK=('X...............', 'X...............', 'X.......x.......')),
 'farewell': dict(KICK=('X.........x.....', 'X.........x.....', 'X...............'), CRASH=('x...............', '................', '........x.......')),
 # Techno / Trance
 'roll': dict(HAT=('.gX..gX..gX..gX.', '.gX..gX..gX..gX.', '.gX..gX..gXgXgXg')),
 'drive2': dict(),
 'berlin': dict(PERC2=('gggggggggggggggg', 'gggggggggggggggg', 'gggggggggggggggg'), PERC1=('..x...x...x...x.', '..x...x...x...x.', '..x...x...x...x.')),
 'rise': dict(SNARE=('................', '................', 'x.x.x.x.xxxxXXXX'), CRASH=('X...............', '................', '................')),
 'syncopated': dict(KICK=('X...X...X...X...', 'X...X...X...X...', 'X...X...X..xX.x.'), PERC1=('x..x..x...x..x..', 'x..x..x...x..x..', 'x..x..x.x.x.x.x.')),
 'euphoric': dict(HAT=('..X...X...X...X.', '..X...X...X...X.', '..X.X.X.XXXXXXXX'), SNARE=('................', '................', 'x.x.x.x.xxxxXXXX')),
 'arp': dict(PERC2=('xgxgxgxgxgxgxgxg', 'xgxgxgxgxgxgxgxg', 'xgxgxgxgxxxxxxxx')),
 'dub': dict(KICK=('X...X...X...X...', 'X...X...X...X...', 'X...X...X...X...'), CLAP=('................', '................', '....x.......x...'),
             PERC1=('...x.......x....', '...x.....x.x....', '...x...x.x.x.x..'), PERC2=('..g...g...g...g.', '..g...g...g...g.', '..g...g...g...g.')),
 'gate': dict(PERC2=('xxxxxxxxxxxxxxxx', 'xxxxxxxxxxxxxxxx', 'xxxxxxxxxxxxxxxx')),
 'hypnotic': dict(PERC1=('..x.....x.x.....', '..x.....x.x...x.', '..x...x.x.x.x.x.')),
 'sub': dict(KICK=('X.......X.......', 'X.......X.......', 'X.......X...X...'), CLAP=('....x.......x...', '....x.......x...', '....x.......x...')),
 'phase': dict(PERC1=('x..x..x..x..x..x', '..x..x..x..x..x.', '.x..x..x..x..x..')),
 'uplift': dict(SNARE=('................', '................', 'xxxxxxxxXXXXXXXX')),
 'ascent': dict(SNARE=('................', '.........g.....g', 'x.x.x.x.xxxxXXXX'), CRASH=('X...............', '................', '................')),
}
VEL = {'.': 0, 'g': 1, 'x': 2, 'X': 3}

# Kit design per genre: (lane, kind, value) applied after the defaults.
def kit(genre, idx):
    def v(base, spread, salt=0):
        """Deterministic per-patch variation: base +/- spread in 17 steps."""
        h = (idx * 2654435761 + salt * 40503 + genre * 97) & 0xffffffff
        h ^= h >> 15
        return round(min(1.0, max(0.0, base + spread * ((h % 17) - 8) / 8)), 3)
    if genre == 0:  # Industrial, E minor: driven, metallic, tight room
        kf = key_freq(0, 1)  # E1
        return [('KICK', V0, kick_pitch(kf * 2) if idx % 3 == 1 else kick_pitch(kf)), ('KICK', V1, v(.32, .06, 1)), ('KICK', V3, v(.6, .1, 2)),
                ('KICK', V4, v(.55, .1, 3)), ('KICK', CUTOFF, .62), ('SNARE', V0, v(.45, .1, 4)), ('SNARE', V1, v(.35, .05, 5)), ('SNARE', V2, .75),
                ('SNARE', V4, v(.45, .1, 6)), ('SNARE', CUTOFF, .75), ('CLAP', V1, v(.28, .08, 105)), ('CLAP', V3, v(.35, .15, 106)), ('CLAP', CUTOFF, .8),
                ('HAT', V0, v(.78, .05, 7)), ('HAT', V1, .045), ('HAT', V2, .8), ('HAT', LEVEL, .7), ('PERC1', V0, v(.3, .05, 8)), ('PERC1', V1, .45),
                ('PERC1', V2, .9), ('PERC1', LEVEL, .65), ('PERC2', V0, v(.75, .1, 9)), ('PERC2', V1, .05), ('PERC2', V2, .95), ('PERC2', LEVEL, .5),
                ('CRASH', V0, v(.7, .1, 107)), ('CRASH', V1, .5), ('CRASH', LEVEL, .55)]
    if genre == 1:  # Ambient, D dorian: soft, round, roomy
        kf = key_freq(1, 2)  # D2
        root = key_freq(1, 3 + idx % 2)
        return [('KICK', V0, kick_pitch(kf)), ('KICK', V1, v(.62, .08, 10)), ('KICK', V3, .25), ('KICK', CUTOFF, .45), ('KICK', LEVEL, .8),
                ('SNARE', V0, v(.3, .15, 101)), ('SNARE', V1, v(.35, .1, 102)), ('SNARE', V2, .92), ('SNARE', CUTOFF, .55), ('SNARE', LEVEL, .45),
                ('HAT', V0, v(.7, .08, 11)), ('HAT', V1, .03), ('HAT', V2, .3), ('HAT', LEVEL, .4), ('HAT', CUTOFF, .85), ('HAT', FTYPE, LP),
                ('PERC1', V0, round(min(1, (root - 80) / 6000), 4)), ('PERC1', V1, v(.75, .1, 12)), ('PERC1', V2, .75), ('PERC1', LEVEL, .7),
                ('PERC2', V0, v(.55, .15, 13)), ('PERC2', V1, v(.35, .1, 14)), ('PERC2', V2, .25), ('PERC2', LEVEL, .45),
                ('CRASH', V0, .55), ('CRASH', V1, .95), ('CRASH', V2, .3), ('CRASH', LEVEL, .3), ('CRASH', CUTOFF, .75)]
    kf = key_freq(2, 1)  # A1
    return [('KICK', V0, kick_pitch(kf)), ('KICK', V1, v(.42, .05, 15)), ('KICK', V3, v(.5, .1, 16)), ('KICK', V4, v(.3, .1, 17)), ('KICK', CUTOFF, .6),
            ('SNARE', V0, v(.55, .15, 103)), ('SNARE', V1, v(.3, .08, 104)), ('SNARE', V2, .8), ('SNARE', LEVEL, .55), ('SNARE', CUTOFF, .85),
            ('CLAP', V0, .55), ('CLAP', V1, v(.25, .05, 18)), ('CLAP', V2, .6), ('CLAP', CUTOFF, .78), ('CLAP', LEVEL, .75),
            ('HAT', V0, v(.72, .06, 19)), ('HAT', V1, v(.1, .04, 20)), ('HAT', V2, .6), ('HAT', LEVEL, .6),
            ('PERC1', V0, .2), ('PERC1', V1, .3), ('PERC1', V2, .6), ('PERC1', LEVEL, .6),
            ('PERC2', V0, .95), ('PERC2', V1, .02), ('PERC2', V2, .5), ('PERC2', LEVEL, .4),
            ('CRASH', V0, v(.7, .1, 108)), ('CRASH', V1, .6), ('CRASH', LEVEL, .45)]

FX = [(0, 10, 20, 34, 80, 0, 0), (0, 22, 44, 92, 108, 0, 0), (0, 8, 26, 40, 85, 0, 0)]
TECHNO_FEEL = {'drive': 'drive2'}


def groove(genre, idx):
    feel = SONGS[genre][idx]['feel']
    if genre == 2:
        feel = TECHNO_FEEL.get(feel, feel)
    lanes = dict(BASE[genre])
    lanes.update(FEELS[feel])
    out = []
    for lane in LANES:
        a, b, fill = lanes[lane]
        bars = [a, b, a, b, a, b, a, fill]
        steps = ''.join(bars)
        assert len(steps) == 128 and set(steps) <= set(VEL), (genre, idx, lane)
        out.append([VEL[c] for c in steps])
    return out


def pack(lane):
    return [sum(lane[i * 4 + k] << (k * 2) for k in range(4)) for i in range(32)]


def main():
    names, edits, fx, tempos, grooves, locks, gestures, kits = [], [], [], [], [], [], [], []
    for name, recipe in KITS:
        names.append(name)
        edits.append([(P(l, k), float(v)) for l, k, v in recipe])
        fx.append((0, 0, 0, 0, 104, 0, 0))
        tempos.append(0)
    for g in range(3):
        for i in range(16):
            names.append(NAMES[g][i])
            edits.append([(P(l, k), float(v)) for l, k, v in kit(g, i)] +
                         [(l * KINDS + k, float(v)) for l, k, v in sample_mix(g)])
            fx.append(FX[g])
            tempos.append(TEMPOS[g][i])
            synth = groove(g, i)
            grooves.append(synth + sample_parts(g, i, synth))
            kits.append(kit_for(g, i))
            lk, used, _ = drum_locks(g, i, synth, kit(g, i))
            slk, sused = sample_locks(g, i, grooves[-1], kits[-1])
            assert len(lk) + len(slk) <= 320, (g, i, len(lk), len(slk))
            locks.append(sorted(lk + slk))
            gestures.append(used + sused)
    n_edits = max(len(e) for e in edits) + 1
    lines = ['/* SPDX-License-Identifier: GPL-3.0-only */',
             '/* Generated by tools/genre_patches.py from tools/genre_songs.py. Do not edit. */',
             '#ifndef SYNDRM_GENRE_PRESETS_H', '#define SYNDRM_GENRE_PRESETS_H',
             f'#define FP_EDITS {n_edits}',
             'const char*const fp_names[FP_COUNT]={' + ','.join(f'"{n}"' for n in names) + '};',
             'static const fp_edit fp_edits[FP_COUNT][FP_EDITS]={']
    for e in edits:
        lines.append(' {' + ','.join(f'{{{p},{v!r}f}}' for p, v in e) + (',' if e else '') + '{255,0}},')
    lines.append('};')
    lines.append('static const signed char fp_fx[FP_COUNT][7]={' + ','.join('{' + ','.join(map(str, f)) + '}' for f in fx) + '};')
    lines.append('static const unsigned short fp_tempos[FP_COUNT]={' + ','.join(map(str, tempos)) + '};')
    lines.append('static const uint8_t fp_grooves[48][14][32]={')
    for gr in grooves:
        lines.append(' {' + ','.join('{' + ','.join(map(str, pack(l))) + '}' for l in gr) + '},')
    lines.append('};')
    lines.append('/* Sample kit of each groove (0-based, see docs/SAMPLE_BANK.md). */')
    lines.append('static const uint8_t fp_kits[48]={' + ','.join(map(str, kits)) + '};')
    start = [0]
    for lk in locks:
        start.append(start[-1] + len(lk))
    lines.append('/* Step locks per groove: step, lane<<4|kind, value (1/200 steps or a switch). */')
    lines.append(f'#define FP_LOCK_TOTAL {start[-1]}')
    lines.append('static const unsigned short fp_lock_start[49]={' + ','.join(map(str, start)) + '};')
    lines.append('static const uint8_t fp_lock_data[FP_LOCK_TOTAL][3]={')
    for lk in locks:
        lines.append(' ' + ','.join(f'{{{s},{l << 4 | k},{v}}}' for s, l, k, v in lk) + ',')
    lines.append('};')
    lines.append('#endif')
    (ROOT / 'src/genre_presets.h').write_text('\n'.join(lines) + '\n', newline='\n')
    docs = ['| Patch | Bank 2 Industrial (E minor) | BPM | Bank 3 Ambient (D dorian) | BPM | Bank 4 Techno/Trance (A minor) | BPM |',
            '| ---: | --- | ---: | --- | ---: | --- | ---: |']
    for i in range(16):
        docs.append(f'| {i + 1} | {NAMES[0][i]} | {TEMPOS[0][i]} | {NAMES[1][i]} | {TEMPOS[1][i]} | {NAMES[2][i]} | {TEMPOS[2][i]} |')
    docs += ['', '| Groove | Sample kit | Locks | What the locks do |', '| --- | --- | ---: | --- |']
    for n, (lk, used) in enumerate(zip(locks, gestures)):
        kn = BANK['kits'][kits[n]]['name']
        docs.append(f'| {n // 16 + 2}-{n % 16 + 1} {NAMES[n // 16][n % 16]} | {kits[n] + 1} {kn} | {len(lk)} | {", ".join(dict.fromkeys(used))} |')
    (ROOT / 'build').mkdir(exist_ok=True)
    (ROOT / 'build/factory-table.md').write_text('\n'.join(docs) + '\n')
    print('Wrote src/genre_presets.h:', len(names), 'patches,', len(grooves), 'grooves,', start[-1], 'locks')


if __name__ == '__main__':
    main()
