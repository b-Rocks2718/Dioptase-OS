"""Collect all radio lines from say()/say_now() in root/skyforge2/*.c, synthesize any uncached lines
in 9 distinct character voices at 25 kHz via Klatt cascade formant synthesis,
and pack root/skyforge2/data/voice.dat sorted by FNV-1a hash of (who, text).

    python tools/lines.py [--rebuild] [--audition OUT.wav]
    python tools/lines.py --list          only say what would be spoken

What has been spoken once is kept in build/voices (or in $SKYFORGE_WORK/voices), so that running it again after a line has
been added renders only that line.
"""
import hashlib
import math
import os
import re
import struct
import sys
import wave

for _name in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ.setdefault(_name, "1")

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
CLEAVE_TOOLS = os.path.join(os.path.dirname(ROOT), "cleave2", "tools")
sys.path.insert(0, HERE)
sys.path.insert(0, CLEAVE_TOOLS)
import speech

RADIO_MAGIC = 0x32465352             # "RSF2"
RADIO_MAX = 512
RATE = 25000
RADIO_RATE = 12500                   # stored half-rate (0..6.25 kHz) keeps 400+ lines < 6 MB
FRAME_SAMPLES = 200                  # 8 ms at 25 kHz (matches speech.FRAME_MS)
NOSE_HZ = 272.0
NOSE_BW = 100.0
VOICE_CACHE_VER = "v3"

# Standard IMA ADPCM tables matching synth.c bit-for-bit.
IMA_INDEX = [-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8]
IMA_STEP = [
        7,     8,     9,    10,    11,    12,    13,    14,    16,    17,
       19,    21,    23,    25,    28,    31,    34,    37,    41,    45,
       50,    55,    60,    66,    73,    80,    88,    97,   107,   118,
      130,   143,   157,   173,   190,   209,   230,   253,   279,   307,
      337,   371,   408,   449,   494,   544,   598,   658,   724,   796,
      876,   963,  1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
     2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,
     5894,  6484,  7132,  7845,  8630,  9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
]

EXTRA_LEX = {
    "harbor": ["HH", "AA1", "R", "B", "ER0"],
    "wasps": ["W", "AA1", "S", "P", "S"],
    "ditch": ["D", "IH1", "CH"],
    "dug": ["D", "AH1", "G"],
    "hers": ["HH", "ER1", "Z"],
    "flies": ["F", "L", "AY1", "Z"],
    "smooth": ["S", "M", "UW1", "DH"],
    "sea": ["S", "IY1"],
    "sea's": ["S", "IY1", "Z"],
    "it'll": ["IH1", "T", "AX", "L"],
    "they've": ["DH", "EY1", "V"],
    "that's": ["DH", "AE1", "T", "S"],
    "there's": ["DH", "EH1", "R", "Z"],
    "can't": ["K", "AE1", "N", "T"],
    "breathe": ["B", "R", "IY1", "DH"],
    "living": ["L", "IH1", "V", "IH0", "NG"],
    "waiting": ["W", "EY1", "T", "IH0", "NG"],
    "water": ["W", "AO1", "T", "ER0"],
    "she": ["SH", "IY1"],
    "her": ["HH", "ER1"],
    "him": ["HH", "IH1", "M"],
    "his": ["HH", "IH1", "Z"],
    "name": ["N", "EY1", "M"],
    "break": ["B", "R", "EY1", "K"],
}


def make_glottal_wave(open_pct, shut_pct, soft, size=1024):
    """Differentiated glottal pulse for Klatt formant synthesis."""
    raw = np.zeros(size, dtype=np.float64)
    op = int(size * open_pct / 100)
    sh = int(size * shut_pct / 100)
    for i in range(size):
        if i < op:
            raw[i] = math.sin(math.pi * i / op) * 0.315
        elif i < op + sh:
            raw[i] = -math.sin(0.5 * math.pi * (i - op) / sh)
    out = np.zeros(size, dtype=np.float64)
    w = (soft + 1) ** 2
    for k in range(-soft, soft + 1):
        out += np.roll(raw, -k) * (soft + 1 - abs(k))
    out /= w
    out -= np.mean(out)
    out /= max(np.mean(np.abs(out)), 1e-9)
    return out


