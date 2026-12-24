"""The cries of the seven bosses, SFX_CRY + 0..6 of sound.h, made from numbers
like the other effects (effects.py, dsp.py).

Each is heard when its boss appears and again when it grows angrier, played
higher or lower and louder or softer as SFX_ROAR is, so each is long (some
four seconds) and built to be told from the others at once by what it is
made of: iron and steam; wings and breath; water; ice and a man; hammer
blows; organ pipes; and the hero's own sounds turned backwards. A listener
who had never heard them matched all seven to descriptions of their bosses.
"""
import numpy as np

from dsp import RATE, TAU, band, filtered, highpass, hz, lowpass, peak, seconds
from effects import (ad, at, body, buzz, crackle, flicker, glide_sine, hiss, hurt, impact, leap, length, ring,
                     scatter, shaped, spit_crimson, spit_orange, spit_yellow, swept)


def envelope(n, points):
    """A curve through (seconds, value) points, straight between them."""
    t = seconds(n)
    return np.interp(t, [p[0] for p in points], [p[1] for p in points])


def voices(n, f, count, spread, rng, shape, rough=0.0, top=4500):
    """count voices of the same cry a little apart in pitch (spread, a
    fraction), each wavering on its own: one throat that holds many."""
    out = np.zeros(n)
    for k in range(count):
        detune = 1 + spread * rng.uniform(-1, 1)
        wave = 1 + 0.01 * shaped(n, rng, lambda q: lowpass(q, 6))
        out += buzz(n, f * detune * wave, shape, rough=rough, rng=rng, top=top) * rng.uniform(0.6, 1.0)
    return out / (np.max(np.abs(out)) + 1e-12)


def chest(n, rng, low=40, high=220):
    """The rumble of a great chest under a cry."""
    return shaped(n, rng, lambda q: band(q, low, high))


def unit(x):
    """x scaled so that its loudest sample is 1."""
    return x / (np.max(np.abs(x)) + 1e-12)


def old_hundredweight(rng, i):
    """The mine train that learned to hate: steam chuffing faster and faster
    as it runs away with itself, couplings that clank like heavy iron, wheels
    screeching, a chest under it all, and its whistle of three pipes a
    semitone apart, which climbs as it comes on and ends in a shriek, cut off
    by a last blast of steam. The steam under the whistle comes and goes with
    the chuffs and stays below 3.8 kHz: as an even hiss up to 5 kHz it was
    heard in the fight, three times in forty seconds, as a wall of noise
    over the music."""
    n = length(4.0)
    t = seconds(n)
    climb = 1 + 0.12 * np.clip((t - 0.4) / 2.4, 0, 1) ** 1.5 + 0.06 * np.clip((t - 2.9) / 0.25, 0, 1)
    scream = np.zeros(n)
    for note, a in ((61, 1.0), (62, 0.8), (66, 0.6)):
        f = hz(note) * climb * (1 - 0.05 * np.exp(-t / 0.1)) * (1 + 0.004 * np.sin(TAU * 7.0 * t + note))
        ph = TAU * np.cumsum(f) / RATE
        scream += a * (np.sin(ph) + 0.35 * np.sin(2 * ph) + 0.15 * np.sin(3 * ph))
    # Chuffs that come faster as it runs away with itself.
    rate = 3.0 + 6.0 * np.clip(t / 2.8, 0, 1)
    phase = np.cumsum(rate) / RATE
    steam = hiss(n, rng, 900, 3800) * (0.35 + 0.65 * np.maximum(np.sin(TAU * phase), 0) ** 2)
    scream = (0.55 * scream / 2.2 + 0.2 * steam) * envelope(n, ((0, 0), (0.15, 0.6), (2.0, 0.75), (2.9, 1.0),
                                                                 (3.3, 1.0), (3.38, 0), (4.0, 0)))
    chuff = np.maximum(np.sin(TAU * phase), 0) ** 6 * shaped(n, rng, lambda q: band(q, 120, 2000))
    chuff *= envelope(n, ((0, 0.3), (0.5, 1), (3.0, 1), (3.4, 0), (4.0, 0)))
    squeal = np.zeros(n)
    for f0, a in ((2630, 1.0), (3410, 0.6), (4170, 0.35)):
        f = f0 * (1 + 0.01 * shaped(n, rng, lambda q: band(q, 3, 12)))
        squeal += a * np.sin(TAU * np.cumsum(f) / RATE)
    squeal *= envelope(n, ((0, 0), (0.6, 0), (1.0, 0.5), (2.0, 0.7), (2.6, 0), (4.0, 0)))
    squeal *= flicker(n, rng, 8, 30, 0.6)
    # Couplings: heavy iron, low and short (brighter ones were heard as pots).
    clanks = scatter(n, (0.0, 0.42, 0.95, 1.6, 2.2), (1.0, 0.6, 0.7, 0.5, 0.6),
                     lambda k: ring(length(0.5), ((rng.uniform(170, 260), 1.0, 0.4), (rng.uniform(480, 700), 0.5, 0.22),
                                                  (rng.uniform(1100, 1450), 0.18, 0.1)), rng)
                     + impact(rng, length(0.5), 110, 45, 1.0, 0.25))
    beast = voices(n, 46 * (1 + 0.2 * np.clip(t / 0.6, 0, 1)) * climb, 2, 0.02, rng,
                   ((300, 200, 1.0), (700, 300, 0.7), (1600, 500, 0.25)), rough=0.2, top=3000)
    beast *= envelope(n, ((0, 0), (0.3, 1), (3.0, 0.9), (3.4, 0.3), (3.9, 0), (4.0, 0)))
    blast = hiss(n, rng, 500, 3800) * envelope(n, ((0, 0), (3.36, 0), (3.4, 1), (3.9, 0), (4.0, 0)))
    return 0.9 * scream + 0.6 * chuff + 0.2 * squeal + 0.55 * clanks + 0.6 * beast + 0.4 * blast \
        + 0.4 * chest(n, rng) * envelope(n, ((0, 0), (0.3, 1), (3.3, 0.8), (4.0, 0)))


