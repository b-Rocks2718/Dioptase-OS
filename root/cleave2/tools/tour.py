"""Has somebody who makes no mistake go through the whole game, from the first room
to the last, with build/host/tour.

    python3 tools/tour.py [-v]

The way follows the chains of links.py, so it stays right when rooms change places;
only the walks through the hall and the visits to rooms that one comes to twice are
written down here. What a room's own script does is played by somebody who has come
in by the gate, with the neighbours loaded and with everything that has happened
before. The regions must have been built (regions.py leaves the scripts in
build/levels). Exit status 0 means that the end was reached without a failure.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import links

# Through the hall from one gate to another. Up the stairs in the west to the gallery.
UP = "go 14 24; go 14 8; go 8.5 8; go 8.5 25"
HALL = {
    (3, 1): "wait 60; go 21 9; go 14 20; go 14 36; go 24 39",
    (11, 2): "wait 60; go 14.5 38; go 34 36; go 39 25",
    (9, 4): "wait 60; go 36 33.5; go 34 36; go 14 36; go 11 32",
    (10, 5): "wait 60; go 14 26.5; " + UP + "; go 8.5 26.5",
    (5, 6): "wait 60; go 8.5 30.5",
    (6, 7): "wait 60; go 8.5 34.5",
    (7, 8): "wait 60; go 8.5 38.5",
}
# Rooms that are entered a second time, or left by another gate than their script says.
AGAIN = {
    # The white wall behind the bars, and the one beside the door.
    ("idle_loop", 1): "wait 30; go 9 4.6; go 8.5 9.5; aim 17 9.5 7.6; fire 0; aim 7 7 5.5; fire 1; wait 30; expect linked; "
                      "go 8.5 7; go 6 7; until ground; go 15.5 10.5; go 15.5 14",
}


def route():
    """The visits, as lines for tour.c."""
    out = []
    inner = {}
    for chain in links.CHAINS:
        for r in chain:
            inner[r] = links.IN_OUT.get(r, (1, 2))

    def go(chain, first=None):
        """All regions of a chain by their gates."""
        for i, r in enumerate(chain):
            a, b = inner[r]
            out.append("%s %s %d" % (r, "-" if first is not None and i == 0 else a, b))

    def hall(a, b):
        out.append("hub_hall %d %d = %s" % (a, b, HALL[a, b]))

    prologue, hotel, wheel, station, kernel = links.CHAINS
    go(prologue, "-")
    out.append("idle_loop 1 3 = " + AGAIN["idle_loop", 1])
    out.append("idle_garden 1 2")
    out.append("idle_landing 1 2")
    hall(3, 1)
    go(station)
    hall(11, 2)
    go(hotel)
    hall(9, 4)
    go(wheel)
    hall(10, 5)
    for name, rooms, a, b in (("b_rose", ("b1_both", "b2_letterbox"), 5, 6), ("b_green", ("b3_level", "b4_kept"), 6, 7),
                              ("b_ice", ("b5_under", "b6_round"), 7, 8)):
        out.append("%s 1 2" % name)
        for r in rooms:
            out.append("%s 1 2" % r)
        out.append("%s 3 1" % name)
        hall(a, b)
    go(kernel[:-1])
    # A word off the floor, on to the plate; and out by the arch.
    out.append("%s 1 - = wait 120; go 7 7; go 10.3 7; go 10.3 6.34; aim 11.3 6.34 5.12; use; wait 4; expect holding; "
               "go 8.5 5.8; aim 8.5 4.5 6.6; wait 10; use; wait 60; expect empty; go 10 6; go 10 4.6; expect event 50" % kernel[-1])
    return out


def main():
    path = os.path.join(ROOT, "build", "tour.txt")
    with open(path, "w") as f:
        f.write("\n".join(route()) + "\n")
    done = subprocess.run([os.path.join(ROOT, "build", "host", "tour"), path, os.path.join("build", "levels")] + sys.argv[1:], cwd=ROOT)
    sys.exit(done.returncode)


if __name__ == "__main__":
    main()
