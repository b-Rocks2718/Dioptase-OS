"""Offline renderer, loudness meter, and listening harness for SKYFORGE 2 sound.

    python tools/listen.py build                         compile build/host/listen
    python tools/listen.py air OUT.wav                   render air tour
    python tools/listen.py water OUT.wav                 render all 8 water states
    python tools/listen.py piece N SEC OUT.wav [MASK]    render a music piece
    python tools/listen.py villages OUT.wav              render all 8 settlement songs
    python tools/listen.py war_guns OUT.wav              render combat weapons, hits, kills
    python tools/listen.py war_missiles OUT.wav          render missile lock, launch, warning
    python tools/listen.py war_engines OUT.wav           render 8 jet engines & Doppler flybys
    python tools/listen.py war_jingles OUT.wav           render 10 war & race jingles
    python tools/listen.py loudness IN.wav ...           integrated LUFS (BS.1770) and peak dBFS
"""
import math
import os
import subprocess
import sys
import wave

for _name in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ.setdefault(_name, "1")

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SCRATCH = os.path.join(os.environ.get("SKYFORGE_WORK", os.path.join(ROOT, "build")), "listen")
LISTEN = os.path.join(ROOT, "build", "host", "listen")
RATE = 25000

SOURCES = ["mix.c", "synth.c", "tools/host/listen.c"]
HEADERS = ["mix.h", "audio.h", "cover.h"]

PIECE_NAMES = {
    1: "title",
    2: "downs",
    3: "harbour",
    4: "flats",
    5: "rocks",
    6: "last_sea",
    7: "funnels",
    8: "stripes",
    9: "old_land",
    10: "high_sky",
    11: "mouth",
    12: "tower",
    13: "bell",
    14: "queen",
    15: "tin_king",
    16: "morning",
    17: "battle_1",
    18: "battle_2",
    19: "battle_3",
    20: "battle_4",
    21: "race_1",
    22: "race_2",
    23: "race_3",
    24: "race_4",
    25: "long_day",
    26: "war_map",
    27: "hangar",
    28: "briefing",
    29: "leviathan",
}


def build():
    """Compile build/host/listen if older than any source or header."""
    os.makedirs(os.path.dirname(LISTEN), exist_ok=True)
    newest = max(os.path.getmtime(os.path.join(ROOT, s)) for s in SOURCES + HEADERS)
    if os.path.exists(LISTEN) and os.path.getmtime(LISTEN) > newest:
        return
    cmd = [
        "gcc", "-O2", "-g", "-DSKYFORGE_HOST", "-fwrapv", "-fno-strict-aliasing",
        "-Wall", "-Wextra", "-o", LISTEN,
    ] + SOURCES
    subprocess.run(cmd, cwd=ROOT, check=True)


def render(out, seconds, orders):
    """Run build/host/listen with a script file under scratch to render orders."""
    build()
    os.makedirs(SCRATCH, exist_ok=True)
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    script = os.path.join(SCRATCH, "orders.txt")
    with open(script, "w") as f:
        for line in orders:
            f.write(line + "\n")
    subprocess.run([LISTEN, "-q", "-f", script, out, "%g" % seconds], cwd=ROOT, check=True)


def read_wav(path):
    """Read mono 16-bit WAV normalized to -1..1."""
    with wave.open(path, "rb") as w:
        sr = w.getframerate()
        n = w.getnframes()
        raw = w.readframes(n)
    return np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0, sr


def write_wav(path, samples, sr=RATE):
    """Write mono 16-bit WAV from -1..1 float array."""
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    pcm = np.clip(np.round(samples * 32767.0), -32767, 32767).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(sr)
        w.writeframes(pcm.tobytes())


def biquad_filter(x, b0, b1, b2, a1, a2):
    """Direct-form II transposed biquad in numpy blocks."""
    # Exact IIR via simple Python loop on decimated or compiled? Use scipy-free recurrence.
    # For K-weighting on short/medium buffers, FFT frequency-domain exact filter is fast & accurate.
    n = len(x)
    nfft = 1 << (n - 1).bit_length()
    if nfft < n:
        nfft <<= 1
    freqs = np.fft.rfftfreq(nfft, d=1.0)
    z1 = np.exp(-2j * np.pi * freqs)
    z2 = z1 * z1
    H = (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2)
    y = np.fft.irfft(np.fft.rfft(x, nfft) * H, nfft)[:n]
    return y


