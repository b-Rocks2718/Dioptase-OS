"""Compare full and banded C with Dioptase, including depth and shadows."""
from pathlib import Path
import struct
import subprocess
import sys

build = Path(sys.argv[1])
errors = {1:'fixture could not load', 2:'too little opaque coverage', 3:'no recognizable shadow',
          4:'photo registration failed', 5:'glass took depth',
          6:'bad large bell coverage or depth', 7:'bad large kite coverage or depth',
          8:'bad tower coverage or depth', 9:'shadow changed a land depth',
          10:'no visible shadow at cruise', 11:'wrong foreground or background sand coverage',
          12:'large wash changed depth or missed the half-screen area',
          13:'procedural triangle lost colour or coverage', 14:'high-view mask misplaced',
          15:'stale or missing smoke trail handle', 16:'wrong combat effect coverage or depth',
          17:'vertical trails left a gap between drawing jobs', 18:'rain visible below water',
          19:'too few visible raindrops', 20:'invalid targeting, radar or radio marks',
          21:'missing course map or leaked combat marks in race', 22:'could not allocate the ground fixture',
          23:'cable crossing behind the camera changed depth, vanished or flooded the view',
          24:'preparing another picture changed a live bank or its photo registration'}


def host(*args):
    """Name invariant failures before comparing the two host render orders."""
    run = subprocess.run([build/'picture', *args], text=True, capture_output=True)
    if run.returncode:
        sys.exit(f'picture test: {errors.get(run.returncode, run.returncode)} {run.stdout}{run.stderr}')
    return run.stdout.strip()


expected = host('whole')
bands = host()
if bands != expected:
    sys.exit(f'whole screen {expected} disagrees with bands {bands}')
image = build/'picture-run.hex'
with image.open('w', encoding='ascii') as out:
    out.write((build/'picture.hex').read_text(encoding='ascii'))
    for i, name in enumerate(('bird.fig', 'casts.dat', 'icons.dat', 'the_bell.fig', 'great_kite.fig', 'tower.fig', 'blast.dat')):
        address = 0x02000000+i*0x100000
        data = (Path('data')/name).read_bytes()
        if not 0 < len(data) <= 0x100000-4096:
            sys.exit(f'{name} needs a nonempty fixture slot, saw {len(data)} bytes')
        out.write(f'\n@{address//4:x}\n{len(data):08x}\n@{(address+4096)//4:x}\n')
        out.writelines(f'{word:08x}\n' for word, in struct.iter_unpack('<I', data+bytes(-len(data)%4)))


def measure(name, start, stop):
    """Bound emulator diagnostics in case a bad guest address repeats every row."""
    profile = build/name
    args = [sys.argv[2], '--ram', image, '--cores', '1', '--max-cycles', '250000000',
            '--profile', profile, '--symbols', build/'picture.hex',
            '--profile-start', start, '--profile-stop', stop]
    with subprocess.Popen(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as child:
        output = child.stdout.read(4096)
        if len(output) == 4096:
            child.kill()
        lines = output.decode(errors='replace').splitlines()
        if child.wait() or [line for line in lines if not line.startswith('Profile written to ')] != [expected]:
            sys.exit(f'expected host colour and depth {expected}, got Dioptase {lines!r}')
    report = profile.read_text().splitlines()
    total = next(int(line.split()[3]) for line in report if line.split()[:1] == ['total'])
    if not total:
        sys.exit(f'no instructions measured between {start} and {stop}')
    return total


close = measure('picture-profile', 'measure_begin', 'measure_end')
cruise = measure('cruise-profile', 'draw_cruise', 'cruise_score')
wash = measure('wash-profile', 'draw_wash', 'wash_score')
combat = measure('combat-profile', 'draw_combat', 'combat_score')
hud = measure('hud-profile', 'draw_instruments', 'instrument_score')
if combat > 500000:
    sys.exit(f'combat draw exceeded 500000 instructions with full pools: {combat}')
print(f'Whole screen, bands and Dioptase agree ({expected}), cruise {cruise}, close {close}, wash {wash}, combat {combat}, HUD {hud} instructions')
