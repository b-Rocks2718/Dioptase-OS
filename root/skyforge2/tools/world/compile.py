"""Build the whole land or refresh one region. Use --check for a C round trip."""
import argparse
import os
from pathlib import Path
import subprocess
import time
import tempfile
import numpy as np
from pack import GAME, BLOCKS, encode
from layers import assemble, WORK
from build_land import cooked


def check(folder, maps, scratch):
    """Run the actual C decoder in four disjoint ranges, comparing every cell."""
    exe = scratch / 'land_check'
    subprocess.run(['sh', 'tools/host/build.sh', exe, 'tools/world/land_check.c', 'land.c',
                    'land_load.c', 'stamp.c', 'fx.c', 'tools/host/plat_host.c'], cwd=GAME, check=True)
    for name,a in zip(('ground','water','cover','lift'),maps):
        a.tofile(scratch / (name+'.raw'))
    subprocess.run([exe, folder, scratch], check=True)


def main():
    """Check an isolated candidate before atomically replacing the installed file."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('region', nargs='?')
    parser.add_argument('--fresh', action='store_true')
    parser.add_argument('--raw', type=Path)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('-o','--out', type=Path, default=GAME/'data/land.dat')
    args = parser.parse_args()
    started = time.monotonic()
    if args.raw:
        arrays = [np.fromfile(args.raw / (name+'.raw'), fmt).reshape(BLOCKS, -1)
                  for name,fmt in zip(('ground','water','cover'), ('<u2','<u2','u1'))]
        lift = np.zeros_like(arrays[0])
        blob = encode(*arrays,lift)
    else:
        from pack import blocks
        w = assemble(args.region,args.fresh)
        blob,arrays,lift = cooked(w)
        lift = blocks(lift)
        print(f'{len(w.stamps)} stamps, {len(w.things)} things, {len(w.places)} places')
    if args.check:
        WORK.mkdir(exist_ok=True,parents=True)
        with tempfile.TemporaryDirectory(dir=WORK) as temp:
            folder = Path(temp)
            (folder/'data').mkdir()
            (folder/'data/land.dat').write_bytes(blob)
            check(folder,(*arrays,lift),folder)
    path = args.out.with_suffix(f'.{os.getpid()}.new')
    path.write_bytes(blob)
    path.replace(args.out)
    print(f'{args.out}   {len(blob):,} bytes   {time.monotonic()-started:.2f} s')


if __name__ == '__main__':
    main()
