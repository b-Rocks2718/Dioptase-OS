#!/usr/bin/env python3
"""Whether everything that is written in data/lines.txt is said somewhere, and everybody who is told to say
something has words for it: calls in the C files, areas named say_... in the regions, and the names that the
game puts together (a rival's, a region's, a film's, a card's)."""
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent.parent
RIVALS = "odette bram haul twins veit sal".split()
REGIONS = "coast city harbour flats pass tide ring".split()
# Not everybody has something to say at each of these moments.
MAY_BE_SILENT = [r + part for r in RIVALS for part in ("_first", "_two", "_three", "_last")] \
    + [r + part for r in REGIONS for part in ("_arrive", "_late")] + ["film_%d" % i for i in range(1, 9)]


def main():
    written = {line.split()[0] for line in open(HERE / "data/lines.txt") if line.strip() and line[0] != "#"}
    code = "".join(p.read_text() for p in sorted(HERE.glob("*.c")))
    places = "".join(p.read_text() for p in sorted((HERE / "tools/regions").glob("*.py")))
    said = set(re.findall(r'radio_tell\("([^"]+)"\)', code))
    said |= {name for name in re.findall(r'say_([a-z_0-9]+)', places)}
    said |= set(re.findall(r'"(coast_[a-z]+)"', places)) & written          # say_ and a name out of a list
    said |= {r + "_start" for r in RIVALS[1:]} | {r + "_beaten" for r in RIVALS} | {"seven"}
    said |= {"*" + r + part for r in RIVALS for part in ("_lost", "_left", "_day", "_won", "_wins")} | {"*seven_lost", "*seven_won", "*seven_wins"}
    said |= {"chat_%02d" % i for i in range(1, 17)} | {"card_%d" % i for i in range(1, 9)}
    said |= {"*lost_%d" % i for i in range(1, 7)} | {"ring_%d" % i for i in range(1, 7)}
    said |= {"*lost_%dx" % i for i in range(2, 7)} | {"*here_%d" % i for i in range(7)} | {"*more_%d" % i for i in range(1, 7)}
    silent = sorted(written - said - set(MAY_BE_SILENT))
    wordless = sorted(said - written)
    for name in silent:
        print("nobody says", name)
    for name in wordless:
        print("no words for", name)
    return 1 if silent or wordless else 0


if __name__ == "__main__":
    sys.exit(main())
