#!/usr/bin/env python3
"""OFFCUT DS -- by Synth Centric
Synthesises every sound that ships with Offcut: the drum kit and the short loop
inside the ROM (arm9/data/*.bin), and the card pack (starter SoundFont, WAVs).
Nothing here is a recording.   python3 tools/make_sounds.py [card_pack_dir]
"""
import os, struct, sys, wave
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, "arm9", "data")
PACK = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "card", "offcut")
FS = 32728
rng = np.random.default_rng(86)
T = lambda s, fs=FS: np.arange(int(s * fs)) / fs

def norm(x, p=.89): return x / np.max(np.abs(x)) * p
def lp(x, a):
    y = np.empty_like(x); s = 0.
    for i, v in enumerate(x): s += (v - s) * a; y[i] = s
    return y
def hp(x, a): return x - lp(x, a)
def fade(x, n=200): x = x.copy(); x[-n:] *= np.linspace(1, 0, n); return x

def drums():
    t = T(.42); d = {}
    ph = 2 * np.pi * np.cumsum(47 + 120 * np.exp(-t * 38)) / FS
    d["kick"] = np.tanh(1.6 * np.sin(ph)) * np.exp(-t * 8) + .3 * rng.normal(size=t.size) * np.exp(-t * 500)
    t = T(.28); n = rng.normal(size=t.size)
    d["snare"] = .7 * np.sin(2 * np.pi * 185 * t) * np.exp(-t * 26) + .45 * hp(n, .2) * np.exp(-t * 17)
    t = T(.07); m = sum(np.sign(np.sin(2 * np.pi * f * t)) for f in (3170, 4370, 5230, 6710, 7930, 9110))
    d["hat"] = hp(m + 2 * rng.normal(size=t.size), .6) * np.exp(-t * 70)
    t = T(.34); m = sum(np.sign(np.sin(2 * np.pi * f * t)) for f in (3170, 4370, 5230, 6710, 7930, 9110))
    d["open"] = hp(m + 2 * rng.normal(size=t.size), .6) * np.exp(-t * 10)
    t = T(.24); n = hp(rng.normal(size=t.size), .15); e = np.zeros(t.size)
    for k in (0, .011, .022): e += np.where(t >= k, np.exp(-(t - k) * 170), 0)
    d["clap"] = n * (e + .5 * np.where(t > .03, np.exp(-(t - .03) * 20), 0))
    t = T(.07); d["rim"] = (np.sin(2 * np.pi * 1720 * t) + .6 * np.sin(2 * np.pi * 820 * t)) * np.exp(-t * 85)
    t = T(.36); d["tom"] = np.sin(2 * np.pi * np.cumsum(92 + 60 * np.exp(-t * 20)) / FS) * np.exp(-t * 9)
    t = T(.11); d["shaker"] = hp(rng.normal(size=t.size), .5) * np.minimum(1, t * 45) * np.exp(-t * 32)
    return {k: fade(norm(v)) for k, v in d.items()}

def epiano(f, dur, fs, vel=.8):
    t = T(dur, fs)
    mod = np.sin(2 * np.pi * f * t) * 1.3 * vel * np.exp(-t * 2.2) + .25 * vel * np.sin(2 * np.pi * f * 14 * t) * np.exp(-t * 18)
    return np.sin(2 * np.pi * f * t + mod) * np.exp(-t * 1.1) * np.minimum(1, t * 400)

def loop(bars, fs, kit):
    """F minor chords with a soft beat, 86 BPM."""
    beat = 60 / 86; n = int(bars * 4 * beat * fs); x = np.zeros((n, 2))
    hz = lambda m: 440 * 2 ** ((m - 69) / 12)
    chords = [(53, 60, 63, 68), (49, 56, 60, 65), (51, 58, 61, 67), (48, 55, 58, 64)]
    def put(at, s, l=1., r=1.):
        i = int(at * beat * fs); s = s[:max(0, n - i)]
        x[i:i + len(s), 0] += s * l; x[i:i + len(s), 1] += s * r
    for b in range(bars):
        c = chords[(b * 2) % 4], chords[(b * 2 + 1) % 4]
        for at, ch, v in ((0, 0, .9), (1.5, 0, .55), (2, 1, .8), (3.25, 1, .5)):
            for j, m in enumerate(c[ch]): put(b * 4 + at + j * .012, epiano(hz(m), 1.5, fs, v) * .16 * v, 1 - j * .15, .55 + j * .15)
        res = lambda k: np.interp(np.arange(0, len(kit[k]), FS / fs), np.arange(len(kit[k])), kit[k])
        for at in (0, 1.75, 2.5): put(b * 4 + at, res("kick") * .5)
        for at in (1, 3): put(b * 4 + at, res("snare") * .3)
        for h in range(8): put(b * 4 + h * .5 + (.06 if h % 2 else 0), res("hat") * (.09 if h % 2 else .13), .8, 1)
    x += rng.normal(size=x.shape) * .0012
    return norm(np.tanh(x * 1.2), .85)

def s16(x): return np.clip(np.round(x * 32767), -32768, 32767).astype("<i2")
def wav(path, x, fs):
    with wave.open(path, "wb") as w:
        w.setnchannels(x.shape[1] if x.ndim > 1 else 1); w.setsampwidth(2); w.setframerate(fs); w.writeframes(s16(x).tobytes())

