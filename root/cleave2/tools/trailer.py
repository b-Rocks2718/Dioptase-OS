"""The sound of the trailer, CLEAVE 2 - WAIT FOR ME, made of nothing but what
the game has: the tune of the four (gen_music.trailer), the four voices, and the
effects, machines and rooms of synth.c, all played by build/host/listen.

    python3 tools/trailer.py FILM.mp4 OUT_DIR [--loud LUFS] [--keep]

FILM.mp4 is the silent picture edit (84 s, 60 frames a second; its moments are
in timeline.txt beside it). This writes OUT_DIR/mix.wav (48 kHz stereo, -16
LUFS integrated unless --loud says otherwise, true peaks under -1.5 dBTP) and
OUT_DIR/cleave2.mp4 (the film's pictures copied as they are, the sound as AAC
at 192 kbit/s), and in OUT_DIR/work/ the game data it made, the four stems
(music, rooms, effects, voices, at the game's rate), cues.txt (where each sound
went) and mix.png (the spectrum of the mix with its loudness over time and the
cues). The single renders the stems are made of (80 MB) are deleted at the end
unless --keep.

How it is made. The music is one piece; each of its eight layers (four parts,
four hums) is rendered alone so that it can have a place of its own between
left and right. The machines and the rooms' own noise come from a pass of their
own. Every effect and every line is rendered alone in the room of its place and
put down to the sample, some of them moved in pitch or across the picture.
Under the words the music and the rooms step back by 5 dB. The music breaks off
after the leading note of bar 14 and its echo is cut, so that a second of real
silence comes before the last note, which is rendered by itself in a fresh room.
Then all of it is made as loud as a film wants and held under its peak.
"""
import math
import os
import re
import subprocess
import sys
import wave

for _name in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ.setdefault(_name, "1")

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import gen_music
import gen_voice
import hums
import listen
import script
import speech

FPS = 60
RATE = listen.RATE                   # the game's 25 kHz
OUT_RATE = 48000                     # the film's
SECONDS = 84.0                       # the film's length
LEAD = 1.0                           # s a one-shot waits in its room first: the echo takes 0.7 s to be all there
DUCK_DB = -5.0                       # the music and the rooms under a word
PEAK_DB = -2.0                       # sample peaks of the 48 kHz mix: true peaks stay under -1.5 dBTP, AAC's under -1
# The balance. The game's voices stand far above its quiet music, so that a
# line is understood while one thinks; here each phrase is brought to one
# loudness of its own (alone, before the film is made loud), the effects step
# back so that the tune carries the film, and the rooms' noise is set for each
# place (seconds from, to, dB).
VOICE_LUFS = -24.0
EFFECTS_DB = -4.0
ROOM_GAINS = [(0.0, 6.0, -8.0), (60.0, 70.0, 8.0), (70.0, 78.0, 2.0)]
KERNEL_LOW = (60.0, 70.0, 350.0)     # seconds from, to, and Hz above which the kernel's noise is let go
LAST_DB = 0.0                        # the last note, against the music before it


def defines(*names):
    """The numbers #defined in the game's headers and synth.c, by name, so that
    this file cannot fall out of step with them."""
    found = {}
    for name in names:
        with open(os.path.join(ROOT, name)) as f:
            for m in re.finditer(r"^#define\s+([A-Z_0-9]+)\s+(-?\d+)\b", f.read(), re.M):
                found[m.group(1)] = int(m.group(2))
    return found


D = defines("world.h", "audio.h", "synth.h", "synth.c")


def frame(n):
    """The second at which picture n of the film begins."""
    return n / FPS


# ---- What happens when ---------------------------------------------------------------
# The rooms of the places, as the cuts go (timeline.txt): the desk, IDLE's
# halls, the hotel, the wheel (and its hush), the station, the kernel, the hall.
ROOMS_AT = [(0.0, "ROOM_KERNEL"), (6.0, "ROOM_HALLS"), (24.0, "ROOM_HOTEL"), (36.0, "ROOM_WHEEL"),
            (48.0, "ROOM_STATION"), (60.0, "ROOM_KERNEL"), (70.0, "ROOM_HUB")]
BREAK = gen_music.TRAILER_BREAK      # the music breaks off,
CUT = 0.45                           # and its echo is gone this much later:
TITLE = gen_music.TRAILER_TITLE      # silence until the last note
FADE_OUT = (frame(4996), SECONDS)    # the end goes quiet as the picture fades to black

