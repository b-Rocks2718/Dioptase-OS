"""FIREDAMP's loops, the LOOP_ of sound.h: what goes on by itself, as loud as
it is near.

Each is a recording that goes round from its end to its beginning without a
seam: everything in it is made on a circle of its length (periodic noise,
filters applied round the circle, events that wrap, envelopes that are whole
cycles). The synthesizer plays most of them in grains from places at random
that fade into each other, so that forty minutes beside a fire never hear the
same second twice; rhythmic ones (machines, engine) go round and round. A
second recording ("more") comes in from half nearness: the blaze of the fire,
the running of the water, the close details of a machine.
"""
import numpy as np

from bank import Recording, Texture
from dsp import RATE, TAU, band, highpass, lowpass, peak, periodic_noise, seconds

LOW_RATE = 6250


# ---- Means: everything on a circle ------------------------------------------


def circle(x, response, rate=RATE):
    """x through a filter of magnitude response(f), round the circle of its
    own length (the end runs on into the beginning)."""
    n = len(x)
    spec = np.fft.rfft(x)
    f = np.arange(len(spec)) * rate / float(n)
    return np.fft.irfft(spec * response(f), n)


def coloured(n, rng, response, rate=RATE):
    """Noise of a colour that repeats after n samples, rms 1."""
    return periodic_noise(n, response, rng, rate)


def cycles(n, count, rate=RATE, phase=0.0):
    """A sine that goes round `count` whole times in n samples."""
    return np.sin(TAU * count * np.arange(n) / n + phase)


def wander(n, rng, slowest, fastest, rate=RATE):
    """A slow random movement between -1 and 1 that repeats after n samples,
    made of whole cycles between two speeds (Hz)."""
    x = coloured(n, rng, lambda f: band(f, slowest, fastest, 1), rate)
    return x / (np.max(np.abs(x)) + 1e-12)


def lay(n, times, louds, grain, rate=RATE):
    """Copies of grain(i) at seconds `times`, wrapping round the end."""
    out = np.zeros(n)
    for i, (t, a) in enumerate(zip(times, louds)):
        g = grain(i)
        idx = (int(t * rate) + np.arange(len(g))) % n
        np.add.at(out, idx, a * g)
    return out


