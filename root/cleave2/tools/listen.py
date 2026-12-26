"""Hear the sound of the game on the development machine, in the only ways
open to a program: as WAV files, as pictures of their spectra, and as numbers.

    python3 tools/listen.py build                  build build/host/listen
    python3 tools/listen.py lines DIR [WHO]         every line of the script (of one speaker) as DIR/line_N.wav
    python3 tools/listen.py piece N SECONDS OUT.wav [MASK [ROOM]]
    python3 tools/listen.py minutes DIR             a minute of every piece (the song whole), as DIR/NN_name.wav
    python3 tools/listen.py effects OUT.wav         every effect in turn, at every size of the steps
    python3 tools/listen.py picture IN.wav OUT.png [FROM TO]   spectrogram, 0..6 kHz, seconds FROM..TO
    python3 tools/listen.py loudness IN.wav ...     integrated loudness (LUFS after ITU-R BS.1770, mono) and peak
    python3 tools/listen.py chords IN.wav BEAT_MS [OFFSET_MS]  the strongest pitch classes in every beat

The WAVs come from build/host/listen, which runs synth.c, voice.c and the C
twins of mix.s; build it again after changing any of them. Run this in
root/cleave2. Needs numpy and Pillow.
"""
import math
import os
import subprocess
import sys
import wave

# The machine is shared: numerical libraries get one thread each.
for _name in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ.setdefault(_name, "1")

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
LISTEN = os.path.join(ROOT, "build", "host", "listen")
RATE = 25000
SOURCES = ["fx.c", "tables.c", "synth.c", "voice.c", "mix.c", "tools/host/mix_ref.c", "tools/host/plat_host.c", "tools/host/listen.c"]
NAMES = {1: "title", 2: "prologue", 3: "hub", 4: "hotel", 5: "wheel", 6: "station", 7: "bridge", 8: "kernel",
         9: "climax_yield", 10: "climax_spin", 11: "climax_halt", 12: "desk", 13: "song", 14: "after"}
# The room each piece is heard in.
ROOMS = {1: 0, 2: 0, 3: 6, 4: 1, 5: 2, 6: 3, 7: 6, 8: 5, 9: 1, 10: 2, 11: 4, 12: 5, 13: 5, 14: 0}
# How the layers come in during the minute that `minutes` renders: the piece
# begins with its own, then the others join, as when the player gets further.
# SPIN's climax gets the CUE_HUSH that the game gives at its stop.
GROWING = {
    1: ["30:layers:3"],
    2: ["12:layers:7", "24:layers:15", "36:layers:31"],
    3: ["8:layers:3", "16:layers:7", "24:layers:15", "32:layers:31", "40:layers:63", "48:layers:127", "54:layers:255"],
    4: ["15:layers:7", "28:layers:15", "40:layers:31"],
    5: ["15:layers:7", "28:layers:15", "40:layers:31"],
    6: ["20:layers:7", "35:layers:15", "45:layers:31"],
    7: ["0.2:layers:9", "30:layers:6"],
    8: ["20:layers:3", "40:layers:7"],
    10: ["8:effect:34:255:0"],
}


def build():
    """Compile build/host/listen if it is older than any of its sources."""
    os.makedirs(os.path.dirname(LISTEN), exist_ok=True)
    newest = max(os.path.getmtime(os.path.join(ROOT, s)) for s in SOURCES + ["synth.h", "voice.h", "mix.h", "score.h", "audio.h"])
    if os.path.exists(LISTEN) and os.path.getmtime(LISTEN) > newest:
        return
    subprocess.run([os.path.join(HERE, "host", "build.sh"), LISTEN] + SOURCES, cwd=ROOT, check=True)


def render(out, seconds, orders):
    """Play orders ("T:what:args") for seconds into out."""
    build()
    subprocess.run([LISTEN, "-q", out, "%g" % seconds] + orders, cwd=ROOT, check=True)


def read(path):
    """A WAV file's samples as floats of -1..1."""
    with wave.open(path) as w:
        return np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(np.float64) / 32768.0


def biquad(x, b, a):
    """A second-order filter, direct form."""
    y = np.zeros_like(x)
    x1 = x2 = y1 = y2 = 0.0
    b0, b1, b2 = b
    _, a1, a2 = a
    for i in range(len(x)):
        v = b0 * x[i] + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, x[i], y1, v
        y[i] = v
    return y


