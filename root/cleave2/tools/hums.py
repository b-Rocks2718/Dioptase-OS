"""How the four hum with their mouths shut: one period of the sound each makes,
at three pitches, for voice.dat (struct Hums in score.h).

A hum holds its mouth still, so what it sounds like is a matter of its
pitch alone: the throat's own buzz (voice.c, make_buzz) through three
resonances at half the rate, low and wide for the murmur of an m, scaled by
the length of its throat. (The gap of the nose that voice.c puts into a spoken
m is left out: in a hum it would cancel whichever harmonic falls on it, and the
hum sounded like a flute.) It is computed here once, as a spectrum: every
harmonic of the buzz times what the filters make of its frequency. The
synthesizer then plays the table nearest to a note like any other wave, which
costs a tenth of a throat.

    python3 tools/hums.py        prints the tables' pitches and loudest harmonics
"""
import math
import os

# The machine is shared: numerical libraries get one thread each.
for _name in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ.setdefault(_name, "1")

import numpy as np

WAVE = 1024
TABLES = 3
FS = 12500.0                         # the half rate, at which hums are made
# As in voice.c: the buzz of each throat (open, shut, soft) and the length of
# its throat against IDLE's.
OPEN = [42, 58, 34, 46]
SHUT = [16, 26, 10, 19]
SOFT = [7, 15, 4, 10]
SIZE = [256 / 256, 318 / 256, 280 / 256, 222 / 256]
# Where each one hums: the pitches of its three tables, Hz.
REFS = [(150.0, 225.0, 337.0), (220.0, 330.0, 495.0), (175.0, 262.0, 393.0), (65.0, 98.0, 147.0)]
LEVEL = 9000.0                       # RMS of every table


def buzz(who):
    """One period of a throat's buzz, as voice.c makes it (without its integer
    rounding): a sine arch while the cords open, a deeper and shorter one as they
    shut, rounded off by a triangle `soft` wide, without its mean."""
    o, s, k = WAVE * OPEN[who] // 100, WAVE * SHUT[who] // 100, SOFT[who]
    raw = np.zeros(WAVE)
    i = np.arange(WAVE)
    raw[:o] = np.sin(np.pi * i[:o] / o) * (2 ** 30 / 104000)
    raw[o:o + s] = -np.sin(np.pi / 2 * (i[o:o + s] - o) / s) * (2 ** 30 / 32768)
    kernel = np.array([k + 1 - abs(j) for j in range(-k, k + 1)], float) / (k + 1) ** 2
    out = np.zeros(WAVE)
    for j, w in zip(range(-k, k + 1), kernel):
        out += w * np.roll(raw, -j)
    return out - out.mean()


def pole(f, w, z):
    """The response at z of a resonance as mix_tune sets it: unity for low tones."""
    r = math.exp(-math.pi * w / FS)
    b, c = 2 * r * math.cos(2 * math.pi * f / FS), -r * r
    return (1 - b - c) / (1 - b / z - c / (z * z))


def response(who, f):
    """What the resonances of a humming throat make of a tone of f Hz."""
    z = np.exp(2j * np.pi * f / FS)
    s = SIZE[who]
    h = 1.0
    for formant, width in ((270 * s, 130.0), (1150 * s, 200.0), (2250 * s, 260.0)):
        h = h * pole(formant, width, z)
    return h


def table(who, hz):
    """A period of the hum at hz, with harmonics up to what a note a third
    above can still hold at the half rate."""
    spectrum = np.fft.rfft(buzz(who))
    top = int(6000.0 / (hz * 1.26))
    out = np.zeros(WAVE // 2 + 1, complex)
    for k in range(1, min(top, WAVE // 2) + 1):
        out[k] = spectrum[k] * response(who, k * hz)
    wave = np.fft.irfft(out, WAVE)
    wave *= LEVEL / math.sqrt(np.mean(wave ** 2))
    return np.clip(np.round(wave), -32767, 32767).astype(int)


def semitones256(hz):
    """A frequency as a note number in 1/256 semitones, as synth.c counts pitch."""
    return int(round((69 + 12 * math.log2(hz / 440.0)) * 256))


def all_tables():
    """(pitches, waves): 16 ints and 12 * WAVE ints, in the order of struct Hums."""
    pitches = [0] * 16
    waves = []
    for who in range(4):
        for k, hz in enumerate(REFS[who]):
            pitches[who * TABLES + k] = semitones256(hz)
            waves.append(table(who, hz))
    return pitches, np.concatenate(waves)


if __name__ == "__main__":
    for who in range(4):
        for hz in REFS[who]:
            t = table(who, hz)
            spec = np.abs(np.fft.rfft(t))[1:16]
            print("throat %d at %5.0f Hz: peak %5d, harmonics %s" % (who, hz, np.max(np.abs(t)), " ".join("%3.0f" % (20 * math.log10(x / spec.max() + 1e-9)) for x in spec)))
