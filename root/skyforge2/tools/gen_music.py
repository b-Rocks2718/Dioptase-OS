"""Compose all SKYFORGE 2 music pieces and eight 4-bar village songs, check for
cross-layer harmonic clashes, and pack root/skyforge2/data/music.dat.

    python tools/gen_music.py
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)

import music_kit
import music_core


def collect():
    """Collect all Piece objects and all 8 village Track objects."""
    pieces, villages = music_core.core_pieces()
    for mod_name in ("music_regions", "music_giants", "music_end", "music_war"):
        try:
            mod = __import__(mod_name)
        except ImportError:
            continue
        if hasattr(mod, "all_pieces"):
            for p in mod.all_pieces():
                pieces[p.number] = p
    return pieces, villages


def main():
    pieces, villages = collect()
    clashes = music_kit.check_clashes(pieces, villages)
    if clashes:
        print("WARNING: %d minor-second clashes detected:" % len(clashes))
        for c in clashes[:12]:
            print("  ", c)
    else:
        print("clash check: 0 cross-layer minor-second clashes")
    out_path = os.path.join(ROOT, "data", "music.dat")
    music_kit.pack_music_dat(out_path, pieces, villages)


if __name__ == "__main__":
    main()
