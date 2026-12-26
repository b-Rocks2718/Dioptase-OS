"""Builds the regions of the game: their stone, their machines and how to solve
them, which are in realms/*.py.

    python3 tools/regions.py [-fast] [-all] [-look DIR] [-check] [name ...]

computes every region named (or, for `realm:`, all of a realm; by default all of
them) into data/NAME.lvl with mklevel, plays its solution with the host build of
the simulation, and stores what the player did as data/NAME.dem: the player can
ask to be shown it, and the guest test replays it. -fast bakes rough light, -look
draws the pictures that the scripts ask for into DIR/NAME_*.png, -check only plays
what has been built before. A region whose text has not changed since it was
built the same way is not computed again, only played; -all does it anyway.

A module of realms/ registers functions with @region(name, title, ...); they
return a Place of carve.py and the script of a solution (see tools/host/play.c).
In the text of a region @NAME stands for the number of region NAME and @NAME+1 for
the next one: p5=@hub_hall+1 of a logic. Where gates lead is in links.py: whatever
p1 and p2 of a gate say in the region's own text is replaced. The numbers are
those of the lines of numbers.txt, to which new regions are added at the end, so
that saved games and built regions go on fitting; regions.h and regions.c, which
this program writes anew each time, tell the game.

Needs mklevel and play in $CLEAVE_BIN, by default build/host: `make host`.
"""
import hashlib
import importlib
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import carve
import links
import logbook
import story_parts

REALMS = ["idle", "idle_sets", "hub", "hotel", "hotel_sets", "hotel_last", "wheel", "wheel_sets", "station", "station_sets", "bridges", "bridge_sets", "kernel", "kernel_sets", "hub_sets"]
# Regions for tests, which are not part of the game: they are only read when one of
# them, or labs: or first:, is asked for, and have no numbers. labs.py shows each
# rule by itself (the guest test plays those), first.py has the rooms of the first
# game, all of which the engine can still solve; they go to build/tests.
TESTS = ["labs", "first"]
REALM_NUMBERS = {"idle": 0, "hotel": 1, "wheel": 2, "station": 3, "kernel": 4, "hub": 5, "bridge": 6}
STYLES = {"hotel": 1, "wheel": 2, "station": 3, "kernel": 4}   # all others have those of the old machine
NOWHERE = 127                        # MAX_REGIONS - 1 of world.h: a gate to it stays shut
REGIONS = {}


class Region:
    """What the table knows about a region: how to make it, and its realm."""


def region(name, title=None, music=None, layers=None, style=None, visits=None):
    """Register a function that returns (Place, solution script). music is the
    name of a piece of audio.h without its MUSIC_, layers those of its parts that
    play (bits); without them the one of the realm, and more of its parts the further
    in (links.py). style is the realm whose machines it has, by default its own.
    visits maps gate numbers to extra scripts run from those entrances. Only the
    main script is recorded as a demo."""
    def note(make):
        """Keep the region's builder and its optional visits in declaration order."""
        r = Region()
        r.name, r.title, r.make = name, title or "", make
        r.music, r.layers, r.style = music, layers, style
        r.visits = visits or {}
        r.realm = make.__module__.split(".")[-1]
        if name in REGIONS:
            raise ValueError("two regions are called " + name)
        REGIONS[name] = r
        return make
    return note


def load(tests=False):
    """Import all realms, and with `tests` those of TESTS. Their modules import this
    one by its name, which must then not be __main__ as well."""
    me = importlib.import_module("regions")
    for realm in me.REALMS + (me.TESTS if tests else []):
        if os.path.exists(os.path.join(HERE, "realms", realm + ".py")):
            importlib.import_module("realms." + realm)
    links.EXISTING = set(me.REGIONS)
    path = os.path.join(HERE, "numbers.txt")
    before = open(path).read().split() if os.path.exists(path) else []
    names = [n for n in before if n in me.REGIONS and me.REGIONS[n].realm not in TESTS]
    names += [n for n in me.REGIONS if n not in names and me.REGIONS[n].realm not in TESTS]
    if names != before:
        with open(path, "w") as f:
            f.write("\n".join(names) + "\n")
    for n in names + [n for n in me.REGIONS if n not in names]:
        me.REGIONS[n] = me.REGIONS.pop(n)
    return me.REGIONS