def mother_of_moths(rng, i):
    """The Mother of Moths: a brood in one throat. Wings first, a soft storm
    of them, each stroke a papery flap with a push of air under it; then many
    thin voices at once that rise as a breath drawn out, whispering through
    an open mouth, while the wings draw back to let them be heard; and the
    wings again as the voices sink. Soft, and terrible because there are so
    many. (Wings of plain noise were heard as surf.)"""
    n = length(4.3)

    def flap(j):
        """One stroke of a wing: paper crumpling, and the air it pushes."""
        m = length(0.05)
        paper = shaped(m, rng, lambda q: band(q, 900, 4200)) * np.abs(shaped(m, rng, lambda q: band(q, 150, 600)))
        air = shaped(m, rng, lambda q: band(q, 90, 400))
        return (0.8 * unit(paper) + 0.6 * air) * ad(m, 0.004, 0.045)
    wings = np.zeros(n)
    for k in range(9):
        rate = rng.uniform(9, 17)
        times = np.arange(rng.uniform(0, 1 / rate), 4.2, 1 / rate)
        times = np.maximum(times + rng.normal(0, 0.008, len(times)), 0.0)
        wings += scatter(n, times, rng.uniform(0.4, 1.0, len(times)), flap)
    wings = unit(wings) * envelope(n, ((0, 0), (0.45, 1), (1.1, 0.35), (2.7, 0.35), (3.4, 0.9), (3.8, 0.6), (4.3, 0)))
    rise = envelope(n, ((0, 0.8), (0.6, 0.8), (1.6, 1.2), (2.6, 1.1), (3.4, 0.75), (4.3, 0.7)))
    mouth = ((700, 250, 1.0), (1150, 300, 0.6), (2700, 450, 0.3))
    brood = voices(n, 520 * rise, 9, 0.035, rng, mouth, rough=0.05, top=5000)
    whisper = shaped(n, rng, lambda q: band(q, 400, 5000) * sum(peak(q, c, w, g) for c, w, g in mouth))
    swell = envelope(n, ((0, 0), (0.5, 0), (1.4, 1), (2.7, 0.9), (3.5, 0), (4.3, 0)))
    return 0.6 * wings + (0.5 * brood + 0.4 * whisper) * swell


