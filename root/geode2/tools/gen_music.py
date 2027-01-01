"""Compose all GEODE 2 music and moments and pack /geode2/data/music.dat.

    python tools/gen_music.py

Reads piece builders from music_worlds.py, music_creatures.py (when present),
and music_moments.py, verifies note counts and bounds, and writes the binary
MusicFile matching score.h.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)

from music_theme import MAGIC, PIECES, MOMENTS, TRACKS, NOTE_MAX, BLOCK_MS
import music_moments
import music_worlds


def collect():
    """Collect all available Piece and Moment objects."""
    pieces = {}
    if hasattr(music_worlds, "all_worlds"):
        for p in music_worlds.all_worlds():
            pieces[p.number] = p
    else:
        for p in music_worlds.round1_pieces():
            pieces[p.number] = p
    try:
        import music_creatures
        for p in music_creatures.all_creatures_and_endings():
            pieces[p.number] = p
    except ImportError:
        pass
    moments = {m.number: m for m in music_moments.all_moments()}
    try:
        import music_sand
        for p in music_sand.all_sandbox_pieces():
            pieces[p.number] = p
        for m in music_sand.all_sandbox_moments():
            moments[m.number] = m
    except ImportError:
        pass
    return pieces, moments


def pack_music(out_path):
    """Serialize all pieces and moments into the binary MusicFile format."""
    pieces, moments = collect()
    all_notes = []
    piece_headers = []
    moment_headers = []

    for pid in range(PIECES):
        p = pieces.get(pid)
        if not p:
            piece_headers.append(struct.pack("<4i", 0, 0, 0, 0) + b"\x00" * (16 * TRACKS))
            continue
        hdr = struct.pack("<4i", p.on, p.fade, len(p.tracks), p.lead)
        t_bytes = []
        for k in range(TRACKS):
            if k < len(p.tracks):
                tr = p.tracks[k]
                tr.notes.sort(key=lambda n: n[0])
                first = len(all_notes)
                all_notes.extend(tr.notes)
                blocks = max(1, int(round(tr.ms / BLOCK_MS)))
                again = -1 if tr.again < 0 else int(round(tr.again / BLOCK_MS))
                t_bytes.append(struct.pack("<4i", first, len(tr.notes), blocks, again))
            else:
                t_bytes.append(struct.pack("<4i", 0, 0, 0, 0))
        piece_headers.append(hdr + b"".join(t_bytes))

    for mid in range(MOMENTS):
        m = moments.get(mid)
        if not m:
            moment_headers.append(struct.pack("<4i", 0, 0, 0, 4096))
            continue
        tr = m.track
        tr.notes.sort(key=lambda n: n[0])
        first = len(all_notes)
        all_notes.extend(tr.notes)
        blocks = max(1, int(round(m.ms / BLOCK_MS)))
        moment_headers.append(struct.pack("<4i", first, len(tr.notes), blocks, m.duck))

    if len(all_notes) > NOTE_MAX:
        raise ValueError("Too many notes: %d > %d" % (len(all_notes), NOTE_MAX))

    note_bytes = b"".join(struct.pack("<iH6B", *n) for n in all_notes)
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "wb") as f:
        f.write(struct.pack("<2i", MAGIC, len(all_notes)))
        for h in piece_headers:
            f.write(h)
        for h in moment_headers:
            f.write(h)
        f.write(note_bytes)

    size = os.path.getsize(out_path)
    print("music.dat: %d pieces, %d moments, %d notes, %d bytes" % (
        len(pieces), len(moments), len(all_notes), size))


if __name__ == "__main__":
    pack_music(os.path.join(ROOT, "data", "music.dat"))