def k_weight(x, sr=RATE):
    """Approximate ITU-R BS.1770 K-weighting (high-shelf +4 dB at 1.5 kHz + 38 Hz HPF)."""
    # Bilinear high-shelf +4 dB around 1681 Hz
    f0 = 1681.974450955533
    G = 3.999843853973347
    Q = 0.7071752369554196
    K = math.tan(math.pi * f0 / sr)
    Vh = 10.0 ** (G / 20.0)
    Vb = Vh ** 0.4996667741545416
    a0 = 1.0 + K / Q + K * K
    b0 = (Vh + Vb * K / Q + K * K) / a0
    b1 = 2.0 * (K * K - Vh) / a0
    b2 = (Vh - Vb * K / Q + K * K) / a0
    a1 = 2.0 * (K * K - 1.0) / a0
    a2 = (1.0 - K / Q + K * K) / a0
    y = biquad_filter(x, b0, b1, b2, a1, a2)
    # 38.135 Hz high-pass
    f1 = 38.13547087602444
    Q1 = 0.5003270373238773
    K1 = math.tan(math.pi * f1 / sr)
    a0 = 1.0 + K1 / Q1 + K1 * K1
    y = biquad_filter(y, 1.0 / a0, -2.0 / a0, 1.0 / a0,
                      2.0 * (K1 * K1 - 1.0) / a0, (1.0 - K1 / Q1 + K1 * K1) / a0)
    return y


def measure_loudness(path):
    """Return (integrated_LUFS, peak_dBFS, rms_dBFS) for a WAV file."""
    x, sr = read_wav(path)
    peak = float(np.max(np.abs(x))) if len(x) else 0.0
    peak_db = 20.0 * math.log10(peak) if peak > 1e-9 else -120.0
    rms = float(np.sqrt(np.mean(x * x))) if len(x) else 0.0
    rms_db = 20.0 * math.log10(rms) if rms > 1e-9 else -120.0
    # 400 ms gated blocks with 75% overlap (100 ms hop), BS.1770-4
    y = k_weight(x, sr)
    win = int(round(0.4 * sr))
    hop = int(round(0.1 * sr))
    if len(y) < win:
        ms = float(np.mean(y * y))
        lufs = -0.691 + 10.0 * math.log10(ms) if ms > 1e-12 else -120.0
        return lufs, peak_db, rms_db
    blocks = []
    for i in range(0, len(y) - win + 1, hop):
        ms = float(np.mean(y[i:i + win] ** 2))
        if ms > 0:
            l = -0.691 + 10.0 * math.log10(ms)
            if l > -70.0:
                blocks.append(ms)
    if not blocks:
        return -120.0, peak_db, rms_db
    ungated = -0.691 + 10.0 * math.log10(sum(blocks) / len(blocks))
    thresh = 10.0 ** ((ungated - 10.0 + 0.691) / 10.0)
    gated = [m for m in blocks if m >= thresh]
    if not gated:
        gated = blocks
    lufs = -0.691 + 10.0 * math.log10(sum(gated) / len(gated))
    return lufs, peak_db, rms_db


def render_air_demo(out):
    """Showcase all air states over 30 seconds."""
    orders = [
        "0.0:room:0",
        "0.0:air:4500:40:0:0:0",         # steady cruise
        "3.5:air:5200:5:0:0:0",          # low skim: sand hiss at wing tips
        "7.0:air:9500:80:0:0:1",         # steep dive: buffeting
        "10.5:air:6200:60:0:210:0",      # hard bank: ribbon whistle
        "14.0:air:5000:120:210:40:0",    # rising air: warm chord swells
        "18.5:air:4800:160:-210:0:0",    # sinking air: hollow drop
        "22.0:air:6800:90:0:0:2",        # boost air rush
        "24.5:air:5400:90:0:0:4",        # barrel roll
        "26.5:air:4000:2200:0:0:0",      # high altitude: thin silence + far chime
    ]
    render(out, 31.0, orders)