def realm_of(r):
    """Where a region belongs: hotel_sets.py is part of the hotel."""
    return next((k for k in REALM_NUMBERS if r.realm.startswith(k)), "idle")


def numbered(text, known):
    """The text with a number for every @NAME; a region that is still to be built
    is nowhere."""
    names = list(known)

    def number(m):
        if m.group(1) not in known:
            if m.group(1) != "nowhere":
                print("regions: there is no region called %s yet" % m.group(1))
            return str(NOWHERE)
        return str(names.index(m.group(1)) + int(m.group(2) or 0))
    return re.sub(r"@(\w+)([+]\d+)?", number, text)


def linked(text, name, links):
    """The text with every gate leading where links.py says."""
    def lead(m):
        line = m.group(0)
        number = int(re.search(r" p0=(\d+)", line).group(1))
        region, there = links.get((name, number), ("nowhere", 0))
        line = re.sub(r" p[12]=\S+", "", line)
        return line + " p1=@%s p2=%d" % (region, there)
    return re.sub(r"(?m)^gate .*$", lead, text)


def check_gates(work):
    """Say which gates that belong together are not of one height, or do not exist,
    as far as their regions have been built. If one is wider the other's width
    counts; what is left of it shows the wall behind."""
    sizes = {}
    for name in REGIONS or importlib.import_module("regions").REGIONS:
        path = os.path.join(work, name + ".txt")
        if not os.path.exists(path):
            continue
        for line in re.findall(r"(?m)^gate .*$", open(path).read()):
            number = int(re.search(r" p0=(\d+)", line).group(1))
            size = re.search(r" size=(\S+)", line)
            scale = re.search(r" scale=(\S+)", line)
            sizes[name, number] = (size.group(1) if size else "1,2,0", scale.group(1) if scale else "0")
    seen = set()
    for a, b in links.table().items():
        if (b, a) in seen:
            continue
        seen.add((a, b))
        for x in (a, b):
            if any(n == x[0] for n, _ in sizes) and x not in sizes:
                print("links: %s has no gate %d" % x)
        if a in links.OTHER_SIZE or b in links.OTHER_SIZE:
            continue
        if a in sizes and b in sizes and sizes[a][0].split(",")[1:] + [sizes[a][1]] != sizes[b][0].split(",")[1:] + [sizes[b][1]]:
            print("links: gate %s:%d is %s (scale %s), but %s:%d is %s (scale %s)" % (*a, *sizes[a], *b, *sizes[b]))


def in_order(names):
    """The regions along the chains, each side room behind the one it hangs on, and
    then all others."""
    out = [n for chain in links.CHAINS for n in chain if n in names]
    for n in names:
        if n in out:
            continue
        beside = [b[0] for a, b in links.table().items() if a[0] == n and b[0] in out]
        out.insert(out.index(beside[0]) + 1 if beside else len(out), n)
    return out


def check_story(work, known):
    """Say which lines of the log and which things to take along are promised
    (logbook.py, story_parts.py) but cannot be found anywhere."""
    lines = [w for _, _, w in logbook.LINES if w not in (logbook.START, logbook.NOW, logbook.END, logbook.HERE)]
    for name, what in [(n, "ev=40") for n in lines] + [(n, "ev=41") for n in story_parts.KEPT_IN.values()]:
        path = os.path.join(work, name + ".txt")
        if name not in known:
            print("story: %s is still to be built, and something is to be found there" % name)
        elif os.path.exists(path) and what not in open(path).read():
            print("story: %s should have %s" % (name, "a line of the log" if what == "ev=40" else "a thing to take along"))


