"""FIREDAMP's effects, the SFX_ of sound.h and the CRACKLE before Marl speaks,
made from numbers (dsp.py).

Every effect is a few recordings that are alike; each time one of them is
chosen at random and played a little higher or lower and louder or softer
(Effect.spread and wobble), so that what is heard a thousand times, steps and
spits, is never twice the same. Recordings are made at the mixer's 12.5 kHz,
except SFX_WARN, which is made at the device's 25 kHz and sounds above
everything with the treble nothing else has.

How each is meant to be told apart by ear is in its docstring. The hues of
fire (cell.h) are all short dark noise, a knock and a lick of flame, and
each has a trace of its own, in the spit and again in the hit: orange a
coal's pops, green (copper) a faint crackle, crimson tar's wet second slap,
yellow a rough chuff, violet a soft breath, white a tearing rip, pale blue a
crunch of frost, deep blue a low whump. (The section on them says why.)
"""
import numpy as np

from bank import (CRACKLE, EFFECT_BIG, EFFECT_CLEAR, EFFECT_CROWD, EFFECT_READY, EFFECT_STAY, EFFECT_STEEP, EFFECT_WARN,
                  SFXS, Effect, Recording)
from dsp import RATE, TAU, band, filtered, highpass, hz, lowpass, peak, seconds

FULL_RATE = 25000


# ---- Means ------------------------------------------------------------------


def shot(name, x, rate=RATE):
    """A recording that plays once: it ends in 3 ms of fade, then silence. A
    tail that stays 54 dB under its peak is cut off first: eight bits hold
    nothing there (bank.py's eight_bits), and over half of what synth_ready
    reads from the disk before the sound can begin was such tails."""
    x = np.array(x, float)
    loud = np.where(np.abs(x) > np.max(np.abs(x)) * 10 ** (-54 / 20))[0]
    if len(loud):
        x = x[:min(len(x), loud[-1] + 1 + int(0.003 * rate))]
    k = min(len(x), int(0.003 * rate))
    x[len(x) - k:] *= np.linspace(1.0, 0.0, k)
    k = min(len(x), int(0.0005 * rate) + 1)
    x[:k] *= np.linspace(0.0, 1.0, k)
    return Recording(name, np.concatenate([x, np.zeros(2)]), rate)


def ad(n, attack, fall, rate=RATE):
    """Up in `attack` seconds, then down by 60 dB in `fall` seconds."""
    t = seconds(n, rate)
    up = np.clip(t / max(attack, 1e-4), 0.0, 1.0)
    return up * up * 10 ** (-3.0 * np.maximum(t - attack, 0.0) / fall)


def hiss(n, rng, low, high, rate=RATE, order=2):
    """Noise between two frequencies, its loudest sample at 1."""
    x = filtered(rng.standard_normal(n), lambda f: band(f, low, high, order), rate)
    return x / (np.max(np.abs(x)) + 1e-12)


def shaped(n, rng, response, rate=RATE):
    """Noise of any colour, its loudest sample at 1."""
    x = filtered(rng.standard_normal(n), response, rate)
    return x / (np.max(np.abs(x)) + 1e-12)


def glide_sine(n, f0, f1, time, rate=RATE, phase=0.0):
    """A sine that slides from f0 to f1 over `time` seconds (exponentially)
    and stays there."""
    t = seconds(n, rate)
    f = f1 + (f0 - f1) * np.exp(-t / max(time, 1e-4))
    return np.sin(TAU * np.cumsum(f) / rate + phase)


def ring(n, modes, rng, rate=RATE):
    """Modes (Hz, loudness, seconds to fall 60 dB) struck together."""
    t = seconds(n, rate)
    x = np.zeros(n)
    for f, a, t60 in modes:
        if 20 < f < rate * 0.45:
            x += a * np.sin(TAU * f * t + rng.uniform(0, TAU)) * 10 ** (-3.0 * t / t60)
    return x


def click(rng, low=2000, high=5000, ms=1.5, rate=RATE):
    """One tick of something small and hard."""
    m = max(8, int(rate * ms * 5 / 1000))
    x = filtered(rng.standard_normal(m), lambda f: band(f, low, high), rate)
    return x * np.exp(-seconds(m, rate) / (ms / 1000.0)) / (np.max(np.abs(x)) + 1e-12)


def scatter(n, times, louds, grain, rate=RATE):
    """Copies of grain(i) laid at the given seconds with the given loudness."""
    out = np.zeros(n)
    for i, (t, a) in enumerate(zip(times, louds)):
        g = grain(i)
        s = int(t * rate)
        if s >= n:
            continue
        e = min(n, s + len(g))
        out[s:e] += a * g[:e - s]
    return out


def buzz(n, f, formants, rate=RATE, rough=0.0, rng=None, top=4500):
    """A voiced sound: pulses at f (a number or n values) through formants
    (centre, width, gain); rough jitters the pulses."""
    f = np.full(n, float(f)) if np.isscalar(f) else np.asarray(f, float)
    if rough and rng is not None:
        jitter = filtered(rng.standard_normal(n), lambda q: lowpass(q, 40), rate)
        f = f * (1 + rough * jitter / (np.max(np.abs(jitter)) + 1e-12))
    phase = np.cumsum(f) / rate
    x = np.zeros(n)
    k = 1
    fmax = float(np.max(f))
    while k * fmax < top and k < 80:
        fk = k * f
        amp = sum(peak(fk, c, w, g) for c, w, g in formants) + 0.03
        x += amp * np.sin(TAU * k * phase) / k ** 0.3 * (fk < top)
        k += 1
    return x / (np.max(np.abs(x)) + 1e-12)


def crackle(n, per_second, rng, low=1500, high=5200, rate=RATE, size=(0.3, 1.0), ms=(0.4, 1.6)):
    """Sparks: clicks at random, of random size and sharpness."""
    count = max(1, rng.poisson(per_second * n / rate))
    times = rng.uniform(0, n / rate, count)
    louds = rng.uniform(size[0], size[1], count) ** 2
    return scatter(n, times, louds, lambda i: click(rng, low, high, rng.uniform(*ms), rate), rate)


def mix(*parts):
    """Sounds of different lengths laid over each other from their beginning."""
    n = max(len(p) for p in parts)
    out = np.zeros(n)
    for p in parts:
        out[:len(p)] += p
    return out


def at(x, seconds_in, n=None, rate=RATE):
    """x, begun later by some seconds (and cut or padded to n)."""
    s = int(seconds_in * rate)
    out = np.zeros(max(n or 0, s + len(x)))
    out[s:s + len(x)] = x
    return out[:n] if n else out


def envelope_pts(n, points, rate=RATE):
    """A curve through (seconds, value) points, straight between them."""
    t = seconds(n, rate)
    return np.interp(t, [p[0] for p in points], [p[1] for p in points])


def length(seconds_long, rate=RATE):
    """Samples in `seconds_long` at `rate`."""
    return int(round(seconds_long * rate))


def variants(name, count, make, seed, rate=RATE):
    """count recordings of make(rng, i), each from its own random numbers."""
    return [shot("%s %d" % (name, i), make(np.random.default_rng(seed * 101 + i), i), rate) for i in range(count)]


def short_loudness(x, rate=RATE):
    """How loud a recording sounds at its loudest moment once its peak is at
    full scale, as the bank puts it: the mean power of its loudest 100 ms,
    weighed roughly as the ear weighs (less below 100 Hz, a little more above
    1.5 kHz), in dB."""
    x = np.asarray(x, float) / (np.max(np.abs(x)) + 1e-12)
    y = filtered(x, lambda f: highpass(f, 100, 2) * (1 + 0.6 * highpass(f, 1500, 2)), rate)
    w = int(0.1 * rate)
    p = np.convolve(y * y, np.ones(w) / w, "valid") if len(y) > w else np.array([np.mean(y * y)])
    return 10 * np.log10(np.max(p) + 1e-12)


def chosen(name, count, make, seed, rate=RATE, pool=3):
    """count recordings of make(rng, i), chosen among pool times as many as
    those nearest the middle of them in short_loudness. The bank brings each
    recording's peak to full scale, so a take that is sharper than the
    others would sound softer: of five spits made at random, one was 6 dB
    below another."""
    made = []
    for j in range(count * pool):
        x = make(np.random.default_rng(seed * 101 + j), j % count)
        made.append((short_loudness(x, rate), j, x))
    middle = np.median([m[0] for m in made])
    best = sorted(sorted(made, key=lambda m: abs(m[0] - middle))[:count], key=lambda m: m[1])
    return [shot("%s %d" % (name, k), x, rate) for k, (_, _, x) in enumerate(best)]


def swept(n, rng, centre, q=0.8, low=150.0, rate=RATE, hop=256):
    """Noise through a resonance that moves: centre(t) Hz at time t, as wide
    as q times its centre; its loudest sample at 1."""
    t = seconds(n, rate)
    noise = rng.standard_normal(n + 2 * hop)
    x = np.zeros(n)
    for s in range(0, n, hop):
        c = float(centre(t[s]))
        seg = filtered(noise[s:s + 2 * hop], lambda f: peak(f, c, c * q) * highpass(f, low), rate)
        e = min(n, s + len(seg))
        x[s:e] += (seg * np.hanning(len(seg)))[:e - s]
    return x / (np.max(np.abs(x)) + 1e-12)


def flicker(n, rng, low=20.0, high=70.0, depth=0.5):
    """The unsteady loudness of a flame, between 1 - depth and 1."""
    m = np.abs(shaped(n, rng, lambda f: band(f, low, high)))
    return 1.0 - depth + depth * m / (np.max(m) + 1e-12)


def body(n, f0, f1, time, fall, attack=0.002):
    """The thump of something with weight: a sine that drops from f0 to f1
    (most of the way in `time` s) and falls 60 dB in `fall` s."""
    return glide_sine(n, f0, f1, time) * ad(n, attack, fall)