def the_weir(rng, i):
    """The Weir: a great eel in flooded pipes, heard through the water. It
    lunges first, water forced through the pipe and a gulp of air; then its
    cry, a long wet whine that winds up and down as an eel's body does, over
    a moan the pipe hums along with; bubbles break from its mouth in gurgling
    clusters; and its jaws snap shut. Higher and wetter than a beast's roar
    (a deeper one was lost among the drums, and too like Its Own Shape)."""
    n = length(4.2)
    t = seconds(n)
    lunge = swept(n, rng, lambda s: 250 * (1400 / 250) ** min(s / 0.35, 1.0), 0.9, 120.0)
    lunge *= envelope(n, ((0, 0), (0.08, 1), (0.4, 0.7), (0.7, 0), (4.2, 0)))
    gulp = at(glide_sine(length(0.3), 110, 260, 0.06) * ad(length(0.3), 0.005, 0.2), 0.45, n)
    # The whine winds: a rise and fall with two slow waves on it.
    wind = envelope(n, ((0, 330), (0.6, 340), (1.5, 520), (2.4, 470), (3.4, 300), (4.2, 260)))
    wind = wind * (1 + 0.06 * np.sin(TAU * 1.7 * t) + 0.03 * np.sin(TAU * 3.1 * t + 1.0))
    whine = voices(n, wind, 3, 0.012, rng, ((600, 250, 1.0), (1050, 300, 0.5), (1800, 400, 0.15)), rough=0.04, top=2600)
    whine = unit(filtered(whine, lambda q: lowpass(q, 1500, 3) * highpass(q, 220, 2), RATE))
    whine *= envelope(n, ((0, 0), (0.55, 0), (0.95, 0.9), (2.0, 1), (3.2, 0.7), (3.7, 0), (4.2, 0)))
    f = envelope(n, ((0, 70), (0.4, 72), (1.6, 128), (2.4, 120), (3.6, 62), (4.2, 60)))
    moan = voices(n, f, 3, 0.015, rng, ((260, 160, 1.0), (520, 220, 0.6), (900, 300, 0.2)), rough=0.08, top=1600)
    moan = unit(filtered(moan, lambda q: lowpass(q, 700, 3) * highpass(q, 90, 2), RATE))
    moan *= envelope(n, ((0, 0), (0.6, 0.6), (1.7, 0.8), (3.2, 0.5), (3.8, 0), (4.2, 0)))
    # The pipe: an echo 1/62 s long, so it hums at 62 Hz and its overtones.
    delay = int(RATE / 62.0)
    piped = moan + 0.6 * whine
    for s0 in range(delay, n):
        piped[s0] += 0.8 * piped[s0 - delay]
    piped = unit(piped)

    def glug(k):
        """A cluster of bubbles breaking one after another: "glug-glug"."""
        m = length(0.35)
        out = np.zeros(m)
        when = 0.0
        for j in range(int(rng.integers(3, 7))):
            g = length(0.07)
            f0 = rng.uniform(160, 520)
            out += at(glide_sine(g, f0, f0 * 1.6, 0.025) * ad(g, 0.002, 0.06), when, m)
            when += rng.uniform(0.045, 0.075)
            if when > 0.28:
                break
        return out
    gurgle = scatter(n, (0.5, 1.2, 1.9, 2.5, 3.0, 3.5), rng.uniform(0.6, 1.0, 6), glug)
    m = length(0.3)
    snap = at(impact(rng, m, 160, 60, 1.0, 0.15) + 0.6 * hiss(m, rng, 300, 1800) * ad(m, 0.001, 0.05), 3.72, n)
    water = shaped(n, rng, lambda q: band(q, 90, 900)) * flicker(n, rng, 2, 8, 0.6)
    return 0.4 * lunge + 0.5 * gulp + 0.85 * piped + 0.45 * gurgle + 0.5 * snap \
        + 0.25 * water * envelope(n, ((0, 0.3), (1.0, 1), (3.5, 0.6), (4.2, 0)))