# The machines and the rooms' noise, besides the music (orders for listen).
# A machine hums at the desk until the picture parts (and a little longer, for
# the two halves that part, see mix()); the wheel turns until the hush and runs
# down; in the kernel and the hall the rooms' own noise is heard.
MACHINES = [
    (0.0, "ambience:0"),
    (0.0, "hum:%d:100" % D["HUM_BUS"]), (5.95, "hum:%d:0" % D["HUM_BUS"]),
    (36.0, "hum:%d:64" % D["HUM_WHEEL"]),
    (45.0, "hum:%d:48" % D["HUM_WHEEL"]), (45.3, "hum:%d:32" % D["HUM_WHEEL"]),
    (45.6, "hum:%d:16" % D["HUM_WHEEL"]), (45.9, "hum:%d:0" % D["HUM_WHEEL"]),
    (60.0, "ambience:%d" % D["AMBIENCE_BED"]),
    (BREAK, "ambience:0"),
]
PARTING = frame(282)                 # the first frame in which the picture's edges show (timeline: f276)
DESK_END = 6.0                       # the desk's hum is gone (hum off at 5.95)
PART_HUM = (1.5, 0.9, 1.05)          # its halves go 1.5 semitones apart over 0.9 s, and are gone 1.05 s after
SPLIT = (0.11, 0.35, 0.95)           # an effect that divides: from 0.11 s (CUE_FORK's second note), over 0.35 s, to +-0.95
HELD = [frame(3231), frame(3417)]    # still light catches the parcel, then the traveller


def cue(at, sound, loud=200, size=0, pan=0.0, pitch=0.0, gain=0.0, align="start", cut=None,
        split=None, sweep=None, duck=False, room=None, note=""):
    """One effect of the film: synth_effect(sound, loud, size) rendered alone
    in the room of its place (or `room`), its start (align "start") or its
    loudest moment ("peak") put at second `at`; moved up by `pitch` semitones,
    louder by `gain` dB, cut off at second `cut`, placed at `pan` (-1 left .. 1
    right) or swept across (sweep = (from, to, seconds)), or split into two halves
    that part (split = semitones). duck: it steps back under words as well."""
    return dict(at=at, sound=sound, loud=loud, size=size, pan=pan, pitch=pitch, gain=gain, align=align,
                cut=cut, split=split, sweep=sweep, duck=duck, room=room, note=note)


# The effects: frame-exact where the picture asks for it, and few. A crossing's
# rush is put with its loudest moment on the frame in which one goes through.
# Still light is held 5 dB down, both times alike: at full strength its chord
# rose right under HALT's "One." and a speech recogniser heard "Wrong".
EFFECTS = [
    cue(1.9, D["SOUND_PENCIL"], 120, gain=-3, note="a pencil at the desk"),
    cue(PARTING, D["CUE_FORK"], 210, note="the picture parts"),
    cue(frame(620), D["CUE_WARP"], 200, align="peak", note="first crossing"),
    cue(frame(751), D["CUE_WARP"], 190, align="peak", note="second crossing"),
    cue(frame(792), D["CUE_GRAB"], 130, gain=-4, note="the tool comes to hand"),
    cue(frame(937), D["CUE_FIRE0"], 200, note="teal shot"),
    cue(frame(937), D["CUE_OPEN"], 190, note="teal opening: A and E"),
    cue(frame(1041), D["CUE_WARP"], 200, align="peak", note="through the floor, out of the wall"),
    cue(frame(1104), D["CUE_FIRE1"], 200, note="amber shot"),
    cue(frame(1104), D["CUE_OPEN"], 190, pitch=-2, note="amber opening, a tone lower: G and D"),
    cue(frame(1230), D["CUE_FIRE0"], 200, note="teal shot"),
    cue(frame(1230), D["CUE_OPEN"], 190, note="teal opening"),
    cue(frame(1230), D["CUE_OPEN"], 120, pitch=-2, pan=-0.4, note="and the amber end rings with it"),
    cue(frame(1343), D["CUE_WARP"], 220, align="peak", sweep=(0.5, -0.6, 0.6), note="out of amber, across the room after the traveller"),
    cue(frame(1401), D["CUE_LAND"], 150, gain=-2, note="wooden landing, ringing into the hotel"),
    cue(frame(1644), D["CUE_WARP"], 180, align="peak", note="the traveller crosses"),
    cue(frame(1644), D["CUE_SHRINK"], 200, note="and comes out smaller"),
    cue(frame(1783), D["CUE_SHRINK"], 200, note="first drop, smaller"),
    cue(frame(1836), D["CUE_SHRINK"], 200, pitch=4, note="again, higher"),
    cue(frame(2013), D["CUE_LAND"], 240, size=1, gain=2, note="one deep step at the glass"),
    cue(frame(2398), D["CUE_TURN"], 220, note="what is down turns"),
    cue(frame(2556), D["CUE_WARP"], 210, align="peak", note="crossing into the stars"),
    cue(frame(2556), D["AMB_GUST"], 200, cut=frame(2674), note="the air whistles, until the landing"),
    cue(frame(2626), D["CUE_TURN"], 220, note="what is down turns again"),
    cue(frame(2674), D["CUE_LAND"], 150, gain=-3, note="landing"),
    cue(frame(2700), D["CUE_HUSH"], 255, gain=-3, duck=True, note="the hush: everything mechanical stops"),
    cue(47.15, D["AMB_CREAK"], 110, pitch=12, gain=-4, note="a peg"),
    cue(HELD[0], D["CUE_HELD"], 220, gain=-5, note="the parcel caught in still light"),
    cue(frame(3404), D["CUE_WARP"], 190, align="peak", note="out of the wall"),
    cue(HELD[1], D["CUE_HELD"], 220, gain=-5, note="the traveller caught in the same light"),
    cue(frame(3701), D["CUE_FORK"], 210, split=0.6, note="two come out: one sound divides"),
    cue(frame(3701), D["CUE_WARP"], 150, align="peak", note="and the crossing"),
]