def launch(rng, n, f0=190.0, f1=95.0, weight=0.7, low=350, high=2600):
    """The hero spits: a puff of the mouth, "pt", and the push behind it."""
    return hiss(n, rng, low, high) * ad(n, 0.0015, 0.035) + weight * body(n, f0, f1, 0.02, 0.07)


def impact(rng, n, f0=130.0, f1=50.0, weight=1.0, fall=0.2):
    """A shot strikes: the thud of it, and the knock of what it struck."""
    knock = hiss(n, rng, 120, 1500) * ad(n, 0.0008, 0.03)
    return weight * body(n, f0, f1, 0.025, fall) + 0.7 * knock


def flare(rng, n, f0=2600.0, f1=380.0, time=0.25, fall=0.35, depth=0.5):
    """Fire flares up where it struck and sinks back: a rush of flame whose
    treble dies first."""
    t = seconds(n)
    x = swept(n, rng, lambda s: f0 * (f1 / f0) ** min(s / time, 1.0), 1.1, 90.0)
    return x * ad(n, 0.006, fall) * flicker(n, rng, 15, 60, depth)


# ---- The hues of fire -------------------------------------------------------
#
# Spits and hits come many times a second in a fight, so they are short, dry
# and dark, and no two alike: noise, and nothing tuned or swept. (The tuned
# thumps, bells and rings of the first pass were heard in play as bongos,
# marimbas and rubber ducks, four to eight a second; then the band of noise
# that swept down after a spit, the sharp bursts of a hit and copper's thick
# ticks were heard as laser chirps and dart clicks.) A hit is fire striking
# wet leather or stone: a dull knock, the weight behind it as low noise
# without a note, what was struck answering in the low middle, where small
# speakers still give it, and a lick of flame that flickers up and is gone.
# A spit is the mouth's puff and the shot flying off: dark air whose top
# sinks. Each hue adds a trace of its own, small beside those: orange a
# coal's pops, green (copper) a few faint crackles as of electricity, far
# enough apart not to buzz, crimson tar's wet second slap, yellow a rough
# chuff, violet a soft breath, white a tearing rip, pale blue a crunch of
# frost, deep blue a low whump.


def slap(rng, n, dark, bursts=(2, 4), gap=(0.0015, 0.005), ms=(0.7, 2.2), low=160.0, spread=0.25):
    """The strike itself: two to four bursts of noise a few ms apart, each
    duller than the one before, below some `dark` Hz (give or take
    `spread`); its loudest sample at 1."""
    count = int(rng.integers(bursts[0], bursts[1] + 1))
    times = np.cumsum([0.0] + list(rng.uniform(gap[0], gap[1], count - 1)))
    louds = [1.0] + list(rng.uniform(0.35, 0.8, count - 1) * np.linspace(1.0, 0.6, max(count - 1, 1))[:count - 1])
    x = scatter(n, times, louds,
                lambda k: click(rng, low, dark * rng.uniform(1 - spread, 1 + spread) * 0.85 ** k, rng.uniform(*ms)))
    return x / (np.max(np.abs(x)) + 1e-12)


def knock(rng, n, dark, low=140.0):
    """The strike of a hue: one or two dull bursts, longer than a slap's and
    so heard as a knock, not a tick."""
    return slap(rng, n, dark, bursts=(1, 2), gap=(0.002, 0.006), ms=(1.6, 3.4), low=low, spread=0.2)


def thud(rng, n, top=220.0, fall=0.07, attack=0.0008):
    """Weight without a note: noise below `top` Hz that strikes and is gone
    within `fall` s; its loudest sample at 1."""
    x = hiss(n, rng, 45, top) * ad(n, attack, fall)
    return x / (np.max(np.abs(x)) + 1e-12)


def thock(rng, n, low=150.0, high=750.0, fall=0.05):
    """What was struck answers: a short knock of noise in the low middle;
    its loudest sample at 1."""
    x = hiss(n, rng, low, high) * ad(n, 0.0015, fall)
    return x / (np.max(np.abs(x)) + 1e-12)


def lick(rng, n, low=300.0, high=1500.0, attack=0.012, fall=0.25, depth=0.5):
    """The flame swells up where it struck and is gone: dark rushing noise
    that wavers as a flame does, slowly (faster, it was a rattle)."""
    return hiss(n, rng, low, high) * ad(n, attack, fall) * flicker(n, rng, 8, 30, depth)


def sizzle(rng, n, start=0.015, fall=0.15):
    """What the fire does to what it struck: a faint hiss that comes a little
    after the blow and dies, with a crackle or two in it."""
    m = n - int(start * RATE)
    x = hiss(m, rng, 1500, 3500) * ad(m, 0.01, fall) * flicker(m, rng, 10, 40, 0.6)
    x += 0.5 * crackles(rng, m, 0.0, fall * 0.6, 2, 1300.0, 3000.0, (0.5, 1.0))
    return at(x, start, n)


def strike(rng, n, dark, weight=0.8, flame=0.7, fall=0.08, tail=0.25, top=260.0, burn=0.08):
    """What every hit has: the knock, the weight behind it, what was struck
    answering, a lick of flame and a trace of sizzle, each a little
    different every time. (Without the lick and the sizzle large enough, the
    hits were heard as damped pops, not as fire.)"""
    return knock(rng, n, dark) + weight * thud(rng, n, top * rng.uniform(0.8, 1.25), fall * rng.uniform(0.8, 1.2)) \
        + 0.5 * thock(rng, n, 150 * rng.uniform(0.85, 1.2), 750 * rng.uniform(0.8, 1.25), 0.05 * rng.uniform(0.8, 1.3)) \
        + flame * lick(rng, n, 300 * rng.uniform(0.85, 1.15), 1500 * rng.uniform(0.85, 1.2), fall=tail * rng.uniform(0.75, 1.3)) \
        + burn * sizzle(rng, n, rng.uniform(0.01, 0.025), 0.15 * rng.uniform(0.8, 1.3))


def crackles(rng, n, start, stop, count, low=1100.0, high=2800.0, loud=(0.08, 0.16)):
    """A few faint crackles as of electricity, strewn between `start` and
    `stop` s. (Ticks 1.5 to 4 ms apart, as copper had, made a buzz.)"""
    times = start + (stop - start) * np.sort(rng.random(count))
    return scatter(n, times, rng.uniform(loud[0], loud[1], count), lambda k: click(rng, low, high, rng.uniform(0.3, 0.6)))


def frost(rng, n, start, stop, count, loud=(0.1, 0.3)):
    """A crunch of frost: tiny dry ticks thick at first, between `start` and
    `stop` s."""
    times = start + (stop - start) * np.sort(rng.random(count)) ** 1.5
    return scatter(n, times, rng.uniform(loud[0], loud[1], count) * np.linspace(1.0, 0.5, count),
                   lambda k: click(rng, 1300, 3200, rng.uniform(0.3, 0.6)))


def chuff(rng, n, low=500.0, high=2400.0, rough=60.0, attack=0.002, fall=0.06):
    """A rough breath thrown out: noise that judders some `rough` times a
    second, too fast to be heard as a beat and too irregular to be a note."""
    judder = 0.45 + 0.55 * np.abs(np.sin(np.pi * np.cumsum(rough * (1 + 0.25 * flicker(n, rng, 5, 30, 1.0))) / RATE))
    return hiss(n, rng, low, high) * judder * ad(n, attack, fall)


def puff_of(rng, n, dark=1500.0, low=300.0, weight=0.6):
    """The mouth's "pt": a soft burst of breath, and the push behind it as
    low noise."""
    return slap(rng, n, dark, bursts=(1, 2), ms=(1.5, 3.0), low=low) \
        + weight * thud(rng, n, 220 * rng.uniform(0.85, 1.2), 0.05 * rng.uniform(0.8, 1.2))


def off(rng, n, f0, f1, time=0.1, fall=0.12, depth=0.4, low=220.0, hop=256):
    """What was spat flies off: rushing air whose top sinks from about f0 to
    about f1 Hz in `time` s, and flickers. A slope and no peak: a band of
    noise that moved down was heard as a laser."""
    t = seconds(n)
    a, b = f0 * rng.uniform(0.9, 1.1), f1 * rng.uniform(0.9, 1.1)
    noise = rng.standard_normal(n + 2 * hop)
    x = np.zeros(n)
    for s in range(0, n, hop):
        c = a * (b / a) ** min(t[s] / time, 1.0)
        seg = filtered(noise[s:s + 2 * hop], lambda f: lowpass(f, c, 2) * highpass(f, low), RATE)
        e = min(n, s + len(seg))
        x[s:e] += (seg * np.hanning(len(seg)))[:e - s]
    x /= np.max(np.abs(x)) + 1e-12
    env = np.clip((t - 0.004) / 0.01, 0, 1) * 10 ** (-3.0 * np.maximum(t - 0.014, 0.0) / fall)
    return x * env * flicker(n, rng, 25, 90, depth)


def spit_orange(rng, i):
    """A spat coal: "pt", the coal flying off, two or three dark pops."""
    n = length(0.22)
    pops = scatter(n, rng.uniform(0.03, 0.12, 2 + i % 2), rng.uniform(0.25, 0.5, 2 + i % 2),
                   lambda k: click(rng, 700, 2000, rng.uniform(0.8, 1.4)))
    return puff_of(rng, n) + 0.6 * off(rng, n, 1600, 500) + 0.3 * pops


def spit_green(rng, i):
    """Copper: "pt", the shot flying off, and a crackle or two."""
    n = length(0.22)
    return puff_of(rng, n) + 0.6 * off(rng, n, 1500, 550) \
        + crackles(rng, n, 0.03, 0.14, 2 + int(rng.integers(0, 2)), loud=(0.06, 0.12))


