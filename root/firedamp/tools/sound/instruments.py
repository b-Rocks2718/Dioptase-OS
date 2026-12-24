"""FIREDAMP's instruments, made from numbers (dsp.py).

Two kinds:

- held (sustained): reeds, bows, pipes, voices, brass. Played by a section
  of players (ensemble), each a little off the note, its pitch wandering and,
  for bows and voices, singing a vibrato of its own; the partials are read
  through the resonances of a body or a mouth at the frequency they have at
  each moment, so that they flicker as they move. A beginning of its own
  (the bow or the breath, a swell, the vibrato growing), then a loop of a few
  seconds in which everything goes round a whole number of times, so that it
  can be held as long as a note lasts.
- struck: iron, bells, glass, wood, strings that are plucked. Their modes are
  laid on the same grid; the recording keeps how the brighter modes die away
  against the slowest one, and loops once only the slow ones are left. The
  slowest one's own fall is left to the synthesizer's envelope (decay), so
  that every recording uses all 8 bits for as long as it is heard.

Pitches are MIDI notes (60 is middle C). Zones are recorded near their middle
and cover a few semitones either way. Everything is band-limited below about
4.5 kHz, because the mixer runs at 12.5 kHz and notes are moved up by up to
half an octave.
"""
import functools

import numpy as np

from bank import Instrument, Recording
from dsp import (RATE, TAU, band, decay, envelope, fade, filtered, grid, highpass, hz, lowpass, note_of, peak,
                 periodic_noise, seconds)

LOW_RATE = 6250                      # for what has nothing above 2.5 kHz


def rise(t, length, delay=0.0):
    """0 before delay, 1 from delay + length, a smooth S between."""
    x = np.clip((t - delay) / max(length, 1e-6), 0.0, 1.0)
    return x * x * (3 - 2 * x)


CENT = np.log(2) / 1200.0            # a cent, as a fraction of the frequency


class Player:
    """One player of a held sound (ensemble): how far off the note it plays
    (cents) and how loud; how far its pitch wanders, slowly (cents, rms); its
    vibrato (peak cents, cycles a second, the second it begins and the seconds
    it takes to grow); and how late it comes in (seconds). A player alone
    also lets the vibrato breathe: its depth swings by up to `swing` of
    itself and its speed drifts by up to `drift` (a vibrato that never
    changed was heard as a loop)."""

    def __init__(self, cents=0.0, gain=1.0, wander=3.0, vibrato=0.0, speed=5.5, vib_from=0.2, vib_over=0.3,
                 late=0.0, swing=0.0, drift=0.0):
        self.cents, self.gain, self.wander = cents, gain, wander
        self.vibrato, self.speed, self.vib_from, self.vib_over, self.late = vibrato, speed, vib_from, vib_over, late
        self.swing, self.drift = swing, drift


def section(count, spread, gain_low, wander, vibrato, speed, rng, vib_from=0.1, vib_over=0.3, late=0.03):
    """count Players of a section, scattered within +-spread cents, each with
    its own loudness, vibrato speed and entry, from random numbers rng."""
    out = []
    for k in range(count):
        out.append(Player(cents=rng.uniform(-spread, spread) if k else 0.0, gain=rng.uniform(gain_low, 1.0),
                          wander=wander, vibrato=vibrato * rng.uniform(0.7, 1.2),
                          speed=speed * rng.uniform(0.88, 1.12), vib_from=vib_from * rng.uniform(0.5, 1.0),
                          vib_over=vib_over, late=rng.uniform(0.0, late) if k else 0.0))
    return out


def wobble(n, loop, rng, size, fastest, rate=RATE):
    """A slow random curve, rms `size` over a loop, made of sines that go
    round a whole number of times in `loop` seconds, none faster than
    `fastest` Hz: it repeats with the loop, and its mean over a loop is 0."""
    t = seconds(n, rate)
    out = np.zeros(n)
    for j in range(1, max(1, int(fastest * loop)) + 1):
        out += rng.standard_normal() / j * np.sin(TAU * j / loop * t + rng.uniform(0, TAU))
    r = np.sqrt(np.mean(out[:int(round(loop * rate))] ** 2))
    return out * (size / r) if r > 0 else out


