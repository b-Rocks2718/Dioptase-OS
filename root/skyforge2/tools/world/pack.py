"""Write LND2 in map order. Each block can be decoded with just its own bytes.
Use a mixed difference so smooth hills cost little even on a steep gradient.
"""
import struct
from pathlib import Path
import numpy as np

GAME = Path(__file__).resolve().parents[2]
N, B, SIDE = 2048, 32, 64
BLOCKS = SIDE**2
HEADER = struct.Struct('<17iI')
MAGIC = 0x32444E4C
VERSION = 2


def blocks(a):
    """Bring the cells that share a LAND_AT page together in file order."""
    return a.reshape(SIDE, B, SIDE, B).transpose(0, 2, 1, 3).reshape(BLOCKS, -1)


def residuals(ground):
    """Store west edges literally, then changes of eastward slope from the row below."""
    rows = ground.reshape(-1, B, B).astype(np.int32)
    d = np.diff(rows, axis=2, prepend=rows[:, :, :1])
    d[:, 1:] -= d[:, :-1]
    # Differences wrap like the destination halfword. Bias around zero per bit width.
    d = d.astype(np.int16).astype(np.int32)
    bits = np.ceil(np.log2(np.maximum(d.max(2)+1, -d.min(2)))).astype('u1') + 1
    packed = [None] * 17
    offsets = np.empty_like(bits, dtype=int)
    for width in range(1, 17):
        which = bits == width
        offsets[which] = np.arange(which.sum())
        values = d[which] + (1 << (width-1))
        plane = (values[:, :, None] >> np.arange(width, dtype=np.int32)) & 1
        packed[width] = np.packbits(plane.reshape(len(values), B*width), axis=1, bitorder='little')
    return bits, packed, offsets


def runs(values):
    """Return starts and lengths of constant runs within each page."""
    starts = np.flatnonzero(np.r_[True, values[1:] != values[:-1]])
    return starts, np.diff(np.r_[starts, len(values)])


def maps(ground, water, cover, lift):
    """Rows use whole words. Then runs of cover, water surface and sparse stamp corrections."""
    widths, packed, offsets = residuals(ground)
    surface = np.where(water, ground + water, 0)
    for i in range(BLOCKS):
        chunk = bytearray(ground[i, ::B].tobytes() + widths[i].tobytes())
        for b, j in zip(widths[i], offsets[i]):
            chunk.extend(packed[b][j].tobytes())
        c, length = runs(cover[i])
        chunk.extend(((length << 5) | cover[i, c]).astype('<u2').tobytes())
        w, length = runs(surface[i])
        chunk.extend(np.column_stack((length, surface[i, w])).astype('<u2').tobytes())
        at = np.flatnonzero(lift[i])
        chunk.extend(struct.pack('<H', len(at)))
        chunk.extend(np.column_stack((at, lift[i, at])).astype('<u2').tobytes())
        yield chunk


def encode(ground, water, cover, lift, images=(), stamps=(), colours=(), things=(),
           names=(), places=(), sea=200):
    """Lay out aligned tables and their variable-sized payloads, then seal the header."""
    data = bytearray(HEADER.size)

    def put(blob):
        """Append a table with zero padding up to the next word boundary."""
        start = len(data)
        data.extend(blob)
        data.extend(bytes(-len(data) % 4))
        return start

    def table(fmt, rows):
        """Serialize records without host-dependent padding."""
        return put(b''.join(struct.pack('<'+fmt, *row) for row in rows))

    at_blocks = table('I', [(put(chunk),) for chunk in maps(ground, water, cover, lift)])
    at_images = table('hhIII', [(img.shape[2], img.shape[1], *(put(p.tobytes()) for p in img))
                                for img in images])

    def middle(s):
        """Index a rotated picture by the block containing its centre."""
        x, y, image, turn, flags = s
        _, h, w = images[image].shape
        if turn & 1:
            w, h = h, w
        return ((y+h//2)//128)*SIDE + (x+w//2)//128

    stamps = sorted(stamps, key=middle)
    index = np.searchsorted([middle(s) for s in stamps], np.arange(BLOCKS+1))
    at_stamps = table('hhhBB', stamps)
    at_index = put(index.astype('<u4').tobytes())
    at_colours = put(np.asarray(list(colours) + [0]*(256-len(colours)), '<u4').tobytes())
    at_things = table('hhiiihh6h', things)
    at_names = table('I', [(put(name.encode('ascii') + b'\0'),) for name in names])
    at_places = table('6h', places)
    HEADER.pack_into(data, 0, MAGIC, VERSION, len(data), round(sea*32), at_blocks,
                     len(images), at_images, len(stamps), at_stamps, at_index, at_colours,
                     len(things), at_things, len(names), at_names,
                     len(places), at_places, 0)
    struct.pack_into('<I', data, HEADER.size-4, int(np.frombuffer(data, '<u4').sum()) & 0xffffffff)
    return data
