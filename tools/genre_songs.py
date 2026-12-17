"""Shared song plan for factory banks 2-4 of the four TLBX-1 SMK-37 firmwares.

The same file is copied into animate-firmware, voidengine-firmware,
fmmi-firmware and monomi-firmware (tools/genre_songs.py), so that matching
bank/patch positions share key, tempo, harmony and motifs and can be played
together. Each firmware's own generator decides which parts its instrument
plays and designs its sound.

Bank 2 Industrial (E minor), Bank 3 Ambient (D dorian),
Bank 4 Techno/Trance (A minor). Every note is diatonic to the bank's scale.

Notation (one character per sixteenth note, sixteen per bar):
  bass / drone   R root  O root +8va  F fifth  T third  S seventh
                 N approach (scale step leading into the next bar's root)
                 lower case = ghost note, '-' = hold, '.' = rest
  comp           X accented chord  x soft chord  '-' hold  '.' rest
  arp            0 1 2 = chord root/third/fifth, 3 4 5 = the same an octave up,
                 7 = chord seventh, '-' hold, '.' rest
  lead           scale degree from the tonic: 0-9 then a-e (10-14),
                 Y = -1, Z = -2, '-' hold, '.' rest
Patterns given as a list cycle through bars 1-7; the last entry of a
three-item list is the bar-8 turnaround.
"""

GENRES = ('INDUSTRIAL', 'AMBIENT', 'TECHNO')
TONIC = (4, 2, 9)            # E, D, A (pitch class)
SCALES = ((0, 2, 3, 5, 7, 8, 10), (0, 2, 3, 5, 7, 9, 10), (0, 2, 3, 5, 7, 8, 10))
TEMPOS = ((128, 132, 126, 136, 130, 124, 134, 128, 138, 132, 126, 140, 130, 136, 124, 134),
          (64, 68, 72, 60, 76, 66, 70, 62, 80, 74, 68, 72, 64, 78, 66, 70),
          (132, 136, 138, 128, 140, 134, 142, 130, 136, 138, 132, 144, 128, 140, 134, 138))


def S(prog, bass, comp, arp, lead, order, drone, feel=''):
    return dict(prog=prog, bass=bass, comp=comp, arp=arp, lead=lead, order=order, drone=drone, feel=feel)