WAVE_OLD = make_glottal_wave(48, 20, 9)
WAVE_CHILD = make_glottal_wave(42, 14, 5)


def pole_coeffs(f_hz, bw_hz):
    """Second-order all-pole resonator coefficients preserving DC gain."""
    f = max(40.0, min(f_hz, RATE * 0.46))
    bw = max(25.0, min(bw_hz, RATE * 0.42))
    r = math.exp(-math.pi * bw / RATE)
    c = -(r * r)
    b = 2.0 * r * math.cos(2.0 * math.pi * f / RATE)
    a = 1.0 - b - c
    return a, b, c


def run_pole(x, a, b, c, st):
    """Run all-pole filter over block x, updating state [y1, y2] in place."""
    y1, y2 = st[0], st[1]
    y = np.empty_like(x)
    for i in range(len(x)):
        v = a * x[i] + b * y1 + c * y2
        y2 = y1
        y1 = v
        y[i] = v
    st[0], st[1] = y1, y2
    return y


def run_nose(x, gap_hz, st):
    """Nasal pole-zero pair (pole at 272 Hz, zero at gap_hz)."""
    pa, pb, pc = pole_coeffs(NOSE_HZ, NOSE_BW)
    za, zb, zc = pole_coeffs(gap_hz, NOSE_BW)
    k = pa / max(za, 1e-9)
    x1, x2, y1, y2 = st
    y = np.empty_like(x)
    for i in range(len(x)):
        xi = x[i]
        v = k * (xi - zb * x1 - zc * x2) + pb * y1 + pc * y2
        x2, x1 = x1, xi
        y2, y1 = y1, v
        y[i] = v
    st[0], st[1], st[2], st[3] = x1, x2, y1, y2
    return y