def k_weight_np(x, rate=RATE):
    """The K weighting of BS.1770: a shelf that lifts the treble by 4 dB and a
    high pass at 38 Hz, made for this rate by the bilinear transform."""
    # Stage 1: high shelf, +4 dB above about 1.5 kHz.
    f0, g, q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    k = math.tan(math.pi * f0 / rate)
    vh = 10 ** (g / 20)
    vb = vh ** 0.4996667741545416
    a0 = 1 + k / q + k * k
    b = ((vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0)
    a = (1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0)
    y = lfilter(b, a, x)
    # Stage 2: high pass at 38 Hz.
    f0, q = 38.13547087602444, 0.5003270373238773
    k = math.tan(math.pi * f0 / rate)
    a0 = 1 + k / q + k * k
    b = (1.0, -2.0, 1.0)
    a = (1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0)
    return lfilter(b, a, y)


def lfilter(b, a, x):
    """A biquad over a whole signal, in blocks so that numpy does the work."""
    try:
        import scipy.signal
        return scipy.signal.lfilter(b, a, x)
    except ImportError:
        return biquad(x, b, a)


def loudness(x, rate=RATE):
    """Integrated loudness in LUFS with the gates of BS.1770-4, and the peak in dBFS."""
    y = k_weight_np(x, rate)
    block, step = int(0.4 * rate), int(0.1 * rate)
    powers = np.array([np.mean(y[i:i + block] ** 2) for i in range(0, len(y) - block + 1, step)])
    if not len(powers):
        return -99.0, -99.0
    lk = -0.691 + 10 * np.log10(powers + 1e-20)
    gated = powers[lk > -70]
    if not len(gated):
        return -99.0, 20 * math.log10(np.max(np.abs(x)) + 1e-9)
    rel = -0.691 + 10 * math.log10(np.mean(gated)) - 10
    final = gated[(-0.691 + 10 * np.log10(gated)) > rel]
    return -0.691 + 10 * math.log10(np.mean(final)), 20 * math.log10(np.max(np.abs(x)) + 1e-9)


def picture(src, out, a=0.0, b=None, top=6000):
    """A spectrogram: time to the right, frequency up to `top` Hz on a scale
    that gives the low notes room, loudness as brightness over 70 dB."""
    from PIL import Image
    x = read(src)
    x = x[int(a * RATE):int(b * RATE) if b else None]
    n, hop = 2048, 125
    win = np.hanning(n)
    frames = [np.abs(np.fft.rfft(x[i:i + n] * win)) for i in range(0, max(len(x) - n, 1), hop)]
    s = 20 * np.log10(np.array(frames).T + 1e-9)
    s -= s.max()
    freqs = np.fft.rfftfreq(n, 1 / RATE)
    rows = 400
    # Rows spaced by a mel-like scale from 40 Hz to top.
    mel = lambda f: 2595 * np.log10(1 + f / 700)
    wanted = 700 * (10 ** (np.linspace(mel(40), mel(top), rows) / 2595) - 1)
    idx = np.searchsorted(freqs, wanted).clip(0, len(freqs) - 1)
    img = s[idx][::-1]
    img = np.clip((img + 70) / 70 * 255, 0, 255).astype(np.uint8)
    Image.fromarray(img).resize((min(img.shape[1], 2400), rows)).save(out)


PCS = ["C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"]


def chords(src, beat_ms, offset_ms=0.0):
    """The three strongest pitch classes in each beat, from a spectrum folded
    into one octave: what really sounds, whatever the score meant."""
    x = read(src)
    n = 8192
    beat = int(beat_ms * RATE / 1000)
    t = int(offset_ms * RATE / 1000)
    out = []
    freqs = np.fft.rfftfreq(n, 1 / RATE)
    keep = (freqs > 60) & (freqs < 2500)
    pcs = (np.round(12 * np.log2(freqs[keep] / 440.0)) + 69).astype(int) % 12
    while t + beat <= len(x):
        seg = x[t:t + beat]
        spec = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), n))[keep] ** 2
        chroma = np.bincount(pcs, spec, 12)
        top = np.argsort(chroma)[::-1][:3]
        out.append(" ".join(PCS[i] for i in sorted(top, key=lambda i: -chroma[i])))
        t += beat
    return out


def main():
    """Do what the command line asks (see the top of this file)."""
    a = sys.argv[1:]
    if not a or a[0] not in ("build", "lines", "piece", "minutes", "effects", "picture", "loudness", "chords"):
        sys.exit(__doc__)
    what = a[0]
    if what == "build":
        build()
    elif what == "lines":
        import script
        os.makedirs(a[1], exist_ok=True)
        import struct
        data = open(os.path.join(ROOT, "data", "voice.dat"), "rb").read()
        for i, line in enumerate(script.all_lines()):
            if len(a) > 2 and line.who != a[2]:
                continue
            frames = struct.unpack_from("<iiii", data, 16 + 16 * i)[1]
            render(os.path.join(a[1], "line_%03d.wav" % i), frames * 0.008 + 1.0, ["0:say:%d" % i])
    elif what == "piece":
        n, seconds, out = int(a[1]), float(a[2]), a[3]
        orders = ["0:room:%d" % (int(a[5]) if len(a) > 5 else ROOMS.get(n, 0)), "0:music:%d" % n]
        if len(a) > 4:
            orders.append("0:layers:%d" % int(a[4], 0))
        render(out, seconds, orders)
    elif what == "minutes":
        os.makedirs(a[1], exist_ok=True)
        for n, name in NAMES.items():
            seconds = 150 if n == 13 else 60
            render(os.path.join(a[1], "%02d_%s.wav" % (n, name)), seconds, ["0:room:%d" % ROOMS[n], "0:music:%d" % n] + GROWING.get(n, []))
    elif what == "effects":
        orders = []
        t = 0.5
        for cue in list(range(1, 36)) + list(range(40, 61)):
            for size in ((-2, 0, 2) if cue in (1, 2, 3, 11, 12, 13, 14) else (0,)):
                orders.append("%g:effect:%d:255:%d" % (t, cue, size))
                t += 2.5 if size == 2 else 1.6
        render(a[1], t + 2, orders)
    elif what == "picture":
        picture(a[1], a[2], float(a[3]) if len(a) > 3 else 0.0, float(a[4]) if len(a) > 4 else None)
    elif what == "loudness":
        for path in a[1:]:
            lufs, peak = loudness(read(path))
            print("%-40s %6.1f LUFS  peak %5.1f dBFS" % (os.path.basename(path), lufs, peak))
    elif what == "chords":
        for i, c in enumerate(chords(a[1], float(a[2]), float(a[3]) if len(a) > 3 else 0.0)):
            print("%3d.%d %s" % (i // 3 + 1, i % 3 + 1, c))


if __name__ == "__main__":
    main()