def render_water_demo(out):
    """Showcase all 8 water kinds across 36 seconds."""
    orders = [
        "0.0:room:0",
        "0.0:air:3600:35:0:0:0",
        "0.5:water:1:220:140:0",         # 1 drops
        "4.5:water:2:230:170:-50",       # 2 trickle (left)
        "9.0:water:3:240:220:0",         # 3 rush down channel
        "13.5:water:4:225:140:40",       # 4 lake filling
        "18.0:water:5:235:200:0",        # 5 overflow
        "22.5:water:6:240:220:0",        # 6 waterfall
        "27.0:water:7:110:120:0",        # 7 surf far
        "30.0:water:7:245:210:0",        # 7 surf near
        "34.0:air:3200:-10:0:0:8",
        "34.0:water:8:235:110:0",        # 8 under water: quiet, close, dark
    ]
    render(out, 39.0, orders)


def render_villages_demo(out):
    """Render each of the 8 settlements' 4-bar songs in sequence."""
    orders = ["0.0:room:0", "0.0:air:3800:45:0:0:0"]
    for v in range(8):
        t0 = v * 9.0 + 0.2
        t1 = (v + 1) * 9.0 - 0.5
        orders.append("%.2f:village:%d:235" % (t0, v))
        orders.append("%.2f:village:%d:0" % (t1, v))
    render(out, 73.0, orders)


def render_war_guns_demo(out):
    """Group 1: 12/s our guns, alien plasma by dist, shell hit, armour ping,
    8-step kill chain, blasts near/far, flak, bullet pass, hull hit, low-hull alarm, wall crash."""
    orders = ["0.0:room:0", "0.0:air:5500:80:0:0:0"]
    for i in range(16):
        orders.append("%.3f:shot:46:0:0" % (0.4 + i * 0.083))
    for i in range(6):
        orders.append("%.3f:shot:47:80:0" % (2.2 + i * 0.14))
    for i in range(6):
        orders.append("%.3f:shot:47:320:0" % (3.3 + i * 0.14))
    for i in range(8):
        orders.append("%.3f:shot:48:0:%d" % (4.6 + i * 0.12, i))
    for i in range(4):
        orders.append("%.3f:shot:49:0:0" % (6.0 + i * 0.22))
    for c in range(1, 9):
        orders.append("%.3f:shot:50:40:%d" % (7.2 + (c - 1) * 0.55, c))
    orders += [
        "12.0:shot:51:30:0",
        "12.9:shot:52:30:0",
        "14.1:shot:53:30:0",
        "16.0:shot:51:280:0",
        "16.9:shot:52:280:0",
        "18.0:shot:53:280:0",
        "19.5:shot:54:60:0",
        "19.9:shot:54:90:0",
        "20.4:shot:55:0:0",
        "20.8:shot:55:0:0",
        "21.4:shot:56:0:0",
        "21.9:shot:56:0:0",
        "22.5:engine:0:9000:180:33",
        "25.5:engine:0:9000:180:0",
        "26.5:shot:61:25:0",
    ]
    render(out, 28.0, orders)


def render_war_missiles_demo(out):
    """Group 2: lock closing 1..255 -> locked 256, missile launch, fly-by,
    incoming missile warning accelerating 40..256, reload click, empty cough."""
    orders = ["0.0:room:0", "0.0:air:6000:120:0:0:0"]
    for i in range(12):
        orders.append("%.2f:lock:%d" % (0.5 + i * 0.2, 20 + i * 21))
    orders += [
        "2.9:lock:256",
        "4.1:shot:57:0:0",
        "4.2:lock:0",
        "5.6:shot:58:0:0",
    ]
    for i in range(14):
        orders.append("%.2f:warn:%d" % (6.8 + i * 0.25, 30 + i * 17))
    orders += [
        "10.4:warn:0",
        "10.5:effect:2:230",
        "10.8:shot:58:0:0",
        "12.0:shot:59:0:0",
        "12.8:shot:60:0:0",
        "13.2:shot:60:0:0",
    ]
    render(out, 14.5, orders)