def spit_crimson(rng, i):
    """Tar: a heavy wet gob that gloops off."""
    n = length(0.24)
    gob = swept(n, rng, lambda s: 800 * (280 / 800) ** min(s / 0.1, 1.0), 1.0, 120.0) * ad(n, 0.004, 0.1)
    return puff_of(rng, n, 1300, 200, 0.8) + 0.6 * gob + 0.4 * off(rng, n, 1200, 400)


def spit_yellow(rng, i):
    """A short bark of flame: "pt" and a rough chuff thrown after it."""
    n = length(0.22)
    return puff_of(rng, n) + 0.5 * chuff(rng, n, 600, 2200, 55, 0.003, 0.05) + 0.55 * off(rng, n, 1500, 550)


def spit_violet(rng, i):
    """A soft flame: a gentle puff and a breath, carried off slowly."""
    n = length(0.24)
    t = seconds(n)
    breath = shaped(n, rng, lambda q: band(q, 300, 1600) * (0.4 + peak(q, 500, 400)))
    breath *= np.clip(t / 0.015, 0, 1) * 10 ** (-3 * np.maximum(t - 0.015, 0) / 0.1)
    return 0.7 * slap(rng, n, 1200, bursts=(1, 2), ms=(1.5, 3.5), low=250) + 0.5 * thud(rng, n, 180, 0.05) \
        + 0.5 * breath + 0.4 * off(rng, n, 1200, 450, depth=0.3)


def spit_white(rng, i):
    """The hottest fire: "pt" and a short tearing rip."""
    n = length(0.22)
    rip = chuff(rng, n, 800, 2600, 150, 0.004, 0.08)
    return puff_of(rng, n, 1900) + 0.55 * rip + 0.4 * off(rng, n, 1900, 700)


def spit_pale(rng, i):
    """Frost: "pt", a crunch of tiny ticks, an icy rush."""
    n = length(0.22)
    return puff_of(rng, n) + frost(rng, n, 0.006, 0.04, 4 + int(rng.integers(0, 3)), (0.08, 0.18)) \
        + 0.45 * off(rng, n, 1900, 800, depth=0.25)


def spit_deep(rng, i):
    """A low breath: "hhuh", dark and soft."""
    n = length(0.24)
    t = seconds(n)
    breath = hiss(n, rng, 100, 700) * np.clip(t / 0.02, 0, 1) * 10 ** (-3 * np.maximum(t - 0.02, 0) / 0.1)
    return puff_of(rng, n, 900, 150, 0.8) + 0.7 * breath + 0.35 * off(rng, n, 900, 330)


def hit_orange(rng, i):
    """The coal bursts: the strike and a few dark sparks flying from it."""
    n = length(0.28)
    count = 2 + int(rng.integers(0, 3))
    sparks = scatter(n, 0.03 + 0.14 * np.sort(rng.random(count)) ** 1.4, rng.uniform(0.12, 0.3, count),
                     lambda k: click(rng, 700, 2200, rng.uniform(0.6, 1.2)))
    return strike(rng, n, 1700) + sparks


def hit_green(rng, i):
    """Copper strikes: the strike, and a few faint crackles after it."""
    n = length(0.28)
    return strike(rng, n, 1500) + crackles(rng, n, 0.02, 0.16, 2 + int(rng.integers(0, 3)))


def hit_crimson(rng, i):
    """Tar strikes and spreads: a wet heavy slap, and a smaller one after."""
    n = length(0.3)
    splat = shaped(n, rng, lambda q: band(q, 200, 2000) * (0.3 + peak(q, 700 * rng.uniform(0.85, 1.15), 400)))
    splat *= ad(n, 0.001, 0.04)
    tack = at(knock(rng, length(0.08), 1100), rng.uniform(0.035, 0.055), n)
    return strike(rng, n, 1200, 1.0, 0.3) + 0.6 * splat + 0.35 * tack


def hit_yellow(rng, i):
    """A bark that bursts: a hard strike with a rough chuff in it."""
    n = length(0.28)
    return strike(rng, n, 1800, 0.8, 0.5) + 0.5 * chuff(rng, n, 500, 2200, 60, 0.002, 0.06)


def hit_violet(rng, i):
    """The soft flame strikes: a dull soft knock with weight, in a breath of
    warm air."""
    n = length(0.3)
    breath = shaped(n, rng, lambda q: band(q, 250, 1800) * (0.3 + peak(q, 600, 500))) * ad(n, 0.008, 0.16)
    return 0.7 * knock(rng, n, 1000) + 0.9 * thud(rng, n, 220, 0.08) + 0.4 * thock(rng, n, 150, 650, 0.06) \
        + 0.45 * breath


def hit_white(rng, i):
    """White fire strikes: the hardest knock, and a tearing rip."""
    n = length(0.28)
    rip = chuff(rng, n, 800, 2800, 150, 0.004, 0.12)
    return strike(rng, n, 2200, 0.6, 0.25) + 0.5 * rip


def hit_pale(rng, i):
    """Frost grows where it struck: the strike and a crunch of frost."""
    n = length(0.28)
    return strike(rng, n, 1800, 0.6, 0.3) + frost(rng, n, 0.006, 0.06, 5 + int(rng.integers(0, 5)))


def hit_deep(rng, i):
    """A low "whump": the weight of it, and a deep breath that strikes."""
    n = length(0.3)
    t = seconds(n)
    breath = hiss(n, rng, 80, 600) * np.clip(t / 0.015, 0, 1) * 10 ** (-3 * np.maximum(t - 0.015, 0) / 0.15)
    return 0.5 * knock(rng, n, 800) + 1.1 * thud(rng, n, 180, 0.1) + 0.4 * thock(rng, n, 130, 600, 0.06) \
        + 0.7 * breath


SPITS = (spit_orange, spit_green, spit_crimson, spit_yellow, spit_violet, spit_white, spit_pale, spit_deep)
HITS = (hit_orange, hit_green, hit_crimson, hit_yellow, hit_violet, hit_white, hit_pale, hit_deep)
HUES = ("orange", "green", "crimson", "yellow", "violet", "white", "pale blue", "deep blue")
# Takes of each spit and hit: one never follows itself (synth.c's another).
HUE_TAKES = 5
# Loudness of each spit and hit (Effect.level), set by measure so that all
# eight are alike: the short loudness of a spit some 27 dB under full scale
# and of a hit some 23, 4 dB below what they were before they were heard in
# play, where they stood in front of the music.
SPIT_LEVEL = (0.370, 0.380, 0.435, 0.462, 0.361, 0.540, 0.449, 0.357)
HIT_LEVEL = (0.533, 0.529, 0.542, 0.569, 0.531, 0.575, 0.618, 0.429)


# ---- The hero ---------------------------------------------------------------


def leap(rng, i):
    """The hero springs: claws scuff the stone as they push off, the body
    whips through the air, and the flame flickers with it."""
    n = length(0.24)
    t = seconds(n)
    scuff = shaped(n, rng, lambda f: band(f, 300, 3500) * (1 + peak(f, 1200, 900))) * ad(n, 0.001, 0.035)
    whip = shaped(n, rng, lambda f: band(f, 250, 4000) * (0.6 + peak(f, 900 + 100 * i, 1200)))
    whip *= np.clip((t - 0.015) / 0.04, 0, 1) ** 2 * np.exp(-np.maximum(t - 0.055, 0) / 0.05)
    push = body(n, 160 + 10 * i, 100, 0.02, 0.05)
    flame = crackle(n, 60, rng, 1500, 5000, size=(0.1, 0.5)) * ad(n, 0.02, 0.15)
    return 0.7 * scuff + whip * flicker(n, rng, 30, 90, 0.3) + 0.5 * push + 0.4 * flame


def land(rng, i):
    """It lands: the thud of a small body, a puff of dust and grit, and claws
    taking hold."""
    n = length(0.3)
    thud = body(n, 140 + 8 * i, 55, 0.03, 0.16)
    knock = hiss(n, rng, 120, 1100) * ad(n, 0.001, 0.04)
    dust = hiss(n, rng, 400, 2500) * ad(n, 0.006, 0.12)
    grit = crackle(n, 70, rng, 2000, 5000, size=(0.1, 0.45)) * np.exp(-seconds(n) / 0.06)
    claws = scatter(n, [0.035 + 0.01 * i, 0.05 + 0.012 * i], [0.4, 0.25], lambda k: click(rng, 2500, 5500, 0.6))
    return thud + 0.6 * knock + 0.3 * dust + 0.5 * grit + claws


def dash(rng, i):
    """A rush of flame through the air: a roar that swells and sweeps down
    past, and a crackle in its wake."""
    n = length(0.42)
    rush = swept(n, rng, lambda s: 2800 * (600 / 2800) ** min(s / 0.32, 1.0), 1.0, 120.0) * ad(n, 0.03, 0.36)
    roar = shaped(n, rng, lambda f: band(f, 70, 450)) * ad(n, 0.02, 0.3) * flicker(n, rng, 15, 50, 0.5)
    whump = body(n, 110, 60, 0.05, 0.2)
    crack = crackle(n, 50, rng) * ad(n, 0.02, 0.35)
    return rush * flicker(n, rng, 30, 90, 0.4) + 0.6 * roar + 0.5 * whump + 0.35 * crack


def step(rng, i):
    """Tiny claws on stone: the soft pat of a foot with two or three ticks of
    claw and a little grit, the last tick the softest."""
    n = length(0.07)
    count = 2 + i % 2
    times = np.cumsum([0.004] + list(rng.uniform(0.009, 0.022, count - 1)))
    louds = [1.0, 0.6, 0.35][:count]
    ticks = scatter(n, times, louds, lambda k: click(rng, 1600 + 300 * (i % 3), 4800, rng.uniform(0.5, 1.0)))
    pat = body(n, 220 + 30 * (i % 3), 120, 0.012, 0.035)
    scuff = shaped(n, rng, lambda f: band(f, 300, 2500) * (1 + peak(f, 900, 700))) * ad(n, 0.002, 0.03)
    return 0.7 * ticks + 0.9 * pat + 0.45 * scuff


