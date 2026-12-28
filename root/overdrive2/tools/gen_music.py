"""Compose all OVERDRIVE 2 cassettes and rival pieces and pack data/music.dat.

    python tools/gen_music.py

Packs all 21 pieces (14 cassettes + 7 rival duels) into the binary MusicFile
matching mix.h (little-endian, 4-byte aligned, bit-identical on Dioptase and host).
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)

from music_theme import MAGIC, PIECES, TRACKS, NOTE_MAX, BLOCK_MS
import music_coast
import music_more
import music_later
import music_rivals
import music_special
import music_gp


def collect():
    """Collect all Piece objects keyed by MUSIC_* ID."""
    pieces = {}
    for p in music_coast.all_first_cassettes():
        pieces[p.number] = p
    for p in music_more.all_more_cassettes():
        pieces[p.number] = p
    for p in music_later.all_later_cassettes():
        pieces[p.number] = p
    for p in music_rivals.all_rivals():
        pieces[p.number] = p
    for p in music_special.all_special_pieces():
        pieces[p.number] = p
    for p in music_gp.all_gp_pieces():
        pieces[p.number] = p
    return pieces


def pack_music(out_path):
    """Serialize all pieces into /overdrive2/data/music.dat."""
    pieces = collect()
    all_notes = []
    piece_headers = []

    for pid in range(PIECES):
        p = pieces.get(pid)
        if not p:
            piece_headers.append(struct.pack("<5i", 0, 0, 0, 0, 120) + b"\x00" * (16 * TRACKS))
            continue
        hdr = struct.pack("<5i", p.on, p.fade, len(p.tracks), p.lead, p.bpm)
        t_bytes = []
        for k in range(TRACKS):
            if k < len(p.tracks):
                tr = p.tracks[k]
                tr.notes.sort(key=lambda x: x[0])
                first = len(all_notes)
                all_notes.extend(tr.notes)
                blocks = max(1, int(round(tr.ms / BLOCK_MS)))
                again = -1 if tr.again < 0 else int(round(tr.again / BLOCK_MS))
                t_bytes.append(struct.pack("<4i", first, len(tr.notes), blocks, again))
            else:
                t_bytes.append(struct.pack("<4i", 0, 0, 0, 0))
        piece_headers.append(hdr + b"".join(t_bytes))

    if len(all_notes) > NOTE_MAX:
        raise ValueError("Too many notes: %d > %d" % (len(all_notes), NOTE_MAX))

    note_bytes = b"".join(struct.pack("<iH6B", *x) for x in all_notes)
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "wb") as f:
        f.write(struct.pack("<2i", MAGIC, len(all_notes)))
        for h in piece_headers:
            f.write(h)
        f.write(note_bytes)

    size = os.path.getsize(out_path)
    print("music.dat: %d pieces, %d notes, %d bytes" % (len(pieces), len(all_notes), size))


if __name__ == "__main__":
    pack_music(os.path.join(ROOT, "data", "music.dat"))
