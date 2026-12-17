#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build SynDRM's built-in sample bank and kits from assets/samples-22k16/.

Every master (22050 Hz, 16-bit, mono) is measured and sorted into a role by
its sound, not its file name: kick, snare, closed hat, open hat, cymbal, low drum
(toms, taikos, booms), tonal percussion, noisy percussion (claps, rims, clicks,
shakers) or effect (slow attacks, swells, long or odd sounds). Near-identical
files are kept once. A pool is then chosen role by role in round-robin order,
best candidates first, until the flash budget is used.

Storage: every sound is 4-bit IMA ADPCM (blocks of 256 frames, each starting
with the frame itself and the step index, so an error never runs past a block).
The pool is still chosen with the earlier 12-bit/8-bit sizes (BUDGET below), so
the same 51 sounds and 16 kits are kept; ADPCM then stores them in about 40% of
that. Rates and lengths per role (the old-sampler trick: store less, play back at
pitch):
  kick, low drum      11025 Hz, 12-bit (their energy is below 5 kHz)
  snare, percussion   22050 Hz, 12-bit
  closed hat          22050 Hz, 12-bit
  open hat, cymbal    22050 Hz, 8-bit (noise-like; 8-bit grain is masked)
  effect              11025 Hz, 8-bit
Each sound is trimmed (leading silence, tail below -54 dB, a per-role maximum
length with a fade), stored at full scale so 8-bit and 12-bit keep their resolution, and
given a per-role playback gain (/256) so kits balance without touching the lane knobs.

Kits: seven lanes in a fixed order on every kit, so patterns move between kits:
  8 KICK  9 SNARE  10 CLOSED HAT  11 OPEN HAT / CYMBAL  12 LOW DRUM / TOM
  13 PERCUSSION  14 EXTRA (second percussion or an effect)
Each role's pool is ordered from dark to bright, and kit n takes the n-th step
through every role, so a kit's sounds share a character. Kits reuse samples.

