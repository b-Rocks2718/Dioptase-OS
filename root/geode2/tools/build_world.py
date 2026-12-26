"""Build a named GEODE 2 world. The builder module supplies build() so maps,
diagnostics and the binary are always drawn from the same in-memory canvas.
"""
import argparse
import importlib
from worldkit.marks import ROOT, header, WORLDS


def main():
    """Reject mismatched names before overwriting an unrelated world."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name", choices=WORLDS)
    parser.add_argument("--maps")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    world = importlib.import_module("worlds." + args.name).build()
    if world.name != args.name:
        parser.error(f"worlds.{args.name}.build() returned world {world.name!r}")
    path = ROOT / "data" / (args.name + ".geo")
    path.parent.mkdir(exist_ok=True)
    world.write(path)
    h = ROOT / "worlds.h"
    if not h.exists() or h.read_text() != header():
        h.write_text(header())
    print(f"{path.name}  {path.stat().st_size:,} bytes  {len(world.marks)} marks")
    if args.maps:
        print(world.maps(args.maps))
    if args.check:
        world.check()


if __name__ == "__main__":
    main()