# The words: (second, who, words, region, event of the line they are in the
# game[, manner]). They are said alone, as the game says them (script.manner),
# or in the manner given: SPIN as in its hints, where it slows down to be
# understood (said as fast as in the game, a speech recogniser heard "Any
# moment, how?" every time).
VOICES = [
    (frame(582), "IDLE", "Oh. ~ Hello.", "idle_loop", "ENTER"),
    (frame(1594), "YIELD", "After you.", "h_last", 4),
    (frame(2744), "SPIN", "Any moment now!", "wheel_garden", "enter", script.HINT_MANNER["SPIN"]),
    (frame(3240), "HALT", "One.", "s1_one_moment", "enter"),
    (frame(3464), "HALT", "Moment.", "s3_leisure", "enter"),
]

# Where the music's layers stand: IDLE, YIELD, SPIN, HALT, then their hums.
LAYER_PAN = [0.0, 0.35, -0.35, 0.08, -0.12, 0.3, -0.3, 0.12]
LAYER_GAIN_DB = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0]


# ---- Rendering --------------------------------------------------------------------------
def room_at(t):
    """The room (its number) of the place the film shows at second t."""
    kind = ROOMS_AT[0][1]
    for at, name in ROOMS_AT:
        if at <= t:
            kind = name
    return D[kind]


def render(work, name, seconds, orders):
    """Play orders (second, "what:args"), in their given order where seconds
    are equal, for so many seconds in work/ (where data/ has the trailer's
    voice.dat and music.dat); the samples, as floats."""
    work = os.path.abspath(work)
    out = os.path.join(work, "stems", name + ".wav")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    ordered = sorted(enumerate(orders), key=lambda o: (o[1][0], o[0]))
    args = ["%.4f:%s" % (t, what) for _, (t, what) in ordered]
    subprocess.run(["nice", "-n", "15", listen.LISTEN, "-q", out, "%.3f" % seconds] + args, cwd=work, check=True)
    return listen.read(out)


def make_data(work):
    """work/data/voice.dat with the five lines (and the hums the music needs),
    and work/data/music.dat with the trailer's piece."""
    data = os.path.join(work, "data")
    os.makedirs(data, exist_ok=True)
    takes = []
    for _, who, text, where, event, *how in VOICES:
        frames = speech.speak(script.spoken(text), who, how[0] if how else script.manner(where, event, who, text))
        takes.append((frames, script.WHO[who]))
    packed = [gen_voice.pack(f) for f, _ in takes]
    at = 16 + 16 * len(packed)
    table = b""
    for (f, who), p in zip(takes, packed):
        table += np.array([at, len(f), who, 0], "<i4").tobytes()
        at += len(p)
    body = b"".join(packed) + b"\0" * (-at % 4)
    at += -at % 4
    pitches, waves = hums.all_tables()
    body += np.array(pitches, "<i4").tobytes() + np.array(waves, "<i4").tobytes()
    head = np.array([gen_voice.MAGIC, len(packed), len(packed), at], "<i4").tobytes()
    with open(os.path.join(data, "voice.dat"), "wb") as f:
        f.write(head + table + body)
    gen_music.write([gen_music.trailer()], len(packed), os.path.join(data, "music.dat"))
    return [len(f) * speech.FRAME_MS / 1000.0 for f, _ in takes]