# ---- a small SoundFont, written straight to the SF2 2.01 layout --------------
def tone(kind, key, fs=32000):
    """attack plus a loop that holds a whole number of cycles; returns samples, loop start, end, true rate"""
    f = 440 * 2 ** ((key - 69) / 12); cyc = max(8, int(round(f * .25))); period = fs / f
    n = int(round(cyc * period)); f2 = cyc * fs / n; at = int(.35 * fs); at -= at % 1
    t = np.arange(at + n + 16) / fs; w = 2 * np.pi * f2 * t; top = lambda k: k * f2 < fs * .45
    if kind == "ep":
        x = np.sin(w + 1.1 * np.exp(-t * 5) * np.sin(w) + .5 * np.sin(w)) + .12 * np.exp(-t * 16) * np.sin(14 * w) * top(14)
    elif kind == "organ":
        x = sum(a * np.sin(k * w) for k, a in ((1, 1), (2, .7), (3, .5), (4, .28), (6, .18), (8, .15)) if top(k))
    elif kind == "strings":
        wob = 1 + 0 * t; x = sum(np.sin(k * w + .6 * np.sin(2 * np.pi * (round(5 * n / fs) or 1) * fs / n * t + k)) / k for k in range(1, 24) if top(k)) * wob
    else:
        x = sum(np.sin(k * w) / k * np.exp(-t * k * 1.5) + (np.sin(k * w) / k ** 2) for k in range(1, 12) if top(k))
    # crossfade so the loop closes even where a decay is still running
    e, m = at + n, min(at, n) // 2
    r = np.linspace(0, 1, m); x[e - m:e] = x[e - m:e] * (1 - r) + x[at - m:at] * r
    x[e:e + 16] = x[at:at + 16]
    return norm(x, .8), at, e, f2

def sf2(path):
    keys = [36, 43, 50, 57, 64, 71, 78, 84]
    insts = [("Electric Piano", "ep", 4, dict(dec=9., sus=1000, rel=.25)), ("Drawbar Organ", "organ", 16, dict(dec=.01, sus=0, rel=.08)),
             ("Soft Strings", "strings", 48, dict(atk=.35, dec=.01, sus=0, rel=.6, fc=2600)), ("Round Bass", "bass", 33, dict(dec=5., sus=1000, rel=.1, fc=1500))]
    tc = lambda s: int(round(1200 * np.log2(max(s, .001))))
    smpl = b""; shdr = b""; igen = b""; ibag = b""; inst = b""; pgen = b""; pbag = b""; phdr = b""
    ns = ng = nb = pos = 0
    nm = lambda s: s.encode().ljust(20, b"\0")[:20]
    g = lambda op, v: struct.pack("<Hh", op, v)
    for i, (name, kind, prog, e) in enumerate(insts):
        inst += nm(name) + struct.pack("<H", nb)
        ks = [k for k in keys if kind != "bass" or k < 60]
        for j, k in enumerate(ks):
            x, a, b, f = tone(kind, k); cents = 1200 * np.log2(440 * 2 ** ((k - 69) / 12) / f)
            d = s16(x).tobytes() + b"\0" * 92
            shdr += nm("%s %d" % (kind, k)) + struct.pack("<IIIIIBbHH", pos, pos + len(x), pos + a, pos + b, 32000, k, int(round(cents)), 0, 1)
            smpl += d; pos += len(d) // 2
            klo = 0 if j == 0 else (ks[j - 1] + k) // 2 + 1; khi = 127 if j == len(ks) - 1 else (k + ks[j + 1]) // 2
            ibag += struct.pack("<HH", ng, 0); nb += 1
            z = [struct.pack("<HBB", 43, klo, khi)]
            if "atk" in e: z.append(g(34, tc(e["atk"])))
            if "fc" in e: z.append(g(8, int(1200 * np.log2(e["fc"] / 8.176))))
            z += [g(36, tc(e["dec"])), g(37, e["sus"]), g(38, tc(e["rel"])), g(54, 1), g(53, ns)]
            igen += b"".join(z); ng += len(z); ns += 1
        phdr += nm(name) + struct.pack("<HHHIII", prog, 0, i, 0, 0, 0); pbag += struct.pack("<HH", i, 0); pgen += g(41, i)
    inst += nm("EOI") + struct.pack("<H", nb); ibag += struct.pack("<HH", ng, 0); igen += g(0, 0)
    phdr += nm("EOP") + struct.pack("<HHHIII", 0, 0, len(insts), 0, 0, 0); pbag += struct.pack("<HH", len(insts), 0); pgen += g(0, 0)
    shdr += nm("EOS") + b"\0" * 26
    ck = lambda i, d: i + struct.pack("<I", len(d)) + d + (b"\0" if len(d) & 1 else b"")
    info = ck(b"ifil", struct.pack("<HH", 2, 1)) + ck(b"isng", b"EMU8000\0") + ck(b"INAM", b"Offcut Starter\0\0") + ck(b"ICOP", b"CC0. Synthesised for Offcut DS\0\0")
    pd = b"".join(ck(i, d) for i, d in ((b"phdr", phdr), (b"pbag", pbag), (b"pmod", b"\0" * 10), (b"pgen", pgen), (b"inst", inst), (b"ibag", ibag), (b"imod", b"\0" * 10), (b"igen", igen), (b"shdr", shdr)))
    body = b"sfbk" + ck(b"LIST", b"INFO" + info) + ck(b"LIST", b"sdta" + ck(b"smpl", smpl)) + ck(b"LIST", b"pdta" + pd)
    open(path, "wb").write(ck(b"RIFF", body))

os.makedirs(DATA, exist_ok=True); os.makedirs(PACK, exist_ok=True)
kit = drums()
for k, v in kit.items(): s16(v).tofile(os.path.join(DATA, k + ".bin"))
s16(loop(2, 16364, kit).mean(1)).tofile(os.path.join(DATA, "loop.bin"))
wav(os.path.join(PACK, "DUSTY KEYS 86 FMIN.WAV"), loop(8, 44100, kit), 44100)
sf2(os.path.join(PACK, "STARTER.SF2"))
