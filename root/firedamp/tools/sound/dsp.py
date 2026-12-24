"""Synthesis by numbers: the primitives FIREDAMP's instruments, effects and
loops are made of (instruments.py, effects.py, textures.py).

Everything is a numpy array of floats at RATE samples a second unless a
function says otherwise. Sounds that are held loop: their steady part is made
of components whose frequencies are whole multiples of 1/L for a loop of L
seconds, so that it repeats after exactly L seconds and the loop has no seam
(grid, partials, periodic_noise).
"""
import numpy as np

RATE = 12500                         # of the mixer, and of most recordings
TAU = 2 * np.pi


def hz(note):
    """Frequency of a MIDI note (60 is middle C)."""
    return 440.0 * 2 ** ((note - 69) / 12.0)


def note_of(f):
    """The MIDI note (a float) of frequency f."""
    return 69 + 12 * np.log2(f / 440.0)


def grid(f, loop):
    """The frequency nearest f that goes round a whole number of times in loop
    seconds."""
    return max(1, round(f * loop)) / loop


def seconds(n, rate=RATE):
    """The time of each of n samples."""
    return np.arange(n) / float(rate)


def partials(n, freqs, amps, phases=None, rate=RATE):
    """A sum of sines. amps[k] is a number or an envelope of n values."""
    t = seconds(n, rate)
    out = np.zeros(n)
    for k, f in enumerate(freqs):
        if f <= 0 or f >= rate / 2 * 0.98:
            continue
        ph = 0.0 if phases is None else phases[k]
        out += np.asarray(amps[k]) * np.sin(TAU * f * t + ph)
    return out


def periodic_noise(n, shape, rng, rate=RATE):
    """Noise that repeats after n samples, with the magnitude shape(f) at
    frequency f; scaled to an rms of 1."""
    f = np.arange(n // 2 + 1) * rate / float(n)
    mag = shape(f)
    spec = mag * np.exp(1j * rng.uniform(0, TAU, len(f)))
    spec[0] = 0
    x = np.fft.irfft(spec, n)
    r = np.sqrt(np.mean(x * x))
    return x / r if r > 0 else x


def noise(n, rng):
    """n samples of white noise."""
    return rng.standard_normal(n)


def filtered(x, response, rate=RATE):
    """x through a filter of magnitude response(f) and no phase, with room
    behind it so that nothing wraps round."""
    n = len(x)
    m = 1 << int(np.ceil(np.log2(max(n, 2) * 2)))
    spec = np.fft.rfft(x, m)
    f = np.arange(len(spec)) * rate / float(m)
    return np.fft.irfft(spec * response(f), m)[:n]


def peak(f, centre, width, gain=1.0):
    """A resonance of the given centre and width (Hz), as a function of f."""
    return gain / (1.0 + ((f - centre) / (width / 2.0)) ** 2)


def lowpass(f, corner, order=2):
    """Magnitude of a Butterworth low-pass of `order` at frequencies f."""
    return 1.0 / np.sqrt(1.0 + (f / corner) ** (2 * order))


def highpass(f, corner, order=2):
    """Magnitude of a Butterworth high-pass of `order` at frequencies f."""
    f = np.maximum(f, 1e-6)
    return 1.0 / np.sqrt(1.0 + (corner / f) ** (2 * order))


def band(f, low, high, order=2):
    """Magnitude of a band-pass from `low` to `high` Hz."""
    return highpass(f, low, order) * lowpass(f, high, order)


def decay(n, t60, rate=RATE):
    """Falls by 60 dB in t60 seconds."""
    return 10 ** (-3.0 * seconds(n, rate) / t60)


def ramp(n, a, b):
    """n values in a straight line from a to b."""
    return np.linspace(a, b, n) if n > 0 else np.zeros(0)


def fade(x, inn=0.0, out=0.0, rate=RATE):
    """Fade in and out over inn and out seconds (raised cosine)."""
    x = np.array(x, float)
    a = int(inn * rate)
    b = int(out * rate)
    if a > 0:
        x[:a] *= 0.5 - 0.5 * np.cos(np.pi * np.arange(a) / a)
    if b > 0:
        x[len(x) - b:] *= 0.5 + 0.5 * np.cos(np.pi * np.arange(b) / b)
    return x


def envelope(n, points, rate=RATE):
    """A curve through (seconds, value) points, straight between them."""
    t = seconds(n, rate)
    xs = [p[0] for p in points]
    ys = [p[1] for p in points]
    return np.interp(t, xs, ys)


def chirp(n, f0, f1, curve=1.0, rate=RATE):
    """A sine whose frequency goes from f0 to f1 (f1 reached at the end)."""
    x = np.linspace(0, 1, n) ** curve
    f = f0 * (f1 / f0) ** x if f0 > 0 and f1 > 0 else f0 + (f1 - f0) * x
    return np.sin(TAU * np.cumsum(f) / rate)


def follow(x, ms, rate=RATE):
    """How loud x is, smoothed over ms."""
    k = max(1, int(ms * rate / 1000))
    a = np.abs(x)
    c = np.cumsum(np.insert(a, 0, 0))
    out = np.empty_like(a)
    out[k:] = (c[k + 1:] - c[1:-k]) / k
    out[:k] = c[1:k + 1] / np.arange(1, k + 1)
    return out


def resample(x, ratio):
    """x played ratio times as fast (linear interpolation)."""
    n = int(len(x) / ratio)
    pos = np.arange(n) * ratio
    return np.interp(pos, np.arange(len(x)), x)


def clicks(n, rate_per_s, rng, sr=RATE, loud=(0.3, 1.0), cyclic=True):
    """Positions and loudness of random events, for crackle, drips and grains."""
    count = rng.poisson(rate_per_s * n / sr)
    at = rng.integers(0, n, count)
    amp = rng.uniform(loud[0], loud[1], count) ** 2
    return at, amp


def place(n, at, amp, grain, cyclic=True):
    """Lay copies of grain (or of grain(i), a function) at positions, wrapping
    round the end when cyclic, so that the result loops without a seam."""
    out = np.zeros(n)
    for i, (a, g) in enumerate(zip(at, amp)):
        s = grain(i) if callable(grain) else grain
        m = len(s)
        if cyclic:
            idx = (a + np.arange(m)) % n
            np.add.at(out, idx, g * s)
        else:
            e = min(n, a + m)
            out[a:e] += g * s[:e - a]
    return out


def rms(x):
    """Root mean square of x, 0 for nothing."""
    return float(np.sqrt(np.mean(np.square(x)))) if len(x) else 0.0


def normal(x, top=1.0):
    """x scaled so that its peak is `top`."""
    p = np.max(np.abs(x)) if len(x) else 0
    return x * (top / p) if p > 0 else x