def write_table(known):
    """regions.h and regions.c."""
    root = os.path.dirname(HERE)
    head = ["#ifndef CLEAVE_REGIONS_H", "#define CLEAVE_REGIONS_H", "",
            "/* Written by tools/regions.py: the regions of the game and their numbers. */", "",
            "/* What the game knows about a region without reading its file. */", "struct Region {", "  char* name;                        /* of its file in data/ */",
            "  char* title;                       /* or an empty string */", "  int realm;",
            "  int music;                         /* MUSIC_*, or 0 for that of its realm */",
            "  int layers;                        /* the parts of it that play, bits */",
            "  int finds;                         /* what there is to find: MEMORY_READ, MEMORY_KEPT */", "};",
            "extern struct Region region_list[%d];" % max(len(known), 1), "extern int region_count;", "",
            "/* All of their numbers, in the order in which somebody meets them. */",
            "extern int region_order[%d];" % max(len(known), 1), "",
            "/* Append a region's file name in data/ to an empty string. */",
            "void region_path(char* to, int region, char* ending);", ""]
    head += ["#define REALM_%s %d" % (k.upper(), n) for k, n in REALM_NUMBERS.items()] + ["#define REALMS %d" % len(REALM_NUMBERS), ""]
    rows = []
    for i, (name, r) in enumerate(known.items()):
        head.append("#define REGION_%s %d" % (name.upper(), i))
        finds = 2 * bool(logbook.at(name)) + 4 * (name in story_parts.KEPT_IN.values())
        rows.append('  {"%s", "%s", %d, %s, %d, %d}' % (name, r.title, REALM_NUMBERS[realm_of(r)], "MUSIC_" + r.music if r.music else "0",
                                                       links.layers(name) if r.layers is None else r.layers, finds))
    names = list(known)
    head += ["", "/* Where a new game begins, and the place behind the title (tools/links.py). */"]
    for what, name in (("START", links.START), ("TITLE", links.TITLE)):
        head.append("#define REGION_%s %d" % (what, names.index(name) if name in known else 0))
    head += ["", "/* The last rooms of the realms, or the number of no region. */"]
    head += ["#define REGION_%s_END %d" % (k.upper(), names.index(n) if n in known else NOWHERE) for k, n in links.ENDS.items()]
    special = {logbook.START: "LOG_START", logbook.NOW: "LOG_NOW", logbook.END: "LOG_END", logbook.HERE: "LOG_HERE"}
    log = ['  {%s, %d, "%s"}' % (special.get(w, names.index(w) if w in known else NOWHERE), t or 0, text) for t, text, w in logbook.LINES]
    head += ["", "#define LOG_LINES %d" % len(log), "", "#endif", ""]
    body = ["/* Written by tools/regions.py. */", '#include "audio.h"', '#include "hud.h"', '#include "logbook.h"', '#include "regions.h"', "",
            "int region_count = %d;" % len(rows), "", "struct Region region_list[%d] = {" % max(len(rows), 1), ",\n".join(rows), "};", "",
            "int region_order[%d] = {" % max(len(rows), 1), "  " + ", ".join(str(names.index(n)) for n in in_order(names)), "};", "",
            "struct LogLine log_lines[LOG_LINES] = {", ",\n".join(log), "};", "",
            "void region_path(char* to, int region, char* ending){",
            '  hud_put(hud_put(hud_put(to, "/cleave2/data/"), region_list[region].name), ending);', "}", ""]
    for name, text in (("regions.h", head), ("regions.c", body)):
        text = "\n".join(text)
        path = os.path.join(root, name)
        if not os.path.exists(path) or open(path).read() != text:
            with open(path, "w") as f:
                f.write(text)


def prepare_sky(place):
    """Rebuild a kit panorama only when the source, converter or dither changed."""
    for line in place.head:
        if not line.startswith("sky "):
            continue
        number = int(line.split()[1])
        name = {1: "hotel", 2: "wheel", 3: "station", 4: "kernel", 5: "hub", 6: "wheel_spoke"}.get(number)
        if name is None:
            continue
        data = os.path.join(HERE, "..", "data")
        target = os.path.join(data, "sky%d.dat" % number)
        sources = [os.path.join(HERE, "art", "sky_%s.png" % name),
                   os.path.join(HERE, "gen_sky.py"), os.path.join(data, "walls.dat")]
        if not os.path.exists(target) or any(os.path.getmtime(p) > os.path.getmtime(target) for p in sources):
            import gen_sky
            gen_sky.build(name, number)


def digest(path):
    """What tells one file from another."""
    with open(path, "rb") as f:
        return hashlib.sha1(f.read()).hexdigest()


