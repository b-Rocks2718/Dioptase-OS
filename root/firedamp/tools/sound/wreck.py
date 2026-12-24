"""The ends of iron things, three long effects of sound.h made from the means
of effects.py: SFX_BRAKES, the train that locks its wheels and slides to a
halt; SFX_BOILER, Old Hundredweight's boiler that gives way (the bang after
it is SFX_BLAST_BIG); and SFX_WRECK, what comes down after the bang.

Each is one recording. They are events, heard once: what the player hears
must say what happened, so they are told as a short story in time, each part
made of noise and of metal that does not agree with itself (clank), never of
clean tones, which were heard as sonar.
"""
import numpy as np

from dsp import RATE, TAU, band, peak, seconds
from effects import ad, at, click, crackle, envelope_pts, flicker, hiss, length, mix, scatter, shaped, slap, thud
from textures import clank, wander


def knock(rng, n, top=240.0, fall=0.12, dark=900.0, iron=0.3):
    """A dull heavy knock, as a wagon's buffers strike: the weight of it, the
    slap, and a little iron that rings briefly."""
    ring = clank(rng, 250, 900, 0.15)
    return thud(rng, n, top, fall, 0.002) + 0.5 * slap(rng, n, dark) + iron * at(ring, 0.0, n)


def screech(n, rng, speed, top=2400.0, bottom=1000.0):
    """Iron sliding on iron as it slows: three squeals that do not agree,
    near top Hz at full speed and falling toward bottom as `speed` (0..1, n
    values) falls, wavering as the wheels catch and slip, and rough with
    grit the faster it goes. (From 2.7 kHz, with its upper squeals louder,
    its first moment was heard as piercing.)"""
    t = seconds(n)
    f = bottom + (top - bottom) * speed
    out = np.zeros(n)
    for ratio_, loud in ((1.0, 1.0), (1.47, 0.35), (2.03, 0.12)):
        waver = wander(n, rng, 4, 9) * 0.025 + wander(n, rng, 20, 60) * 0.006
        ph = TAU * np.cumsum(f * ratio_ * (1 + waver)) / RATE + rng.uniform(0, TAU)
        out += loud * np.sin(ph)
    catch = 0.5 + 0.5 * np.abs(wander(n, rng, 25, 80))
    grit = hiss(n, rng, 1000, 3500) * (0.3 + 0.7 * np.abs(wander(n, rng, 30, 90)))
    return (out * catch + 0.8 * grit * speed) / 2.5


def brakes(rng, i):
    """The train locks its wheels and slides to a halt: a screech that starts
    high and rough, wavers and falls as the speed goes, under the rumble of
    the train; the three wagons bump into each other one after another
    (three dull knocks); a last clunk, and a short breath of steam. Loud,
    and nothing like SFX_WARN's two clear strikes: it says get off the
    rails."""
    n = length(1.45)
    t = seconds(n)
    stop = 1.12
    speed = np.clip(1 - t / stop, 0, 1) ** 0.7
    squeal = screech(n, rng, speed) * np.clip(t / 0.03, 0, 1) * np.clip((stop + 0.03 - t) / 0.08, 0, 1)
    rumble = hiss(n, rng, 40, 260) * speed * np.clip(t / 0.02, 0, 1)
    knocks = np.zeros(n)
    for k, (when, loud) in enumerate(((0.62, 1.0), (0.79, 0.8), (0.95, 0.65))):
        m = length(0.3)
        knocks += at(loud * knock(rng, m, 230 - 20 * k, 0.12, 900 - 100 * k), when + rng.uniform(-0.01, 0.01), n)
    clunk = at(mix(thud(rng, length(0.4), 200, 0.18, 0.002), 0.5 * clank(rng, 250, 1200, 0.3),
                   0.4 * slap(rng, length(0.4), 1200)), stop, n)
    steam = hiss(n, rng, 900, 4000) * envelope_pts(n, ((0, 0), (stop, 0), (stop + 0.03, 1), (1.45, 0))) \
        * flicker(n, rng, 20, 80, 0.5)
    return squeal + 0.5 * rumble + 0.9 * knocks + clunk + 0.35 * steam


def ricochet(rng):
    """A rivet that shoots off: the tick of it breaking loose and a short
    whine falling away."""
    m = length(0.16)
    tt = seconds(m)
    f0 = rng.uniform(2600, 3600)
    whine = np.sin(TAU * np.cumsum(f0 * (0.55 ** (tt / tt[-1]))) / RATE) * ad(m, 0.004, 0.12)
    return mix(click(rng, 1500, 5000, 0.4), 0.25 * whine)


def rivet(rng):
    """A rivet that pings off a plate: a tick, a ring of iron that does not
    agree with itself and is gone at once."""
    return mix(click(rng, 1500, 5000, rng.uniform(0.3, 0.6)), 0.5 * clank(rng, 1800, 4200, 0.06))