def hurt(rng, i):
    """The fire is struck: a sharp sizzle and the salamander's thin cry."""
    n = length(0.34)
    t = seconds(n)
    sizzle = hiss(n, rng, 2000, 5500) * (0.4 + 0.6 * np.abs(shaped(n, rng, lambda f: band(f, 40, 200)))) * ad(n, 0.002, 0.25)
    f = (1450 + 60 * i) * (1 - 0.3 * np.clip(t / 0.18, 0, 1))
    cry = buzz(n, f, ((1500, 700, 1.0), (3000, 900, 0.4)), top=5500) * ad(n, 0.01, 0.2)
    return 0.6 * sizzle + cry


def last_ember(rng, i):
    """The fire is nearly out: a slow breath drawn in, held, and the low
    throb of what is left."""
    n = length(1.3)
    t = seconds(n)
    breath = shaped(n, rng, lambda f: band(f, 300, 2600) * (1 + peak(f, 1000, 700)))
    inhale = np.clip(t / 0.6, 0, 1) ** 2 * (t < 0.62) + (t >= 0.62) * np.exp(-(t - 0.62) / 0.02)
    throb = np.sin(TAU * 55 * t) * (0.5 - 0.5 * np.cos(TAU * 1.5 * np.maximum(t - 0.6, 0))) * (t > 0.6)
    throb *= np.clip((t[-1] - t) / 0.3, 0, 1)
    return 0.7 * breath * inhale + 0.6 * throb


def revive(rng, i):
    """The fire comes back: a rush that rises and a bright chord of bells."""
    n = length(1.4)
    t = seconds(n)
    rush = np.zeros(n)
    for lo, hi, w in ((300, 900, 1 - np.clip(t / 0.5, 0, 1)), (900, 3000, np.clip(t / 0.5, 0, 1))):
        rush += hiss(n, rng, lo, hi) * w
    rush *= ad(n, 0.4, 0.6)
    bells = np.zeros(n)
    for k, note in enumerate((74, 78, 81, 86)):
        f = hz(note)
        bells += at(ring(length(1.0), ((f, 1.0, 1.0), (f * 2, 0.3, 0.5), (f * 3, 0.1, 0.25)), rng), 0.35 + 0.08 * k, n)
    return 0.6 * rush + 0.5 * bells


def mote(rng, i):
    """A bit of warmth picked up: a small warm bell (the game raises its pitch)."""
    n = length(0.28)
    f = hz(86) * (1 + 0.004 * i)
    x = ring(n, ((f, 1.0, 0.25), (f * 3.0, 0.12, 0.08), (f + 4, 0.4, 0.22)), rng)
    return x + 0.1 * hiss(n, rng, 2500, 5000) * ad(n, 0.001, 0.02)


def ember(rng, i):
    """Money: two clinks of hot coin, the second higher, and a little fizz."""
    n = length(0.5)
    x = np.zeros(n)
    for k, note in enumerate((88, 95) if i == 0 else (88, 93)):
        f = hz(note)
        x += at(ring(length(0.4), ((f, 1.0, 0.35), (f * 2.7, 0.35, 0.15), (f * 5.1, 0.15, 0.06)), rng), 0.05 * k, n) * (0.8 + 0.2 * k)
    return x + 0.15 * hiss(n, rng, 2000, 5000) * ad(n, 0.01, 0.2)


def no(rng, i):
    """Not possible: two dull knocks, the second lower."""
    n = length(0.26)
    x = np.zeros(n)
    for k, f in enumerate((196, 175)):
        m = length(0.09)
        tt = seconds(m)
        sq = sum(np.sin(TAU * f * j * tt) / j for j in (1, 3, 5, 7))
        x += at(sq * ad(m, 0.003, 0.08), 0.11 * k, n)
    return filtered(x, lambda q: lowpass(q, 1400), RATE)


# ---- Menus ------------------------------------------------------------------


def menu_move(rng, i):
    """A tiny wooden tick."""
    n = length(0.04)
    return mix(np.sin(TAU * 1500 * seconds(n)) * ad(n, 0.0005, 0.02), 0.3 * click(rng, 1500, 4000, 0.8))[:n]


def menu_pick(rng, i):
    """Two soft notes up, warm: yes."""
    n = length(0.3)
    x = np.zeros(n)
    for k, note in enumerate((81, 86)):
        f = hz(note)
        x += at(ring(length(0.25), ((f, 1.0, 0.25), (f * 2, 0.2, 0.1)), rng), 0.06 * k, n)
    return x


def menu_back(rng, i):
    """Two soft notes down: back."""
    n = length(0.25)
    x = np.zeros(n)
    for k, note in enumerate((79, 74)):
        f = hz(note)
        x += at(ring(length(0.2), ((f, 1.0, 0.18), (f * 2, 0.15, 0.08)), rng), 0.05 * k, n) * (1 - 0.2 * k)
    return x


def buy(rng, i):
    """Bought: clinks of coin, a thunk of the purse, and a warm bell."""
    n = length(0.6)
    clinks = np.zeros(n)
    for k in range(3):
        f = rng.uniform(2400, 3600)
        clinks += at(ring(length(0.15), ((f, 1.0, 0.1), (f * 1.6, 0.4, 0.05)), rng), 0.03 * k + rng.uniform(0, 0.01), n)
    thunk = glide_sine(n, 200, 110, 0.02) * at(ad(length(0.15), 0.001, 0.08), 0.1, n)
    f = hz(86)
    bell = at(ring(length(0.45), ((f, 1.0, 0.45), (f * 2, 0.3, 0.2), (f * 3, 0.1, 0.1)), rng), 0.12, n)
    return 0.5 * clinks + 0.6 * thunk + 0.6 * bell


# ---- The world --------------------------------------------------------------


def stones(n, rng, start, stop, count, big=1.0):
    """Stones that fall after a blow, thick at first and then fewer: each a
    short clack of rock on rock (noise in a resonance of its own, not a tone,
    which was heard as bubbles)."""
    u = np.sort(rng.random(count))
    times = start + (stop - start) * u ** 1.7
    louds = rng.uniform(0.3, 1.0, count) * (1.0 - 0.7 * u)

    def stone(k):
        m = length(0.05)
        c = rng.uniform(500, 2400) / (0.6 + 0.5 * big * rng.random())
        return shaped(m, rng, lambda f: peak(f, c, c * 0.6) + 0.2 * band(f, 1500, 5000)) * ad(m, 0.0005, rng.uniform(0.012, 0.03))
    return scatter(n, times, louds, stone)


def blast(rng, size, seconds_long):
    """An explosion; size 0..1. A crack of a few bursts; weight one feels,
    as low noise without a note and a push under it; the roar of it, whose
    treble dies first; the hall answering, three echoes of the crack and a
    long dark tail; and a few stones and grit falling back. (Before, the
    weight sat below 75 Hz, where little of it is heard, and ringing stones
    were most of what was left: "mostly tinny pings".)"""
    n = length(seconds_long)
    t = seconds(n)
    # A small one cracks duller and longer: as sharp as a big one's, a spit's
    # bursts were heard as firecrackers.
    soft = max(0.5 - size, 0.0)
    crack = slap(rng, n, min(4200.0, 2600.0 + 3200.0 * size), bursts=(2, 3), gap=(0.001, 0.003),
                 ms=(0.6 + 0.6 * soft, 1.6 + 0.8 * soft), low=250.0)
    crack += 0.6 * hiss(n, rng, 300, min(3500.0, 2400.0 + 2200.0 * size)) * ad(n, 0.0005, 0.035 + 0.03 * size)
    weight = thud(rng, n, 170 - 40 * size, 0.45 + 0.9 * size, 0.003)
    chest = hiss(n, rng, 70, 320) * ad(n, 0.002, 0.25 + 0.4 * size)
    push = glide_sine(n, 62 - 12 * size, 36 - 4 * size, 0.08 + 0.08 * size) * ad(n, 0.004, 0.5 + 1.0 * size)
    noise = rng.standard_normal(n)
    hop = 512
    roar = np.zeros(n)
    for s0 in range(0, n, hop):
        c = min(2400.0, 1900.0 + 1000.0 * size) * np.exp(-t[s0] / (0.1 + 0.25 * size)) + 200
        seg = filtered(noise[s0:s0 + 2 * hop], lambda f: lowpass(f, c, 2) * highpass(f, 50), RATE)
        e = min(n, s0 + len(seg))
        roar[s0:e] += (seg * np.hanning(len(seg)))[:e - s0]
    roar /= np.max(np.abs(roar)) + 1e-12
    roar *= ad(n, 0.004, 0.4 + 1.2 * size)
    echoes = np.zeros(n)
    dark_crack = filtered(crack, lambda f: lowpass(f, 1500, 2), RATE)
    for delay, gain in ((0.037, 0.35), (0.071, 0.25), (0.118, 0.16)):
        echoes += gain * at(dark_crack, delay * (1 + 0.6 * size), n)
    tail = shaped(n, rng, lambda f: lowpass(f, 900, 2) * highpass(f, 60)) * np.clip(t / (0.06 + 0.06 * size), 0, 1) \
        * 10 ** (-3 * t / (1.1 + 1.5 * size))
    fall = stones(n, rng, 0.25 + 0.1 * size, min(0.5 + 1.0 * size, seconds_long - 0.2), int(5 + 10 * size), 0.4 + size)
    fall = filtered(fall, lambda f: lowpass(f, 2200, 2), RATE)
    grit = crackle(n, 60, rng, 900, 3000, size=(0.05, 0.3)) * envelope_pts(n, ((0, 0), (0.08, 0), (0.2, 1), (seconds_long, 0)))
    # The fire in it: a flash of flame just after the crack, whose top sinks
    # quickly. (Without it the blasts were heard as thunder, or a small one
    # as a muffled drum, not as fire.)
    flash = np.zeros(n)
    sparks = rng.standard_normal(n + 2 * hop)
    for s0 in range(0, n, hop):
        c = 3200 * np.exp(-t[s0] / (0.06 + 0.1 * size)) + 500
        seg = filtered(sparks[s0:s0 + 2 * hop], lambda f: lowpass(f, c, 2) * highpass(f, 300), RATE)
        e = min(n, s0 + len(seg))
        flash[s0:e] += (seg * np.hanning(len(seg)))[:e - s0]
    flash /= np.max(np.abs(flash)) + 1e-12
    flash *= ad(n, 0.003, 0.25 + 0.35 * size) * flicker(n, rng, 10, 40, 0.5)
    # A small one is mostly its roar: with the crack, grit and stones of a
    # big one, many of them were dry snapping taps.
    return (0.8 - 0.5 * soft) * crack + 1.0 * weight + 0.7 * chest + 0.5 * push + (0.5 + 0.8 * soft) * roar \
        + 0.6 * echoes + 0.35 * tail + (0.3 - 0.3 * soft) * fall + (0.25 - 0.2 * soft) * grit + 0.35 * flash