def render_war_engines_demo(out):
    """Group 3: all 8 plane engines (revving), boost roar+whistle, brake, dive,
    roll, lance, race drift, and 4 Doppler flybys."""
    orders = ["0.0:room:0", "0.0:air:5000:120:0:0:0"]
    # Cycle through all 8 planes (1.8 s each, revving from cruise to boost)
    for p in range(8):
        t0 = 0.3 + p * 2.0
        orders.append("%.2f:engine:%d:8500:180:1" % (t0, p))
        orders.append("%.2f:engine:%d:13500:240:1" % (t0 + 0.9, p))
    # Martin boost -> brake -> dive -> roll -> lance -> wing drift
    orders += [
        "16.5:engine:0:9000:180:1",
        "17.5:engine:0:15500:255:3",     # ENG_RUNNING | ENG_BOOST
        "19.3:engine:0:5500:90:5",       # ENG_RUNNING | ENG_BRAKE
        "20.8:engine:0:16500:230:9",     # ENG_RUNNING | ENG_DIVE
        "22.0:engine:0:11000:200:17",    # ENG_RUNNING | ENG_ROLL
        "22.8:engine:0:9500:190:65",     # ENG_RUNNING | ENG_LANCE
        "24.3:engine:5:12500:220:129",   # Kestrel + ENG_DRIFT
        "25.8:engine:0:0:0:0",
    ]
    # Doppler flyby of a Dart approaching at +140 m/s then receding at -140 m/s!
    for i in range(24):
        t = 26.2 + i * 0.12
        # dist: 380 -> 20 -> 380; approach: +14000 -> 0 -> -14000
        dist = int(abs(i - 12) * 30 + 20)
        appr = int((12 - i) * 1150)
        orders.append("%.2f:other:0:2:13000:%d:%d:0" % (t, dist, appr))
    orders.append("29.2:other:0:0:0:500:0:0")
    # Heavy bomber pass + Wasp pass
    for i in range(18):
        t = 29.5 + i * 0.15
        dist = int(abs(i - 9) * 35 + 30)
        appr = int((9 - i) * 900)
        orders.append("%.2f:other:1:3:7500:%d:%d:0" % (t, dist, appr))
    orders.append("32.4:other:1:0:0:500:0:0")
    render(out, 33.0, orders)


def render_war_jingles_demo(out):
    """Render all 10 war & race jingles in sequence."""
    orders = ["0.0:room:0"]
    seq = [
        (0.3, 62), (2.2, 63), (4.4, 64), (7.0, 65), (9.5, 66),
        (11.6, 67), (13.2, 68), (14.0, 68), (14.8, 68), (15.6, 69),
        (17.2, 70), (19.0, 71),
    ]
    for t, sfx in seq:
        orders.append("%.2f:effect:%d:235" % (t, sfx))
    render(out, 21.5, orders)


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(2)
    cmd = sys.argv[1]
    if cmd == "build":
        build()
        print("built", LISTEN)
    elif cmd == "air":
        render_air_demo(sys.argv[2])
        print("air:", measure_loudness(sys.argv[2]))
    elif cmd == "water":
        render_water_demo(sys.argv[2])
        print("water:", measure_loudness(sys.argv[2]))
    elif cmd == "villages":
        render_villages_demo(sys.argv[2])
        print("villages:", measure_loudness(sys.argv[2]))
    elif cmd == "piece":
        pid = int(sys.argv[2])
        sec = float(sys.argv[3])
        out = sys.argv[4]
        mask = int(sys.argv[5]) if len(sys.argv) > 5 else 63
        orders = ["0.0:room:0", "0.0:music:%d" % pid, "0.0:layers:%d" % mask]
        render(out, sec, orders)
        print("piece %d (%s): %.1f LUFS, peak %.1f dBFS" % ((pid, PIECE_NAMES.get(pid, "?")) + measure_loudness(out)[:2]))
    elif cmd == "war_guns":
        render_war_guns_demo(sys.argv[2])
        print("war_guns:", measure_loudness(sys.argv[2]))
    elif cmd == "war_missiles":
        render_war_missiles_demo(sys.argv[2])
        print("war_missiles:", measure_loudness(sys.argv[2]))
    elif cmd == "war_engines":
        render_war_engines_demo(sys.argv[2])
        print("war_engines:", measure_loudness(sys.argv[2]))
    elif cmd == "war_jingles":
        render_war_jingles_demo(sys.argv[2])
        print("war_jingles:", measure_loudness(sys.argv[2]))
    elif cmd == "loudness":
        for p in sys.argv[2:]:
            lufs, pk, rms = measure_loudness(p)
            print("%-42s %6.1f LUFS   peak %5.1f dBFS   rms %5.1f dBFS" % (os.path.basename(p), lufs, pk, rms))
    else:
        print("unknown command:", cmd)
        sys.exit(2)


if __name__ == "__main__":
    main()
