"""Read a built DTEX as a consumer. Verify pages, mips, masks and linear
means against the public C and JSON catalogues without importing the painter.
"""
import json
from pathlib import Path
import struct
import numpy as np


# Unpack the three otherwise independent light floors, including all reserved bits.
def check():
    root = Path(__file__).resolve().parents[2]
    blob = (root/'data/pictures.tex').read_bytes()
    names = json.loads((root/'tools/pictures/table.json').read_text())
    header = (root/'pictures.h').read_text().splitlines()
    assert struct.unpack_from('<4I', blob) == (0x58455444, 1, len(names), 0), 'DTEX header disagrees with table'
    end = 16+32*len(names)
    start = None
    for i, (name, meta) in enumerate(names.items()):
        pos, log, flags, mean, at, *spare = struct.unpack_from('<8I', blob, 16+i*32)
        assert pos == end and blob[pos:].startswith(name.encode()+b'\0'), f'{name} directory name mismatch'
        end += len(name)+1
        assert f'#define PIC_{name.upper()} {i}' in header, f'{name} C index disagrees'
        assert 1 << log == meta['size'] and log in (6, 7), f'{name} invalid size'
        assert not any(spare) and at % 4096 == 0, f'{name} bad page alignment or spare words'
        assert start is None or start == at, f'{name} pages overlap or have gaps'
        start = at+4096*(2 if log == 6 else 6)
        pal = np.frombuffer(blob, '<u4', 256, at)
        assert pal[0] == 0 and not (pal & 0x80000001).any(), f'{name} reserved palette bits set'
        floors = (pal >> 6) & 31
        assert np.isin(floors, (0,8,12,16,20,24,28,31)).all(), f'{name} unknown glow'
        for shift in (16, 26):
            assert np.array_equal(floors, pal >> shift & 31), f'{name} different channel floors'
        counts = []
        for side, offset in ((16, 1024), (32, 1280), (64, 4096), (128, 8192)):
            if side <= meta['size']:
                pixels = np.frombuffer(blob, 'B', side**2, at+offset)
                assert pixels.max() <= 40, f'{name} uses more than 40 inks at {side}'
                counts.append((side, np.count_nonzero(pixels)))
                assert pixels.any() and (flags or pixels.all()), f'{name} lost coverage at {side}'
        for side, solid in counts:
            expected = counts[-1][1]*(side/meta['size'])**2
            assert abs(solid-expected) <= .5, f'{name} changes opaque area at {side}'
        assert flags == int(not pixels.all()), f'{name} hole flag wrong'
        colour = pal[pixels[pixels != 0]]
        avg = [round((colour >> s & 31).mean()*255/31) for s in (1, 11, 21)]
        assert meta['mean'] == avg and mean == int.from_bytes(avg, 'little'), f'{name} mean mismatch'
    assert end <= struct.unpack_from('<I', blob, 32)[0] and start == len(blob), 'DTEX directory or length mismatch'
    print(f'{len(names)} pictures verified, {len(blob)} bytes')


if __name__ == '__main__':
    check()