def small_dies(rng, i):
    """A small beast dies (the game sets the pitch by its size): a wet pop
    and the squelch of it, its last breath going out of it, low and soft,
    and the fire taking what is left with a short sizzle and an ember or
    two. Light: not the groan of SFX_BEAST_DIES, which was heard on every
    tiny one as an ogre's; but alive (without its breath, a tiny squeak in
    its place, it was heard as a dry pod that snaps)."""
    n = length(0.5)
    t = seconds(n)
    pop = swept(n, rng, lambda s: 520 * (1500 / 520) ** min(s / 0.018, 1.0), 0.35, 200.0) * ad(n, 0.001, 0.05)
    pop += 0.5 * slap(rng, n, 1600, bursts=(1, 2))
    squelch = shaped(n, rng, lambda q: band(q, 300, 1500) * (0.3 + peak(q, rng.uniform(500, 800), 300)))
    squelch *= (0.3 + 0.7 * np.abs(shaped(n, rng, lambda q: band(q, 20, 60)))) * ad(n, 0.004, 0.09)
    shape = ((rng.uniform(450, 600), 300, 1.0), (rng.uniform(950, 1200), 400, 0.5))
    breath = shaped(n, rng, lambda q: band(q, 200, 2000) * (0.2 + sum(peak(q, c, w, g) for c, w, g in shape)))
    breath *= envelope_pts(n, ((0, 0), (0.03, 0), (0.07, 1), (0.12, 0.7), (0.24, 0), (0.5, 0)))
    breath *= 0.6 + 0.4 * np.abs(shaped(n, rng, lambda q: band(q, 25, 70)))
    sizzle = hiss(n, rng, 800, 2600) * envelope_pts(n, ((0, 0), (0.04, 0), (0.08, 1), (0.48, 0))) * flicker(n, rng, 20, 70, 0.6)
    embers = scatter(n, rng.uniform(0.06, 0.3, 2), rng.uniform(0.2, 0.4, 2), lambda k: click(rng, 900, 2600, rng.uniform(0.5, 1.0)))
    return pop + 0.6 * squelch + 0.45 * breath + 0.3 * sizzle + 0.4 * embers


def crumble(rng, i):
    """Stone gives way: the block that goes first, a cascade of stones that
    clack on each other, grit, and a rumble under it."""
    n = length(1.0)
    first = impact(rng, n, 150, 60, 0.8, 0.15)
    knocks = stones(n, rng, 0.0, 0.7, 36, 1.0)
    rumble = shaped(n, rng, lambda f: band(f, 40, 400)) * ad(n, 0.06, 0.8)
    grit = crackle(n, 140, rng, 1800, 5200, size=(0.05, 0.4)) * ad(n, 0.04, 0.7)
    return 0.8 * first + knocks + 0.5 * rumble + 0.4 * grit


def clang(rng, i):
    """Metal is struck: a hard blow and a ring that does not agree with itself."""
    n = length(1.3)
    f = 420 * (1 + 0.06 * i)
    modes = ((f, 1.0, 1.2), (f + 2.5, 0.7, 1.1), (f * 2.76, 0.7, 0.8), (f * 5.40, 0.45, 0.5),
             (f * 8.93, 0.25, 0.3), (f * 3.9, 0.2, 0.4))
    x = ring(n, modes, rng)
    return x + 0.8 * hiss(n, rng, 1500, 6000) * ad(n, 0.0003, 0.012) + 0.5 * impact(rng, n, 220, 110, 0.6, 0.08)


def glass_breaks(rng, i):
    """Glass or crystal breaks: a hard crunching crack, and shards that fall
    and break again, short and bright."""
    n = length(0.75)
    count = 40
    times = np.sort(0.04 + 0.5 * rng.random(count) ** 1.8)
    shards = scatter(n, times, rng.uniform(0.2, 1.0, count),
                     lambda k: ring(length(0.15), ((rng.uniform(2200, 5800), 1.0, rng.uniform(0.03, 0.12)),
                                                   (rng.uniform(2200, 5800), 0.6, rng.uniform(0.02, 0.08))), rng)
                     + 0.6 * np.concatenate([click(rng, 2500, 6000, 0.4), np.zeros(length(0.15))])[:length(0.15)])
    crack = hiss(n, rng, 1500, 6000) * ad(n, 0.0003, 0.03)
    crunch = crackle(n, 700, rng, 1500, 6000, size=(0.3, 1.0), ms=(0.2, 0.8)) * ad(n, 0.0005, 0.07)
    knock = impact(rng, n, 300, 150, 0.5, 0.05)
    return 0.45 * shards + crack + 0.8 * crunch + 0.4 * knock + 0.15 * hiss(n, rng, 3000, 6000) * ad(n, 0.005, 0.4)


def ice(rng, i):
    """Ice cracks: a sharp snap, a run of small cracks along the fault,
    splinters that tinkle, and the low creak of the sheet. (Not a falling
    tone: that was heard as a laser.)"""
    n = length(0.7)
    snap = hiss(n, rng, 1200, 6000) * ad(n, 0.0002, 0.012)
    count = 9 + 2 * i
    run = scatter(n, np.sort(rng.uniform(0.01, 0.25, count)), rng.uniform(0.25, 0.9, count),
                  lambda k: click(rng, 1500, 6000, rng.uniform(0.3, 0.9)))
    tinkle = scatter(n, 0.05 + rng.uniform(0, 0.35, 8), rng.uniform(0.1, 0.4, 8),
                     lambda k: ring(length(0.12), ((rng.uniform(3000, 5500), 1.0, 0.06),), rng))
    creak = shaped(n, rng, lambda f: band(f, 90, 500)) * ad(n, 0.02, 0.35)
    creak *= 0.4 + 0.6 * np.abs(shaped(n, rng, lambda f: band(f, 12, 35)))
    return snap + 0.7 * run + 0.25 * tinkle + 0.6 * creak + 0.3 * impact(rng, n, 120, 60, 0.6, 0.12)


def freeze(rng, i):
    """Water turns to ice: a glitter that grows faster and higher, then sets."""
    n = length(0.8)
    count = 26
    u = np.sort(rng.random(count))
    times = 0.65 * np.sqrt(u)
    x = scatter(n, times, 0.3 + 0.7 * u,
                lambda k: ring(length(0.15), ((2000 + 3000 * u[k] + rng.uniform(-200, 200), 1.0, 0.1),), rng))
    swell = hiss(n, rng, 3000, 6000) * np.clip(seconds(n) / 0.6, 0, 1) ** 2 * (seconds(n) < 0.66)
    f = hz(93)
    tink = at(ring(length(0.15), ((f, 1.0, 0.12), (f * 2.4, 0.3, 0.05)), rng), 0.66, n)
    return 0.6 * x + 0.15 * swell + 0.7 * tink


def zap(rng, i):
    """Green fire runs along metal: a buzz that climbs and flickers."""
    n = length(0.5)
    t = seconds(n)
    f = 110 * (1 + 0.3 * t / t[-1]) * (1 + 0.04 * i)
    ph = TAU * np.cumsum(f) / RATE
    saw = sum(np.sin(k * ph) / k for k in range(1, 40) if k * 143 < 5800)
    x = filtered(saw, lambda q: (0.3 + peak(q, 2800, 1600)) * lowpass(q, 5500, 3), RATE)
    x /= np.max(np.abs(x)) + 1e-12
    flicker = 0.5 + 0.5 * (shaped(n, rng, lambda q: band(q, 20, 60)) > -0.1)
    return x * flicker * ad(n, 0.005, 0.5) + 0.4 * crackle(n, 80, rng)


def splash(rng, i):
    """Something falls into water: the slap of it with the weight behind, the
    water thrown up, and its drops falling back as a patter; a gulp of air
    under it all."""
    n = length(0.85)
    t = seconds(n)
    slap = hiss(n, rng, 150, 3000) * ad(n, 0.001, 0.06)
    thud = body(n, 160 + 10 * i, 70, 0.04, 0.15)
    sheet = shaped(n, rng, lambda f: band(f, 400, 5000) * (1 + peak(f, 1500, 1500)))
    sheet = sheet * ad(n, 0.012, 0.45) * flicker(n, rng, 15, 50, 0.4)
    count = 22
    times = np.sort(0.12 + 0.5 * rng.random(count) ** 1.3)
    patter = scatter(n, times, rng.uniform(0.2, 1.0, count) * np.linspace(1.0, 0.4, count),
                     lambda k: hiss(length(0.012), rng, rng.uniform(1200, 2500), 5500) * ad(length(0.012), 0.0005, 0.008))
    gulp = at(glide_sine(length(0.1), 300, 150, 0.03) * ad(length(0.1), 0.01, 0.08), 0.03, n)
    return slap + 0.6 * thud + 0.55 * sheet + 0.45 * patter + 0.25 * gulp