def main_orders():
    """The orders of the passes that play the music and the machines: rooms,
    machines, and the moments when still light makes the room dry (an effect
    of no loudness that only does that)."""
    orders = [(t, "room:%d" % D[name]) for t, name in ROOMS_AT] + MACHINES
    orders += [(t, "effect:%d:0:0" % D["CUE_HELD"]) for t in HELD]
    return orders


def one_shot(work, name, room, order, seconds, context=()):
    """Render one order alone at LEAD seconds in a room (no noise or chance
    sounds of its own), with context orders at their own seconds after LEAD;
    the samples from that order on."""
    orders = [(0.0, "ambience:0"), (0.0, "room:%d" % room)] + [(LEAD + t, o) for t, o in context] + [(LEAD, order)]
    x = render(work, name, LEAD + seconds, orders)
    return x[int(round(LEAD * RATE)):]


def held_context(at):
    """Still light that has made the room dry shortly before second `at`, as
    (seconds relative to it, order), so that a one-shot hears the same room."""
    return [(t - at, "effect:%d:0:0" % D["CUE_HELD"]) for t in HELD if -1.5 < t - at <= 0]


# ---- Sound in the mix ------------------------------------------------------------------
def pan_gains(p):
    """Left and right gains of a constant-power pan at p (-1 .. 1)."""
    a = (p + 1) * math.pi / 4
    return math.cos(a) * math.sqrt(2), math.sin(a) * math.sqrt(2)


def place(mix, x, at, pan=0.0, sweep=None):
    """Add mono x into the stereo mix so that its sample 0 falls at second at,
    at a pan, or swept (from, to, seconds) from one pan to another and kept
    there."""
    i = int(round(at * RATE))
    if i < 0:
        x, i = x[-i:], 0
    x = x[:max(0, mix.shape[1] - i)]
    if sweep:
        k = np.clip(np.arange(len(x)) / (sweep[2] * RATE), 0, 1)
        p = sweep[0] + (sweep[1] - sweep[0]) * k * k * (3 - 2 * k)
        a = (p + 1) * math.pi / 4
        mix[0, i:i + len(x)] += x * np.cos(a) * math.sqrt(2)
        mix[1, i:i + len(x)] += x * np.sin(a) * math.sqrt(2)
    else:
        left, right = pan_gains(pan)
        mix[0, i:i + len(x)] += x * left
        mix[1, i:i + len(x)] += x * right


def repitch(x, semitones):
    """x played faster (higher and shorter) or slower by so many semitones."""
    if not semitones:
        return x
    r = 2 ** (semitones / 12.0)
    return np.interp(np.arange(0, len(x) - 1, r), np.arange(len(x)), x)


def glide(x, semitones, start, length):
    """x with its pitch moving smoothly by `semitones` from sample `start` on,
    over `length` samples, and staying there."""
    t = np.arange(len(x), dtype=np.float64)
    k = np.clip((t - start) / max(length, 1), 0, 1)
    rate = 2 ** (semitones * (k * k * (3 - 2 * k)) / 12.0)
    where = np.concatenate(([0.0], np.cumsum(rate[:-1])))
    keep = where < len(x) - 1
    return np.interp(where[keep], t, x)


def parting(x, semitones, start, length, width=0.8):
    """One sound that becomes two: (left, right), the same until sample start,
    then the left half going down and the right up by `semitones`, moving
    apart to +-width over `length` samples."""
    down, up = glide(x, -semitones, start, length), glide(x, semitones, start, length)
    n = len(x)
    down, up = np.pad(down, (0, n - len(down)))[:n], np.pad(up, (0, n - len(up)))[:n]
    t = np.arange(n)
    k = np.clip((t - start) / max(length, 1), 0, 1)
    p = width * k * k * (3 - 2 * k)
    a_left, a_right = (-p + 1) * math.pi / 4, (p + 1) * math.pi / 4
    left = down * np.cos(a_left) + up * np.cos(a_right)
    right = down * np.sin(a_left) + up * np.sin(a_right)
    # Where the halves are still one, each side carries the whole sound once.
    return left / math.sqrt(2), right / math.sqrt(2)