def ensemble(name, notes, spectrum, players, loop=3.0, attack=0.5, rate=RATE, noise=None, pitched=0.5,
             speak=None, bump=None, scoop=0.0, swell=None, seed=1, top_hz=None):
    """Recordings of a held sound at each note, played by `players` together.
    spectrum(f0, f, k) is the loudness of partial k of a note at f0 when it
    sounds at f Hz; it is read again at every sample as vibrato and wander
    move the partial, so that partials swell and fade as they pass through
    the resonances of a body or a mouth, as in a real instrument (a fixed
    spectrum in a short loop was heard as static, "General MIDI"). noise is
    (shape(f), loudness, how much louder it is while the note begins): bow or
    breath, `pitched` of it pulsing with the first player's pitch. speak(k)
    is the fraction of the attack that partial k takes to come in, bump(k)
    how far it overshoots on the way; scoop: cents the pitch starts below;
    swell: (loudness at the start, seconds) of a swell to full.

    Every entry, scoop, swell and growing vibrato has finished when the loop
    begins, after `attack` seconds; every vibrato and wander goes round a
    whole number of times in the loop's `loop` seconds, and every player's
    frequency is on the loop's grid, so the loop has no seam."""
    for pl in players:
        if pl.late + 0.8 * attack > attack or (pl.vibrato and pl.vib_from + pl.vib_over > attack):
            raise ValueError("%s: a player comes in at %.2f s or its vibrato grows until %.2f s, after the attack "
                             "of %.2f s, so the loop would not repeat" % (name, pl.late + 0.8 * attack,
                                                                         pl.vib_from + pl.vib_over, attack))
    if swell and swell[1] > attack:
        raise ValueError("%s: the swell lasts %.2f s, longer than the attack of %.2f s" % (name, swell[1], attack))
    rng = np.random.default_rng(seed)
    top_hz = top_hz or rate * 0.42
    n_att = int(round(attack * rate))
    n_loop = int(round(loop * rate))
    n = n_att + n_loop
    t = seconds(n, rate)
    out = []
    for note in notes:
        f0 = grid(hz(note), loop)
        x = np.zeros(n)
        lead = None
        for pl in players:
            fp = grid(f0 * 2 ** (pl.cents / 1200.0), loop)
            m = wobble(n, loop, rng, pl.wander * CENT, 1.5, rate)
            if pl.vibrato:
                speed = max(1, round(pl.speed * loop)) / loop
                depth = pl.vibrato * CENT * (1 + 0.15 * np.sin(TAU * t / loop + rng.uniform(0, TAU)))
                turn = TAU * speed * t + rng.uniform(0, TAU)
                if pl.swing:
                    depth = depth * (1 + pl.swing * (0.7 * np.sin(TAU * 2 * t / loop + rng.uniform(0, TAU))
                                                     + 0.3 * np.sin(TAU * 5 * t / loop + rng.uniform(0, TAU))))
                if pl.drift:
                    # Speed * (1 + drift * cos): the phase gains a sine that
                    # goes round three times a loop, so the loop still closes.
                    turn = turn + pl.drift * speed * loop / 3 * np.sin(TAU * 3 * t / loop + rng.uniform(0, TAU))
                m = m + depth * rise(t, pl.vib_over, pl.vib_from) * np.sin(turn)
            if scoop:
                m = m - scoop * CENT * (1 - rise(t, attack * 0.5, pl.late))
            phase = TAU * np.cumsum(fp * (1 + m)) / rate
            if lead is None:
                lead = phase
            flutter = 1 + wobble(n, loop, rng, 0.04, 3.0, rate)
            span = 1 + float(np.max(np.abs(m)))
            k = 1
            while k * fp * span < top_hz:
                a = spectrum(f0, k * fp * (1 + m), k)
                env = rise(t, attack * 0.8 * (speak(k) if speak else 1.0), pl.late)
                if bump:
                    env = env * (1 + bump(k) * np.where(t < attack, np.sin(np.pi * t / attack), 0.0))
                x += pl.gain * a * env * flutter * np.sin(k * phase + rng.uniform(0, TAU))
                k += 1
        if noise:
            shape, level, louder = noise
            nz = np.tile(periodic_noise(n_loop, shape, rng, rate), n // n_loop + 2)[:n]
            nz *= 1 - pitched + pitched * (0.5 + 0.5 * np.cos(lead))
            env = rise(t, attack * 0.5)
            if louder:
                env = env + louder * np.clip(1 - t / attack, 0, 1) ** 2 * rise(t, 0.008)
            x += level * nz * env * np.max(np.abs(x)) / 3
        if swell:
            x *= swell[0] + (1 - swell[0]) * rise(t, swell[1])
        out.append(Recording("%s %d" % (name, note), x, rate, note_of(f0), loop=n_att))
    return out


def resonances(seed, low, high, count, width=(0.06, 0.16), gain=(0.3, 1.0)):
    """count resonances of a body between low and high Hz, spaced and sized
    at random (fixed by seed): (centre, width, gain) for peak()."""
    rng = np.random.default_rng(seed)
    centres = np.sort(np.exp(rng.uniform(np.log(low), np.log(high), count)))
    return tuple((c, c * rng.uniform(*width), rng.uniform(*gain)) for c in centres)


def response(f, modes, floor):
    """Magnitude at f of a body with these resonances over a floor."""
    out = floor
    for c, w, g in modes:
        out = out + peak(f, c, w, g)
    return out


def struck(name, notes, modes, loop=0.5, length=0.8, rate=RATE, hit=None, seed=2):
    """Recordings of a struck sound: modes(f0) is a list of (frequency,
    loudness, seconds to fall 60 dB); hit(n, rng) is the noise of the blow.
    Returns the recordings and the fall of the slowest mode, which the
    instrument's envelope takes over."""
    rng = np.random.default_rng(seed)
    out = []
    slowest = 0.0
    for note in notes:
        f0 = grid(hz(note), loop)
        ms = [(grid(f, loop), a, t60) for f, a, t60 in modes(f0) if f < rate * 0.45]
        slow = max(t60 for _, a, t60 in ms if a >= 0.2 * max(a2 for _, a2, _ in ms))
        slowest = max(slowest, slow)
        n_end = int(round(length * rate))
        n_loop = int(round(loop * rate))
        n = n_end + n_loop
        t = seconds(n, rate)
        x = np.zeros(n)
        for f, a, t60 in ms:
            # The mode's fall against the slowest; constant once the loop begins.
            rel = 10 ** (-3.0 * np.minimum(t, length) * (1.0 / t60 - 1.0 / slow))
            x += a * rel * np.sin(TAU * f * t + rng.uniform(0, TAU))
        if hit is not None:
            h = hit(n, rng)
            x[:len(h)] += h[:n] * np.max(np.abs(x[:int(0.05 * rate)] + 1e-9))
        out.append(Recording("%s %d" % (name, note), x, rate, note_of(f0), loop=n_end))
    return out, slowest


def blow(n, rng, rate=RATE, low=800, high=4500, ms=6.0, level=0.5):
    """The click of something hard striking."""
    m = int(rate * ms * 6 / 1000)
    x = filtered(rng.standard_normal(m), lambda f: band(f, low, high), rate)
    return level * x * np.exp(-seconds(m, rate) / (ms / 1000.0)) / (np.max(np.abs(x)) + 1e-9)


def one_shot(name, x, rate=RATE, note=60.0):
    """A recording played once, faded at its end, with a little silence after
    it."""
    x = np.asarray(x, float)
    x = fade(x, 0.0, 0.01, rate)
    return Recording(name, np.concatenate([x, np.zeros(4)]), rate, note)


# ---- Held -------------------------------------------------------------------


@functools.lru_cache(None)
def harmonium():
    """The Stokers' reed organ: a warm reed, a second one a little apart that
    beats slowly against it, the bellows' breath, and the pressure of the
    pedals that comes and goes. Soft, as a reed organ's gentlest stop: its
    harmonics fall faster than a bare reed's and its formant is low and
    broad (a brighter reed, and more so with its low middle cut away, was
    heard as nasal, wheezy and like an accordion)."""
    def spectrum(f0, f, k):
        """Loudness of harmonic k at f: falling, through the reed's formants."""
        a = k ** -1.1 * (0.6 + peak(f, 900, 1200, 0.45) + peak(f, 2600, 900, 0.12)) * lowpass(f, 2800, 3)
        return a * highpass(f, 120, 2) * (0.75 if k == 2 else 1.0)
    rng = np.random.default_rng(12)
    players = [Player(0.0, 1.0, wander=1.5), Player(4.0, 0.3, wander=1.5)]
    recs = ensemble("harmonium", (50, 60, 69), spectrum, players, loop=3.0, attack=0.25,
                    noise=(lambda f: band(f, 400, 2600), 0.05, 1.5), pitched=0.6,
                    speak=lambda k: 0.55 + 0.45 * min(k, 12) / 12, seed=11)
    # The bellows: pressure that rises and falls a little, slowly.
    for r in recs:
        n = len(r.data)
        r.data = r.data * (1 + wobble(n, 3.0, rng, 0.05, 0.7))
    return Instrument("harmonium", list(zip(recs, (55, 64, 127))), attack=0.03, release=0.35, level=0.25)


# Resonances of the wooden box of a violin; a cello's are the same shape about
# 2.3 times lower. Many, close together, so that vibrato makes the partials
# flicker as they move through them.
VIOLIN_BOX = resonances(201, 260, 3400, 14)


def string_body(f, low=1.0, hill=2300.0):
    """The box of a bowed string `low` times as high as a violin's: its
    resonances, the bridge's broad hill near `hill` Hz, and the fall above."""
    box = response(f / low, VIOLIN_BOX, 0.3)
    return (box + peak(f, hill, hill * 0.7, 0.45)) * lowpass(f, 3400, 3)


def bowed(f0, f, k, low, tilt, hill=2300.0, clear=0.0):
    """Partial k of a bowed string through its box: a bowed string's
    partials fall as 1/k (tilt bends that), and the bow leaves out a few;
    clear takes some of the 200-450 Hz away, where the low parts of a full
    piece pile up (heard as mud)."""
    return k ** -tilt * string_body(f, low, hill) * (0.6 if k % 7 == 0 else 1.0) * (1 - clear * peak(f, 300, 260))


@functools.lru_cache(None)
def low_strings():
    """Cellos and basses together, bowed slowly: six players, each with its
    own vibrato and wander."""
    rng = np.random.default_rng(21)
    players = section(6, 7.0, 0.6, 4.0, 12.0, 5.0, rng, vib_from=0.15, vib_over=0.3, late=0.08)
    recs = ensemble("low strings", (38, 47, 56), lambda f0, f, k: bowed(f0, f, k, 0.45, 1.05, 1900.0, 0.4), players,
                    loop=3.0, attack=0.5, noise=(lambda f: band(f, 500, 3200) * (0.6 + peak(f, 1600, 1400)), 0.09, 2.0),
                    pitched=0.6, speak=lambda k: 0.6 + 0.4 * min(k, 10) / 10, seed=21)
    return Instrument("low strings", list(zip(recs, (42, 51, 127))), attack=0.10, release=0.45, level=0.37)


@functools.lru_cache(None)
def short_strings():
    """Low strings bowed short and hard, the bow biting at once: the pulse of
    danger. Four players, no vibrato (the notes are short)."""
    rng = np.random.default_rng(24)
    players = section(4, 6.0, 0.7, 3.0, 0.0, 5.0, rng, late=0.012)
    recs = ensemble("short strings", (38, 47, 56), lambda f0, f, k: bowed(f0, f, k, 0.45, 0.95, 1900.0, 0.4), players,
                    loop=1.0, attack=0.06, noise=(lambda f: band(f, 700, 3500), 0.14, 4.0), pitched=0.7, seed=24)
    return Instrument("short strings", list(zip(recs, (42, 51, 127))), attack=0.0, release=0.08, level=0.26)


@functools.lru_cache(None)
def cello():
    """One cello, for a line of its own, as a player would bow it: the bow's
    noise first, the note swelling a little, and a vibrato that comes in only
    once the note has begun (a vibrato from the first moment, and no swell,
    were heard as stiff)."""
    player = Player(0.0, 1.0, wander=2.0, vibrato=16.0, speed=5.3, vib_from=0.22, vib_over=0.4, swing=0.3,
                    drift=0.07)
    recs = ensemble("cello", (45, 53, 60), lambda f0, f, k: bowed(f0, f, k, 0.45, 1.1, 1800.0, 0.2), [player],
                    loop=5.0, attack=0.7, noise=(lambda f: band(f, 600, 3500) * (0.5 + peak(f, 1500, 1200)), 0.11, 3.0),
                    pitched=0.7, speak=lambda k: 0.5 + 0.5 * min(k, 10) / 10, swell=(0.7, 0.6), seed=22)
    return Instrument("cello", list(zip(recs, (49, 56, 127))), attack=0.06, release=0.4, level=0.29)


@functools.lru_cache(None)
def high_strings():
    """Violins, far away and soft (over the fingerboard): six players, each
    with its own vibrato."""
    rng = np.random.default_rng(23)
    players = section(6, 6.0, 0.6, 3.0, 14.0, 5.8, rng, vib_from=0.15, vib_over=0.3, late=0.08)
    recs = ensemble("high strings", (69, 78, 87), lambda f0, f, k: bowed(f0, f, k, 1.0, 1.3), players,
                    loop=3.0, attack=0.5, noise=(lambda f: band(f, 1500, 4500), 0.08, 1.0), pitched=0.5,
                    speak=lambda k: 0.7 + 0.3 * min(k, 10) / 10, seed=23)
    return Instrument("high strings", list(zip(recs, (73, 82, 127))), attack=0.18, release=0.6, level=0.28)


@functools.lru_cache(None)
def flute():
    """A low wooden flute of the Stokers, played softly: nearly a sine, a few
    soft harmonics, much breath, a chiff as the note speaks, and a vibrato
    that comes late and is never quite the same twice. The tune of the
    Cinder Galleries."""
    def spectrum(f0, f, k):
        """Harmonic k: the fundamental strong, the rest falling fast."""
        a = (1.0, 0.32, 0.16, 0.06, 0.035, 0.02)[k - 1] if k <= 6 else 0.02 * (6.0 / k) ** 2
        return a * lowpass(f, 3500, 2)
    player = Player(0.0, 1.0, wander=3.0, vibrato=9.0, speed=5.0, vib_from=0.3, vib_over=0.4, swing=0.4, drift=0.08)
    recs = ensemble("flute", (67, 74, 81), spectrum, [player], loop=4.0, attack=0.75,
                    noise=(lambda f: band(f, 800, 5000) * (0.5 + peak(f, 2500, 2500)), 0.25, 2.0), pitched=0.4,
                    speak=lambda k: 0.4 + 0.6 * min(k, 4) / 4, bump=lambda k: 0.6 if k in (2, 3) else 0.0,
                    swell=(0.75, 0.5), seed=61)
    return Instrument("flute", list(zip(recs, (70, 77, 127))), attack=0.04, release=0.3, level=0.3)


def vowel(f, formants):
    """Magnitude of the resonances (centre, width, gain) of a vowel at f."""
    return sum(peak(f, c, w, g) for c, w, g in formants) + 0.02


AAH_LOW = ((650, 110, 1.0), (1080, 130, 0.5), (2450, 200, 0.22), (3300, 300, 0.1))
AAH_HIGH = ((800, 130, 1.0), (1200, 150, 0.45), (2800, 250, 0.2), (3600, 300, 0.08))
OOH = ((370, 80, 1.0), (800, 110, 0.35), (2400, 220, 0.06))


@functools.lru_cache(None)
def choir():
    """Voices singing "ah", men below and women above: seven singers to a
    part, each with a vibrato of its own, so that the vowel shimmers."""
    def spectrum_low(f0, f, k):
        """Harmonic k of the men's "ah"."""
        return k ** -0.9 * vowel(f, AAH_LOW) * lowpass(f, 3800, 3)

    def spectrum_high(f0, f, k):
        """Harmonic k of the women's "ah"."""
        return k ** -0.9 * vowel(f, AAH_HIGH) * lowpass(f, 4200, 3)
    rng = np.random.default_rng(31)
    singers = section(7, 9.0, 0.55, 5.0, 26.0, 5.4, rng, vib_from=0.15, vib_over=0.3, late=0.1)
    breath_low = (lambda f: vowel(f, AAH_LOW) * band(f, 300, 4000), 0.10, 0.0)
    breath_high = (lambda f: vowel(f, AAH_HIGH) * band(f, 300, 4000), 0.10, 0.0)
    lo = ensemble("choir", (55,), spectrum_low, singers, loop=3.0, attack=0.5, noise=breath_low, pitched=0.3, seed=31)
    hi = ensemble("choir", (64, 72), spectrum_high, singers, loop=3.0, attack=0.5, noise=breath_high, pitched=0.3,
                  seed=32)
    return Instrument("choir", [(lo[0], 59), (hi[0], 68), (hi[1], 127)], attack=0.25, release=0.7, level=0.32)


@functools.lru_cache(None)
def hum():
    """Voices humming with closed lips, "mm" going to "oo": for the lullaby.
    Four singers, gently wavering."""
    rng = np.random.default_rng(33)
    singers = section(4, 7.0, 0.6, 4.0, 16.0, 5.0, rng, vib_from=0.2, vib_over=0.4, late=0.1)
    spectrum = lambda f0, f, k: k ** -1.3 * vowel(f, OOH) * lowpass(f, 2500, 3)
    recs = ensemble("hum", (58, 66, 74), spectrum, singers, loop=3.0, attack=0.6, seed=33)
    return Instrument("hum", list(zip(recs, (62, 70, 127))), attack=0.3, release=0.8, level=0.32)


@functools.lru_cache(None)
def organ():
    """A pipe organ: an open principal with its octave rank, a second
    principal a hair apart so that the ranks beat slowly, wind in the pipes,
    and a little chiff as each pipe speaks. Darker than before (heard as a
    sawtooth buzz)."""
    def spectrum(f0, f, k):
        """Harmonic k of the principal and, on the even harmonics, of the
        octave rank above it: strong low, falling fast above."""
        a = k ** -1.5
        if k % 2 == 0:
            a += 0.35 * (k // 2) ** -1.4
        return a * lowpass(f, 3200, 3)
    recs = ensemble("organ", (36, 48, 62), spectrum, [Player(0.0, 1.0, wander=0.5), Player(1.5, 0.25, wander=0.5)],
                    loop=3.0, attack=0.15, noise=(lambda f: band(f, 800, 4000), 0.04, 3.0), pitched=0.3,
                    speak=lambda k: 0.3 if k == 2 else 0.5 + 0.5 * min(k, 10) / 10,
                    bump=lambda k: 0.8 if k == 2 else 0.0, seed=41)
    return Instrument("organ", list(zip(recs, (42, 55, 127))), attack=0.04, release=0.5, level=0.28)


def brass_spectrum(formant, bright):
    """A brass spectrum: harmonics through one broad formant at `formant` Hz,
    falling away above `bright` Hz."""
    def spectrum(f0, f, k):
        """Harmonic k, at frequency f, of the brass."""
        return (peak(f, formant, formant * 1.6, 1.0) + 0.25) * np.exp(-f / bright) * lowpass(f, 3600, 4)
    return spectrum


@functools.lru_cache(None)
def horns():
    """French horns, four of them, round and dark, a hair apart and not
    quite together: the brass of the Stokers' pumps and bands."""
    rng = np.random.default_rng(51)
    players = section(4, 6.0, 0.7, 2.5, 0.0, 5.0, rng, late=0.025)
    recs = ensemble("horns", (50, 59, 67), brass_spectrum(400, 950), players, loop=2.0, attack=0.15, scoop=30,
                    noise=(lambda f: band(f, 300, 2000), 0.03, 2.0), pitched=0.8,
                    speak=lambda k: 0.35 + 0.65 * min(k, 8) / 8, seed=51)
    return Instrument("horns", list(zip(recs, (54, 63, 127))), attack=0.05, release=0.35, level=0.28)


@functools.lru_cache(None)
def trombones():
    """Trombones, loud but round: four players, the bright partials held back
    and let through only as the note opens (a brighter brass was heard as
    shrill). The brass of the machines."""
    rng = np.random.default_rng(52)
    players = section(4, 6.0, 0.7, 2.5, 0.0, 5.0, rng, late=0.02)
    recs = ensemble("trombones", (42, 50, 58), brass_spectrum(500, 1450), players, loop=2.0, attack=0.12, scoop=25,
                    noise=(lambda f: band(f, 400, 2500), 0.035, 2.0), pitched=0.8,
                    speak=lambda k: 0.3 + 0.7 * min(k, 8) / 8, bump=lambda k: 0.35 if k >= 5 else 0.0, seed=52)
    return Instrument("trombones", list(zip(recs, (46, 54, 127))), attack=0.02, release=0.25, level=0.25)


@functools.lru_cache(None)
def bowed_metal():
    """A bowed saw, or a cymbal stroked with a bow: a few partials that do not
    agree, swelling in."""
    rng = np.random.default_rng(61)
    recs = []
    for note in (60, 72):
        loop = 1.0
        f0 = grid(hz(note), loop)
        n_att = int(0.35 * RATE)
        n = n_att + int(loop * RATE)
        t = seconds(n)
        x = np.zeros(n)
        for ratio, a in ((1.0, 1.0), (2.13, 0.35), (3.41, 0.22), (4.87, 0.12), (6.6, 0.06)):
            for off in (0.0, 1.0):
                f = grid(f0 * ratio + off, loop)
                x += a * (0.7 if off else 1.0) * rise(t, 0.3) * np.sin(TAU * f * t + rng.uniform(0, TAU))
        recs.append(Recording("bowed metal %d" % note, x, RATE, note_of(f0), loop=n_att))
    return Instrument("bowed metal", list(zip(recs, (66, 127))), attack=0.4, release=1.2, level=0.22,
                      vibrato=8, speed=3.1)

# ---- Struck -----------------------------------------------------------------


@functools.lru_cache(None)
def iron():
    """A bar of iron struck with a small hammer, the bells of the Cinder
    Galleries: nearly in tune, with a warm beat in every mode."""
    def modes(f0):
        """Frequency, loudness and ring time of each mode, every mode beating 2
        Hz against a twin."""
        out = []
        for r, a, k in ((1.0, 1.0, 1.0), (2.02, 0.55, 0.55), (3.01, 0.35, 0.36), (4.18, 0.24, 0.24),
                        (5.43, 0.14, 0.16), (6.9, 0.08, 0.11)):
            out.append((f0 * r, a, 3.0 * k))
            out.append((f0 * r + 2.0, a * 0.45, 3.0 * k * 0.9))
        return out
    recs, slow = struck("iron", (60, 72), modes, loop=0.5, length=0.6,
                        hit=lambda n, rng: blow(n, rng, low=1200, high=5000, ms=4, level=0.9), seed=71)
    return Instrument("iron", list(zip(recs, (66, 127))), decay=slow, sustain=0.0, release=0.5, level=0.40)


@functools.lru_cache(None)
def celesta():
    """A music box of soft iron with a wooden box: the lullaby of the hearth."""
    def modes(f0):
        """The modes of a soft iron tine on a wooden box."""
        return [(f0, 1.0, 1.8), (f0 + 4.0, 0.3, 1.6), (f0 * 4.0, 0.3, 0.5), (f0 * 10.0, 0.08, 0.12)]
    recs, slow = struck("celesta", (72, 84), modes, loop=0.25, length=0.35,
                        hit=lambda n, rng: blow(n, rng, low=600, high=3000, ms=3, level=0.35), seed=72)
    return Instrument("celesta", list(zip(recs, (78, 127))), decay=slow, sustain=0.0, release=0.4, level=0.32)


@functools.lru_cache(None)
def frost_bells():
    """Bells that have hung in the cold too long: a minor third inside, and a
    long glassy hum."""
    def modes(f0):
        """Modes with a minor third and a hum below the strike note."""
        return [(f0 * 0.5, 0.6, 5.0), (f0, 1.0, 3.5), (f0 * 1.19, 0.45, 2.8), (f0 * 1.5, 0.3, 2.2),
                (f0 * 2.0, 0.5, 1.8), (f0 * 2.51, 0.2, 1.2), (f0 * 2.66, 0.18, 1.0), (f0 * 3.0, 0.12, 0.8),
                (f0 * 4.07, 0.08, 0.5), (f0 + 2.0, 0.4, 3.2)]
    recs, slow = struck("frost bells", (67, 79), modes, loop=0.5, length=0.9,
                        hit=lambda n, rng: blow(n, rng, low=2000, high=5500, ms=3, level=0.5), seed=73)
    return Instrument("frost bells", list(zip(recs, (73, 127))), decay=slow, sustain=0.0, release=1.5, level=0.30)


@functools.lru_cache(None)
def glass():
    """Fungi that ring like glass when touched."""
    def modes(f0):
        """The modes of a ringing cap of fungus."""
        return [(f0, 1.0, 2.2), (f0 * 2.32, 0.4, 1.2), (f0 * 4.25, 0.18, 0.6), (f0 + 2.0, 0.5, 2.0)]
    recs, slow = struck("glass", (74, 86), modes, loop=0.5, length=0.5,
                        hit=lambda n, rng: blow(n, rng, low=2500, high=5500, ms=2, level=0.25), seed=74)
    return Instrument("glass", list(zip(recs, (80, 127))), decay=slow, sustain=0.0, release=0.8, level=0.27)


@functools.lru_cache(None)
def wood():
    """Bars of wood over gourds: warm and short."""
    def modes(f0):
        """The modes of a wooden bar over a gourd."""
        return [(f0, 1.0, 0.9), (f0 * 3.93, 0.35, 0.25), (f0 * 9.2, 0.08, 0.08), (f0 + 2.0, 0.3, 0.8)]
    recs, slow = struck("wood", (60, 72), modes, loop=0.25, length=0.3,
                        hit=lambda n, rng: blow(n, rng, low=500, high=3000, ms=3, level=0.6), seed=75)
    return Instrument("wood", list(zip(recs, (66, 127))), decay=slow, sustain=0.0, release=0.2, level=0.30)


def plucked_modes(pluck, inharm, t60, k_fall, count=40, body=None):
    """The modes of a string plucked at `pluck` of its length, stiff by
    `inharm`, through `body` if given."""
    def modes(f0):
        """The modes of the string at fundamental f0."""
        out = []
        for k in range(1, count + 1):
            f = f0 * k * np.sqrt(1 + inharm * k * k)
            a = abs(np.sin(k * np.pi * pluck)) / k ** 1.1
            if body:
                a *= body(f)
            out.append((f, a, t60 / (1 + k_fall * (k - 1))))
        return out
    return modes


@functools.lru_cache(None)
def bass():
    """An upright bass, plucked: the slow walk of the Cinder Galleries."""
    body = lambda f: 0.4 + peak(f, 110, 60, 0.9) + peak(f, 240, 150, 0.4)
    recs, slow = struck("bass", (33, 45), plucked_modes(0.18, 0.00012, 2.6, 0.32, 30, body), loop=0.5,
                        length=0.45, rate=LOW_RATE,
                        hit=lambda n, rng: blow(n, rng, LOW_RATE, low=80, high=900, ms=8, level=0.5), seed=81)
    return Instrument("bass", list(zip(recs, (39, 127))), decay=slow, sustain=0.0, release=0.18, level=0.42)


@functools.lru_cache(None)
def roots():
    """Strings of root, plucked: dry, a little out of true."""
    body = lambda f: 0.5 + peak(f, 400, 300, 0.7) + peak(f, 1300, 700, 0.3)
    recs, slow = struck("roots", (52, 64), plucked_modes(0.13, 0.0006, 1.6, 0.4, 30, body), loop=0.5,
                        length=0.4, hit=lambda n, rng: blow(n, rng, low=300, high=2500, ms=4, level=0.5), seed=82)
    return Instrument("roots", list(zip(recs, (58, 127))), decay=slow, sustain=0.0, release=0.15, level=0.30)


@functools.lru_cache(None)
def harp():
    """A small harp, for the hearth: clear and warm."""
    body = lambda f: 0.6 + peak(f, 500, 500, 0.4)
    recs, slow = struck("harp", (55, 67, 79), plucked_modes(0.3, 0.00005, 3.0, 0.35, 24, body), loop=0.5,
                        length=0.45, hit=lambda n, rng: blow(n, rng, low=400, high=3000, ms=3, level=0.25), seed=83)
    return Instrument("harp", list(zip(recs, (61, 73, 127))), decay=slow, sustain=0.0, release=0.5, level=0.28)


@functools.lru_cache(None)
def timpani():
    """Kettle drums, tuned."""
    def modes(f0):
        """The modes of a kettle drum, tuned so that the first ones fall nearly
        in fifths and octaves."""
        return [(f0, 1.0, 2.2), (f0 * 1.5, 0.7, 1.5), (f0 * 1.99, 0.5, 1.1), (f0 * 2.44, 0.35, 0.8),
                (f0 * 2.92, 0.25, 0.6), (f0 * 3.4, 0.12, 0.4)]
    recs, slow = struck("timpani", (43,), modes, loop=0.5, length=0.5, rate=LOW_RATE,
                        hit=lambda n, rng: blow(n, rng, LOW_RATE, low=60, high=1200, ms=10, level=1.2), seed=84)
    return Instrument("timpani", [(recs[0], 127)], decay=slow, sustain=0.0, release=0.4, level=0.45)


# ---- Percussion: recordings that play once, as they are ----------------------


def drum(name, rec, level, release=0.08):
    """An instrument of one unpitched recording, played as it is."""
    return Instrument(name, [(rec, 127)], attack=0.0, decay=None, sustain=1.0, release=release, level=level)


@functools.lru_cache(None)
def big_drum():
    """A big drum: the heart of a fight. The felt beater's thock, the skin's
    slap, and a deep note that drops as the skin settles; shorter and with
    more of its beginning than before (heard as a woofy, muffled boom)."""
    rng = np.random.default_rng(91)
    n = int(0.8 * RATE)
    t = seconds(n)
    f = 52 + 40 * np.exp(-t / 0.025)
    x = np.sin(TAU * np.cumsum(f) / RATE) * decay(n, 0.6)
    x += 0.3 * np.sin(TAU * np.cumsum(f * 1.59) / RATE) * decay(n, 0.25)
    slap = filtered(rng.standard_normal(n), lambda q: band(q, 250, 900), RATE)
    x += 0.5 * slap / np.max(np.abs(slap)) * decay(n, 0.06)
    thock = blow(n, rng, low=900, high=3500, ms=2.5, level=0.45)
    x[:len(thock)] += thock
    return drum("big drum", one_shot("big drum", x), 0.52)


@functools.lru_cache(None)
def stone():
    """A hammer on a stone slab: a hard crack, the slab's two short low notes
    under it, and the grit and crumbs that jump. Fuller below and sharper on
    top than before (heard as a papery snare)."""
    rng = np.random.default_rng(92)
    n = int(0.35 * RATE)
    t = seconds(n)
    body = (np.sin(TAU * np.cumsum(170 + 60 * np.exp(-t / 0.01)) / RATE) * decay(n, 0.16)
            + 0.6 * np.sin(TAU * 287 * t + 1.0) * decay(n, 0.1))
    crack = filtered(rng.standard_normal(n), lambda f: band(f, 1500, 5000), RATE)
    crack = crack / np.max(np.abs(crack)) * np.exp(-t / 0.004)
    grit = filtered(rng.standard_normal(n), lambda f: band(f, 400, 4000) * (0.6 + peak(f, 1800, 1500)), RATE)
    grit = grit / np.max(np.abs(grit)) * np.exp(-t / 0.035)
    crumbs = np.zeros(n)
    for _ in range(14):
        a = int(rng.uniform(0.01, 0.15) * RATE)
        crumbs[a:a + 30] += rng.uniform(-1, 1) * np.exp(-np.arange(min(30, n - a)) / 6.0)
    crumbs = filtered(crumbs, lambda f: band(f, 900, 3500), RATE)
    x = 0.9 * body + 0.8 * crack + 0.45 * grit + 0.08 * crumbs / (np.max(np.abs(crumbs)) + 1e-12)
    return drum("stone", one_shot("stone", x), 0.68)


@functools.lru_cache(None)
def clank():
    """Iron on iron, short."""
    rng = np.random.default_rng(93)
    n = int(0.55 * RATE)
    t = seconds(n)
    x = np.zeros(n)
    for f, a, t60 in ((640, 1.0, 0.45), (1121, 0.8, 0.35), (1777, 0.6, 0.3), (2453, 0.45, 0.22),
                      (3311, 0.3, 0.15), (4170, 0.2, 0.1)):
        x += a * np.sin(TAU * f * t + rng.uniform(0, TAU)) * decay(n, t60)
    x[:200] += blow(n, rng, low=1500, high=5500, ms=3, level=1.0)[:200] * 2
    return drum("clank", one_shot("clank", x), 0.30)


@functools.lru_cache(None)
def anvil():
    """An anvil: a hammer blow that rings high and long."""
    def modes(f0):
        """The modes of an anvil: high, long, and far from harmonic."""
        return [(f0, 1.0, 1.8), (f0 * 1.74, 0.7, 1.3), (f0 * 2.41, 0.5, 1.0), (f0 * 2.96, 0.35, 0.8),
                (f0 + 2.0, 0.6, 1.6)]
    recs, slow = struck("anvil", (79,), modes, loop=0.5, length=0.4,
                        hit=lambda n, rng: blow(n, rng, low=200, high=5000, ms=4, level=2.0), seed=94)
    return Instrument("anvil", [(recs[0], 127)], decay=slow, sustain=0.0, release=0.3, level=0.24)


@functools.lru_cache(None)
def chuff():
    """Steam from a piston: the breath of the machines, a soft round puff
    with the push of the piston under it (a bright, hard one was heard as a
    papery, lo-fi snare)."""
    rng = np.random.default_rng(95)
    n = int(0.3 * RATE)
    t = seconds(n)
    x = filtered(rng.standard_normal(n), lambda f: band(f, 200, 2600) * (0.5 + peak(f, 700, 600)), RATE)
    x = x / np.max(np.abs(x)) * rise(t, 0.015) * np.exp(-t / 0.075)
    push = np.sin(TAU * np.cumsum(70 + 40 * np.exp(-t / 0.02)) / RATE) * rise(t, 0.004) * decay(n, 0.12)
    return drum("chuff", one_shot("chuff", x + 0.35 * push), 0.30)


@functools.lru_cache(None)
def gravel():
    """A handful of gravel shaken: the small beat of tools and stone, a
    little lower and softer than a shaker."""
    rng = np.random.default_rng(96)
    n = int(0.2 * RATE)
    t = seconds(n)
    x = np.zeros(n)
    for _ in range(60):
        a = int(rng.beta(2, 3) * (n - 40))
        x[a:a + 20] += rng.uniform(-1, 1) * np.exp(-np.arange(20) / 4.0)
    x = filtered(x, lambda f: band(f, 1200, 4600), RATE) * np.exp(-t / 0.07)
    return drum("gravel", one_shot("gravel", x), 0.17)


@functools.lru_cache(None)
def drop():
    """A drop of water falling into a pool: the tick of it striking and a
    short plink that rises a little, left to ring in the hall's long echo (a
    longer, wider rise was heard as a cartoon bloop, or sonar)."""
    rng = np.random.default_rng(97)
    n = int(0.16 * RATE)
    t = seconds(n)
    f0 = hz(72)
    f = f0 * (1 + 0.22 * (1 - np.exp(-t / 0.006)))
    x = np.sin(TAU * np.cumsum(f) / RATE) * np.exp(-t / 0.022) * rise(t, 0.0015)
    tick = filtered(rng.standard_normal(n), lambda q: band(q, 2000, 5000), RATE)
    x += 0.25 * tick / np.max(np.abs(tick)) * np.exp(-t / 0.002)
    return Instrument("drop", [(one_shot("drop", x, note=note_of(f0 * 1.2)), 127)], level=0.2, release=0.05)