def whoosh(rng, i):
    """Something big catches fire at once: "fwoomp", and the roar settles."""
    n = length(1.3)
    t = seconds(n)
    noise = rng.standard_normal(n)
    hop = 512
    x = np.zeros(n)
    for s in range(0, n, hop):
        c = 250 + 2800 * np.clip(t[s] / 0.2, 0, 1) * np.exp(-np.maximum(t[s] - 0.2, 0) / 0.4)
        seg = filtered(noise[s:s + 2 * hop], lambda f: lowpass(f, c, 2) * highpass(f, 60), RATE)
        e = min(n, s + len(seg))
        x[s:e] += (seg * np.hanning(len(seg)))[:e - s]
    x /= np.max(np.abs(x)) + 1e-12
    low = np.sin(TAU * 58 * t) * ad(n, 0.15, 0.9)
    return x * ad(n, 0.15, 1.0) + 0.5 * low + 0.4 * crackle(n, 60, rng) * ad(n, 0.2, 1.0)


def gate(rng, i):
    """A heavy gate slides open: stone grinding on stone, then it stops hard."""
    n = length(1.9)
    t = seconds(n)
    slide = t < 1.45
    grind = shaped(n, rng, lambda f: band(f, 70, 1100) * (1 + peak(f, 300, 200)))
    stick = 0.5 + 0.5 * np.abs(shaped(n, rng, lambda f: band(f, 8, 25)))
    squeal = np.sin(TAU * np.cumsum(180 + 12 * shaped(n, rng, lambda f: lowpass(f, 5))) / RATE) * 0.15
    body = (grind * stick + squeal) * slide * np.clip(t / 0.15, 0, 1) * np.clip((1.45 - t) / 0.05, 0, 1)
    thud = at(glide_sine(length(0.45), 110, 50, 0.05) * ad(length(0.45), 0.002, 0.35), 1.45, n)
    ringing = at(ring(length(0.45), ((320, 1.0, 0.4), (880, 0.5, 0.25)), rng), 1.45, n) * 0.3
    return 0.8 * body + thud + ringing


def socket(rng, i):
    """One of its three lights comes on: a click, and a tone that swells and
    hums (the game gives each light its own pitch)."""
    n = length(1.0)
    t = seconds(n)
    x = np.zeros(n)
    for f, a in ((hz(69), 1.0), (hz(69) * 1.003, 0.7), (hz(76), 0.5), (hz(81), 0.35)):
        x += a * np.sin(TAU * f * t + rng.uniform(0, TAU))
    env = np.clip(t / 0.08, 0, 1) * 10 ** (-3 * np.maximum(t - 0.08, 0) / 0.9)
    return 0.6 * x * env + 0.5 * at(click(rng, 1500, 5000, 1.0), 0.0, n)


def lever(rng, i):
    """A lever is pulled: a ratchet of clicks, then a clunk."""
    n = length(0.4)
    times = [0.0, 0.035, 0.07, 0.105]
    clicks = scatter(n, times, (0.6, 0.7, 0.8, 0.9), lambda k: click(rng, 1200, 4500, 1.2))
    clunk = at(glide_sine(length(0.2), 260, 140, 0.02) * ad(length(0.2), 0.001, 0.12), 0.16, n)
    metal = at(ring(length(0.25), ((760, 1.0, 0.2), (1830, 0.4, 0.1)), rng), 0.16, n) * 0.4
    return clicks + clunk + metal


def valve(rng, i):
    """A wheel is turned with a squeal, and water begins to run."""
    n = length(1.4)
    t = seconds(n)
    squeal_t = t < 0.3
    f = 900 + 200 * np.clip(t / 0.3, 0, 1) + 40 * shaped(n, rng, lambda q: band(q, 10, 40))
    squeal = np.sin(TAU * np.cumsum(f) / RATE) * squeal_t * np.clip(t / 0.02, 0, 1) * np.clip((0.3 - t) / 0.03, 0, 1)
    squeal *= 0.6 + 0.4 * np.abs(shaped(n, rng, lambda q: band(q, 20, 60)))
    gush = shaped(n, rng, lambda q: band(q, 250, 3500) * (1 + peak(q, 900, 700)))
    gush *= np.clip((t - 0.25) / 0.4, 0, 1) * np.clip((t[-1] - t) / 0.5, 0, 1)
    gush *= 0.7 + 0.3 * np.abs(shaped(n, rng, lambda q: band(q, 4, 20)))
    return 0.35 * squeal + 0.6 * gush


def bell(rng, i):
    """A bell of the Stokers, of bronze, at D4 (the game moves it)."""
    n = length(2.6)
    f = hz(62)
    modes = ((f * 0.5, 0.5, 3.2), (f * 0.5 + 1.0, 0.3, 3.0), (f, 1.0, 2.6), (f + 1.5, 0.5, 2.4), (f * 1.19, 0.55, 2.0),
             (f * 1.5, 0.35, 1.6), (f * 2.0, 0.6, 1.4), (f * 2.51, 0.25, 0.9), (f * 2.66, 0.2, 0.8),
             (f * 3.01, 0.18, 0.6), (f * 4.16, 0.1, 0.4), (f * 5.43, 0.06, 0.25))
    x = ring(n, modes, rng)
    return x + 0.4 * hiss(n, rng, 800, 4000) * ad(n, 0.0005, 0.015)


# ---- Creatures --------------------------------------------------------------


def chirp_small(rng, i):
    """A small creature notices: two quick chirps that rise."""
    n = length(0.17)
    x = np.zeros(n)
    for k in range(2):
        m = length(0.05)
        tt = seconds(m)
        f = (1900 + 200 * i) * (1.6 ** (tt / tt[-1]))
        x += at(np.sin(TAU * np.cumsum(f) / RATE) * np.sin(np.pi * tt / tt[-1]) ** 2, 0.07 * k, n) * (1 - 0.2 * k)
    return x


def croak(rng, i):
    """A heavy creature notices: a low, rough croak."""
    n = length(0.42)
    t = seconds(n)
    f = (62 + 8 * i) * (1 + 0.15 * np.sin(np.pi * np.clip(t / 0.4, 0, 1)))
    x = buzz(n, f, ((420, 200, 1.0), (950, 300, 0.6), (2300, 500, 0.15)), rough=0.12, rng=rng)
    pulses = 0.5 + 0.5 * np.sign(np.sin(TAU * 22 * t))
    return x * (0.5 + 0.5 * pulses) * ad(n, 0.02, 0.4)


def flutter(rng, i):
    """Wings close by: soft beats of air, coming and going."""
    n = length(0.55)
    t = seconds(n)
    rate = 15 + 3 * i
    flaps = np.maximum(np.sin(TAU * rate * t), 0) ** 3
    air = shaped(n, rng, lambda f: band(f, 250, 2500))
    return air * flaps * np.sin(np.pi * t / t[-1]) ** 1.5


def skitter(rng, i):
    """Many hard legs: clicks in little runs."""
    n = length(0.5)
    times = []
    s = 0.0
    while s < 0.42:
        for k in range(rng.integers(2, 5)):
            times.append(s + 0.012 * k + rng.uniform(0, 0.004))
        s += rng.uniform(0.04, 0.08)
    louds = rng.uniform(0.3, 1.0, len(times))
    return scatter(n, times, louds, lambda k: click(rng, 2000, 5500, rng.uniform(0.4, 0.9)))


def squish(rng, i):
    """Something soft is hit: a wet, heavy squelch that sucks back."""
    n = length(0.4)
    t = seconds(n)
    wet = shaped(n, rng, lambda f: band(f, 150, 1800) * (1 + peak(f, 500 + 80 * i, 450)))
    wet *= 0.3 + 0.7 * np.abs(shaped(n, rng, lambda f: band(f, 20, 70)))
    suck = shaped(n, rng, lambda f: band(f, 300, 1500)) * envelope_pts(n, ((0, 0), (0.12, 0), (0.18, 0.6), (0.3, 0), (0.4, 0)))
    return wet * ad(n, 0.003, 0.3) + 0.7 * body(n, 170, 85, 0.05, 0.2) + 0.5 * suck


def beast_hurt(rng, i):
    """A creature is hurt: a short rough snarl, more breath than voice, that
    sinks a little (the game raises it for a small one). It comes with every
    hit that tells, twice a second in a fight: a yelp whose pitch fell was
    heard there as a rubbery laser."""
    n = length(0.26)
    t = seconds(n)
    f = (210 + 25 * i) * (0.8 ** np.clip(t / 0.2, 0, 1))
    shape = ((500, 300, 1.0), (900, 400, 0.6), (2000, 600, 0.12))
    voice = buzz(n, f, shape, rough=0.3, rng=rng, top=3000)
    breath = shaped(n, rng, lambda q: band(q, 200, 2200) * (0.3 + sum(peak(q, c, w, g) for c, w, g in shape)))
    rasp = 0.5 + 0.5 * np.abs(shaped(n, rng, lambda q: band(q, 30, 90)))
    return (0.45 * voice + 0.8 * breath) * rasp * ad(n, 0.006, 0.22)


def beast_dies(rng, i):
    """A creature dies: a long falling groan, and a puff of dust."""
    n = length(1.0)
    t = seconds(n)
    f = (300 + 30 * i) * (0.3 ** np.clip(t / 0.75, 0, 1))
    groan = buzz(n, f, ((600, 300, 1.0), (1100, 400, 0.6), (2400, 600, 0.2)), rough=0.1, rng=rng)
    groan *= np.clip(t / 0.02, 0, 1) * np.clip((0.8 - t) / 0.2, 0, 1)
    dust = at(hiss(length(0.3), rng, 300, 3000) * ad(length(0.3), 0.01, 0.25), 0.65, n)
    return groan + 0.6 * dust