def low_pass(x, hz):
    """x without what lies well above hz (12 dB an octave, no shift in time), in one FFT."""
    n = len(x) + RATE
    f = np.fft.rfftfreq(n, 1.0 / RATE)
    return np.fft.irfft(np.fft.rfft(x, n) / np.sqrt(1 + (f / hz) ** 4), n)[:len(x)]


def envelope_peak(x):
    """The sample at which x is loudest, measured over 20 ms."""
    n = int(0.02 * RATE)
    power = np.convolve(x * x, np.ones(n) / n, "same")
    return int(np.argmax(power))


def onset(x, below_db=-30.0):
    """The first sample at which x comes within below_db of its loudest 10 ms."""
    n = int(0.01 * RATE)
    power = np.convolve(x * x, np.ones(n) / n, "same")
    over = np.nonzero(power > power.max() * 10 ** (below_db / 10))[0]
    return int(over[0]) if len(over) else 0


def raised(t, a, b):
    """0 before second a, 1 after b, a raised cosine between."""
    k = np.clip((t - a) / max(b - a, 1e-9), 0, 1)
    return 0.5 - 0.5 * np.cos(np.pi * k)


def duck_curve(n, spans):
    """Gain over n samples that steps back by DUCK_DB during each (from, to)
    second, softly: down over 0.15 s before, up over 0.4 s after."""
    t = np.arange(n) / RATE
    depth = np.zeros(n)
    for a, b in spans:
        depth = np.maximum(depth, raised(t, a - 0.15, a) * (1 - raised(t, b, b + 0.4)))
    return 10 ** (DUCK_DB * depth / 20)