def tam(rng, i):
    """Tam Who Sat Down: a huge man frozen into the ice, waking. The ice
    creaks first, slowly, as it is pushed; then a groan, "oh", deep, rough and
    very tired, that falls; the ice gives way under it in long sinking pings
    and booms while he groans, and the frost on him rings on into his sigh.
    Sad, not angry."""
    n = length(4.2)
    # Creaking: stick and slip, slowly.
    slips = np.zeros(n)
    s0 = 0.0
    while s0 < 1.2:
        m = length(0.03)
        slips += at(shaped(m, rng, lambda q: band(q, 80, 900)) * ad(m, 0.002, 0.03), s0, n)
        s0 += rng.uniform(0.03, 0.09) * (1 + s0)
    creak = slips * envelope(n, ((0, 0.4), (0.8, 1), (1.4, 0), (4.2, 0)))
    f = envelope(n, ((0, 58), (0.6, 58), (1.3, 66), (2.2, 61), (3.4, 50), (4.2, 48)))
    oh = ((420, 120, 1.0), (760, 150, 0.6), (2400, 300, 0.3))
    groan = voices(n, f, 2, 0.008, rng, oh, rough=0.18, top=3200)
    breath = shaped(n, rng, lambda q: band(q, 200, 3000) * sum(peak(q, c, w, g) for c, w, g in oh))
    groan = (groan + 0.25 * breath) * envelope(n, ((0, 0), (0.55, 0), (1.0, 1), (2.6, 0.95), (3.5, 0.35), (3.9, 0),
                                                   (4.2, 0)))
    sigh = breath * envelope(n, ((0, 0), (3.3, 0), (3.6, 0.5), (4.1, 0), (4.2, 0)))

    def ping(k):
        """Ice that gives way far off: a tone that sinks fast from high to
        low, as cracks ring in a lake of ice, over a boom."""
        m = length(0.7)
        tt = seconds(m)
        f0 = rng.uniform(2500, 4000)
        f = 180 + f0 * np.exp(-tt / 0.08)
        return np.sin(TAU * np.cumsum(f) / RATE) * ad(m, 0.001, 0.5) + 0.8 * body(m, 70, 40, 0.05, 0.5)
    when = (1.15, 1.7, 2.3, 2.85)
    cracks = scatter(n, when, (0.8, 0.6, 1.0, 0.7), ping)
    snaps = np.zeros(n)
    for w in when:
        snaps += at(hiss(length(0.02), rng, 1500, 6000) * ad(length(0.02), 0.0003, 0.015), w, n)
    # Frost that rings on, from inside the groan into the sigh (a shimmer
    # that began only after the groan was heard as stitched on).
    count = 30
    frost = scatter(n, np.sort(rng.uniform(1.3, 3.9, count)), rng.uniform(0.2, 1.0, count),
                    lambda k: ring(length(0.4), ((rng.uniform(2400, 4800), 1.0, rng.uniform(0.2, 0.4)),), rng))
    frost *= envelope(n, ((0, 0), (1.3, 0), (2.2, 0.7), (3.6, 1), (4.2, 0)))
    return 0.7 * creak + 1.0 * groan + 0.4 * sigh + 0.45 * cracks + 0.5 * snaps + 0.12 * frost