Writes src/sample_bank.h, src/sample_bank_info.h, tools/sample_kits.json and
docs/SAMPLE_BANK.md.
Run: python3 tools/sample_bank.py  (from syndrm-firmware)
"""
import json, math, os, pathlib, sys
import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[1]
SRC = ROOT / 'assets/samples-22k16'
RATE = 22050
BUDGET = int(os.environ.get('SYNDRM_SAMPLE_BUDGET', 424000))  # selection budget, in 12/8-bit sizes
KITS = 16
ROLES = ['KICK', 'SNARE', 'CHAT', 'OHAT', 'CYM', 'LOW', 'TONE', 'NOISE', 'FX']
TAG = dict(KICK='BD', SNARE='SN', CHAT='CH', OHAT='OH', CYM='CY', LOW='LO', TONE='TN', NOISE='PC', FX='FX')
# rate, bits, longest kept (s), peak level (dBFS)
PACK = dict(KICK=(11025, 12, .4, 0), SNARE=(22050, 12, .3, -1), CHAT=(22050, 12, .12, -7),
            OHAT=(22050, 8, .4, -7), CYM=(22050, 8, .75, -6), LOW=(11025, 12, .5, -1),
            TONE=(22050, 12, .3, -3), NOISE=(22050, 12, .25, -3), FX=(11025, 8, .8, -4))
# order in which roles take the next sound while the budget lasts
ORDER = ['KICK', 'SNARE', 'CHAT', 'LOW', 'NOISE', 'TONE', 'OHAT', 'KICK', 'SNARE', 'CYM', 'FX', 'TONE']
LIMIT = dict(KICK=16, SNARE=16, CHAT=8, OHAT=8, CYM=4, LOW=12, TONE=12, NOISE=8, FX=8)


def read(path):
    b = path.read_bytes()
    assert b[:4] == b'RIFF' and b[22:24] == b'\x01\x00' and int.from_bytes(b[24:28], 'little') == RATE
    i = 12
    while i + 8 <= len(b):
        cid, n = b[i:i + 4], int.from_bytes(b[i + 4:i + 8], 'little')
        if cid == b'data':
            return np.frombuffer(b[i + 8:i + 8 + n], '<i2').astype(np.float64) / 32768
        i += 8 + n + (n & 1)
    raise ValueError(path)


def envelope(x, ms=10):
    w = max(1, int(RATE * ms / 1000))
    return np.convolve(np.abs(x), np.ones(w) / w, 'same')


def features(x):
    env = envelope(x)
    pk = env.max()
    on = np.nonzero(env > pk * 10 ** (-48 / 20))[0]
    s, e = on[0], on[-1]
    ip = int(np.argmax(env))
    below = np.nonzero(env[ip:] < env[ip] * 10 ** (-30 / 20))[0]
    y = x[s:e + 1]
    n = min(len(y), 8192)
    spec = np.abs(np.fft.rfft(y[:n] * np.hanning(n), 8192)) ** 2
    fr = np.fft.rfftfreq(8192, 1 / RATE)
    tot = spec.sum() + 1e-12
    return dict(dur=(e - s) / RATE, attack=(ip - s) / RATE, decay=(below[0] if len(below) else len(env) - ip) / RATE,
                centroid=float((spec * fr).sum() / tot), low=float(spec[fr < 150].sum() / tot),
                high=float(spec[fr > 5000].sum() / tot),
                flat=float(np.exp(np.mean(np.log(spec[1:] + 1e-12))) / np.mean(spec[1:] + 1e-12)),
                punch=float(20 * np.log10(np.abs(y).max() / (np.sqrt(np.mean(y ** 2)) + 1e-12))))


def role(f):
    if f['dur'] < .03:
        return None
    if f['attack'] > .15 or f['dur'] > 3:
        return 'FX'
    if f['low'] >= .85 and f['centroid'] < 150:
        return 'KICK' if f['decay'] <= .55 and f['dur'] <= 1.3 else 'LOW'
    if f['centroid'] >= 5000 or f['high'] >= .5:
        return 'CHAT' if f['decay'] <= .15 or f['dur'] <= .2 else ('OHAT' if f['dur'] <= 1.0 else 'CYM')
    if f['high'] >= .3 and f['flat'] >= .1:
        return 'CYM' if f['dur'] > .8 else 'OHAT'
    if f['flat'] >= .05 and 900 <= f['centroid'] < 5000 and f['low'] < .5:
        return 'SNARE'
    if f['flat'] < .05:
        return 'LOW' if f['centroid'] < 900 and f['low'] >= .3 else 'TONE'
    return 'NOISE'


def score(r, f):
    """Higher is better: a clean, quick attack, and a length that suits the role."""
    s = -f['attack'] * 20
    want = PACK[r][2]
    s -= abs(min(f['dur'], 2 * want) - want) / want
    if r in ('KICK', 'SNARE', 'NOISE', 'CHAT'):
        s += min(f['punch'], 20) / 20
    return s


def trimmed(x, r):
    rate, bits, longest, level = PACK[r]
    env = envelope(x, 5)
    pk = env.max()
    on = np.nonzero(env > pk * 10 ** (-54 / 20))[0]
    s = max(0, on[0] - int(RATE * .001))
    e = on[-1] + 1
    e = min(e, s + int(RATE * longest))
    y = x[s:e].copy()
    fade = max(int(RATE * .01), int(len(y) * .2)) if e - s >= int(RATE * longest) - 1 else int(RATE * .004)
    fade = min(fade, len(y))
    y[-fade:] *= np.cos(np.linspace(0, math.pi / 2, fade)) ** 2
    if rate != RATE:  # half rate: a 31-tap windowed-sinc low-pass, then every second sample
        k = np.arange(-15, 16)
        h = np.sinc(k * .45 * 2 / 2) * np.hanning(31)
        h /= h.sum()
        y = np.convolve(y, h, 'same')[::RATE // rate]
    return y / np.abs(y).max()  # full scale; the role level is a playback gain


def pack(y, bits, rng):
    lsb = 2 ** (bits - 1)
    q = np.clip(np.round(y * (lsb - 1) + (rng.random(len(y)) - rng.random(len(y)))), -lsb, lsb - 1).astype(np.int64)
    if bits == 8:
        return bytes((q & 0xff).astype(np.uint8))
    if len(q) % 2:
        q = np.append(q, 0)
    a, b = q[0::2] & 0xfff, q[1::2] & 0xfff
    out = np.empty(len(a) * 3, np.uint8)
    out[0::3] = a & 0xff
    out[1::3] = (a >> 8) | ((b & 0xf) << 4)
    out[2::3] = b >> 4
    return bytes(out)


ADPCM_STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73,
              80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494,
              544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499,
              2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487,
              12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
ADPCM_INDEX = [-1, -1, -1, -1, 2, 4, 6, 8]
BLOCK = 256


def adpcm(y):
    """IMA ADPCM as src/engine.c decodes it. Each block: int16 first frame
    (little-endian), step index, a zero byte, then frames 1..255 as nibbles, low
    nibble first (132 bytes for a full block). Returns (bytes, decoded int16s)."""
    s = np.clip(np.round(y * 32767), -32768, 32767).astype(int)
    out = bytearray()
    dec = []
    index = 0
    for b0 in range(0, len(s), BLOCK):
        blk = s[b0:b0 + BLOCK]
        pred = int(blk[0])
        out += (pred & 0xffff).to_bytes(2, 'little') + bytes([index, 0])
        dec.append(pred)
        codes = []
        for v in blk[1:]:
            step = ADPCM_STEP[index]
            diff = int(v) - pred
            code = 8 if diff < 0 else 0
            diff = abs(diff)
            d = step >> 3
            if diff >= step:
                code |= 4; diff -= step; d += step
            if diff >= step >> 1:
                code |= 2; diff -= step >> 1; d += step >> 1
            if diff >= step >> 2:
                code |= 1; d += step >> 2
            pred = max(-32768, min(32767, pred - d if code & 8 else pred + d))
            index = max(0, min(88, index + ADPCM_INDEX[code & 7]))
            codes.append(code)
            dec.append(pred)
        if len(codes) % 2:
            codes.append(0)
        out += bytes(codes[i] | codes[i + 1] << 4 for i in range(0, len(codes), 2))
    return bytes(out), dec


def main():
    files = sorted(p for p in SRC.rglob('*.wav'))
    cands = {r: [] for r in ROLES}
    seen = []
    report = []
    for p in files:
        x = read(p)
        f = features(x)
        r = role(f)
        key = (round(f['dur'], 2), round(f['centroid'] / 20), round(f['low'], 2))
        dup = key in seen
        seen.append(key)
        report.append((str(p.relative_to(SRC)), r, f, dup))
        if r and not dup:
            cands[r].append((score(r, f), str(p.relative_to(SRC)), f, x))
    for r in ROLES:
        cands[r].sort(key=lambda c: -c[0])
    pool = {r: [] for r in ROLES}
    used = 0
    rng = np.random.default_rng(1)
    full = set()
    while len(full) < len(set(ORDER)):
        progressed = False
        for r in ORDER:
            if r in full:
                continue
            if len(pool[r]) >= LIMIT[r] or len(pool[r]) >= len(cands[r]):
                full.add(r)
                continue
            _, name, f, x = cands[r][len(pool[r])]
            rate, bits = PACK[r][:2]
            y = trimmed(x, r)
            reference = len(pack(y, bits, rng))
            if used + reference > BUDGET:
                full.add(r)
                continue
            data, dec = adpcm(y)
            pool[r].append(dict(name=name, f=f, rate=rate, bits=4, frames=len(y), data=data,
                                gain=round(10 ** (PACK[r][3] / 20) * 256), check=sum(dec) & 0xffffffff))
            used += reference
            progressed = True
        if not progressed:
            break
    # dark to bright inside each role, then give every sound its display name
    samples = []
    for r in ROLES:
        pool[r].sort(key=lambda s: s['f']['centroid'])
        for i, s in enumerate(pool[r]):
            s['role'] = r
            s['label'] = f'{TAG[r]} {i + 1:02d}'
            samples.append(s)
    index = {id(s): i + 1 for i, s in enumerate(samples)}  # 0 = empty lane

    def pick(r, k, alt=None):
        lst = pool[r] or (pool[alt] if alt else [])
        return index[id(lst[round(k * (len(lst) - 1) / (KITS - 1))])] if lst else 0

    names = ['DEEP', 'SUB', 'DUST', 'WOOD', 'WARM', 'ROOM', 'TAPE', 'IRON',
             'GRIT', 'STEEL', 'CHROME', 'GLASS', 'SPARK', 'ACID', 'BLADE', 'NEON']
    kits = []
    for k in range(KITS):
        top = pool['OHAT'] + pool['CYM']
        top.sort(key=lambda s: s['f']['centroid'])
        oh = index[id(top[round(k * (len(top) - 1) / (KITS - 1))])] if top else 0
        perc = sorted(pool['NOISE'] + pool['TONE'], key=lambda s: s['f']['centroid'])
        p13 = perc[round(k * (len(perc) - 1) / (KITS - 1))] if perc else None
        if k % 2 and pool['FX']:
            p14 = pool['FX'][(k // 2) % len(pool['FX'])]
        else:  # a second percussion sound from the other half of the range
            p14 = perc[(round(k * (len(perc) - 1) / (KITS - 1)) + len(perc) // 2) % len(perc)] if perc else None
        kits.append((names[k], [pick('KICK', k), pick('SNARE', k), pick('CHAT', k), oh, pick('LOW', k),
                                 index[id(p13)] if p13 else 0, index[id(p14)] if p14 else 0]))
    stored = sum(len(s['data']) for s in samples)
    # For tools/genre_patches.py: what each kit holds (sound numbers start at 1).
    (ROOT / 'tools/sample_kits.json').write_text(json.dumps(dict(
        sounds=[dict(label=s['label'], role=s['role']) for s in samples],
        kits=[dict(name=n, sounds=ids) for n, ids in kits]), indent=1) + '\n', newline='\n')
    write_header(samples, kits, stored)
    write_doc(samples, kits, stored, report)
    print(f'{len(samples)} samples, {stored} bytes ADPCM ({used} as 12/8-bit), {len(kits)} kits;',
          ', '.join(f'{r} {len(pool[r])}/{len(cands[r])}' for r in ROLES))


def write_header(samples, kits, used):
    head = '/* SPDX-License-Identifier: GPL-3.0-only */\n/* Generated by tools/sample_bank.py from assets/samples-22k16. Do not edit. */\n'
    (ROOT / 'src/sample_bank_info.h').write_text(
        head + '#ifndef SYNDRM_SAMPLE_BANK_INFO_H\n#define SYNDRM_SAMPLE_BANK_INFO_H\n'
        f'#define SB_COUNT {len(samples)}u\n#define SB_KITS {len(kits)}u\n#define SB_BYTES {used}u\n#endif\n', newline='\n')
    L = [head.rstrip('\n'), '#ifndef SYNDRM_SAMPLE_BANK_H', '#define SYNDRM_SAMPLE_BANK_H', '#include "sample_bank_info.h"']
    off = 0
    rows = []
    blob = bytearray()
    for s in samples:
        rows.append(f' {{{off}u,{s["frames"]}u,{s["rate"]}u,{s["bits"]}u,{s["gain"]}u,"{s["label"]}",{s["check"]}u}},')
        blob += s['data']
        off += len(s['data'])
    L.append('static const sb_entry sb_entries[SB_COUNT]={')
    L += rows
    L.append('};')
    L.append('static const char *const sb_kit_names[SB_KITS]={' + ','.join(f'"{n}"' for n, _ in kits) + '};')
    L.append('static const uint8_t sb_kits[SB_KITS][7]={' + ','.join('{' + ','.join(map(str, k)) + '}' for _, k in kits) + '};')
    L.append(f'static const uint8_t sb_data[{len(blob)}]={{')
    for i in range(0, len(blob), 40):
        L.append(','.join(map(str, blob[i:i + 40])) + ',')
    L.append('};')
    L.append('#endif')
    (ROOT / 'src/sample_bank.h').write_text('\n'.join(L) + '\n', newline='\n')


def write_doc(samples, kits, used, report):
    D = ['# SynDRM built-in sample bank', '',
         'Generated by `tools/sample_bank.py` from `assets/samples-22k16/`; rerun it after',
         'changing the masters. Roles come from measurements of each sound (length,',
         'attack, decay, brightness, low-end share, noisiness), not from file names, and',
         'have not been checked by ear: listen and move files between kits as you like.', '',
         f'{len(samples)} sounds, {used:,} bytes of 4-bit ADPCM audio, {len(kits)} kits.', '',
         '## Kits', '',
         'Lanes are in the same order on every kit: 8 kick, 9 snare, 10 closed hat,',
         '11 open hat or cymbal, 12 low drum, 13 percussion, 14 extra (an effect on even',
         'kits, a second percussion sound on odd ones).', '',
         '| Kit | Name | 8 | 9 | 10 | 11 | 12 | 13 | 14 |', '| ---: | --- | --- | --- | --- | --- | --- | --- | --- |']
    for k, (n, ids) in enumerate(kits):
        D.append(f'| {k + 1} | {n} | ' + ' | '.join(samples[i - 1]['label'] if i else '—' for i in ids) + ' |')
    D += ['', '## Sounds', '', '| Label | Source (assets/samples-22k16) | Stored | Length | Bytes |',
          '| --- | --- | --- | ---: | ---: |']
    for s in samples:
        D.append(f'| {s["label"]} | {s["name"]} | {s["rate"]} Hz ADPCM | {s["frames"] / s["rate"]:.2f} s | {len(s["data"]):,} |')
    left = [(n, r) for n, r, f, dup in report if r is None or dup or not any(s['name'] == n for s in samples)]
    D += ['', '## Not in the bank', '',
          f'{len(left)} masters: near-identical to a sound already kept, too short, or past the',
          'flash budget for their role.', '', '| Master | Role |', '| --- | --- |']
    D += [f'| {n} | {r or "too short"} |' for n, r in left]
    (ROOT / 'docs/SAMPLE_BANK.md').write_text('\n'.join(D) + '\n', newline='\n')


if __name__ == '__main__':
    main()