def synth_frames(frames, speaker):
    """Render Klatt frame sequence (N x 18 uint8) to 25 kHz int16 PCM."""
    wave_tab = WAVE_OLD if speaker == "OLD" else WAVE_CHILD
    f5_hz = 4150.0 if speaker == "OLD" else 4850.0
    hoarse = 0.085 if speaker == "OLD" else 0.015
    rng = np.random.RandomState(1001 if speaker == "OLD" else 2002)

    nframes = len(frames)
    out = np.zeros(nframes * FRAME_SAMPLES, dtype=np.float64)
    phase = 0.0
    f_st = [[0.0, 0.0] for _ in range(5)]
    h_st = [[0.0, 0.0], [0.0, 0.0]]
    nose_st = [0.0, 0.0, 0.0, 0.0]
    hp_x1 = 0.0
    hp_y1 = 0.0

    sub = FRAME_SAMPLES // 2
    for fi in range(nframes):
        cur = frames[fi].astype(np.float64)
        nxt = frames[min(fi + 1, nframes - 1)].astype(np.float64)
        for half in range(2):
            alpha = 0.25 if half == 0 else 0.75
            row = cur * (1.0 - alpha) + nxt * alpha
            f0 = ((cur[0] + cur[1] * 256.0) * (1.0 - alpha) +
                  (nxt[0] + nxt[1] * 256.0) * alpha) / 64.0
            av = row[2] / 255.0
            ah = row[3] / 255.0
            f1, f2, f3 = row[4] * 4.0, row[5] * 12.0, row[6] * 16.0
            b1, b2, b3 = max(row[7] * 4.0, 40.0), max(row[8] * 4.0, 50.0), max(row[9] * 4.0, 70.0)
            f4 = max(row[17] * 20.0, 3000.0)
            gap = row[10] * 4.0

            step = max(f0, 40.0) / RATE * 1024.0
            idx = (phase + np.arange(sub) * step) % 1024.0
            phase = (phase + sub * step) % 1024.0
            i0 = idx.astype(np.int32)
            frac = idx - i0
            glott = wave_tab[i0] * (1.0 - frac) + wave_tab[(i0 + 1) & 1023] * frac
            asp_noise = rng.uniform(-1.0, 1.0, sub)
            src = av * glott * (1.0 + hoarse * rng.uniform(-0.35, 0.35, sub))
            src += (ah + av * hoarse * 0.55) * asp_noise * 0.85

            if gap > NOSE_HZ + 8.0:
                src = run_nose(src, gap, nose_st)
            else:
                nose_st[0], nose_st[1] = src[-1], src[-2]
                nose_st[2], nose_st[3] = src[-1], src[-2]

            for k, (fk, bk) in enumerate(((f5_hz, 230.0), (f4, 210.0), (f3, b3), (f2, b2), (f1, b1))):
                a, b, c = pole_coeffs(fk, bk)
                src = run_pole(src, a, b, c, f_st[k])

            l0, l1, l2 = row[13] / 255.0, row[15] / 255.0, row[16] / 255.0
            if l0 > 1e-4 or l1 > 1e-4 or l2 > 1e-4:
                n1f, n1w = max(row[11] * 40.0, 400.0), max(row[12] * 16.0, 180.0)
                n2f = max(row[14] * 40.0, 800.0)
                if l0 > 1e-4:
                    a, b, c = pole_coeffs(n1f, n1w)
                    src += run_pole(rng.uniform(-1.0, 1.0, sub) * l0 * 2.1, a, b, c, h_st[0])
                if l1 > 1e-4:
                    a, b, c = pole_coeffs(n2f, 1100.0)
                    src += run_pole(rng.uniform(-1.0, 1.0, sub) * l1 * 1.9, a, b, c, h_st[1])
                if l2 > 1e-4:
                    src += rng.uniform(-1.0, 1.0, sub) * l2 * 1.15

            block_out = np.empty(sub, dtype=np.float64)
            for i in range(sub):
                xi = src[i]
                yi = xi - hp_x1 + 0.985 * hp_y1
                hp_x1, hp_y1 = xi, yi
                block_out[i] = yi
            pos = fi * FRAME_SAMPLES + half * sub
            out[pos:pos + sub] = block_out

    nz = np.where(np.abs(out) > np.max(np.abs(out)) * 0.008)[0]
    if len(nz):
        a = max(0, int(nz[0]) - int(0.05 * RATE))
        b = min(len(out), int(nz[-1]) + int(0.09 * RATE))
        out = out[a:b]
    fi_n = min(int(0.012 * RATE), len(out) // 4)
    fo_n = min(int(0.024 * RATE), len(out) // 4)
    if fi_n > 1:
        out[:fi_n] *= np.linspace(0.0, 1.0, fi_n)
    if fo_n > 1:
        out[-fo_n:] *= np.linspace(1.0, 0.0, fo_n)
    peak = float(np.max(np.abs(out))) if len(out) else 1.0
    if peak > 1e-9:
        out = np.tanh((out / peak) * 1.18) / math.tanh(1.18) * 0.82
    return np.clip(np.round(out * 32767.0), -32767, 32767).astype(np.int16)


def encode_ima_adpcm(pcm):
    """Encode 16-bit signed PCM array to packed 4-bit IMA ADPCM bytes (low nibble first)."""
    pred = 0
    idx = 0
    n = len(pcm)
    out = bytearray((n + 1) // 2)
    for i in range(n):
        sample = int(pcm[i])
        step = IMA_STEP[idx]
        diff = sample - pred
        nib = 0
        if diff < 0:
            nib = 8
            diff = -diff
        vpdiff = step >> 3
        if diff >= step:
            nib |= 4
            diff -= step
            vpdiff += step
        step >>= 1
        if diff >= step:
            nib |= 2
            diff -= step
            vpdiff += step
        step >>= 1
        if diff >= step:
            nib |= 1
            vpdiff += step
        if nib & 8:
            pred -= vpdiff
        else:
            pred += vpdiff
        pred = max(-32768, min(32767, pred))
        idx = max(0, min(88, idx + IMA_INDEX[nib]))
        if i & 1:
            out[i >> 1] |= (nib << 4)
        else:
            out[i >> 1] = nib
    return bytes(out)

CACHE_DIR = os.path.join(os.environ.get("SKYFORGE_WORK", os.path.join(ROOT, "build")), "voices")

SPEAKER_NAMES = {
    "HUD_HERON": 0, "HERON": 0, "0": 0,
    "HUD_MAGPIE": 1, "MAGPIE": 1, "1": 1,
    "HUD_WREN": 2, "WREN": 2, "2": 2,
    "HUD_RAZOR": 3, "RAZOR": 3, "3": 3,
    "HUD_SHARD_A": 4, "SHARD_A": 4, "4": 4,
    "HUD_SHARD_B": 5, "SHARD_B": 5, "5": 5,
    "HUD_NOCTURNE": 6, "NOCTURNE": 6, "6": 6,
    "HUD_WARDEN": 7, "WARDEN": 7, "7": 7,
    "VOICE_ANNOUNCER": 8, "HUD_ANNOUNCER": 8, "ANNOUNCER": 8, "8": 8,
}

SPEAKER_STYLE = [
    "HERON", "MAGPIE", "WREN", "RAZOR",
    "SHARD_A", "SHARD_B", "NOCTURNE", "WARDEN", "ANNOUNCER",
]

# Register all 9 distinct DIOPTASE / THORN radio voices in speech.STYLES.
speech.STYLES["HERON"] = dict(
    speech.BASE,
    high=112.0, low=86.0, floor=76.0, accent=22.0,
    rate=0.96, level=122.0, size=0.92, breath=0.11,
    final=1.22, stretch=1.02, pause=1.02, tilde=1.05,
    soft=30, trail=0.10, tremble=1.1, crisp=1.36,
)
speech.STYLES["MAGPIE"] = dict(
    speech.BASE,
    high=170.0, low=128.0, floor=112.0, accent=40.0,
    rate=0.84, level=120.0, size=1.06, breath=0.055,
    final=1.12, stretch=1.00, pause=0.85, tilde=0.95,
    jumpy=0.35, crisp=1.42,
)
speech.STYLES["WREN"] = dict(
    speech.BASE,
    high=244.0, low=198.0, floor=178.0, accent=44.0,
    rate=0.88, level=120.0, size=1.21, breath=0.05,
    final=1.15, stretch=1.02, pause=0.88, tilde=1.0,
    jumpy=0.32, crisp=1.42,
)
# RAZOR (3): aggressive hissing alien predator
speech.STYLES["RAZOR"] = dict(
    speech.BASE,
    high=124.0, low=88.0, floor=76.0, accent=38.0,
    rate=0.96, level=126.0, size=0.90, breath=0.22,
    final=1.18, stretch=1.04, pause=0.98, tilde=1.05,
    soft=18, tremble=1.8, crisp=1.58,
)
# SHARD A (4) & SHARD B (5): one alien voice split in two halves (B a third higher)
speech.STYLES["SHARD_A"] = dict(
    speech.BASE,
    high=142.0, low=116.0, floor=106.0, accent=24.0,
    rate=0.95, level=120.0, size=1.00, breath=0.13,
    final=1.16, stretch=1.02, pause=0.92, tilde=1.0,
    soft=22, crisp=1.46,
)
speech.STYLES["SHARD_B"] = dict(
    speech.BASE,
    high=180.0, low=147.0, floor=134.0, accent=30.0,
    rate=0.95, level=120.0, size=1.08, breath=0.13,
    final=1.16, stretch=1.02, pause=0.92, tilde=1.0,
    soft=22, crisp=1.46,
)
# NOCTURNE (6): eerie, poised, almost singing alien contralto
speech.STYLES["NOCTURNE"] = dict(
    speech.BASE,
    high=236.0, low=198.0, floor=180.0, accent=52.0,
    rate=1.10, level=118.0, size=1.18, breath=0.12,
    final=1.35, stretch=1.08, pause=1.08, tilde=1.15,
    soft=36, trail=0.16, tremble=2.4, crisp=1.38,
)
# THE WARDEN (7): slow, colossal, deep bell with whispered layers
speech.STYLES["WARDEN"] = dict(
    speech.BASE,
    high=98.0, low=74.0, floor=64.0, accent=26.0,
    rate=1.22, level=126.0, size=0.84, breath=0.18,
    final=1.36, stretch=1.10, pause=1.15, tilde=1.18,
    soft=26, trail=0.14, tremble=1.4, crisp=1.40,
)
speech.STYLES["ANNOUNCER"] = dict(
    speech.BASE,
    high=162.0, low=118.0, floor=104.0, accent=48.0,
    rate=0.85, level=124.0, size=0.99, breath=0.045,
    final=1.15, stretch=1.02, pause=0.86, tilde=0.95,
    jumpy=0.38, crisp=1.46,
)


def fnv1a_line_hash(who, text):
    """Exact 32-bit FNV-1a hash matching mix_line_hash() in mix.c bit-for-bit."""
    h = 2166136261
    h = ((h ^ (who & 0xFF)) * 16777619) & 0xFFFFFFFF
    for ch in text:
        c = ord(" ") if ch == "\n" else (ord(ch) & 0xFF)
        h = ((h ^ c) * 16777619) & 0xFFFFFFFF
    return h


def load_pronounce(lex):
    """Load custom ARPABET overrides from tools/pronounce.txt."""
    path = os.path.join(HERE, "pronounce.txt")
    if not os.path.exists(path):
        return
    with open(path, "r") as f:
        for line in f:
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            parts = line.split()
            if len(parts) >= 2:
                lex[parts[0].lower()] = parts[1:]


def unescape_c_string(raw):
    """Decode C string literal escapes (\\n, \\\", \\\\, \\t)."""
    out = []
    i = 0
    while i < len(raw):
        if raw[i] == "\\" and i + 1 < len(raw):
            nxt = raw[i + 1]
            if nxt == "n":
                out.append("\n")
            elif nxt == "t":
                out.append(" ")
            elif nxt == '"':
                out.append('"')
            elif nxt == "\\":
                out.append("\\")
            else:
                out.append(nxt)
            i += 2
        else:
            out.append(raw[i])
            i += 1
    return "".join(out)


def strip_c_comments(src):
    """Remove /* ... */ and // ... comments while keeping string literals intact."""
    pat = re.compile(r'"(?:\\.|[^"\\])*"|/\*.*?\*/|//[^\n]*', re.S)
    def repl(m):
        s = m.group(0)
        return s if s.startswith('"') else " "
    return pat.sub(repl, src)


def arguments(src, at):
    """The arguments of a call whose opening bracket stands at `at`, cut at the commas between them."""
    args, depth, begin, i = [], 0, at + 1, at
    while i < len(src):
        c = src[i]
        if c == '"':
            i = re.compile(r'"(?:\\.|[^"\\])*"').match(src, i).end()
            continue
        depth += c in "([{"
        depth -= c in ")]}"
        if not depth or (c == "," and depth == 1):
            args.append(src[begin:i].strip())
            begin = i + 1
            if not depth:
                break
        i += 1
    return args


def choices(arg):
    """What an argument may be: `a ? b : c` is b or c, whatever stands in b and c; anything else is itself."""
    depth, marks, i = 0, [], 0
    while i < len(arg):
        c = arg[i]
        if c == '"':
            i = re.compile(r'"(?:\\.|[^"\\])*"').match(arg, i).end()
            continue
        depth += c in "([{"
        depth -= c in ")]}"
        if c in "?:" and not depth:
            marks.append((c, i))
        i += 1
    if not marks or marks[0][0] != "?":
        return [arg.strip()]
    open_, first = 0, marks[0][1]
    for c, i in marks:
        open_ += 1 if c == "?" else -1
        if not open_:
            return choices(arg[first + 1:i]) + choices(arg[i + 1:])
    return [arg.strip()]


def scan_c_files():
    """Collect every text that say(WHO, TEXT) and say_now(WHO, TEXT) may speak in root/skyforge2/*.c. If who speaks and
    what depend on the same question, each speaker has his own text. Whatever cannot be read off is reported."""
    found = []
    call_pat = re.compile(r"\bsay(?:_now)?\s*(?=\()")
    str_pat = re.compile(r'"((?:\\.|[^"\\])*)"')
    for fname in sorted(os.listdir(ROOT)):
        if not fname.endswith(".c") or fname == "loop.c":
            continue
        with open(os.path.join(ROOT, fname), "r", errors="replace") as f:
            src = strip_c_comments(f.read())
        for m in call_pat.finditer(src):
            args = arguments(src, m.end())
            if len(args) != 2 or args[0].startswith("int "):
                continue
            speakers, texts = choices(args[0]), choices(args[1])
            if len(speakers) > 1 and len(speakers) == len(texts) and args[0].split("?")[0] == args[1].split("?")[0]:
                pairs = list(zip(speakers, texts))
            else:
                pairs = [(s, x) for s in speakers for x in texts]
            for who_tok, raw in pairs:
                text = "".join(unescape_c_string(s) for s in str_pat.findall(raw))
                if who_tok not in SPEAKER_NAMES or not raw.startswith('"'):
                    if fname != "mission.c":
                        print("WARNING: %s: nobody can read off what say(%s, %s) speaks" % (fname, who_tok, raw))
                    continue
                if text:
                    found.append((SPEAKER_NAMES[who_tok], text, fname))
    return found


def apply_character_color(pcm_f, who):
    """Apply character-specific alien/radio coloration while keeping 100% intelligibility."""
    y = pcm_f.astype(np.float64, copy=True)
    n = len(y)
    rng = np.random.RandomState(3000 + who * 137)
    # Envelope follower for whispered / hissing alien layers.
    env = np.abs(y)
    win = 180
    if n > win:
        env = np.convolve(env, np.ones(win) / win, mode="same")

    if who == 3:
        # RAZOR: fierce hissing alien rasp + aggressive edge!
        noise = rng.uniform(-1.0, 1.0, n)
        hiss = np.zeros_like(y)
        a, b, c = pole_coeffs(3100.0, 1100.0)
        y1 = y2 = 0.0
        for i in range(n):
            v = a * noise[i] + b * y1 + c * y2
            y2, y1 = y1, v
            hiss[i] = v
        # Subtle 42 Hz alien vocal-cord flutter + sibilant hiss riding on speech!
        mod = 1.0 + 0.16 * np.sin(2.0 * math.pi * 42.0 * np.arange(n) / RATE)
        y = np.tanh(y * 1.25) * mod * 0.80 + hiss * env * 1.45
    elif who in (4, 5):
        # SHARD A & SHARD B: one alien voice in two halves (eerie cold metallic twin + whisper delay)
        delay = 220 if who == 4 else 270
        echo = np.zeros_like(y)
        if n > delay:
            echo[delay:] = y[:-delay]
        res = np.zeros_like(y)
        a, b, c = pole_coeffs(1120.0 if who == 4 else 1410.0, 160.0)
        y1 = y2 = 0.0
        for i in range(n):
            v = a * y[i] + b * y1 + c * y2
            y2, y1 = y1, v
            res[i] = v
        y = y * 0.72 + res * 0.22 + echo * 0.22
    elif who == 6:
        # NOCTURNE: eerie almost-singing alien shimmer (crystalline harmonic choir echo)
        d1, d2 = 340, 720
        e1 = np.zeros_like(y)
        e2 = np.zeros_like(y)
        if n > d1:
            e1[d1:] = y[:-d1]
        if n > d2:
            e2[d2:] = y[:-d2]
        shimmer = np.zeros_like(y)
        a, b, c = pole_coeffs(880.0, 75.0)
        y1 = y2 = 0.0
        for i in range(n):
            v = a * y[i] + b * y1 + c * y2
            y2, y1 = y1, v
            shimmer[i] = v
        y = y * 0.72 + shimmer * 0.22 + e1 * 0.20 + e2 * 0.14
    elif who == 7:
        # THE WARDEN: colossal deep bell resonance + eerie delayed whispered high layer!
        bell = np.zeros_like(y)
        for freq, bw, wt in ((196.0, 22.0, 0.30), (392.0, 34.0, 0.22), (587.0, 48.0, 0.16)):
            a, b, c = pole_coeffs(freq, bw)
            y1 = y2 = 0.0
            for i in range(n):
                v = a * y[i] + b * y1 + c * y2
                y2, y1 = y1, v
                bell[i] += v * wt
        # Delayed whispered layer trailing 18 ms behind the voice.
        noise = rng.uniform(-1.0, 1.0, n)
        whisp = np.zeros_like(y)
        a, b, c = pole_coeffs(2450.0, 1200.0)
        y1 = y2 = 0.0
        for i in range(n):
            v = a * noise[i] + b * y1 + c * y2
            y2, y1 = y1, v
            whisp[i] = v
        d = 450
        env_d = np.zeros_like(env)
        if n > d:
            env_d[d:] = env[:-d]
        y = y * 0.68 + bell * 0.44 + whisp * env_d * 1.15
    elif who == 8:
        # RACE ANNOUNCER: bright sky-league stadium PA presence boost around 1.8 kHz.
        res = np.zeros_like(y)
        a, b, c = pole_coeffs(1850.0, 420.0)
        y1 = y2 = 0.0
        for i in range(n):
            v = a * y[i] + b * y1 + c * y2
            y2, y1 = y1, v
            res[i] = v
        y = y * 0.78 + res * 0.30
    peak = np.max(np.abs(y))
    if peak > 1e-6:
        y = y / peak * 0.88
    return np.clip(np.round(y * 32767.0), -32767, 32767).astype(np.int16)


def synthesize_line_pcm(who, text, lex, unknowns):
    """Synthesize one (who, text) line at 25 kHz PCM int16."""
    style_name = SPEAKER_STYLE[who]
    # Replace line breaks with slight natural pause (comma or space).
    spoken = text.replace("\n", ", ")
    # Check lexicon coverage before synthesis.
    for w in re.findall(r"[A-Za-z']+", spoken):
        wl = w.lower().strip("'")
        if wl and wl not in lex:
            unknowns.add(wl)
    frames = speech.speak(spoken, style_name)
    # Use warmer hoarser glottal pulse for gruff/elder/booming voices, crisp pulse for others.
    throat = "OLD" if who in (0, 3, 6, 7) else "CHILD"
    pcm = synth_frames(frames, throat)
    pcm_f = pcm.astype(np.float64) / 32768.0
    full = apply_character_color(pcm_f, who)
    # Decimate 25 kHz -> 12.5 kHz with 3-tap anti-aliasing [0.25, 0.5, 0.25] for crisp radio audio.
    if len(full) >= 4:
        f64 = full.astype(np.float64)
        filt = 0.25 * f64[:-2:2] + 0.5 * f64[1:-1:2] + 0.25 * f64[2::2]
        return np.clip(np.round(filt), -32767, 32767).astype(np.int16)
    return full[::2]


def pack_voice_dat(out_path, entries):
    """Write root/skyforge2/data/voice.dat sorted by ascending uint32 FNV-1a hash."""
    entries = sorted(entries, key=lambda e: e["hash"])
    if len(entries) > RADIO_MAX:
        raise ValueError("Too many radio lines (%d > RADIO_MAX %d)" % (len(entries), RADIO_MAX))
    header_size = 8 + RADIO_MAX * 20
    offset = header_size
    blob = bytearray()
    table = []
    for e in entries:
        adpcm = e["adpcm"]
        table.append((e["hash"], offset, e["samples"], e["speaker"], e["gain"]))
        blob.extend(adpcm)
        offset += len(adpcm)
        pad = (4 - (offset & 3)) & 3
        if pad:
            blob.extend(b"\x00" * pad)
            offset += pad

    with open(out_path, "wb") as f:
        f.write(struct.pack("<ii", RADIO_MAGIC, len(entries)))
        for h, off, smp, spk, gain in table:
            f.write(struct.pack("<Iiiii", h, off, smp, spk, gain))
        for _ in range(RADIO_MAX - len(entries)):
            f.write(struct.pack("<Iiiii", 0, 0, 0, 0, 0))
        f.write(blob)

    total_sec = sum(e["samples"] for e in entries) / float(RADIO_RATE)
    print("voice.dat: %d lines, %.1f s total, %d bytes (%.2f MB)" % (
        len(entries), total_sec, offset, offset / 1048576.0))


def main():
    rebuild = "--rebuild" in sys.argv
    audition_path = None
    if "--audition" in sys.argv:
        idx = sys.argv.index("--audition")
        if idx + 1 < len(sys.argv):
            audition_path = sys.argv[idx + 1]

    lex = speech.load_lexicon()
    lex.update(EXTRA_LEX)
    load_pronounce(lex)
    speech.LEXICON = lex

    os.makedirs(CACHE_DIR, exist_ok=True)

    raw_lines = scan_c_files()
    if "--list" in sys.argv:
        for who, text, src in raw_lines:
            print("%-10s %-16s %s" % (SPEAKER_STYLE[who], src, text.replace("\n", " / ")))
        return
    by_hash = {}
    for who, text, src in raw_lines:
        h = fnv1a_line_hash(who, text)
        if h in by_hash:
            prev_who, prev_text, _ = by_hash[h]
            if prev_who != who or prev_text.replace("\n", " ") != text.replace("\n", " "):
                print("WARNING: FNV-1a hash collision %08x: (%d,%r) vs (%d,%r)" % (
                    h, prev_who, prev_text, who, text))
            continue
        by_hash[h] = (who, text, src)

    entries = []
    rendered_new = 0
    reused = 0
    unknowns = set()

    for h in sorted(by_hash.keys()):
        who, text, src = by_hash[h]
        cache_key = "%s_%08x.adpcm" % (VOICE_CACHE_VER, h)
        cache_file = os.path.join(CACHE_DIR, cache_key)
        if not rebuild and os.path.exists(cache_file):
            with open(cache_file, "rb") as cf:
                hdr = cf.read(8)
                samples, gain = struct.unpack("<ii", hdr)
                adpcm = cf.read()
            reused += 1
        else:
            pcm = synthesize_line_pcm(who, text, lex, unknowns)
            samples = len(pcm)
            gain = 4096
            adpcm = encode_ima_adpcm(pcm)
            with open(cache_file, "wb") as cf:
                cf.write(struct.pack("<ii", samples, gain))
                cf.write(adpcm)
            rendered_new += 1
        entries.append({
            "hash": h,
            "samples": samples,
            "speaker": who,
            "gain": gain,
            "adpcm": adpcm,
            "text": text,
            "src": src,
        })

    if unknowns:
        print("NOTE: %d words not in pronounce.txt/lexicon (add to tools/pronounce.txt if mispronounced): %s" % (
            len(unknowns), " ".join(sorted(unknowns))))
    print("lines.py: %d total lines (%d newly rendered, %d cached)" % (
        len(entries), rendered_new, reused))

    out_dat = os.path.join(ROOT, "data", "voice.dat")
    pack_voice_dat(out_dat, entries)

    if audition_path:
        # Render a showcase of 2 lines per character (18 lines across all 9 characters)
        # directly through the real synth.c radio filter + squelch clicks!
        import subprocess
        listen_bin = os.path.join(ROOT, "build", "host", "listen")
        picked = []
        counts = [0] * 9
        for e in sorted(entries, key=lambda x: (x["speaker"], x["hash"])):
            sp = e["speaker"]
            if counts[sp] < 2:
                counts[sp] += 1
                picked.append(e)
        picked.sort(key=lambda x: (x["speaker"], x["text"]))
        # Find each picked entry's sorted index in voice.dat
        sorted_hashes = [e["hash"] for e in sorted(entries, key=lambda x: x["hash"])]
        orders = ["0.0:room:0", "0.0:music:33", "0.0:layers:1"]
        t = 0.4
        print("\nAudition lineup (%d lines across all 9 characters):" % len(picked))
        for e in picked:
            idx = sorted_hashes.index(e["hash"])
            dur = e["samples"] / float(RADIO_RATE)
            print("  %5.1fs  %-10s  %s" % (t, SPEAKER_STYLE[e["speaker"]], e["text"].replace("\n", " / ")))
            orders.append("%.2f:line_idx:%d" % (t, idx))
            t += dur + 0.65
        cmd = [listen_bin, "-q", audition_path, "%.1f" % (t + 0.5)] + orders
        subprocess.run(cmd, cwd=ROOT, check=True)
        print("Wrote radio audition:", audition_path)


if __name__ == "__main__":
    main()