def spat(rng, i):
    """A creature spits something cold: a thin icy whistle in a hiss."""
    n = length(0.25)
    t = seconds(n)
    hissing = hiss(n, rng, 3000, 5800) * ad(n, 0.005, 0.2)
    whistle = np.sin(TAU * np.cumsum(2600 + 300 * t / t[-1] + 100 * i) / RATE) * ad(n, 0.01, 0.15)
    return 0.6 * hissing + 0.5 * whistle


def warn(rng, i):
    """A blow is about to fall: two strikes a fourth apart ("do-DING") whose
    overtones are nearly in tune, so that they ring like a glass rim rather
    than metal and keep clear of breaking glass and iron, each opened by a
    tick up to 10 kHz that cuts through the loudest music. At 25 kHz. (Heard
    against a brighter chime, which grated after a few, and two knocks on
    wood, which went under the drums: this one was chosen.)"""
    rate = FULL_RATE
    n = int(0.32 * rate)
    x = np.zeros(n)
    for k, (f, a, t60) in enumerate(((1175.0, 0.75, 0.16), (1568.0, 1.0, 0.24))):
        m = int(0.24 * rate)
        tone = ring(m, ((f, 1.0, t60), (f * 2.0, 0.22, t60 * 0.5), (f * 3.0, 0.1, t60 * 0.3)), rng, rate)
        tick = filtered(rng.standard_normal(m), lambda q: band(q, 5000, 11000), rate)
        tick = tick / (np.max(np.abs(tick)) + 1e-12) * np.exp(-seconds(m, rate) / 0.003)
        x += at(a * (tone + 0.75 * tick), 0.1 * k, n, rate)
    return x


def roar(rng, i):
    """A big beast roars (the game lowers it for a big one): a long breath out
    through a wide throat over a deep chest, the voice in it rough, rising and
    sinking at the end. Not a growl that judders: that was heard as a saw."""
    n = length(1.9)
    t = seconds(n)
    rise = np.clip(t / 0.35, 0, 1) ** 0.7 * (1 - 0.35 * np.clip((t - 0.95) / 0.7, 0, 1))
    f = (56 + 4 * i) * (0.85 + 0.3 * rise)
    shape = ((320, 220, 1.0), (760, 300, 0.8), (1700, 500, 0.35), (2600, 700, 0.12))
    voice = buzz(n, f, shape, rough=0.25, rng=rng, top=3500)
    under = np.sin(TAU * np.cumsum(f / 2) / RATE)
    breath = shaped(n, rng, lambda q: band(q, 150, 2800) * sum(peak(q, c, w, g) for c, w, g in shape))
    chest = shaped(n, rng, lambda q: band(q, 40, 220))
    env = np.clip(t / 0.25, 0, 1) ** 1.5 * np.clip((1.85 - t) / 0.6, 0, 1)
    return (0.8 * voice + 0.2 * under + 0.6 * breath + 0.5 * chest) * env


def boss_hurt(rng, i):
    """A boss is hurt: a crunch of iron and a short cry that bends down. It
    comes with every hit that tells, more than once a second in a fight, so
    the iron is noise in wide resonances: a ringing crunch, so often, was a
    xylophone."""
    n = length(0.6)
    t = seconds(n)
    f = 190 * (0.7 ** np.clip(t / 0.4, 0, 1))
    cry = buzz(n, f, ((650, 300, 1.0), (1150, 400, 0.7), (2500, 600, 0.25)), rough=0.2, rng=rng) * ad(n, 0.01, 0.5)
    modes = [(c * rng.uniform(0.9, 1.1), g) for c, g in ((530, 1.0), (1460, 0.6), (2290, 0.35))]
    crunch = shaped(n, rng, lambda q: sum(peak(q, c, 0.25 * c, g) for c, g in modes)) * ad(n, 0.001, 0.12)
    return cry + 0.6 * crunch + 0.4 * hiss(n, rng, 600, 3500) * ad(n, 0.0005, 0.03)


def boss_dies(rng, i):
    """A boss dies: its roar sinks to nothing, iron falls, the ground shakes."""
    n = length(2.8)
    t = seconds(n)
    f = 120 * (0.35 ** np.clip(t / 2.2, 0, 1))
    voice = buzz(n, f, ((500, 250, 1.0), (1000, 350, 0.6), (2300, 600, 0.2)), rough=0.15, rng=rng)
    voice *= np.clip(t / 0.1, 0, 1) * np.clip((2.4 - t) / 0.8, 0, 1)
    rumble = shaped(n, rng, lambda q: band(q, 30, 300)) * np.clip(t / 0.8, 0, 1) * np.clip((t[-1] - t) / 1.2, 0, 1)
    crashes = np.zeros(n)
    for when, f0 in ((0.9, 380), (1.5, 290), (2.1, 430)):
        crashes += at(clang(rng, 0)[:length(1.0)] * np.exp(-seconds(length(1.0)) / 0.4) * 0.6
                      + blast(rng, 0.2, 1.0) * 0.5, when, n)
    return 0.8 * voice + 0.7 * rumble + 0.6 * crashes


def map_unfolds(rng, i):
    """Paper unfolds: three crisp crackles of a folded sheet."""
    n = length(0.6)
    x = np.zeros(n)
    for k in range(3):
        m = length(0.13)
        crinkle = crackle(m, 500, rng, 1500, 5800, size=(0.2, 1.0), ms=(0.3, 1.0))
        body = hiss(m, rng, 1200, 5000) * 0.3
        x += at((crinkle + body) * np.sin(np.pi * seconds(m) / seconds(m)[-1]), 0.05 + 0.17 * k, n)
    return x


def slurp(rng, i):
    """The Damp drinks light: a long cold draw that closes, as if sucked away,
    and a drop into the low."""
    n = length(1.2)
    t = seconds(n)
    x = swept(n, rng, lambda s: 3500 * (180 / 3500) ** min(s / 0.9, 1.0), 1.4, 60.0)
    env = np.clip(t / 0.85, 0, 1) ** 2 * np.clip((0.93 - t) / 0.03, 0, 1)
    sink = glide_sine(n, 220, 45, 0.15) * np.clip((t - 0.75) / 0.1, 0, 1) * np.exp(-np.maximum(t - 0.85, 0) / 0.08)
    return x * env + 0.5 * sink


def choir_voice(rng, i):
    """One voice of the Cathedral singing "ah" at A4, swelling and fading
    (the game picks the note): two singers a little apart, with breath, whose
    vibrato comes in as the note opens."""
    n = length(1.8)
    t = seconds(n)
    shape = ((800, 160, 1.0), (1200, 180, 0.45), (2800, 300, 0.16), (3600, 350, 0.06))
    voice = np.zeros(n)
    for k, (detune, speed, a) in enumerate(((1.0, 5.2, 1.0), (1.004, 5.7, 0.7))):
        wave = 1 + 0.007 * np.sin(TAU * speed * t + k) * np.clip((t - 0.25) / 0.4, 0, 1)
        voice += a * buzz(n, hz(69) * detune * wave, shape, top=5000)
    breath = shaped(n, rng, lambda q: band(q, 500, 4000) * sum(peak(q, c, w, g) for c, w, g in shape))
    env = np.clip(t / 0.35, 0, 1) ** 2 * np.clip((t[-1] - t) / 0.6, 0, 1) ** 1.5
    return (voice + 0.12 * breath) * env


def whistle(rng, i):
    """The train: a steam whistle of three pipes, with the breath of steam."""
    n = length(1.4)
    t = seconds(n)
    x = np.zeros(n)
    for note, a in ((69, 1.0), (73, 0.8), (76, 0.7)):
        f = hz(note) * (1 - 0.04 * np.exp(-t / 0.08))
        ph = TAU * np.cumsum(f) / RATE
        x += a * (np.sin(ph) + 0.25 * np.sin(2 * ph) + 0.1 * np.sin(3 * ph))
    steam = hiss(n, rng, 1000, 5000)
    env = np.clip(t / 0.06, 0, 1) * np.clip((t[-1] - t) / 0.25, 0, 1)
    return (0.5 * x + 0.3 * steam) * env


def puff(rng, i):
    """A puff of steam, as a second leap pushes off the air: a breath that
    opens upwards, and the push of it."""
    n = length(0.24)
    steam = swept(n, rng, lambda s: (900 + 100 * i) * (2600 / (900 + 100 * i)) ** min(s / 0.12, 1.0), 1.2, 250.0)
    return steam * ad(n, 0.006, 0.18) + 0.4 * body(n, 170, 110, 0.02, 0.05)


def fizzle(rng, i):
    """A dash that cannot be: the flame gathers itself and chokes. A short
    rush cut off after a moment, two or three crackles as it sputters, and
    the small push of it; much less than a dash, and without its swell."""
    n = length(0.3)
    t = seconds(n)
    rush = swept(n, rng, lambda s: 1600 * (500 / 1600) ** min(s / 0.12, 1.0), 1.0, 150.0) * ad(n, 0.012, 0.2)
    choke = np.clip(1.0 - (t - 0.07) / 0.03, 0.15, 1.0)
    times = [0.075 + 0.035 * k + rng.uniform(0.0, 0.012) for k in range(2 + i % 2)]
    sputter = scatter(n, times, (0.8, 0.5, 0.3), lambda k: click(rng, 900, 4200, rng.uniform(0.8, 1.6)))
    return 0.8 * rush * choke * flicker(n, rng, 30, 90, 0.5) + 0.5 * sputter + 0.3 * body(n, 140, 90, 0.02, 0.06)


def burrow(rng, i):
    """Through loose ground: grit that scrapes and a low push."""
    n = length(0.45)
    grains = crackle(n, 350, rng, 1200, 4500, size=(0.1, 0.7), ms=(0.6, 2.0))
    push = shaped(n, rng, lambda f: band(f, 60, 500)) * 0.6
    return (grains + push) * np.sin(np.pi * seconds(n) / seconds(n)[-1]) ** 0.7