def level(text, base, out, tools, fast, again):
    """Compute a region from its text, unless that has been done and what came of it
    is still there: git may have put back an older file. Returns what mklevel had
    to say, or None if it failed."""
    program = os.path.join(tools, "mklevel")
    key = hashlib.sha1((text + str(fast)).encode() + open(program, "rb").read()).hexdigest()
    with open(base + ".txt", "w") as f:
        f.write(text)
    if not again and os.path.exists(out) and os.path.exists(base + ".made"):
        was, said = open(base + ".made").read().split("\n", 1)
        if was == key + " " + digest(out):
            return said
    made = subprocess.run([program, base + ".txt", out] + (["-fast"] if fast else []), stdout=subprocess.PIPE, text=True,
                          env=dict(os.environ, OMP_NUM_THREADS=os.environ.get("OMP_NUM_THREADS", "4")))
    if made.returncode:
        return None
    with open(base + ".made", "w") as f:
        f.write(key + " " + digest(out) + "\n" + made.stdout)
    print(made.stdout.split("\n")[0].split("/")[-1], flush=True)
    return made.stdout


def build(r, known, fast, look, check, again):
    """Returns 0 if all went well."""
    root = os.path.dirname(HERE)
    tools = os.environ.get("CLEAVE_BIN", os.path.join(root, "build", "host"))
    work = os.path.join(root, "build", "levels")
    os.makedirs(work, exist_ok=True)
    base = os.path.join(work, r.name)
    out = os.path.join("data", r.name)
    if r.realm == "first":
        os.makedirs(os.path.join(root, "build", "tests"), exist_ok=True)
        out = os.path.join("build", "tests", r.name)
    if not check:
        carve.Place.building = r.name
        place, script = r.make()
        story_parts.add(place)
        prepare_sky(place)
        text = "style %d\n" % STYLES.get(r.style or realm_of(r), 0) + numbered(linked(place.text(), r.name, links.table()), known)
        said = level(text, base, os.path.join(root, out + ".lvl"), tools, fast, again)
        if said is None:
            return 1
        # Scripts name signals the way the region does; the game numbers them.
        signals = re.findall(r"signal (\d+) = (\w+)", said)
    failed = False
    for gate in [None, *r.visits]:
        suffix = "" if gate is None else "_g%d" % gate
        path = base + suffix + ".play"
        if not check:
            body = script if gate is None else r.visits[gate]
            for no, name in signals:
                body = re.sub(r"(?m)^((?:until|expect) !?sig) %s\b" % name, r"\1 " + no, body)
            with open(path, "w") as f:
                f.write(body)
        cmd = [os.path.join(tools, "play"), out + ".lvl", path]
        cmd += ["-r", out + ".dem"] if gate is None else ["-g", str(gate)]
        if look:
            cmd += ["-o", look, "-n", r.name + suffix + "_"]
        if subprocess.run(cmd, cwd=root).returncode:
            print("regions: failed script", path)
            failed = True
    return int(failed)


def main():
    args = sys.argv[1:]
    look = None
    if "-look" in args:
        i = args.index("-look")
        look = os.path.abspath(args[i + 1])
        os.makedirs(look, exist_ok=True)
        del args[i:i + 2]
    fast, check, again = "-fast" in args, "-check" in args, "-all" in args
    asked = [a for a in args if not a.startswith("-")]
    known = load()
    if any(a not in known and a[:-1] not in REALMS for a in asked):
        known = load(True)
    names = []
    for a in args:
        if a in ("-fast", "-check", "-all"):
            continue
        some = [n for n, r in known.items() if n == a or r.realm + ":" == a]
        if not some:
            sys.exit("regions: there is no region or realm: called %s" % a)
        names += some
    game = {n: r for n, r in known.items() if r.realm not in TESTS}
    write_table(game)
    failed = [n for n in names or game if build(known[n], game, fast, look, check, again)]
    check_gates(os.path.join(os.path.dirname(HERE), "build", "levels"))
    check_story(os.path.join(os.path.dirname(HERE), "build", "levels"), game)
    if failed:
        print("FAILED:", *failed)
        sys.exit(1)


if __name__ == "__main__":
    main()
