#!/usr/bin/env python3
"""Cuts the four brass and lead instruments that boss 1's music takes from Windows' own bank out of a General MIDI SoundFont, as a small DLS bank.
   make_gm_bank.py FluidR3_GM.sf2 modules/music/gm/brass.dls"""
import struct, sys, math
import numpy as np
WANT = {0x52: (60, 100), 0x3a: (28, 60), 0x3c: (50, 72), 0x39: (40, 70)}       # patch: keys the music uses, with a margin
RATE = 22050
b = open(sys.argv[1], 'rb').read(); ck = {}
def walk(o, e):
    while o + 8 <= e:
        t = b[o:o+4]; n = struct.unpack_from('<I', b, o+4)[0]
        if t in (b'RIFF', b'LIST'): walk(o+12, o+8+n)
        else: ck[t] = (o+8, n)
        o += 8 + n + (n & 1)
walk(0, len(b))
def recs(t, f): s = struct.calcsize(f); o, n = ck[t]; return [struct.unpack_from(f, b, o+i*s) for i in range(n//s)]
ph, pb, pg = recs(b'phdr', '<20sHHHIII'), recs(b'pbag', '<HH'), recs(b'pgen', '<Hh')
ih, ib, ig, sh = recs(b'inst', '<20sH'), recs(b'ibag', '<HH'), recs(b'igen', '<Hh'), recs(b'shdr', '<20sIIIIIBbHH')
def zones(bags, gens, a, z):
    glob, out = {}, []
    for i in range(a, z):
        g = dict((k, v) for k, v in gens[bags[i][0]:bags[i+1][0]]); last = 53 in g or 41 in g
        if not last and i == a: glob = g; continue
        if last: out.append({**glob, **g})
    return out
def keys(g): v = g.get(43); return (v & 255, (v >> 8) & 255) if v is not None else (0, 127)
def chunk(t, d): return t + struct.pack('<I', len(d)) + d + (b'\0' if len(d) & 1 else b'')
def lst(t, d): return chunk(b'LIST', t + d)
waves, index, inss = [], {}, []
def wave(si, loop):
    if (si, loop) in index: return index[si, loop]
    n, s, e, ls, le, rate, key, corr, link, typ = sh[si]; o = ck[b'smpl'][0]
    x = np.frombuffer(b, '<i2', e - s, o + 2*s).astype(float); a, z = ls - s, le - s
    # the loop must come out a whole number of samples long: pick the new rate to fit it
    if loop: L = max(2, round((z - a) * RATE / rate)); r = L / (z - a)
    else: r = RATE / rate
    m = int((z if loop else len(x)) * r); t = np.arange(m + 2) / r
    if r < 1:                                                                    # keep out what the lower rate can't hold
        k = np.arange(-24, 25); h = np.sinc(k * r) * r * np.hamming(49); x = np.convolve(np.concatenate([np.full(24, x[0]), x, x[a:a+24] if loop else np.zeros(24)]), h, 'valid')
    y = np.interp(t, np.arange(len(x)), x); y = y[:(round(a * r) + L) if loop else m]
    index[si, loop] = len(waves); waves.append((np.clip(np.round(y), -32768, 32767).astype('<i2').tobytes(), int(round(rate * r)), key, corr, round(a * r) if loop else 0, L if loop else 0)); return len(waves) - 1
for prog, (k0, k1) in WANT.items():
    pi = next(i for i, p in enumerate(ph[:-1]) if p[1] == prog and p[2] == 0); print(hex(prog), ph[pi][0].rstrip(b'\0').decode())
    rg = b''; n = 0; used = set()
    for pz in zones(pb, pg, ph[pi][3], ph[pi+1][3]):
        ii = pz[41]
        for iz in zones(ib, ig, ih[ii][1], ih[ii+1][1]):
            a, z = [f(x, y) for f, x, y in zip((max, min), keys(pz), keys(iz))]; a, z = max(a, k0), min(z, k1); si = iz[53]
            if a > z or (a, z) in used: continue                                  # one sample to a key: the first of a stereo pair or of the velocity layers
            used.add((a, z)); loop = iz.get(54, 0) & 1; w = wave(si, bool(loop)); _, rate, key, corr, ls, L = waves[w]
            root = iz.get(58, -1); root = root if root >= 0 else key; tune = 100 * (iz.get(51, 0) + pz.get(51, 0)) + iz.get(52, 0) + pz.get(52, 0) + corr
            root -= round(tune / 100); tune -= 100 * round(tune / 100); att = (iz.get(48, 0) + pz.get(48, 0)) * 0.4 / 10
            tc = lambda g, d: max(-32768, iz.get(g, d) + pz.get(g, 0)) if g in iz or g in pz else None
            art = []
            for g, dst in ((34, 0x206), (36, 0x207), (38, 0x209)):
                v = tc(g, -12000)
                if v is not None and v > -11000: art.append((0, 0, dst, 0, v * 65536))
            sus = min(960, max(0, iz.get(37, 0) + pz.get(37, 0))); art.append((0, 0, 0x20A, 0, int((1 - sus / 960) * 1000 * 65536)))
            smp = struct.pack('<IHhiII', 20, root, tune, int(-att * 655360), 0, 1 if L else 0) + (struct.pack('<IIII', 16, 0, ls, L) if L else b'')
            rg += lst(b'rgn ', chunk(b'rgnh', struct.pack('<HHHHHH', a, z, 0, 127, 0, 0)) + chunk(b'wsmp', smp) + chunk(b'wlnk', struct.pack('<HHII', 0, 0, 1, w)) + lst(b'lart', chunk(b'art1', struct.pack('<II', 8, len(art)) + b''.join(struct.pack('<HHHHi', *x) for x in art)))); n += 1
            print('   keys %d-%d root %d %+d, %d samples%s, %.1f dB, %s' % (a, z, root, tune, len(waves[w][0])//2, ' looped' if L else '', -att, [(hex(x[2]), round(x[4]/65536)) for x in art]))
    inss.append(lst(b'ins ', chunk(b'insh', struct.pack('<III', n, 0, prog)) + lst(b'lrgn', rg)))
wl, off = b'', []
for d, rate, *_ in waves: off.append(len(wl)); wl += lst(b'wave', chunk(b'fmt ', struct.pack('<HHIIHH', 1, 1, rate, rate*2, 2, 16)) + chunk(b'data', d))
info = lst(b'INFO', chunk(b'ICOP', b'From FluidR3 GM by Frank Wen, MIT licence\0'))
body = b'DLS ' + chunk(b'colh', struct.pack('<I', len(inss))) + lst(b'lins', b''.join(inss)) + chunk(b'ptbl', struct.pack('<II', 8, len(off)) + b''.join(struct.pack('<I', o) for o in off)) + lst(b'wvpl', wl) + info
open(sys.argv[2], 'wb').write(chunk(b'RIFF', body)); print(len(body), 'bytes')
