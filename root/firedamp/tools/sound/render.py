#!/usr/bin/env python3
"""Build the renderer of FIREDAMP's sound on the development machine, and
render with it what is to be heard (into build/listen, which is not kept).

    render.py build                                  build build/host/render
    render.py piece <n> [seconds] [danger]           a piece of sound.h (MUSIC_*)
    render.py say <name or n>                        a line of tools/script.py
    render.py play <effect> [loud] [pitch]           an effect (SFX_*)
    render.py loop <n> <near> <seconds>              a loop (LOOP_*)
    render.py sting <n> [piece]                      a sting, over a piece or alone
    render.py timeline <file>                        orders at moments (render.c)
    render.py listen                                 all of it, a file each

The renderer (tools/host/render.c) is the synthesizer of the game, synth.c,
voice.c and mix.c, with tools/host/mix_host.c for the loops of mix.s and
plat_host.c for the platform; it reads data/sound.dat and data/voice.dat. It
is built again whenever one of those sources is newer than it. Every command
but build and listen writes build/listen/<what>.wav and prints the renderer's
lines: length, peak, clipped samples, loudness, sounds mixed, and how often
and how far the limiter held the bus down.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

RENDERER = os.path.join(GAME, "build", "host", "render")
LISTEN = os.path.join(GAME, "build", "listen")
SOURCES = ["tools/host/render.c", "synth.c", "voice.c", "mix.c", "tools/host/mix_host.c", "tools/host/plat_host.c"]
HEADERS = ["plat.h", "mix.h", "synth.h", "sound.h", "voice.h", "bank.h"]
# -fwrapv: the synthesizer relies on two's complement wrapping, as the game's
# compiler does; FIREDAMP_HOST leaves out what only the guest has.
FLAGS = ["-O2", "-fwrapv", "-DFIREDAMP_HOST", "-Wall", "-Wno-unused-function"]
PIECES = {1: "title", 2: "cinder", 3: "rootwell", 4: "cistern", 5: "rime", 6: "foundry", 7: "salt", 8: "damp",
          9: "hearth", 10: "machines", 11: "beasts", 12: "sorrow", 13: "last-fight", 14: "dawn", 15: "deep",
          16: "prologue"}
STRATA = (2, 3, 4, 5, 6, 7, 8, 15)  # pieces with layers for danger


def build():
    """Build the renderer if any source is newer than it."""
    paths = [os.path.join(GAME, p) for p in SOURCES + HEADERS]
    if os.path.exists(RENDERER) and all(os.path.getmtime(p) <= os.path.getmtime(RENDERER) for p in paths):
        return
    os.makedirs(os.path.dirname(RENDERER), exist_ok=True)
    cmd = ["nice", "-n", "10", "gcc"] + FLAGS + ["-o", RENDERER] + [os.path.join(GAME, p) for p in SOURCES] + ["-lm"]
    subprocess.run(cmd, check=True)


def run(name, args):
    """Render into build/listen/<name>.wav; returns the renderer's line."""
    build()
    os.makedirs(LISTEN, exist_ok=True)
    path = os.path.join(LISTEN, name + ".wav")
    out = subprocess.run(["nice", "-n", "10", RENDERER, GAME, path] + [str(a) for a in args], check=True,
                         stdout=subprocess.PIPE, universal_newlines=True).stdout.strip()
    return "%-28s %s" % (name, out.replace("render: ", "").replace("\n", "\n" + " " * 29))


def piece_seconds():
    """The length of every piece in the bank, from balance.py's reading of it."""
    import balance
    return {n: seconds for n, (seconds, _, _) in balance.pieces().items()}


def line_number(which):
    """The number and name of a line of tools/script.py given by either."""
    import script
    names = [n for n, _, _ in script.LINES]
    if which.isdigit():
        return int(which), names[int(which)]
    if which not in names:
        sys.exit("render: no line %r in tools/script.py (lines are named like %s)" % (which, names[0]))
    return names.index(which), which


def listen():
    """The set to be heard: every piece (strata quiet and in danger), the
    first and the last of Marl's lines, every effect, loop and sting."""
    import script
    seconds = piece_seconds()
    for n, name in sorted(PIECES.items()):
        if n not in seconds:
            continue
        span = "%.1f" % (seconds[n] + 4)
        print(run("piece-%02d-%s" % (n, name), ["piece", n, span, 0]))
        if n in STRATA or n in (10, 11, 12, 13):
            print(run("piece-%02d-%s-danger" % (n, name), ["piece", n, span, 256]))
    for which in ("cinder-wake", "rime-lamp-2", "salt-hearth", "damp-hearth", "damp-end"):
        k, name = line_number(which)
        print(run("say-" + name, ["say", k]))
    import effects
    for k, e in enumerate(effects.all_effects()):
        print(run("sfx-%02d-%s" % (k, e.name.replace(" ", "-")), ["play", k, 256, 256]))
    import textures
    for k, t in enumerate(textures.all_textures()):
        print(run("loop-%d-%s" % (k, t.name.replace(" ", "-")), ["loop", k, 200, 8]))
    for k in range(5):
        print(run("sting-%d" % k, ["sting", k, 2]))
    print("(in %s)" % LISTEN)


def main():
    """Carry out the command on the command line (see the top)."""
    args = sys.argv[1:]
    if not args:
        sys.exit(__doc__)
    what, rest = args[0], args[1:]
    if what == "build":
        build()
    elif what == "listen":
        listen()
    elif what == "piece" and rest:
        n = int(rest[0])
        span = rest[1] if len(rest) > 1 else "%.1f" % (piece_seconds().get(n, 60) + 4)
        danger = rest[2] if len(rest) > 2 else "0"
        print(run("piece-%02d-%s%s" % (n, PIECES.get(n, "x"), "-danger" if danger != "0" else ""),
                  ["piece", n, span, danger]))
    elif what == "say" and rest:
        k, name = line_number(rest[0])
        print(run("say-" + name, ["say", k]))
    elif what == "play" and rest:
        print(run("sfx-%s" % rest[0], ["play"] + rest[:3]))
    elif what == "loop" and len(rest) >= 3:
        print(run("loop-%s-%s" % (rest[0], rest[1]), ["loop"] + rest[:3]))
    elif what == "sting" and rest:
        print(run("sting-%s" % rest[0], ["sting"] + rest[:2]))
    elif what == "timeline" and rest:
        name = os.path.splitext(os.path.basename(rest[0]))[0]
        print(run("timeline-" + name, ["timeline", os.path.abspath(rest[0])]))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
