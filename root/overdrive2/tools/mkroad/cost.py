"""Write 50 m view costs, both ways, to CSV and print the ten heaviest views.
The host renderer runs without traffic, two metres above the road. Lighting defaults
to each region's starting hour, with an optional daylight sweep.
"""
import argparse
import csv
from pathlib import Path
import statistics
import subprocess
import sys

import clearance

ROOT = Path(__file__).resolve().parents[2]
SOURCES = ('fx.c texture.c road.c draw.c span.c hour.c night.c sky.c glow.c picture.c flat.c weather.c mirror.c '
           'figure.c figure_names.c tools/host/plat_host.c').split()
FIELDS = ('chunks', 'poor', 'corners', 'faces', 'shown', 'pixels')
# Region targets apply to full-detail views sampled in both directions.
# Each field has a limit for the mean and a limit for any single view.
BUDGETS = {'faces': (900, 1700), 'corners': (1500, 2800)}


def budget(views):
    """Compare unrounded counters with the region targets and identify the peak view."""
    for field, (mean, peak) in BUDGETS.items():
        col = 4+FIELDS.index(field)
        average = statistics.mean(row[col] for row in views)
        worst = max(views, key=lambda row: row[col])
        over = sum(row[col] > peak for row in views)
        status = 'over' if average > mean or over else 'within'
        print(f'{field} {status} budget, mean {average:.2f}/{mean}, worst {worst[col]}/{peak} '
              f'at {worst[1]} {worst[2]} m {worst[3]}, {over} views above {peak}')


def renderer(program='cost'):
    """Use the game's 32-bit host build so pointer layout matches the viewer."""
    exe = ROOT/'build/host'/f'road-{program}'
    sources = [*SOURCES, f'tools/mkroad/{program}.c']
    flags = ['-DCOST_CHUNKS'] if program == 'cost' else []
    exe.parent.mkdir(exist_ok=True, parents=True)
    deps = [Path(__file__), *(ROOT/s for s in sources)] + list(ROOT.glob('*.h'))
    deps.extend((ROOT/'tools/host/host.h', ROOT/'tools/host/build.sh'))
    if not exe.exists() or any(p.stat().st_mtime_ns > exe.stat().st_mtime_ns for p in deps):
        subprocess.run(['tools/host/build.sh', exe, *flags, *sources], cwd=ROOT, check=True)
    return exe


def depth_report(views, rows):
    """Check attribution against renderer totals before quoting any ratio."""
    totals = [sum(column) for column in zip(*rows)]
    expected = [sum(row[4+FIELDS.index(key)] for row in views) for key in ('faces', 'corners')]
    if len(rows) != 5 or totals[:2] != expected:
        sys.exit(f'Expected five depth bins totalling {expected}, measured {rows}')
    print('Meshes writing no pixels, by nearest sphere distance in metres')
    labels = ('all', '<60', '60..<120', '120..<180', '180..<300', '300+')
    for label, (faces, corners, lost_f, lost_c) in zip(labels, [totals, *rows]):
        print(f'{label:10s} {lost_f}/{faces} faces ({100*lost_f/max(1,faces):.2f}%), '
              f'{lost_c}/{corners} corners ({100*lost_c/max(1,corners):.2f}%)')


def measure(path, root, day=False, depth=False):
    """Read tagged rows and pass through any missing-picture diagnostics."""
    views, textures, bins = [], [], []
    command = [renderer(), path, root]
    if day:
        command.append('-day')
    run = subprocess.run(command, text=True, stdout=subprocess.PIPE)
    for line in run.stdout.splitlines():
        if line.startswith('view '):
            _, edge, along, back, *counts, name = line.split()
            views.append([int(edge), name, int(along), 'back' if int(back) else 'forward',
                          *map(int, counts)])
        elif line.startswith('depth '):
            bins.append(list(map(int, line.split()[1:])))
        elif line.startswith('tex '):
            _, near, poor, name = line.split()
            textures.append((int(near)+int(poor), name, int(near), int(poor)))
        else:
            print(line, file=sys.stderr)
    if run.returncode or not views:
        sys.exit(f'Could not measure {path}, renderer status {run.returncode}')
    if depth:
        depth_report(views, bins)
    return views, textures


def report(views, textures, output, rank):
    """Keep raw counters in CSV with summary rows using the same column order."""
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open('w', newline='') as stream:
        writer = csv.writer(stream)
        writer.writerow(['index', 'edge', 'metres', 'direction', *FIELDS])
        writer.writerows(views)
        print(f'{len(views)} views written to {output}')
        for label, fn in [('mean', statistics.mean), ('worst', max)]:
            counts = [round(fn(column), 2) for column in list(zip(*views))[4:]]
            writer.writerow(['',label,'','',*counts])
            print(label, *(f'{key} {value}' for key, value in zip(FIELDS, counts)))
    budget(views)
    print(f'Ten worst by {rank} (edge, metres, direction, {", ".join(FIELDS)})')
    column = 4+FIELDS.index(rank)
    for row in sorted(views, key=lambda r: -r[column])[:10]:
        print(*row[1:])
    print('Submitted faces by picture (mean per view, near and poor)')
    for total, name, near, poor in sorted(textures, reverse=True):
        if total:
            print(f'{name:22s} {near/len(views):8.2f} {poor/len(views):8.2f}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('name', help='region name or path ending in .road')
    parser.add_argument('-o', type=Path, help='CSV path, defaults to build/NAME-cost.csv')
    parser.add_argument('-root', type=Path, default=ROOT, help='game root with data/pictures.tex')
    parser.add_argument('-depth', action='store_true', help='count submitted meshes writing no pixels')
    parser.add_argument('-day', action='store_true', help='use daylight in every region')
    parser.add_argument('-rank', choices=FIELDS, default='faces')
    parser.add_argument('-land', action='append', default=[], help='also check this terrain picture for road overlaps')
    args = parser.parse_args()
    src = Path(args.name) if args.name.endswith('.road') else args.root/'data'/f'{args.name}.road'
    out = args.o or ROOT/'build'/f'{src.stem}-cost.csv'
    report(*measure(src.resolve(), args.root.resolve(), args.day, args.depth), out, args.rank)
    errors = list(clearance.inspect(src, args.land))
    for message in errors:
        print(message, file=sys.stderr)
    print(f'{len(errors)} terrain clearance errors', file=sys.stderr)
