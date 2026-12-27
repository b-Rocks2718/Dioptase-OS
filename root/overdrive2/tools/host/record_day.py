"""Reproduce the twelve supplied runs, using the host player and built roads.

Run with PLAY ROOT OUT where ROOT contains data/ and OUT is a fresh scratch
directory. The player steers with keys, including on the approach. Each
trial gets a fresh game so that seeds and traffic are reproducible. Compare
OUT/her_*.dat with data/ and the printed board beats with stretch.c.
"""
import argparse
import struct
import subprocess
from pathlib import Path

# For each route, cornering acceleration, drift threshold and chalk margin.
# Selected from runs at different speeds with traffic enabled.
RUNS = (
    ('coast',52,65,4), ('coast',48,140,4),
    ('city',31,85,4), ('city',56,55,4),
    ('harbour',65,90,4), ('harbour',48,200,3),
    ('flats',31,85,3), ('flats',33,74,4),
    ('pass',65,0,4), ('pass',48,140,4),
    ('tide',31,85,4), ('ring',65,90,4),
)


def record(args, number, region, pull, drift, margin):
    """Run one complete route and check its file against both crossings."""
    folder = args.out / f'trial_{number:02}'
    folder.mkdir()
    script = folder / 'keys.txt'
    script.write_text(f'day\nenter {region} 1\ntrial {number} record {pull} {drift}\n')
    run = subprocess.run([args.play, '-root', args.root, '-pics', folder, script],
                         text=True, stdout=subprocess.PIPE, check=True)
    report = next(line for line in run.stdout.splitlines() if line.startswith('trial '))
    beats = int(report.split()[8])
    data = (folder / f'ghost_{number:02}.dat').read_bytes()
    if struct.unpack_from('<3I',data) != (0x3152444f,number,beats) or len(data) != 12+20*(1+(beats+5)//6):
        raise ValueError(f'{folder}: expected a complete ODR1 run lasting {beats} beats')
    board = (beats*(100+margin)+50)//100
    if not 60*60 <= board <= 110*60:
        raise ValueError(f'{folder}: chalk time {board} beats outside 60 to 110 seconds')
    (args.out / f'her_{number:02}.dat').write_bytes(data)
    print(report,'board',board)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('play','root','out'):
        parser.add_argument(key,type=Path)
    args = parser.parse_args()
    args.play = args.play.resolve()
    args.out.mkdir(parents=True)
    for i, spec in enumerate(RUNS,1):
        record(args,i,*spec)