# ---- Loudness -------------------------------------------------------------------------
def k_weighted(x, rate):
    """x through the K weighting of BS.1770 (a +4 dB shelf above 1.5 kHz and a
    high pass at 38 Hz), applied as their response in one long FFT."""
    n = len(x) + rate
    f = np.fft.rfftfreq(n, 1.0 / rate)
    z = np.exp(-2j * np.pi * f / rate)

    def response(b, a):
        """What a biquad does at every frequency."""
        return (b[0] + b[1] * z + b[2] * z * z) / (a[0] + a[1] * z + a[2] * z * z)
    f0, g, q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    k = math.tan(math.pi * f0 / rate)
    vh = 10 ** (g / 20)
    vb = vh ** 0.4996667741545416
    a0 = 1 + k / q + k * k
    h = response(((vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0),
                 (1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0))
    f0, q = 38.13547087602444, 0.5003270373238773
    k = math.tan(math.pi * f0 / rate)
    a0 = 1 + k / q + k * k
    h *= response((1.0, -2.0, 1.0), (1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0))
    return np.fft.irfft(np.fft.rfft(x, n) * h, n)[:len(x)]


def block_powers(channels, rate, block_s, step_s):
    """Mean K-weighted power of the channels together in each block of block_s
    seconds, every step_s seconds."""
    y = sum(k_weighted(c, rate) ** 2 for c in channels)
    c = np.concatenate(([0.0], np.cumsum(y)))
    block, step = int(block_s * rate), int(step_s * rate)
    starts = np.arange(0, len(y) - block + 1, step)
    return (c[starts + block] - c[starts]) / block


def integrated(channels, rate):
    """Integrated loudness in LUFS, with the absolute and relative gates of BS.1770-4."""
    p = block_powers(channels, rate, 0.4, 0.1)
    lk = -0.691 + 10 * np.log10(p + 1e-20)
    p = p[lk > -70]
    if not len(p):
        return -99.0
    rel = -0.691 + 10 * math.log10(p.mean()) - 10
    p = p[-0.691 + 10 * np.log10(p) > rel]
    return -0.691 + 10 * math.log10(p.mean())


def true_peak(channels, rate):
    """The highest peak in dBTP: each channel four times oversampled, in pieces."""
    top = 0.0
    piece, edge = rate * 8, rate // 10
    for c in channels:
        for i in range(0, len(c), piece):
            seg = c[max(0, i - edge):i + piece + edge]
            up = np.fft.irfft(np.fft.rfft(seg), 4 * len(seg)) * 4
            top = max(top, float(np.max(np.abs(up))))
    return 20 * math.log10(top + 1e-12)


def resample(x, rate_in, rate_out):
    """x at another rate, by zero-padding its spectrum (it begins and ends in silence)."""
    n_out = int(round(len(x) * rate_out / rate_in))
    spec = np.fft.rfft(x)
    out = np.zeros(n_out // 2 + 1, complex)
    k = min(len(spec), len(out))
    out[:k] = spec[:k]
    return np.fft.irfft(out, n_out) * (n_out / len(x))


def limit(channels, ceiling, rate, ahead_ms=3.0, release_ms=120.0):
    """A limiter that looks ahead and holds both channels together: wherever a
    sample would pass the ceiling the gain is down in time for it, and it comes
    back slowly."""
    from numpy.lib.stride_tricks import sliding_window_view
    a = int(ahead_ms * rate / 1000)
    peak = np.max(np.abs(channels), axis=0)
    peak = sliding_window_view(np.pad(peak, (a, a)), 2 * a + 1).max(axis=1)
    goal = np.minimum(1.0, ceiling / np.maximum(peak, 1e-12))
    if goal.min() >= 1.0:
        return channels, 0.0
    k = 1 - math.exp(-1000.0 / (release_ms * rate))
    gain = np.ones_like(goal)
    now = 1.0
    for j in range(int(np.argmax(goal < 1.0)), len(goal)):
        g = goal[j]
        now = g if g < now else now + (g - now) * k
        gain[j] = now
    return channels * gain, 20 * math.log10(gain.min())


# ---- The mix ----------------------------------------------------------------------------
def mix(work, durations, log):
    """All of it, at the game's rate, as (music, rooms, effects, voices): each a
    stereo array; and the spans of the words."""
    n = int(round(SECONDS * RATE))
    t = np.arange(n) / RATE
    # A piece begins one block after its order (synth_music waits its lead + 1).
    shift = RATE * gen_music.BLOCK_MS // 1000

    # The music, one layer at a time, until the break; the last note alone.
    music = np.zeros((2, n))
    tail = 1 - raised(t, BREAK, BREAK + CUT)
    trailer = D["MUSIC_TRAILER"]
    for k in range(8):
        x = render(work, "music_%d" % k, SECONDS, main_orders() + [
            (0.0, "levels:0:6:0"), (0.0, "music:%d" % trailer), (0.0, "layers:%d" % (1 << k))])
        x = np.concatenate((x[shift:], np.zeros(shift)))[:n]
        g = 10 ** (LAYER_GAIN_DB[k] / 20)
        place(music, x * tail * g, 0.0, LAYER_PAN[k])
        last = render(work, "last_%d" % k, SECONDS, [
            (0.0, "ambience:0"), (0.0, "room:%d" % D["ROOM_HUB"]), (0.0, "levels:0:6:0"),
            (0.0, "music:%d" % trailer), (0.0, "layers:0"), (TITLE - 0.05, "layers:%d" % (1 << k))])
        last = np.concatenate((last[shift:], np.zeros(shift)))[:n]
        last[:int((TITLE - 0.05) * RATE)] = 0
        place(music, last * g * 10 ** (LAST_DB / 20), 0.0, LAYER_PAN[k])
        log.append("music layer %d: pan %+.2f" % (k, LAYER_PAN[k]))

    # The machines and the rooms' noise: the desk's hum comes up slowly and,
    # when the picture parts, parts with it.
    rooms = np.zeros((2, n))
    x = render(work, "machines", SECONDS, main_orders() + [(0.0, "levels:0:0:6")])[:n]
    x = x * raised(t, 0.2, 1.6) * tail
    for a, b, db in ROOM_GAINS:
        x[int(a * RATE):int(b * RATE)] *= 10 ** (db / 20)
    # Of the kernel's noise only what is low: the mains and the rumble of its fan.
    a, b = int(KERNEL_LOW[0] * RATE), int(KERNEL_LOW[1] * RATE)
    x[a:b] = low_pass(x[a:b], KERNEL_LOW[2]) * (1 - raised(t[a:b], KERNEL_LOW[1] - 0.05, KERNEL_LOW[1]))
    i, j = int(round(PARTING * RATE)), int(round(DESK_END * RATE))
    whole = x.copy()
    whole[i:j] *= 1 - raised(t[i:j], PARTING, PARTING + 0.12)
    place(rooms, whole, 0.0)
    seg = x[i:j]
    left, right = parting(seg, PART_HUM[0], 0, int(PART_HUM[1] * RATE))
    fade = 1 - raised(np.arange(len(seg)) / RATE, 0.25, PART_HUM[2])
    rooms[0, i:i + len(seg)] += left * fade
    rooms[1, i:i + len(seg)] += right * fade
    log.append("%7.3f s  f%04d  the desk's hum parts" % (PARTING, round(PARTING * FPS)))

    # The words.
    voices = np.zeros((2, n))
    spans = []
    for k, (at, who, text, where, event, *_) in enumerate(VOICES):
        x = one_shot(work, "say_%d" % k, room_at(at), "say:%d" % k, durations[k] + 3.0, held_context(at))
        x = x * 10 ** ((VOICE_LUFS - integrated([x, x], RATE)) / 20)
        start = onset(x)
        place(voices, x, at - start / RATE)
        end_at = at + (len(np.trim_zeros(np.where(np.abs(x) > np.abs(x).max() * 0.03, x, 0), "b")) - start) / RATE
        spans.append((at, end_at))
        log.append("%7.3f s  f%04d  %-5s %r (room %d, heard until %.2f s)" % (at, round(at * FPS), who, text, room_at(at), end_at))

    # The effects.
    effects = np.zeros((2, n))
    ducked = np.zeros((2, n))
    for k, c in enumerate(EFFECTS):
        room = c["room"] if c["room"] is not None else room_at(c["at"])
        x = one_shot(work, "effect_%02d" % k, room, "effect:%d:%d:%d" % (c["sound"], c["loud"], c["size"]), 6.0,
                     held_context(c["at"]))
        x = repitch(x, c["pitch"]) * 10 ** ((c["gain"] + EFFECTS_DB) / 20)
        at = c["at"] - (envelope_peak(x) / RATE if c["align"] == "peak" else 0.0)
        if c["cut"] is not None:
            keep = int(round((c["cut"] - at) * RATE))
            x = x[:keep] * (1 - raised(np.arange(keep) / RATE, keep / RATE - 0.03, keep / RATE))
        into = ducked if c["duck"] else effects
        if c["split"]:
            left, right = parting(x, c["split"], int(SPLIT[0] * RATE), int(SPLIT[1] * RATE), SPLIT[2])
            j = int(round(at * RATE))
            m = min(len(left), n - j)
            into[0, j:j + m] += left[:m]
            into[1, j:j + m] += right[:m]
        else:
            place(into, x, at, c["pan"], c["sweep"])
        log.append("%7.3f s  f%04d  effect %3d at %3d%s  %s" % (c["at"], round(c["at"] * FPS), c["sound"], c["loud"],
                                                             (" (%+g st)" % c["pitch"]) if c["pitch"] else "", c["note"]))
    duck = duck_curve(n, spans)
    music *= duck
    rooms *= duck
    effects += ducked * duck
    return music, rooms, effects, voices, spans


def write_wav(path, channels, rate):
    """A 16-bit WAV of float channels (-1 .. 1)."""
    pcm = np.clip(np.round(np.asarray(channels).T * 32767), -32767, 32767).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(pcm.shape[1])
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(pcm.tobytes())


def picture(path, channels, rate, spans, log_marks):
    """mix.png: the spectrum of the mix (0..8 kHz, a mel-like scale) with its
    short-term loudness (3 s) drawn in white and the momentary (0.4 s) in
    yellow, -40..-6 LUFS; the words in green, the cues as ticks below."""
    from PIL import Image, ImageDraw
    x = (channels[0] + channels[1]) / 2
    hop = rate // 50
    nfft = 2048
    win = np.hanning(nfft)
    starts = range(0, len(x) - nfft, hop)
    spec = np.array([np.abs(np.fft.rfft(x[i:i + nfft] * win)) for i in starts]).T
    s = 20 * np.log10(spec + 1e-9)
    s -= s.max()
    freqs = np.fft.rfftfreq(nfft, 1.0 / rate)
    rows = 360
    mel = lambda f: 2595 * np.log10(1 + f / 700)
    wanted = 700 * (10 ** (np.linspace(mel(40), mel(8000), rows) / 2595) - 1)
    img = s[np.searchsorted(freqs, wanted).clip(0, len(freqs) - 1)][::-1]
    img = np.clip((img + 80) / 80 * 255, 0, 255).astype(np.uint8)
    width = img.shape[1]
    im = Image.fromarray(img).convert("RGB")
    canvas = Image.new("RGB", (width, rows + 120), (0, 0, 0))
    canvas.paste(im, (0, 0))
    d = ImageDraw.Draw(canvas)
    seconds = len(x) / rate

    def px(sec):
        """The column of a second."""
        return int(sec / seconds * width)
    for sec in range(0, int(seconds) + 1, 6):
        d.line([(px(sec), rows), (px(sec), rows + 8)], fill=(160, 160, 160))
        d.text((px(sec) + 2, rows + 8), "%d" % sec, fill=(160, 160, 160))
    for a, b in spans:
        d.rectangle([px(a), rows + 22, px(b), rows + 28], fill=(0, 200, 0))
    for sec in log_marks:
        d.line([(px(sec), rows + 32), (px(sec), rows + 40)], fill=(255, 120, 0))
    for block_s, color in ((3.0, (255, 255, 255)), (0.4, (255, 220, 0))):
        p = block_powers(channels, rate, block_s, 0.1)
        lk = -0.691 + 10 * np.log10(p + 1e-20)
        pts = [(px(block_s + 0.1 * i), rows + 118 - int((min(max(v, -40), -6) + 40) / 34 * 74)) for i, v in enumerate(lk)]
        d.line(pts, fill=color)
    canvas.save(path)


def main():
    """Make the data, render, mix, make it loud enough, write the WAV and the film."""
    args = sys.argv[1:]
    if len(args) < 2:
        sys.exit(__doc__)
    film, out = os.path.abspath(args[0]), os.path.abspath(args[1])
    loud = float(args[args.index("--loud") + 1]) if "--loud" in args else -16.0
    if not os.path.exists(film):
        sys.exit("trailer: no film at %s; expected the silent picture edit (full.mp4)" % film)
    work = os.path.join(out, "work")
    os.makedirs(work, exist_ok=True)
    listen.build()
    durations = make_data(work)
    log = []
    music, rooms, effects, voices, spans = mix(work, durations, log)
    for name, stem in (("music", music), ("rooms", rooms), ("effects", effects), ("voices", voices)):
        write_wav(os.path.join(work, "stem_%s.wav" % name), np.clip(stem, -1, 1), RATE)
    full = music + rooms + effects + voices
    n = full.shape[1]
    t = np.arange(n) / RATE
    full *= 1 - raised(t, *FADE_OUT)
    # Silence before the last note is silence.
    full[:, int((BREAK + CUT) * RATE):int((TITLE - 0.06) * RATE)] = 0.0
    hi = np.array([resample(c, RATE, OUT_RATE) for c in full])
    gain_db = loud - integrated(hi, OUT_RATE)
    ceiling = 10 ** (PEAK_DB / 20)
    for _ in range(3):
        y, squeezed = limit(hi * 10 ** (gain_db / 20), ceiling, OUT_RATE)
        miss = loud - integrated(y, OUT_RATE)
        if abs(miss) < 0.05:
            break
        gain_db += miss
    lufs, tp = integrated(y, OUT_RATE), true_peak(y, OUT_RATE)
    wav = os.path.join(out, "mix.wav")
    write_wav(wav, y, OUT_RATE)
    mp4 = os.path.join(out, "cleave2.mp4")
    import imageio_ffmpeg
    subprocess.run(["nice", "-n", "15", imageio_ffmpeg.get_ffmpeg_exe(), "-y", "-loglevel", "error", "-i", film, "-i", wav,
                    "-map", "0:v:0", "-map", "1:a:0", "-c:v", "copy", "-c:a", "aac", "-b:a", "192k",
                    "-movflags", "+faststart", mp4], check=True)
    quiet = y[:, int((BREAK + CUT) * OUT_RATE):int((TITLE - 0.06) * OUT_RATE)]
    log.append("")
    log.append("made %+.1f dB louder, the limiter took up to %.1f dB; %.1f LUFS integrated, true peak %.1f dBTP" % (
        gain_db, -squeezed, lufs, tp))
    log.append("silence before the last note: %.2f s, loudest sample %.1f dBFS" % (
        quiet.shape[1] / OUT_RATE, 20 * math.log10(np.max(np.abs(quiet)) + 1e-12)))
    with open(os.path.join(work, "cues.txt"), "w") as f:
        f.write("\n".join(log) + "\n")
    picture(os.path.join(work, "mix.png"), y, OUT_RATE, spans, [c["at"] for c in EFFECTS])
    if "--keep" not in args:
        import shutil
        shutil.rmtree(os.path.join(work, "stems"))
    print("\n".join(log))
    print("trailer: wrote %s and %s" % (wav, mp4))


if __name__ == "__main__":
    main()