def tick(rng, low, high, ms, rate=RATE):
    """One click, a few ms long."""
    m = max(8, int(rate * ms * 5 / 1000))
    x = np.fft.irfft(np.fft.rfft(rng.standard_normal(m)) * band(np.arange(m // 2 + 1) * rate / m, low, high), m)
    return x * np.exp(-np.arange(m) / (rate * ms / 1000.0)) / (np.max(np.abs(x)) + 1e-12)


def together(*parts):
    """Sounds of different lengths laid over each other from their beginning."""
    out = np.zeros(max(len(p) for p in parts))
    for p in parts:
        out[:len(p)] += p
    return out


def loop_of(name, x, rate=RATE):
    """The recording of a loop: it goes on from its end at its beginning."""
    x = np.asarray(x, float)
    x = x - np.mean(x)
    return Recording(name, x, rate, loop=0)


def count_in(n, per_second, rng, rate=RATE):
    """How many of something that comes `per_second` on average fall into n
    samples, at least one."""
    return max(1, int(rng.poisson(per_second * n / rate)))


def crackle(n, rng, per_second, size, gap, click, rate=RATE):
    """Crackling as burning wood does it: `per_second` bursts a second, each
    of size[0]..size[1] clicks a mean `gap` seconds apart, most bursts small
    and now and then a large one."""
    out = np.zeros(n)
    for _ in range(count_in(n, per_second, rng, rate)):
        t = rng.uniform(0, n / rate)
        top = rng.uniform(0.15, 1.0) ** 2
        for _ in range(rng.integers(size[0], size[1] + 1)):
            g = click()
            idx = (int(t * rate) + np.arange(len(g))) % n
            np.add.at(out, idx, top * rng.uniform(0.25, 1.0) * g)
            t += rng.exponential(gap)
    return out


def snap(rng, rate=RATE):
    """Wood that splits in the fire: a crack, darker than a spark, and the
    short knock of the piece that comes away."""
    m = int(0.03 * rate)
    t = seconds(m, rate)
    knock = np.sin(TAU * rng.uniform(350, 900) * t + rng.uniform(0, TAU)) * np.exp(-t / rng.uniform(0.003, 0.008))
    return together(tick(rng, 600, 4000, rng.uniform(0.4, 1.2), rate), 0.45 * knock)


def bouts(n, rng, per_second, length, rate=RATE):
    """An envelope of bouts that come and go, `per_second` of them, each
    length[0]..length[1] seconds, rising and falling smoothly; at most 1."""
    out = np.zeros(n)
    for _ in range(count_in(n, per_second, rng, rate)):
        m = int(rng.uniform(*length) * rate)
        idx = (int(rng.uniform(0, n)) + np.arange(m)) % n
        np.add.at(out, idx, rng.uniform(0.4, 1.0) * np.sin(np.pi * np.arange(m) / m) ** 2)
    return np.minimum(out, 1.0)


def clank(rng, low, high, longest, rate=RATE):
    """Iron struck on iron: a crack, then many modes between low and high Hz
    that do not agree and die within `longest` seconds, as a thick part
    rings. (A few clean modes that rang on were heard as sonar pings.)"""
    m = int(longest * 1.3 * rate)
    t = seconds(m, rate)
    x = np.zeros(m)
    for f in np.exp(rng.uniform(np.log(low), np.log(high), 9)):
        x += rng.uniform(0.3, 1.0) / (1 + f / 1500.0) * np.sin(TAU * f * t + rng.uniform(0, TAU)) \
            * 10 ** (-3 * t / rng.uniform(0.25 * longest, longest))
    x /= np.max(np.abs(x)) + 1e-12
    return together(0.7 * x, tick(rng, 1500, 6000, 1.2, rate))


def friction(n, rng, centre, glide, envelope, rate=RATE):
    """Metal that rubs: a squeal near `centre` Hz that rises by `glide` over
    the loop and back, whose pitch and loudness shiver as the surfaces catch
    and slip, with its octave a little; scaled by envelope. (A pure tone with
    a steady vibrato was heard as sonar.)"""
    shiver = wander(n, rng, 15, 70, rate)
    f = centre * (1 + glide * (0.5 - 0.5 * cycles(n, 1, rate))) + 0.012 * centre * shiver
    f *= np.round(np.sum(f) / rate) / (np.sum(f) / rate)     # whole turns in a loop: no seam
    turn = TAU * np.cumsum(f) / rate
    catch = 0.55 + 0.45 * np.abs(wander(n, rng, 18, 60, rate))
    return (np.sin(turn) + 0.3 * np.sin(2 * turn + 1.0)) * catch * envelope


# ---- The loops --------------------------------------------------------------


def fire():
    """An ember: the low soft breath of a flame that swells and sinks, and
    wood that snaps now and then, few enough to count; hardly anything
    steady above 2 kHz. More: the blaze, a deeper roar that flutters, with
    more snaps and now and then a split. (Before, the crackle was so thick
    that it was steady, up to 6 kHz: heard in play as untuned radio static, a
    fan stuck at full. Earlier still a roar that breathed slowly under a
    steady hiss was heard as surf.)"""
    rng = np.random.default_rng(201)
    n = int(3.0 * RATE)
    breath = coloured(n, rng, lambda f: band(f, 50, 500, 1) * (1 + peak(f, 140, 160)) * lowpass(f, 700, 2))
    swell = 0.75 + 0.25 * wander(n, rng, 0.4, 2.0)
    flick = 0.85 + 0.15 * wander(n, rng, 4, 11)
    snaps = crackle(n, rng, 2.2, (1, 3), 0.03, lambda: tick(rng, 700, 3500, rng.uniform(0.3, 0.8)))
    k = count_in(n, 0.5, rng)
    splits = lay(n, rng.uniform(0, n / RATE, k), rng.uniform(0.4, 1.0, k), lambda i: snap(rng))
    ember = 0.35 * breath * swell * flick + 0.9 * snaps + 0.7 * splits
    n2 = int(2.0 * RATE)
    roar = coloured(n2, rng, lambda f: band(f, 45, 800, 1) * (1 + peak(f, 180, 250)) * lowpass(f, 1000, 2))
    flutter = 0.7 + 0.3 * wander(n2, rng, 5, 13)
    surge = 0.8 + 0.2 * wander(n2, rng, 0.5, 2.0)
    snaps2 = crackle(n2, rng, 5, (1, 4), 0.02, lambda: tick(rng, 700, 3800, rng.uniform(0.3, 0.9)))
    k = count_in(n2, 1.2, rng)
    splits2 = lay(n2, rng.uniform(0, n2 / RATE, k), rng.uniform(0.4, 1.0, k), lambda i: snap(rng))
    blaze = 0.55 * roar * flutter * surge + 0.8 * snaps2 + 0.7 * splits2
    return Texture("fire", loop_of("fire", ember), loop_of("blaze", blaze), level=0.090, grain=1.2, fade=0.3,
                   glide=0.4)


def drip(rng, rate=RATE):
    """A drop falling into a pool: the tick of it meeting the water and, most
    times, the short plink of the bubble it pulls under, which rises a little
    as the bubble shrinks to the top. (Low plinks that rose far and rang long
    were heard as cartoon bloops and sonar.)"""
    m = int(0.05 * rate)
    t = seconds(m, rate)
    x = np.zeros(m)
    hit = tick(rng, 900, 5000, rng.uniform(0.2, 0.5), rate)[:m]
    x[:len(hit)] += 0.4 * hit
    if rng.random() < 0.5:
        f0 = np.exp(rng.uniform(np.log(1300), np.log(3300)))
        f = f0 * (1 + rng.uniform(0.06, 0.25) * (1 - np.exp(-t / 0.006)))
        x += 0.7 * np.sin(TAU * np.cumsum(f) / rate) * np.exp(-t / rng.uniform(0.005, 0.012)) * np.clip(t / 0.0008, 0, 1)
    return x


def bubble(rng, low, high, rate=RATE):
    """One small bubble of running water: a quick plink that rises a little."""
    m = int(0.012 * rate)
    t = seconds(m, rate)
    f0 = np.exp(rng.uniform(np.log(low), np.log(high)))
    f = f0 * (1 + rng.uniform(0.05, 0.2) * t / t[-1])
    return np.sin(TAU * np.cumsum(f) / rate) * np.exp(-t / rng.uniform(0.0015, 0.004)) * np.clip(t / 0.0005, 0, 1)


def gurgle(rng, rate=RATE):
    """Water that gulps round a stone: a larger bubble, low, whose voice
    rises quickly as it closes, in a little noise of its own."""
    m = int(rng.uniform(0.03, 0.07) * rate)
    t = seconds(m, rate)
    f0 = rng.uniform(220, 450)
    f = f0 * (1 + rng.uniform(0.5, 1.4) * np.clip(t / t[-1], 0, 1) ** 1.5)
    voice = np.sin(TAU * np.cumsum(f) / rate) * np.clip(t / 0.004, 0, 1) * np.exp(-t / (0.4 * t[-1]))
    wet = np.fft.irfft(np.fft.rfft(rng.standard_normal(m)) * band(np.arange(m // 2 + 1) * rate / m, 200, 1200), m)
    wet = wet / (np.max(np.abs(wet)) + 1e-12) * np.exp(-t / (0.3 * t[-1]))
    return voice + 0.3 * wet


def water():
    """Drips into still water, here and there, over a trickle that runs:
    small soft bubbles, low in pitch, and hardly any noise. More: water that
    runs, a babble of bubbles and gurgles over a dark rush. (Before, the
    trickle was a band of noise and the rush noise up to 3 kHz: heard in play
    as a hiss.)"""
    rng = np.random.default_rng(202)
    n = int(3.0 * RATE)
    k = count_in(n, 2.2, rng)
    drips = lay(n, rng.uniform(0, n / RATE, k), rng.uniform(0.25, 1.0, k) ** 1.5, lambda i: drip(rng))
    k = count_in(n, 60, rng)
    trickle = lay(n, rng.uniform(0, n / RATE, k), rng.uniform(0.05, 1.0, k) ** 2.5, lambda i: bubble(rng, 400, 1800))
    trickle = 0.12 * trickle * (0.6 + 0.4 * wander(n, rng, 0.3, 2)) \
        + 0.012 * coloured(n, rng, lambda f: band(f, 150, 900))
    n2 = int(2.0 * RATE)
    k = count_in(n2, 300, rng)
    bubbles = lay(n2, rng.uniform(0, n2 / RATE, k), rng.uniform(0.05, 1.0, k) ** 2.5, lambda i: bubble(rng, 300, 1500))
    k = count_in(n2, 8, rng)
    gurgles = lay(n2, rng.uniform(0, n2 / RATE, k), rng.uniform(0.3, 1.0, k), lambda i: gurgle(rng))
    rush = coloured(n2, rng, lambda f: band(f, 100, 1200) * (1 + peak(f, 350, 400))) * 0.15
    running = 0.6 * bubbles + 0.5 * gurgles + rush * (0.6 + 0.4 * wander(n2, rng, 0.3, 3))
    return Texture("water", loop_of("drips", drips + trickle), loop_of("running", running), level=0.147, grain=1.1,
                   fade=0.3, glide=0.5, room=True)


def lava():
    """Molten stone: a deep slow rumble, and now and then a heavy bubble
    that rises and breaks."""
    rng = np.random.default_rng(203)
    rate = LOW_RATE
    n = int(5.0 * rate)
    rumble = coloured(n, rng, lambda f: band(f, 25, 250, 1), rate) * (0.7 + 0.3 * wander(n, rng, 0.2, 1.5, rate))

    def blorp(i):
        """One bubble of lava: a low tone that rises, and a pop as it bursts."""
        m = int(0.35 * rate)
        t = seconds(m, rate)
        f = rng.uniform(50, 80) * (1 + 1.2 * t / t[-1])
        body = np.sin(TAU * np.cumsum(f) / rate) * np.clip(t / 0.03, 0, 1) * np.exp(-t / 0.12)
        pop = tick(rng, 150, 1200, 3.0, rate)
        body[int(0.2 * rate):int(0.2 * rate) + len(pop)] += 0.5 * pop[:m - int(0.2 * rate)]
        return body
    k = count_in(n, 1.3, rng, rate)
    bubbles = lay(n, rng.uniform(0, n / rate, k), rng.uniform(0.4, 1.0, k), blorp, rate)
    return Texture("lava", loop_of("lava", 0.6 * rumble + bubbles, rate), level=0.132, grain=1.6, fade=0.4, glide=0.6)


def hiss_loop():
    """Water on hot stone, acid, steam: frying, many small pops of every size
    one after another, thick but never one steady noise, dark rather than
    bright, and a seethe under them that comes and goes. More: a jet of
    steam, a rush with a voice in it near 1 kHz that pulses. (Before, the
    sizzle was steady noise: heard in play as broadband noise. Earlier a
    narrow high sizzle that shook fast was heard as piercing static.)"""
    rng = np.random.default_rng(204)
    n = int(2.0 * RATE)
    k = count_in(n, 180, rng)
    pops = lay(n, rng.uniform(0, n / RATE, k), rng.uniform(0.05, 1.0, k) ** 3,
               lambda i: tick(rng, rng.uniform(600, 1500), rng.uniform(2500, 4200), rng.uniform(0.2, 0.6)))
    seethe = coloured(n, rng, lambda f: band(f, 500, 2500)) * bouts(n, rng, 1.5, (0.3, 0.9))
    steam = coloured(n, rng, lambda f: band(f, 400, 2600) * (1 + 2 * peak(f, 1000, 500)))
    pulse = 0.6 + 0.4 * wander(n, rng, 1.5, 4)
    return Texture("hiss", loop_of("sizzle", 0.9 * pops + 0.08 * seethe), loop_of("steam", 0.4 * steam * pulse),
                   level=0.094, grain=0.8, fade=0.2, glide=0.3)


def grain_loop():
    """Sand pouring: a fine, even patter of grains. More: stones in it that
    knock and bounce, now here, now there. (A patter that came in quick
    surges was heard as stuttering.)"""
    rng = np.random.default_rng(205)
    n = int(2.4 * RATE)
    k = count_in(n, 2200, rng)
    sand = lay(n, rng.uniform(0, n / RATE, k), rng.uniform(0.05, 1.0, k) ** 2, lambda i: tick(rng, 1200, 5500, 0.2))
    sand = sand * (0.85 + 0.15 * wander(n, rng, 0.2, 0.8)) + 0.05 * coloured(n, rng, lambda f: band(f, 900, 5000))
    stones = np.zeros(n)
    for _ in range(count_in(n, 1.8, rng)):
        # A stone that bounces: knocks ever closer and softer.
        t, gap, a = rng.uniform(0, n / RATE), rng.uniform(0.07, 0.16), rng.uniform(0.4, 1.0)
        for _ in range(rng.integers(1, 4)):
            g = clank(rng, 350, 2600, 0.05)
            idx = (int(t * RATE) + np.arange(len(g))) % n
            np.add.at(stones, idx, a * g)
            t, gap, a = t + gap, gap * 0.6, a * 0.6
    rumble = coloured(n, rng, lambda f: band(f, 60, 400)) * 0.1 * (0.8 + 0.2 * wander(n, rng, 0.3, 1.5))
    return Texture("grain", loop_of("sand", sand), loop_of("rubble", 0.6 * stones + rumble), level=0.133, grain=0.9,
                   fade=0.25, glide=0.3)


def wind():
    """A draught in a shaft: air that rushes low and steady, swelling and
    sinking slowly, and now and then a faint moan from the shaft's mouth
    whose pitch hardly moves. More: gusts that rush higher, and whistle a
    little in a crack. (A moan whose pitch swept widely was heard as a
    synthesizer.)"""
    rng = np.random.default_rng(206)
    rate = LOW_RATE
    n = int(6.0 * rate)

    def norm(x):
        """x scaled to a peak of 1."""
        return x / (np.max(np.abs(x)) + 1e-12)
    air = norm(coloured(n, rng, lambda f: highpass(f, 40, 1) * lowpass(f, 800, 2) * (1 + peak(f, 120, 200)), rate))
    swell = 0.6 + 0.4 * wander(n, rng, 0.1, 0.4, rate)
    moan = norm(coloured(n, rng, lambda f: peak(f, 310, 18) + 0.5 * peak(f, 465, 25), rate))
    moan = moan * np.clip(wander(n, rng, 0.1, 0.4, rate), 0, 1) ** 2
    low = (0.75 * air + 0.2 * moan) * swell
    gust = np.clip(0.2 + 0.9 * wander(n, rng, 0.15, 0.6, rate), 0, 1) ** 1.5
    rush = norm(coloured(n, rng, lambda f: band(f, 200, 2500, 1) * (1 + peak(f, 700, 900)), rate))
    whistle = norm(coloured(n, rng, lambda f: peak(f, 880, 30) + peak(f, 1240, 40, 0.6), rate))
    gusts = (0.8 * rush + 0.15 * whistle) * gust
    return Texture("wind", loop_of("draught", low, rate), loop_of("gusts", gusts, rate), level=0.107, grain=2.0,
                   fade=0.6, glide=0.8)


def machine():
    """Wheels and hammers far away: a slow beat in seven, the dull boom of
    each blow through the rock and the knock of the frame, the hum of a
    shaft and the grind of its wheels, steam. More: the same machine close,
    its clanks, an axle that squeals and a ratchet. Both are 2.8 s long and
    go round in step. (Blows that fell in pitch like a drum machine's, and
    clanks and a squeal that rang as pure tones, were heard as techno and
    sonar.)"""
    rng = np.random.default_rng(207)
    n = int(2.8 * RATE)
    beat = 0.4                                   # seven beats in a turn: 2 + 2 + 3
    hammer_at = [0.0, 2 * beat, 4 * beat]

    def thud(i):
        """One far hammer blow: a boom of low noise and the frame's knock."""
        m = int(0.3 * RATE)
        tt = seconds(m)
        boom = coloured(m, rng, lambda f: band(f, 30, 220, 2)) * np.exp(-tt / 0.06) * np.clip(tt / 0.004, 0, 1)
        knock = sum(a * np.sin(TAU * f * tt + rng.uniform(0, TAU)) * np.exp(-tt / d)
                    for f, a, d in ((63.0 + 4 * i, 0.6, 0.05), (97.0, 0.35, 0.035), (151.0, 0.2, 0.025)))
        return boom + knock
    far = lay(n, hammer_at, (1.0, 0.7, 0.8), thud)
    hum = sum(a * cycles(n, round(f * 2.8)) for f, a in ((60, 0.3), (120, 0.15), (180, 0.06)))
    hum = hum * (0.8 + 0.2 * wander(n, rng, 0.5, 3)) + 0.15 * coloured(n, rng, lambda f: peak(f, 120, 60))
    chuff_at = [beat * k + beat / 2 for k in range(7)]
    chuffs = lay(n, chuff_at, [0.4 + 0.2 * (k % 2) for k in range(7)],
                 lambda i: coloured(int(0.12 * RATE), rng, lambda f: band(f, 200, 1600)) * np.exp(-seconds(int(0.12 * RATE)) / 0.03))
    # The wheels turn all the while: a low grind that swells with each beat.
    grind = coloured(n, rng, lambda f: band(f, 40, 260)) * (0.6 + 0.4 * np.abs(cycles(n, 7)))
    far_mix = circle(far + 0.25 * hum + 0.3 * chuffs + 0.3 * grind, lambda f: lowpass(f, 900, 2))
    far_mix = np.interp(np.arange(0, n, 2), np.arange(n), far_mix)  # nothing above 1 kHz: half the rate
    clanks = lay(n, hammer_at, (1.0, 0.6, 0.8), lambda i: clank(rng, 400, 4200, 0.18))
    squeal = friction(n, rng, 1350.0, 0.04, np.maximum(cycles(n, 2), 0) ** 4) * 0.1
    ratchet = lay(n, [beat * 5 + 0.05 * k for k in range(6)], [0.4] * 6, lambda i: tick(rng, 1500, 5000, 0.8))
    close = clanks + squeal + 0.5 * ratchet + 0.3 * chuffs
    return Texture("machine", loop_of("machine far", far_mix, LOW_RATE), loop_of("machine close", close), level=0.206,
                   grain=0, glide=0.6, room=True)


def gloom():
    """The Damp: a cold hum, two low tones that beat slowly, and something
    like breath drawn in and let out. More, when it is close: the breath
    near, as if at the ear, and a throb under it. 6 s, round and round."""
    rng = np.random.default_rng(208)
    rate = LOW_RATE // 2
    n = int(6.0 * rate)
    hum = 0.6 * cycles(n, 6 * 49) + 0.45 * cycles(n, 6 * 49 + 2) + 0.3 * cycles(n, 6 * 73.5)
    hum *= 0.75 + 0.25 * cycles(n, 1, phase=1.0)
    breath = coloured(n, rng, lambda f: band(f, 150, 1100, 1) * (1 + peak(f, 450, 300)) * lowpass(f, 1300, 3), rate)
    draw = np.maximum(cycles(n, 2), 0) ** 2 * 0.8 + np.maximum(-cycles(n, 2), 0) ** 3 * 0.5
    far = 0.5 * hum + 0.35 * breath * draw
    rate2 = LOW_RATE
    n = int(6.0 * rate2)
    near_breath = coloured(n, rng, lambda f: band(f, 400, 2800, 1) * (1 + peak(f, 1200, 700) + peak(f, 2300, 600, 0.5)), rate2)
    draw2 = np.maximum(cycles(n, 2, phase=0.3), 0) ** 1.5
    throb = cycles(n, 6 * 41) * (0.5 + 0.5 * cycles(n, 3)) ** 2
    near = 0.45 * near_breath * draw2 + 0.4 * throb
    return Texture("gloom", loop_of("gloom", far, rate), loop_of("gloom near", near, rate2), level=0.34, grain=0,
                   glide=1.5, room=False)


def jet():
    """The hero's own jet of flame, a blowtorch: a roar with a body, deep and
    full near 200 Hz, rough as burning gas is and wavering a little; above it
    only a soft rush. More, at full strength: the roar harder and wider,
    still dark. It rises in pitch as it grows. (Before, sparks and a rush up
    to 3.5 kHz over a thin roar: heard in play as static. Earlier a roar
    bright to 4 kHz with a hiss at 3 kHz was heard as a harsh torrent.)"""
    rng = np.random.default_rng(209)
    n = int(1.5 * RATE)
    roar = coloured(n, rng, lambda f: band(f, 60, 1500, 1) * (1 + 1.5 * peak(f, 210, 220) + 0.6 * peak(f, 650, 500))
                    * lowpass(f, 1600, 2))
    rough = 0.75 + 0.25 * wander(n, rng, 22, 45)
    waver = 0.85 + 0.15 * wander(n, rng, 2, 6)
    rush = coloured(n, rng, lambda f: band(f, 900, 3000) * (1 + peak(f, 1500, 1000)))
    hard = coloured(n, rng, lambda f: band(f, 150, 2200) * (1 + peak(f, 450, 500)) * lowpass(f, 2400, 2))
    return Texture("jet", loop_of("jet", 0.6 * roar * rough * waver + 0.06 * rush * waver),
                   loop_of("jet hard", 0.45 * hard * rough), level=0.068, grain=0.5, fade=0.12, glide=0.08, bend=250)


def engine():
    """A big thing that rolls: four chuffs a second, each a round whoosh that
    opens and closes, the rumble of its weight, and wheels that knock on the
    joints two by two. More, when close: steam that spurts with each chuff,
    and a wheel that squeals now and then. 2 s, round and round. (Before,
    steam that hissed all the time was heard in play as broadband noise;
    earlier, hard bright chuffs as raspy.)"""
    rng = np.random.default_rng(210)
    n = int(2.0 * RATE)
    rumble = coloured(n, rng, lambda f: band(f, 30, 220, 1)) * (0.7 + 0.3 * np.maximum(cycles(n, 8), 0))

    def chuff(i):
        """One chuff of steam from the engine: a soft round whoosh."""
        m = int(0.22 * RATE)
        tt = seconds(m)
        return coloured(m, rng, lambda f: band(f, 120, 1300) * (1 + peak(f, 330, 380))) * np.clip(tt / 0.015, 0, 1) \
            * np.exp(-tt / 0.07)
    beats = [0.25 * k for k in range(8)]
    chuffs = lay(n, beats, [1.0, 0.6, 0.8, 0.6] * 2, chuff)
    knocks = lay(n, [0.0, 0.12, 1.0, 1.12], [1.0, 0.8, 0.9, 0.7], lambda i: clank(rng, 180, 1200, 0.1))
    far = 0.7 * rumble + 0.6 * chuffs + 0.5 * knocks
    far = np.interp(np.arange(0, n, 2), np.arange(n), circle(far, lambda f: lowpass(f, 2200, 4)))
    squeal = friction(n, rng, 1900.0, 0.03, np.maximum(cycles(n, 1, phase=2.0), 0) ** 6) * 0.1

    def spurt(i):
        """Steam that spurts as the engine chuffs."""
        m = int(0.2 * RATE)
        tt = seconds(m)
        return coloured(m, rng, lambda f: band(f, 600, 2600) * (1 + peak(f, 1200, 900))) * np.clip(tt / 0.01, 0, 1) \
            * np.exp(-tt / 0.06)
    steam = lay(n, [b + 0.01 for b in beats], [1.0, 0.5, 0.8, 0.5] * 2, spurt) * 0.25
    return Texture("engine", loop_of("engine", far, LOW_RATE), loop_of("engine close", squeal + steam), level=0.100,
                   grain=0, glide=0.5, room=True)


def all_textures():
    """The LOOPS loops in the order of sound.h. Their levels were set in play:
    at the game's own levels (voice 7, music 6, effects 7) each at its
    nearest is about 1 dB under the music of the first stratum exploring,
    and so 7 dB under it at half nearness; all but the Damp, which only
    swallows. Before, at their nearest they stood 9 dB over the music."""
    return [fire(), water(), lava(), hiss_loop(), grain_loop(), wind(), machine(), gloom(), jet(), engine()]