def warming(rng, i):
    """A pipe that has gone cold warms before Marl speaks: two or three ticks
    of metal that expands and a breath of crackle, short and low (it sounds
    through the pipe)."""
    n = length(0.16)
    t = seconds(n)
    count = 2 + i % 2
    ticks = scatter(n, np.sort(rng.uniform(0.01, 0.12, count)), rng.uniform(0.3, 0.8, count),
                    lambda k: ring(length(0.03), ((rng.uniform(1500, 2800), 1.0, 0.02),), rng))
    fizz = crackle(n, 50, rng, 900, 3200, size=(0.05, 0.3))
    return (ticks + 0.4 * fizz) * np.clip(t / 0.02, 0, 1) * np.clip((0.16 - t) / 0.04, 0, 1)


# ---- All of them ------------------------------------------------------------


def effect(name, make, count, seed, level, spread=0, wobble=0.0, flags=0, room=False, rate=RATE, even=False):
    """An effect of `count` variants of make(rng, i); even: chosen to be
    about as loud as each other (chosen)."""
    takes = chosen(name, count, make, seed, rate) if even else variants(name, count, make, seed, rate)
    return Effect(name, takes, level, spread, wobble, flags, True, room)


# What must sound the moment it is asked for, without waiting for the disk:
# what the hero does, the warning, the menus, the crackle before Marl speaks.
AT_ONCE = EFFECT_READY
# What comes again and again in a fight, and steps back by itself when it
# does (synth.c's synth_play): the hues, what they strike, small beasts.
CROWD = EFFECT_CROWD
# What the loops make room for a moment: blasts, bosses, the ends of iron.
BIG = EFFECT_BIG
# Heard in play (a walk through the first stratum at the game's own levels,
# voice 7, music 6, effects 7), the effects stood some 6 dB over the music
# on the whole and up to 9 in fights. All but SFX_WARN, which must be heard
# over everything, are this much softer than their levels say.
IN_PLAY = 10 ** (-4.0 / 20)


def all_effects():
    """SFXS + 1 effects in the order of sound.h, then CRACKLE."""
    out = [None] * (SFXS + 1)
    for k in range(8):
        out[k] = effect("spit " + HUES[k], SPITS[k], HUE_TAKES, 10 + k, SPIT_LEVEL[k], spread=90, wobble=0.15,
                        flags=AT_ONCE | CROWD, even=True)
        out[8 + k] = effect("hit " + HUES[k], HITS[k], HUE_TAKES, 20 + k, HIT_LEVEL[k], spread=60, wobble=0.12,
                            flags=AT_ONCE | CROWD, even=True)
    # The game plays the leap at loud 130 and the steps at 26: in play the leap
    # stood 18 dB over the steps, so it is 4 dB softer and they 6 dB louder.
    out[16] = effect("leap", leap, 3, 30, 0.27, spread=80, wobble=0.15, flags=AT_ONCE)
    # A landing as loud as the game says squared: the soft ones of every
    # stride near the steps, the hard ones from high up as hard as before.
    out[17] = effect("land", land, 3, 31, 0.55, spread=80, wobble=0.1, flags=AT_ONCE | EFFECT_STEEP)
    out[18] = effect("dash", dash, 3, 32, 0.34, spread=60, wobble=0.1, flags=AT_ONCE)
    out[19] = effect("step", step, 6, 33, 0.64, spread=200, wobble=0.3, flags=AT_ONCE)
    out[20] = effect("hurt", hurt, 2, 34, 0.57, spread=50, wobble=0.05, flags=AT_ONCE | EFFECT_STAY)
    out[21] = effect("last ember", last_ember, 1, 35, 0.29)
    out[22] = effect("revive", revive, 1, 36, 0.42, room=True)
    out[23] = effect("mote", mote, 2, 37, 0.15, wobble=0.1)
    out[24] = effect("ember", ember, 2, 38, 0.18, spread=30, wobble=0.1, flags=CROWD)
    out[25] = effect("no", no, 1, 39, 0.33, flags=EFFECT_CLEAR | EFFECT_READY)
    out[26] = effect("menu move", menu_move, 1, 40, 0.29, spread=20, flags=EFFECT_CLEAR | EFFECT_READY)
    out[27] = effect("menu pick", menu_pick, 1, 41, 0.18, flags=EFFECT_CLEAR | EFFECT_READY)
    out[28] = effect("menu back", menu_back, 1, 42, 0.19, flags=EFFECT_CLEAR | EFFECT_READY)
    out[29] = effect("buy", buy, 1, 43, 0.26, flags=EFFECT_CLEAR)
    out[30] = effect("blast small", lambda rng, i: blast(rng, 0.0, 0.6), 5, 44, 0.482, spread=80, wobble=0.1,
                     flags=CROWD, room=True, even=True)
    out[31] = Effect("blast", [shot("blast %d" % k, blast(np.random.default_rng(450 + k), 0.5, 1.6))
                               for k in range(2)], 0.854, 60, 0.1, BIG, True, True)
    out[32] = Effect("blast big", [shot("blast big %d" % k, blast(np.random.default_rng(460 + k), 1.0, 2.8))
                                   for k in range(2)], 0.938, 30, 0.0, BIG, True, True)
    out[33] = effect("crumble", crumble, 3, 47, 0.50, spread=80, wobble=0.1, flags=CROWD, room=True)
    # Struck iron comes in a fight with a locomotive up to eight times a second,
    # in the register of the boss's music: 1.5 dB softer.
    out[34] = effect("clang", clang, 3, 48, 0.354, spread=60, wobble=0.1, flags=CROWD, room=True)
    out[35] = effect("glass", glass_breaks, 3, 49, 0.48, spread=60, wobble=0.1, room=True)
    out[36] = effect("ice", ice, 3, 50, 0.71, spread=80, wobble=0.1, room=True)
    out[37] = effect("freeze", freeze, 1, 51, 0.51, spread=40, room=True)
    out[38] = effect("zap", zap, 2, 52, 0.50, spread=60, wobble=0.1, flags=CROWD)
    out[39] = effect("splash", splash, 3, 53, 0.56, spread=80, wobble=0.1, flags=CROWD, room=True)
    out[40] = effect("whoosh", whoosh, 2, 54, 0.50, spread=60, wobble=0.08, room=True)
    out[41] = effect("gate", gate, 1, 55, 0.54, room=True)
    out[42] = effect("socket", socket, 1, 56, 0.27, room=True)
    out[43] = effect("lever", lever, 1, 57, 0.52, spread=40, room=True)
    out[44] = effect("valve", valve, 1, 58, 0.27, room=True)
    out[45] = effect("bell", bell, 1, 59, 0.30, room=True)
    out[46] = effect("chirp", chirp_small, 3, 60, 0.19, spread=120, wobble=0.1, flags=CROWD)
    out[47] = effect("croak", croak, 2, 61, 0.55, spread=80, wobble=0.1, room=True)
    out[48] = effect("flutter", flutter, 2, 62, 0.39, spread=80, wobble=0.1, flags=CROWD)
    out[49] = effect("skitter", skitter, 2, 63, 0.70, spread=100, wobble=0.15, flags=CROWD)
    out[50] = effect("squish", squish, 3, 64, 0.35, spread=100, wobble=0.1, flags=CROWD)
    out[51] = effect("beast hurt", beast_hurt, 3, 65, 0.368, spread=100, wobble=0.1, flags=CROWD)
    out[52] = effect("beast dies", beast_dies, 1, 66, 0.44, spread=100, room=True)
    out[53] = effect("spat", spat, 2, 67, 0.32, spread=80, wobble=0.1, flags=CROWD)
    out[54] = effect("warn", warn, 1, 68, 0.65, flags=EFFECT_WARN | EFFECT_READY, rate=FULL_RATE)
    out[55] = effect("roar", roar, 2, 69, 0.82, flags=BIG, room=True)
    out[56] = effect("boss hurt", boss_hurt, 2, 70, 0.68, spread=60, flags=CROWD, room=True)
    out[57] = effect("boss dies", boss_dies, 1, 71, 0.757, flags=BIG, room=True)
    out[58] = effect("map", map_unfolds, 1, 72, 0.37, spread=40, flags=EFFECT_CLEAR)
    out[59] = effect("slurp", slurp, 2, 73, 0.38, spread=60, room=True)
    out[60] = effect("choir", choir_voice, 1, 74, 0.21, room=True)
    out[61] = effect("whistle", whistle, 1, 75, 0.36, room=True)
    out[62] = effect("puff", puff, 3, 76, 0.25, spread=80, wobble=0.15, flags=AT_ONCE)
    out[63] = effect("burrow", burrow, 3, 77, 0.23, spread=80, wobble=0.15)
    out[71] = effect("fizzle", fizzle, 2, 87, 0.175, spread=60, wobble=0.1, flags=AT_ONCE)
    out[72] = effect("small dies", small_dies, 3, 88, 0.202, spread=60, wobble=0.1, flags=CROWD, even=True)
    import cries                     # they build on this module's means
    import wreck
    for k, make in enumerate(cries.CRIES):
        out[64 + k] = effect("cry " + cries.NAMES[k], make, 1, 80 + k, cries.LEVELS[k], flags=BIG, room=True)
    out[73] = effect("boiler", wreck.boiler, 1, 89, 0.613, flags=BIG, room=True)
    out[74] = effect("wreck", wreck.wreck, 1, 90, 0.573, flags=BIG, room=True)
    out[75] = effect("brakes", wreck.brakes, 1, 91, 0.835, flags=BIG, room=True)
    out[CRACKLE] = effect("crackle", warming, 3, 78, 0.12, flags=AT_ONCE)
    for k in range(SFXS):
        if out[k] is not None and not out[k].flags & EFFECT_WARN:
            out[k].level *= IN_PLAY
    return out