def foreman(rng, i):
    """The Foreman: a furnace-sized machine that shouts its orders in hammer
    blows, each with a bellow behind it through an iron throat, gritty as a
    megaphone: "HUP! HUP! HAH! HAAAH!", the first short and high, the last
    long and falling. Then slag pours, crackling, over the low roar of its
    fire, and steam lets go. (Four alike were heard as car horns.)"""
    n = length(3.9)
    blows = np.zeros(n)
    hup = ((620, 160, 1.0), (1150, 220, 0.6), (2500, 300, 0.3))
    hah = ((780, 180, 1.0), (1250, 240, 0.7), (2600, 320, 0.3))
    # (when, loudness, hammer Hz, voice Hz, vowel, seconds held)
    orders = ((0.0, 0.9, 190, 150, hup, 0.12), (0.34, 0.8, 200, 138, hup, 0.12), (0.66, 0.95, 175, 126, hah, 0.18),
              (1.15, 1.0, 160, 118, hah, 0.55))
    for when, a, f0, fv, vowel, held in orders:
        m = length(1.0)
        tt = seconds(m)
        anvil = ring(m, ((f0 * 2.1, 1.0, 0.6), (f0 * 2.1 * 2.76, 0.5, 0.35), (f0 * 2.1 * 5.4, 0.2, 0.15)), rng)
        blow = impact(rng, m, f0 * 0.6, 40, 1.2, 0.35) + 0.5 * anvil + 0.5 * hiss(m, rng, 800, 4000) * ad(m, 0.0003, 0.02)
        fall = fv * (1 - 0.18 * np.clip((tt - held * 0.5) / max(held, 0.1), 0, 1))
        bellow = buzz(m, fall, vowel, rough=0.25, rng=rng, top=3800)
        bellow = unit(filtered(np.tanh(3.0 * bellow), lambda q: band(q, 280, 3500), RATE))
        bellow *= np.clip(tt / 0.015, 0, 1) * np.exp(-np.maximum(tt - held, 0) / 0.06)
        blows += at(a * (blow + 0.8 * bellow), when, n)
    slag = unit(crackle(n, 260, rng, 400, 3000, size=(0.2, 1.0), ms=(0.8, 2.5)))
    slag = slag + 0.2 * hiss(n, rng, 1000, 3500) * flicker(n, rng, 6, 20, 0.6)
    slag *= envelope(n, ((0, 0), (1.75, 0), (1.95, 1), (3.1, 0.8), (3.7, 0), (3.9, 0)))
    pour = glide_sine(n, 90, 60, 1.0) * envelope(n, ((0, 0), (1.75, 0), (2.0, 1), (3.4, 0.6), (3.9, 0)))
    fire = chest(n, rng, 35, 260) * flicker(n, rng, 3, 12, 0.5) * envelope(n, ((0, 0.4), (1.7, 0.8), (3.3, 1.0), (3.9, 0)))
    steam = hiss(n, rng, 1800, 5000) * envelope(n, ((0, 0), (2.9, 0), (3.0, 1), (3.8, 0), (3.9, 0)))
    return blows + 0.6 * slag + 0.4 * pour + 1.0 * fire + 0.3 * steam


def the_choir(rng, i):
    """The Choir: organ pipes under water that draw breath together, a sigh
    of air with the pipes' own notes in it, then sing a chord that is not
    right, one pipe after another: five pipes a quarter tone off where a
    chord would be, each wavering on its own and beating against a twin, one
    sliding slowly down, the water around them making their sound swell and
    sink. It holds, and stops as if out of breath."""
    n = length(4.2)
    t = seconds(n)
    # (note, loudness, semitones it slides, second it speaks)
    notes = ((50.0, 1.0, 0.0, 0.8), (53.5, 0.8, 0.0, 0.92), (56.5, 0.75, -0.6, 1.04), (60.5, 0.6, 0.0, 1.16),
             (62.0, 0.45, 0.0, 1.3))
    # The breath in: air through the pipes, so that it has their notes in it.
    air = shaped(n, rng, lambda q: band(q, 100, 3000))
    inhale = np.zeros(n)
    for note, a, _, _ in notes:
        delay = int(round(RATE / hz(note)))
        y = air.copy()
        for s0 in range(delay, n):
            y[s0] += 0.9 * y[s0 - delay]
        inhale += a * unit(y)
    inhale = unit(inhale) * envelope(n, ((0, 0), (0.6, 1), (0.8, 0), (4.2, 0)))
    chord = np.zeros(n)
    chiffs = np.zeros(n)
    for note, a, slide, start in notes:
        on = np.clip((t - start) / 0.06, 0, 1)
        waver = 1 + 0.004 * shaped(n, rng, lambda q: band(q, 0.3, 1.2))
        for beat in (0.0, 0.11):
            f = hz(note + beat) * 2 ** (slide * np.clip((t - 1.6) / 2.0, 0, 1) / 12) * waver
            ph = TAU * np.cumsum(f) / RATE + rng.uniform(0, TAU)
            chord += a * on * (np.sin(ph) + 0.15 * np.sin(2 * ph) + 0.05 * np.sin(3 * ph))
        chiffs += a * at(hiss(length(0.08), rng, 800, 3500) * ad(length(0.08), 0.002, 0.05), start, n)
    chord = unit(chord)
    drowned = 0.82 + 0.18 * np.abs(shaped(n, rng, lambda q: band(q, 1.5, 6)))
    wind = shaped(n, rng, lambda q: band(q, 200, 2000)) * envelope(n, ((0, 0), (0.8, 0), (0.9, 1), (3.5, 1), (3.62, 0),
                                                                       (4.2, 0)))
    hold = envelope(n, ((0, 0), (0.8, 1), (2.0, 0.85), (3.4, 1), (3.55, 0), (4.2, 0)))
    return 0.45 * inhale + 0.8 * chord * hold * drowned + 0.4 * chiffs + 0.2 * wind


