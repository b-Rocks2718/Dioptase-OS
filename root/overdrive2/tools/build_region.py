"""Build one region from its kit script, or regenerate the standalone test circuit."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def compile_region(name, fast, simplify=True):
    """Generate the raw file first, then publish the finished road in data."""
    os.chdir(ROOT)
    build = Path('build')
    build.mkdir(exist_ok=True)
    Path('data').mkdir(exist_ok=True)
    raw = build / f'{name}.raw'
    src = Path('tools/mkroad')
    if name == 'test':
        with raw.open('w') as out:
            subprocess.run([sys.executable, src/'test.py'], stdout=out, check=True)
    else:
        env = dict(os.environ, OPENBLAS_NUM_THREADS='1', OMP_NUM_THREADS='1', PYTHONPATH=str(ROOT/'tools') + os.pathsep + os.environ.get('PYTHONPATH', ''))
        subprocess.run([sys.executable, f'tools/regions/{name}.py'], env=env, check=True)
    exe = build/'mkroad'
    deps = [*src.glob('*.[ch]'), *ROOT.glob('*.h'), ROOT/'road.c', ROOT/'fx.c']
    if not exe.exists() or any(p.stat().st_mtime_ns > exe.stat().st_mtime_ns for p in deps):
        subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-DHOST_BUILD', '-fwrapv', '-fno-builtin',
                        src/'main.c', ROOT/'road.c', ROOT/'fx.c', '-o', exe, '-lm', '-pthread'], check=True)
    options = ['-fast'] if fast else []
    if not simplify:
        options.append('-no-simplify')
    if name.startswith('gp_'):                                   # twelve cars at three times the speed: light may lie in larger tiles
        options.append('-coarse')
    subprocess.run([exe, raw, f'data/{name}.road', *options], check=True)
    audit = build/f'{name}.audit'
    with audit.open('w') as out:
        subprocess.run([exe, raw, '-audit'], stdout=out, check=True)
    if audit.stat().st_size:
        with audit.open() as report:
            count = 0
            for count, warning in enumerate(report, 1):
                if count <= 6:
                    print('warning:', warning.rstrip(), file=sys.stderr)
        print(f'WARNING: {name} has {count} clearance faults. See {audit}', file=sys.stderr)
    else:
        print(f'{name}: road clearance clean')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('name')
    parser.add_argument('-fast', action='store_true', help='skip shadows and use distance for visibility')
    parser.add_argument('-no-simplify', action='store_true', help='retain the original poor meshes for comparison')
    args = parser.parse_args()
    try:
        compile_region(args.name, args.fast, not args.no_simplify)
    except (OSError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