def boiler(rng, i):
    """Old Hundredweight's end before the bang: the whistle sticks and climbs
    higher and thinner; steam bursts from one seam and then another until it
    comes from every seam; rivets ping off, faster and faster; the plates
    shudder harder; and at the end it stops dead (SFX_BLAST_BIG follows)."""
    n = length(3.4)
    t = seconds(n)
    u = t / t[-1]
    climb = 2.0 ** (1.2 * u ** 1.6)
    whistle = np.zeros(n)
    for note, loud in ((69, 1.0), (73, 0.8), (76, 0.7)):
        f = 440.0 * 2 ** ((note - 69) / 12.0) * climb * (1 + 0.012 * u * wander(n, rng, 3, 8))
        ph = TAU * np.cumsum(f) / RATE
        thin = 1 - 0.6 * u
        whistle += loud * (np.sin(ph) + 0.25 * thin * np.sin(2 * ph) + 0.1 * thin * np.sin(3 * ph))
    # At its height it is still a brass whistle full of steam, rough and
    # breathy: thinner than that, it was heard as a siren of sines.
    rasp = 1 - 0.35 * u * np.abs(wander(n, rng, 40, 90))
    breathy = shaped(n, rng, lambda q: band(q, 700, 4500)) * (0.2 + 0.8 * u)
    whistle = (whistle / 2.5 * rasp + 0.4 * breathy) * np.clip(t / 0.05, 0, 1)
    steam = np.zeros(n)
    for k in range(7):
        start = 0.15 + 2.6 * (k / 6.0) ** 1.3 + rng.uniform(-0.08, 0.08)
        low = rng.uniform(700, 2200)
        seam = hiss(n, rng, low, low * rng.uniform(1.8, 2.6)) * flicker(n, rng, 15, 70, 0.6)
        steam += rng.uniform(0.5, 1.0) * seam * np.clip((t - start) / 0.012, 0, 1)
    steam /= 3.0
    rate_ = 1.5 + 16 * u ** 2.5
    times = []
    when = 0.25
    while when < 3.35:
        times.append(when)
        when += rng.exponential(1.0 / np.interp(when, t, rate_))
    louds = rng.uniform(0.4, 1.0, len(times))
    pings = scatter(n, times, louds, lambda k: rivet(rng) if rng.random() > 0.2 else ricochet(rng))
    shudder_rate = 8 + 6 * u
    shake = 0.5 + 0.5 * np.sin(TAU * np.cumsum(shudder_rate) / RATE) * (0.4 + 0.6 * np.abs(wander(n, rng, 2, 6)))
    plates = shaped(n, rng, lambda q: band(q, 60, 500) * (0.3 + peak(q, 140, 40) + peak(q, 230, 50) + peak(q, 370, 70)))
    plates *= shake * (0.15 + 0.85 * u ** 1.5)
    x = 0.8 * whistle + 0.6 * steam + 0.5 * pings + 0.8 * plates
    return x * np.clip((t[-1] - t) / 0.004, 0, 1)


def plate(rng, n, top=180.0, low=180.0, high=1400.0, longest=0.8):
    """A plate of iron comes down: the weight, a slap, a ring that does not
    agree with itself, and a short rattle as it settles."""
    m = length(0.25)
    rattle = hiss(m, rng, 300, 2000) * (0.5 + 0.5 * np.sign(np.sin(TAU * rng.uniform(18, 30) * seconds(m)))) \
        * ad(m, 0.005, 0.2)
    ring = clank(rng, low, high, longest)
    return thud(rng, n, top, 0.25, 0.002) + 0.5 * slap(rng, n, 2000) + 0.6 * at(ring, 0.0, n) \
        + 0.3 * at(rattle, 0.03, n)


def wreck(rng, i):
    """After the bang: plates come down one after another, a wheel crashes
    down and rolls out, slowing, and falls over (it wobbles faster and
    faster as it settles, and lies still); a last long breath of steam;
    metal ticking as it cools."""
    n = length(4.0)
    t = seconds(n)
    x = np.zeros(n)
    for when, loud in ((0.12, 1.0), (0.48, 0.8), (0.85, 0.9), (1.35, 0.6)):
        m = length(1.0)
        x += at(loud * plate(rng, m, rng.uniform(150, 220), rng.uniform(150, 260), rng.uniform(1000, 1600)),
                when + rng.uniform(-0.03, 0.03), n)
    wheel = at(mix(thud(rng, length(0.6), 140, 0.3, 0.002), 0.7 * clank(rng, 120, 700, 1.2)), 1.0, n)
    rolling = envelope_pts(n, ((0, 0), (1.05, 0), (1.15, 1), (2.3, 0.4), (2.45, 0)))
    bump_rate = np.interp(t, (1.1, 2.4), (4.0, 2.0))
    bumps = 0.4 + 0.6 * np.clip(np.sin(TAU * np.cumsum(bump_rate) / RATE), 0, 1) ** 4
    roll = (hiss(n, rng, 80, 600) * bumps + 0.4 * crackle(n, 80, rng, 900, 3000, size=(0.05, 0.4))) * rolling
    wobble = []
    when, gap = 2.45, 0.22
    while gap > 0.03:
        wobble.append(when)
        when += gap
        gap *= 0.8
    settle = scatter(n, wobble, np.linspace(0.8, 0.3, len(wobble)),
                     lambda k: mix(clank(rng, 200, 1200, 0.15), 0.4 * thud(rng, length(0.2), 200, 0.05)))
    last = at(mix(clank(rng, 180, 1100, 0.5), thud(rng, length(0.6), 180, 0.12)), when + 0.02, n)
    # The long breath of steam sinks while the wheel settles, so that its
    # wobble is heard through it.
    steam = hiss(n, rng, 600, 3000) * envelope_pts(n, ((0, 0), (1.6, 0), (1.9, 1), (2.4, 0.35), (3.95, 0))) \
        * flicker(n, rng, 10, 50, 0.4)
    ticks = scatter(n, np.sort(rng.uniform(2.6, 3.95, 5)), rng.uniform(0.2, 0.5, 5),
                    lambda k: click(rng, 2000, 5000, rng.uniform(0.2, 0.4)))
    return x + 0.9 * wheel + 0.6 * roll + 0.55 * settle + 0.6 * last + 0.35 * steam + 0.4 * ticks