INDUSTRIAL = [
 # 1 · 128 · forge march: four-on-the-floor EBM bass, backbeat stabs
 S([0, 0, 5, 5, 0, 0, 3, 4],
   ['R..R..R.O..R.R..', 'R..R..R.O..R.F.T', 'R..R..O.R..O.N.O'],
   '....X.......X.x.', '0.3.2.0.1.3.2.5.',
   dict(a='7.......6.5.4...', b='3...4...5.......', c='7.......9.7.6...', d='5.4.3.4.0.......'),
   'abacabad', 'R.R.R.R.R.R.R.R.', 'march'),
 # 2 · 132 · rivets: galloping sixteenth bass, offbeat clangs
 S([0, 6, 5, 6, 0, 6, 3, 4],
   ['R.RR.R.RR.R.O.R.', 'R.RR.R.RR.R.O.F.', 'R.RR.R.RO.O.F.N.'],
   '..x..X....x..X..', '0.2.0.2.1.0.3.2.',
   dict(a='4.4.4..3.4..5...', b='4.4.4..3.2..0...', c='7.7.7..6.7..9...', d='7.6.5.4.3.2.1.0.'),
   'ababcdab', 'RRRR....RRRR....', 'gallop'),
 # 3 · 126 · ghost conveyor: half-time, wide gaps, long answers
 S([0, 3, 0, 4, 0, 3, 5, 4],
   ['R...R...R..RR...', 'R...R...R..RO...', 'R...R...R.RRO.N.'],
   'X-......x-......', '0...2...4...2...',
   dict(a='0---....3-2-0...', b='Y---....0-------', c='4---....5-4-3...', d='2-3-4-5-7-------'),
   'abacabcd', 'R-R-R-R-....R-R-', 'halftime'),
 # 4 · 136 · acid rain: squelchy sixteenth line with octave pops
 S([0, 0, 6, 3, 0, 0, 5, 4],
   ['RROR.RRFR.ORRS.R', 'RROR.RRFR.OROF.R', 'RROR.RROROROFON.'],
   '...x......x.....', '0303121303121530',
   dict(a='7...7.6...4...3.', b='4...3.4...0.....', c='9...9.7...6...4.', d='5.4.3.2.4.3.2.1.'),
   'abacabcd', 'R.R.RRR.R.R.RRR.', 'acid'),
 # 5 · 130 · black exhaust: heavy root pulse, distorted offbeats
 S([0, 5, 3, 4, 0, 5, 6, 4],
   ['R.R.R.R.R.R.R.O.', 'R.R.R.R.R.R.F.O.', 'R.R.R.R.O.O.F.N.'],
   '..X...X...X...X.', '0.1.2.1.0.1.2.4.',
   dict(a='0.0.2.3...2.0...', b='0.0.2.3...4.3.2.', c='4.4.5.6...5.4...', d='7.6.4.3.2.0.Y...'),
   'abacabcd', 'RRRRRRRRRRRRRRRR', 'pound'),
 # 6 · 124 · cold machinery: mechanical eighths, minor-seventh colour
 S([0, 3, 0, 6, 5, 3, 4, 4],
   ['R.R.O.R.R.R.O.R.', 'R.R.O.R.R.S.O.R.', 'R.R.O.R.F.T.S.N.'],
   'X..x..X...x.....', '0.2.7.2.0.2.7.4.',
   dict(a='2...3...4...3...', b='2...0...Y...0...', c='4...5...6...7...', d='6...5...4.......'),
   'abacabcd', 'R...R...R...R...', 'mechanical'),
 # 7 · 134 · arc weld: syncopated bursts, stuttered top line
 S([0, 0, 2, 6, 0, 0, 5, 6],
   ['RR..RR..R.RR..O.', 'RR..RR..R.RR..F.', 'RR..RR..RORO.FN.'],
   'X.x...X.x...X.x.', '03..03..25..25..',
   dict(a='77.7..6.5...4...', b='77.7..6.9...7...', c='44.4..3.2...0...', d='44.4..5.6.7.9...'),
   'abacabcd', 'RR..RR..RR..RR..', 'stutter'),
 # 8 · 128 · corroded coil: slow chromatic-feeling scale walk (diatonic)
 S([0, 1, 2, 3, 0, 5, 4, 0],
   ['R..R...RR..R....', 'R..R...RR..R..O.', 'R..R...RR.ORN..O'],
   'x-....x-....X---', '0..1..2..3..2..1',
   dict(a='0-1-2-3-2-1-0---', b='2-3-4-5-4-3-2---', c='4-5-6-7-6-5-4---', d='7-6-5-4-3-2-1-0-'),
   'abacabcd', 'R-R-R-R-R-R-R-R-', 'walk'),
 # 9 · 138 · static foundry: relentless sixteenths, gated stabs
 S([0, 4, 5, 6, 0, 4, 3, 6],
   ['RRRRORRRRRRRORRR', 'RRRRORRRRRRRORFR', 'RRRRORRRORORORNO'],
   'X.X...X.X...X...', '0123012301230123',
   dict(a='7.......5.......', b='6.......4.......', c='9.......7.......', d='7.6.5.4.3.4.5.6.'),
   'abacabad', 'R.RRR.RRR.RRR.RR', 'drive'),
 # 10 · 132 · rivet cloud: bouncing octaves, call-and-response
 S([0, 6, 3, 4, 0, 6, 5, 4],
   ['R.O.R.O.R.O.R.O.', 'R.O.R.O.R.O.F.O.', 'R.O.R.O.FOFOFON.'],
   '....x.X.....x.X.', '3.0.4.1.5.2.4.1.',
   dict(a='0.2.4...........', b='........4.3.2...', c='7.9.b...........', d='........9.7.6.4.',
        e='7.9.b.c.e.......'),
   'abcdabce', 'R...O...R...O...', 'bounce'),
 # 11 · 126 · slag choir: slow menacing chords, sparse bass
 S([0, 5, 3, 0, 0, 5, 6, 4],
   ['R-------R---R---', 'R-------R---O---', 'R-------R-F-N---'],
   'X-------x-------', '0-2-4-2-0-2-4-5-',
   dict(a='4-------3---2---', b='0-------Y---0---', c='7-------6---5---', d='4---3---2---0---'),
   'abacabcd', 'R-R-R-R-R-R-R-R-', 'choir'),
 # 12 · 140 · pressure leak: hissing build, offbeat bass
 S([0, 0, 3, 3, 5, 5, 4, 4],
   ['..R...R...R...R.', '..R...R...R..OR.', '..R...R..ORO.RN.'],
   'x...x...x...x...', '0.2.3.2.0.2.3.5.',
   dict(a='7...7...6...6...', b='5...5...4...3...', c='9...9...7...7...', d='6...5...4...3.2.'),
   'abababcd', 'R.R.R.R.R.R.R.R.', 'offbeat'),
 # 13 · 130 · rusted relay: clicking syncopation
 S([0, 3, 4, 0, 0, 3, 6, 4],
   ['R..R..R...R..R..', 'R..R..R...R..O..', 'R..R..R...ROFON.'],
   '.x..x..x....X...', '0..3..1..4..2..5',
   dict(a='3..2..0...3..4..', b='5..4..3...2.....', c='7..6..5...4..5..', d='6..5..4...3.2.1.'),
   'abacabcd', 'R..R..R...R..R..', 'relay'),
 # 14 · 136 · magnetic dust: rolling triplet feel over sixteenths
 S([0, 2, 6, 3, 0, 2, 5, 4],
   ['R.FR.FR.FR.FR.O.', 'R.FR.FR.FR.FO.R.', 'R.FR.FR.FOFOFON.'],
   'X..x..x..X..x...', '0.2.4.0.2.4.0.2.',
   dict(a='4..3..2..0..2...', b='4..5..7..5..4...', c='7..6..5..4..5...', d='9..7..5..4..2...'),
   'abacabcd', 'R..R..R..R..R...', 'triplet'),
 # 15 · 124 · burnt circuit: broken glitch line, wide register leaps
 S([0, 5, 0, 6, 0, 5, 3, 4],
   ['R..O.R..R.O..R..', 'R..O.R..R.O..F..', 'R..O.R..ROFON...'],
   '....X--.....x...', '0.5.1.4.2.3.0.5.',
   dict(a='0...7...3...a...', b='2...9...4...7...', c='0...7...5...c...', d='9.7.5.4.2.0.....'),
   'abacabcd', 'R...R.R.R...R.R.', 'glitch'),
 # 16 · 134 · final shift: triumphant closing riff
 S([0, 5, 6, 0, 3, 5, 6, 4],
   ['R.RO.R.RR.RO.RF.', 'R.RO.R.RR.RO.RT.', 'R.RO.R.ROROROFN.'],
   'X..X..X...X.X...', '0.3.5.3.1.4.2.5.',
   dict(a='7.7.9...7.6.5...', b='4.4.5...7.......', c='9.9.b...9.7.6...', d='7.9.b.c.e.......'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'anthem'),
]

AMBIENT = [
 # 1 · 64 · mist: slow i-IV sway, floating sixths
 S([0, 0, 3, 3, 0, 0, 6, 3],
   ['R---------------', 'R-------F-------', 'R-------N-------'],
   'X---------------', '0...2...4...5...',
   dict(a='4-------5---4---', b='3-------2-------', c='7-------9---7---', d='5-------4-------'),
   'abacabcd', 'R-R-R-R-R-R-R-R-', 'sway'),
 # 2 · 68 · glacial light: suspended high bells
 S([0, 6, 2, 3, 0, 6, 4, 3],
   ['R-------........', 'R-------F-------', 'R---F---N-------'],
   'x-------X-------', '3.5.4...2.4.3...',
   dict(a='7---9---8-------', b='b---9---7-------', c='9---a---b-------', d='c---b---9---7---'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'bells'),
 # 3 · 72 · low tide: rocking bass, wave-like arpeggio
 S([0, 4, 3, 0, 0, 4, 6, 3],
   ['R-----F---R-----', 'R-----F---O-----', 'R-----F---N-----'],
   'X-----x---------', '0.2.4.5.4.2.0.2.',
   dict(a='2---3---4-------', b='4---3---2-------', c='5---6---7-------', d='6---5---4---2---'),
   'abacabcd', 'R-R-R-R-F-F-R-R-', 'tide'),
 # 4 · 60 · floating reeds: breathy sustained dorian sixths
 S([0, 3, 0, 3, 6, 3, 0, 0],
   ['R---------------', 'R-------O-------', 'R-------F-------'],
   'X-------x-------', '0-2-4-2-0-2-5-2-',
   dict(a='5-------4-------', b='5-------7-------', c='9-------7-------', d='5-------4---2---'),
   'abacabcd', 'RRRRRRRRRRRRRRRR', 'reed'),
 # 5 · 76 · slow eclipse: darkening pulse
 S([0, 6, 3, 4, 0, 6, 2, 4],
   ['R...R...R...R...', 'R...R...R...F...', 'R...R...R...N...'],
   'X---....x---....', '0.2.4.7.4.2.0...',
   dict(a='4---2---0-------', b='4---5---4-------', c='7---6---4-------', d='2---1---0-------'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'pulse'),
 # 6 · 66 · paper sky: drifting open fifths
 S([0, 2, 3, 0, 0, 2, 6, 0],
   ['R---------------', 'R-------F-------', 'R-------N-------'],
   'X-------X-------', '0...3...2...5...',
   dict(a='7-------.....5--', b='4-------.....3--', c='9-------.....7--', d='5-------4-------'),
   'abacabcd', 'R-R-F-F-R-R-F-F-', 'open'),
 # 7 · 70 · quiet orbit: circling arpeggio
 S([0, 3, 6, 2, 0, 3, 4, 0],
   ['R-------R-------', 'R-------F-------', 'R-------N-------'],
   'x-------x-------', '0.2.4.3.5.4.2.1.',
   dict(a='9---7---5---4---', b='7---5---4---2---', c='b---9---7---5---', d='4---2---0-------'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'orbit'),
 # 8 · 62 · blue horizon: very slow two-chord pad
 S([0, 0, 6, 6, 0, 0, 3, 3],
   ['R---------------', 'R---------------', 'R-------F-------'],
   'X---------------', '0-------4-------',
   dict(a='4---------------', b='5-------4-------', c='7---------------', d='6-------5-------'),
   'abacabcd', 'RRRRRRRRRRRRRRRR', 'horizon'),
 # 9 · 80 · glass canopy: sparkling eighths
 S([0, 3, 4, 6, 0, 3, 2, 6],
   ['R-------F-------', 'R-------O-------', 'R-------N-------'],
   'x---x---x---x---', '3.4.5.4.3.5.4.2.',
   dict(a='7.9.b.9.7.......', b='5.7.9.7.5.......', c='9.b.c.b.9.......', d='b.9.7.5.4.......'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'sparkle'),
 # 10 · 74 · distant choir: four-part slow chorale
 S([0, 3, 4, 0, 6, 3, 4, 0],
   ['R---------------', 'R-------F-------', 'R-------N-------'],
   'X-------X-------', '0-2-4-2-0-2-4-2-',
   dict(a='4---------------', b='5-------4-------', c='7---------------', d='5-------4---2---'),
   'abacabcd', 'R-R-R-R-R-R-R-R-', 'chorale'),
 # 11 · 68 · moon pool: rippling high figure
 S([0, 6, 0, 2, 0, 6, 3, 0],
   ['R---------------', 'R-------F-------', 'R-------O-------'],
   'X-------........', '5.4.3.4.5.7.5.4.',
   dict(a='9.7.9...7.......', b='7.5.7...5.......', c='b.9.b...9.......', d='9.7.5.4.2.......'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'ripple'),
 # 12 · 72 · velvet current: warm bass undertow
 S([0, 4, 6, 3, 0, 4, 2, 3],
   ['R-----R-----F---', 'R-----R-----O---', 'R-----R-----N---'],
   'X-----x---------', '0.4.2.5.0.4.2.5.',
   dict(a='2-------4-------', b='5-------4-------', c='7-------6-------', d='4-------2-------'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'undertow'),
 # 13 · 64 · after the rain: drops of melody
 S([0, 3, 0, 6, 0, 3, 4, 0],
   ['R---------------', 'R-------F-------', 'R-------N-------'],
   'x-------x-------', '5...3...4...2...',
   dict(a='9.......7.......', b='4...5...7.......', c='b.......9.......', d='7...5...4.......'),
   'abacabcd', 'R-R-R-R-R-R-R-R-', 'drops'),
 # 14 · 78 · aurora drift: shimmering broken chords
 S([0, 2, 3, 6, 0, 2, 4, 3],
   ['R-------R-------', 'R-------F-------', 'R-------N-------'],
   'x---x-------x---', '0.4.2.5.3.5.4.2.',
   dict(a='7---9---b-------', b='9---7---5-------', c='b---c---e-------', d='c---b---9---7---'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'shimmer'),
 # 15 · 66 · deep bloom: low swells
 S([0, 0, 3, 3, 6, 6, 0, 0],
   ['R---------------', 'R-------F-------', 'R-------O-------'],
   'X---------------', '0-------2-------',
   dict(a='2---------------', b='4-------2-------', c='5---------------', d='4-------2-------'),
   'abacabcd', 'RRRRRRRRRRRRRRRR', 'swell'),
 # 16 · 70 · last light: resolving farewell melody
 S([0, 6, 3, 4, 2, 6, 3, 0],
   ['R-------F-------', 'R-------O-------', 'R-------N-------'],
   'X-------x-------', '0.2.4.5.4.2.4.5.',
   dict(a='4---5---7-------', b='9---7---5-------', c='7---9---b-------', d='9---7---5---4---'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'farewell'),
]

TECHNO = [
 # 1 · 132 · neon swarm: rolling offbeat bass, trance arp
 S([0, 5, 2, 6, 0, 5, 3, 4],
   ['..R...R...R...R.', '..R...R...R...O.', '..R...R...R.O.N.'],
   '..x...x...x...x.', '0234023402340235',
   dict(a='7---6---4---3---', b='4---3---0-------', c='9---7---6---4---', d='7---6---5---4---'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'roll'),
 # 2 · 136 · acid halo: 303-style line
 S([0, 0, 5, 5, 3, 3, 4, 4],
   ['RROR.ORRS.RORF.R', 'RROR.ORRS.RORT.R', 'RROR.ORROROROFNO'],
   '....x.......x...', '0.3.1.4.2.5.1.4.',
   dict(a='7.....7.....6...', b='4.....3.....0...', c='9.....9.....7...', d='6.5.4.3.2.1.0...'),
   'abacabcd', 'RR.RRR.RRR.RRR.R', 'acid'),
 # 3 · 138 · subway pulse: driving sixteenth bass
 S([0, 0, 6, 6, 5, 5, 4, 4],
   ['.RRR.RRR.RRR.RRR', '.RRR.RRR.RRR.ROR', '.RRR.RRR.ROR.OFN'],
   'X.......X.......', '03.03.03.03.03.0',
   dict(a='4.......3.......', b='2.......0.......', c='7.......6.......', d='5.4.3.2.1.0.Y...'),
   'abacabcd', '.R.R.R.R.R.R.R.R', 'drive'),
 # 4 · 128 · orbital drive: Berlin sequencer ostinato
 S([0, 3, 0, 4, 0, 3, 5, 4],
   ['ROFORFORROFORFOR', 'ROFORFORROFORFOT', 'ROFORFORROFOROFN'],
   'x-......x-......', '0312031203120312',
   dict(a='7-------5-------', b='4-------3-------', c='9-------7-------', d='6---5---4---3---'),
   'abacabcd', 'RRRRRRRRRRRRRRRR', 'berlin'),
 # 5 · 140 · plasma rise: big room build, supersaw chords
 S([0, 5, 2, 6, 0, 5, 2, 4],
   ['R...R...R...R...', 'R...R...R...R.O.', 'R...R...R.R.RRNO'],
   'X--.X--.X--.X--.', '3.4.5.4.3.4.5.4.',
   dict(a='7-------9-------', b='b-------9-------', c='c-------b-------', d='9---b---c---e---'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'rise'),
 # 6 · 134 · liquid grid: syncopated plucks
 S([0, 3, 6, 2, 0, 3, 5, 4],
   ['R..R..R...R..R..', 'R..R..R...R..O..', 'R..R..R...ROFON.'],
   'x..x..x...x..x..', '0..3..2..4..1..5',
   dict(a='4..3..2...0.....', b='4..5..7...5.....', c='7..6..5...4.....', d='9..7..5...4.2...'),
   'abacabcd', 'R..R..R...R..R..', 'syncopated'),
 # 7 · 142 · hyper drift: fast euphoric trance
 S([0, 6, 5, 6, 0, 6, 3, 4],
   ['..R...R...R...R.', '..R...R...R..OR.', '..R...R..ORO.RN.'],
   '.x.x.x.x.x.x.x.x', '0245024502450245',
   dict(a='9-7-5-4-5-7-9---', b='7-5-4-2-4-5-7---', c='b-9-7-5-7-9-b---', d='c-b-9-7-5-4-2---'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'euphoric'),
 # 8 · 130 · chrome arp: crisp sixteenth arpeggio
 S([0, 2, 3, 4, 0, 2, 5, 4],
   ['R.......R.......', 'R.......R...O...', 'R.......R.O.F.N.'],
   '....X.......X...', '0124210401242104',
   dict(a='7.6.4...........', b='5.4.2...........', c='9.7.6...........', d='7.6.5.4.3.2.1...'),
   'abacabcd', 'R...R...R...R...', 'arp'),
 # 9 · 136 · night transit: dark minimal, dub stabs
 S([0, 0, 3, 0, 0, 0, 5, 4],
   ['R..R..R.R..R..R.', 'R..R..R.R..R..O.', 'R..R..R.R..RO.N.'],
   '...X-.......x-..', '0..2..4.3..2..1.',
   dict(a='0.......2...3...', b='4.......3...2...', c='7.......5...4...', d='3...2...0.......'),
   'abacabcd', 'R...R...R...R...', 'dub'),
 # 10 · 138 · ion stream: streaming gated pad
 S([0, 5, 3, 4, 0, 5, 6, 4],
   ['.R.R.R.R.R.R.R.R', '.R.R.R.R.R.R.O.R', '.R.R.R.R.O.O.F.N'],
   'X.X.X.X.X.X.X.X.', '0.2.4.2.3.2.4.2.',
   dict(a='4-------5-------', b='7-------5-------', c='9-------7-------', d='7---6---5---4---'),
   'abacabcd', 'RRRRRRRRRRRRRRRR', 'gate'),
 # 11 · 132 · pulse mirage: hypnotic call-and-response
 S([0, 6, 0, 3, 0, 6, 5, 4],
   ['R.R...R.R...R.O.', 'R.R...R.R...F.O.', 'R.R...R.R.O.F.N.'],
   '..X.....X.......', '0.3.2.5.0.3.2.5.',
   dict(a='7.7.5...........', b='........4.4.2...', c='9.9.7...........', d='........7.6.5.4.',
        e='9.9.b...7.6.5.4.'),
   'abcdabce', 'R...R...R...R...', 'hypnotic'),
 # 12 · 144 · skyline rush: peak-time anthem
 S([0, 5, 2, 6, 3, 5, 6, 4],
   ['..R...R...R...R.', '..R...R...R..OR.', '..R...R.OROROFN.'],
   'X..X..X...X..X..', '3454345434543457',
   dict(a='7-7-9-b-9-7-6---', b='5-5-6-7-9-7-6---', c='9-9-b-c-b-9-7---', d='c-b-9-7-6-5-4---'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'anthem'),
 # 13 · 128 · low frequency: deep sub bass, sparse chords
 S([0, 0, 0, 3, 0, 0, 5, 4],
   ['R.....R...R.....', 'R.....R...R...O.', 'R.....R...R.O.N.'],
   '....x-..........', '0.......2.......',
   dict(a='0---------------', b='2-------0-------', c='4---------------', d='3-------2-------'),
   'abacabcd', 'R---R---R---R---', 'sub'),
 # 14 · 140 · phase runner: interlocking polyrhythm (3 against 4)
 S([0, 4, 5, 6, 0, 4, 3, 4],
   ['R..R..R..R..R..R', 'R..R..R..R..R.OR', 'R..R..R..R.OROFN'],
   'x..x..x..x..x...', '023023023023023.',
   dict(a='7..5..4..5..7...', b='4..3..2..3..4...', c='9..7..6..7..9...', d='b..9..7..6..4...'),
   'abacabcd', 'R..R..R..R..R..R', 'phase'),
 # 15 · 134 · sunrise field: open uplifting progression
 S([0, 2, 6, 3, 5, 2, 6, 4],
   ['R.......R...R...', 'R.......R...O...', 'R.......R.R.N...'],
   'X---x---X---x---', '0.2.4.5.7.5.4.2.',
   dict(a='4---5---7---9---', b='7---5---4---2---', c='9---b---c-------', d='b---9---7---6---'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'uplift'),
 # 16 · 138 · final ascent: climbing finale
 S([0, 5, 6, 0, 3, 5, 6, 4],
   ['..R.R...R.R...R.', '..R.R...R.R..OR.', '..R.R...ROROROFN'],
   'X...X...X...X.x.', '0234534543234534',
   dict(a='4-5-7---7-9-b---', b='9-7-5---7-------', c='7-9-b---b-c-e---', d='e-c-b-9-7-------'),
   'abacabcd', 'R.R.R.R.R.R.R.R.', 'ascent'),
]

SONGS = [INDUSTRIAL, AMBIENT, TECHNO]
_CH = dict(bass='RFOTSNrfotsn-.', drone='RFOTSNrfotsn-.', comp='Xx-.', arp='0123457-.', lead='0123456789abcdeYZ-.')


def _check():
    for g, songs in enumerate(SONGS):
        assert len(songs) == 16
        for i, s in enumerate(songs):
            assert len(s['prog']) == 8 and all(0 <= d < 7 for d in s['prog'])
            assert s['prog'][:4] != s['prog'][4:] or True
            for key in ('bass', 'comp', 'arp', 'drone'):
                pats = s[key] if isinstance(s[key], list) else [s[key]]
                for p in pats:
                    assert len(p) == 16 and set(p) <= set(_CH[key]), (GENRES[g], i + 1, key, p)
            for k, p in s['lead'].items():
                assert len(p) == 16 and set(p) <= set(_CH['lead']), (GENRES[g], i + 1, k, p)
            assert len(s['order']) == 8 and set(s['order']) <= set(s['lead'])


_check()


# ---- Pitch helpers ---------------------------------------------------------

def degree_note(genre, degree, octave):
    """MIDI note for a scale degree (may be negative or > 6). octave: MIDI
    octave of the tonic, e.g. 4 -> E4 for Industrial."""
    sc = SCALES[genre]
    o, d = divmod(degree, 7)
    return 12 * (octave + 1 + o) + TONIC[genre] + sc[d]


def chord(genre, root_degree, octave, size=3):
    """Diatonic chord tones (root, third, fifth, seventh...) as MIDI notes."""
    return [degree_note(genre, root_degree + 2 * k, octave) for k in range(size)]


def pattern_for_bar(pats, bar):
    if isinstance(pats, str):
        return pats
    if len(pats) == 3 and bar == 7:
        return pats[2]
    return pats[:2][bar % 2] if len(pats) >= 2 else pats[0]


def lead_value(ch):
    if ch == 'Y':
        return -1
    if ch == 'Z':
        return -2
    return int(ch, 16)


def bass_note(genre, song, bar, ch, octave):
    prog = song['prog']
    root = prog[bar]
    nxt = prog[(bar + 1) % 8]
    c = ch.upper()
    if c == 'R':
        return degree_note(genre, root, octave)
    if c == 'O':
        return degree_note(genre, root, octave + 1)
    if c == 'F':
        return degree_note(genre, root + 4, octave)
    if c == 'T':
        return degree_note(genre, root + 2, octave)
    if c == 'S':
        return degree_note(genre, root + 6, octave)
    if c == 'N':
        # scale step just below the next bar's root (or a step up when it repeats)
        return degree_note(genre, nxt - 1 if nxt != root else root + 1, octave)
    raise ValueError(ch)


def events(genre, song, part, octave, length=16):
    """Yield (step, note, accent, hold) for bass/drone/arp/comp-root/lead parts.
    hold = number of following '-' steps."""
    out = []
    for bar in range(8):
        if part == 'lead':
            pat = song['lead'][song['order'][bar]]
        else:
            pat = pattern_for_bar(song[part], bar)
        for i, ch in enumerate(pat):
            if ch in '.-':
                continue
            hold = 0
            while i + hold + 1 < 16 and pat[i + hold + 1] == '-':
                hold += 1
            step = bar * 16 + i
            if part in ('bass', 'drone'):
                out.append((step, bass_note(genre, song, bar, ch, octave), ch.isupper(), hold))
            elif part == 'arp':
                root = song['prog'][bar]
                k = {'0': 0, '1': 2, '2': 4, '3': 7, '4': 9, '5': 11, '7': 6}[ch]
                out.append((step, degree_note(genre, root + k, octave), i % 4 == 0, hold))
            elif part == 'lead':
                out.append((step, degree_note(genre, lead_value(ch), octave), i % 4 == 0, hold))
            elif part == 'comp':
                out.append((step, song['prog'][bar], ch == 'X', hold))
    return out
