#!/usr/bin/env python3
"""kit.py N: the props of stratum N's look, with their size in characters of the
map and what they are made of, for whoever draws a map."""
import os
import struct
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pack import MATERIALS

here = os.path.dirname(os.path.abspath(__file__))
HEAD = 1024 * 4 * 2 + 1024 * 2 + 256 * 4 + 8 + 768      # what comes before the offsets in struct Look
NAMES = {v: k for k, v in MATERIALS.items()}


def stamps(n):
    """name, width, height, cells (a list of halfwords or None), wall (the same)."""
    data = open(os.path.join(here, '..', 'data', f'{n}.look'), 'rb').read()
    count, at = struct.unpack_from('<ii', data, HEAD + 4 + 64)
    out = []
    for i in range(count):
        name, w, h, cells, wall = struct.unpack_from('<16shhii', data, at + i * 28)
        part = lambda o: struct.unpack_from(f'<{w * h}H', data, o) if o else None
        out.append((name.split(b'\0')[0].decode(), w, h, part(cells), part(wall)))
    return out


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    for name, w, h, cells, wall in stamps(int(sys.argv[1])):
        made = Counter(NAMES.get(c & 63, '?') for c in cells if c not in (0, 0xFFFF)) if cells else {}
        print(f'{name:14} {w:3} x {h:3} cells = {w / 16:4.1f} x {h / 16:4.1f}  ' + ' '.join(f'{k} {v}' for k, v in sorted(made.items(), key=lambda p: -p[1])[:4])
              + ('  wall' if wall else ''))
