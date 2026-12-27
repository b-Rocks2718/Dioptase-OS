"""Compare an unpruned road and its pruned counterpart in the host renderer.
Both bakes must have the same geometry, lighting, materials and group order.
"""
import argparse
from pathlib import Path
import struct
import subprocess
import sys

import cost


def lists(path):
    """Separate the changing group lists from all other mapped data."""
    data = path.read_bytes()
    header = struct.unpack_from('<41i', data)
    if data[:4] != b'OVD2' or header[1:3] != (1, len(data)):
        sys.exit(f'{path} is not a complete OVD2 version 1 road')
    groups = []
    for index in range(header[8]):
        first, count, poor = struct.unpack_from('<ihh', data, header[20]+8*index)
        ids = struct.unpack_from(f'<{count}H', data, header[21]+2*first)
        groups.append((ids[:count-poor], ids[count-poor:]))
    # Only visibility and the later table offsets can change.
    fixed = (header[3:9], header[10:15], header[15:22], header[27:34],
             header[35:], data[header[15]:header[20]], data[header[22]:])
    return fixed, groups


def check_pair(full, pruned):
    """Reject unrelated bakes, changes of detail level and reordered faces."""
    fixed, original = lists(full)
    other, candidate = lists(pruned)
    if fixed != other:
        sys.exit(f'{full} and {pruned} differ outside the group lists. Bake the same raw file twice.')
    removed = 0
    for index, pair in enumerate(zip(original, candidate)):
        for old, new in zip(*pair):
            source = iter(old)
            if any(item not in source for item in new):
                sys.exit(f'{pruned} group {index} changed order or detail level relative to {full}')
            removed += len(old)-len(new)
    print(f'{len(original)} groups, {removed} entries removed', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('full', type=Path, help='same raw input built with -no-prune')
    parser.add_argument('pruned', type=Path, help='normal full build')
    parser.add_argument('-root', type=Path, default=cost.ROOT, help='game directory with matching data')
    parser.add_argument('-rounds', type=int, default=1, help='pairs of random views per stretch')
    parser.add_argument('-seed', type=int, default=83)
    args = parser.parse_args()
    if not 1 <= args.rounds <= 100 or not 0 <= args.seed <= 2147483647:
        parser.error('expected 1..100 rounds and a nonnegative 31-bit seed')
    check_pair(args.full, args.pruned)
    sys.exit(subprocess.call([cost.renderer('compare'), args.root.resolve(), args.full.resolve(),
                              args.pruned.resolve(), str(args.rounds), str(args.seed)]))