def own_shape(rng, i):
    """Its Own Shape: the Damp in the hero's form, made of the hero's own
    sounds turned backwards, slowed and cold, so that the player knows them
    without knowing why: three spits that suck themselves in, each sooner
    than the last; the hero's thin cry drawn backwards and lower, as its
    voice, with Marl's hum reversed beneath it; a leap that falls into the
    ground; frost over it all. Thin and high, where the Weir is wet and deep;
    no tremolo (a wavering moan was heard as a machine)."""
    n = length(3.7)

    def backwards(x, slower):
        """x reversed and played `slower` times as slowly (lower)."""
        x = x[::-1]
        return unit(np.interp(np.arange(int(len(x) * slower)) / slower, np.arange(len(x)), x))
    spits = np.zeros(n)
    for when, make, seed in ((0.05, spit_orange, 900), (0.55, spit_crimson, 902), (0.92, spit_yellow, 903)):
        spits += at(backwards(make(np.random.default_rng(seed), 0), 1.3), when, n)
    cry = at(backwards(hurt(np.random.default_rng(904), 0), 1.6), 1.25, n) \
        + 0.7 * at(backwards(hurt(np.random.default_rng(904), 0), 1.62), 1.25, n) \
        + 0.6 * at(backwards(hurt(np.random.default_rng(905), 1), 1.9), 1.85, n)
    m = length(1.6)
    tt = seconds(m)
    hum = buzz(m, 84 * (1 - 0.06 * tt / 1.6), ((250, 90, 1.0), (1100, 250, 0.2), (2300, 300, 0.08)), top=2600)
    hum = unit(filtered(hum, lambda q: highpass(q, 160, 2), RATE)) * np.clip(tt / 0.15, 0, 1) * np.clip((1.6 - tt) / 0.5, 0, 1)
    hum = at(hum[::-1], 1.1, n)
    jump = at(backwards(leap(np.random.default_rng(901), 0), 1.4), 2.75, n)
    count = 40
    frost = scatter(n, np.sort(rng.uniform(0.3, 3.4, count)), rng.uniform(0.2, 1.0, count),
                    lambda k: ring(length(0.3), ((rng.uniform(2600, 5200), 1.0, rng.uniform(0.15, 0.3)),), rng)[::-1])
    cold = shaped(n, rng, lambda q: band(q, 2000, 5500)) * envelope(n, ((0, 0), (1.0, 0.6), (3.7, 0)))
    x = 1.0 * spits + 0.75 * cry + 0.35 * hum + 0.8 * jump + 0.14 * frost + 0.1 * cold
    return filtered(x, lambda q: highpass(q, 150, 2) * (lowpass(q, 3800, 2) + 0.3 * peak(q, 4400, 800)), RATE)


CRIES = (old_hundredweight, mother_of_moths, the_weir, tam, foreman, the_choir, own_shape)
NAMES = ("old hundredweight", "mother of moths", "the weir", "tam", "the foreman", "the choir", "its own shape")
# Effect.level of each, measured so that all seven are about as loud as the
# biggest blast but one, at full loudness; Old Hundredweight's 3.5 dB less,
# for it cries three times in forty seconds of its fight, 3.4 s each time,
# and was heard there as too loud and raw over the music.
LEVELS = (0.485, 0.59, 0.58, 0.64, 0.67, 0.51, 0.85)
