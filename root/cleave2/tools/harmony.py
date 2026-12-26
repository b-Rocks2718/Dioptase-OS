"""Check that what the pieces play fits the chords of the tune.

    python3 tools/harmony.py

Every piece built on the sixteen bars of tools/tune.py keeps its layers on
those bars, so a note that begins on a beat should belong to the chord of its
bar, or be a note that one of the four parts itself has there (the tune's own
passing notes). This prints, for every piece, the notes that are neither, by
layer: the places where a transformation (a canon, a part moved by a bar, a
note fitted to a chord) went wrong.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_music
import tune

# Pieces whose time is not the tune's: the station counts a bar as 12.6 s, but
# keeps the bars; the climaxes and the song have their own.
SKIP = {gen_music.CLIMAX_SPIN, gen_music.CLIMAX_HALT, gen_music.SONG}
NAMES = ["C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"]


def own_notes():
    """Pitch classes that some part sounds at each beat of the sixteen bars."""
    out = {}
    for part in tune.PARTS.values():
        for t, b, p in part:
            k = t
            while k < t + b - 1e-6:
                out.setdefault(int(round(k * 2)) % (tune.BARS * 6), set()).add(p % 12)
                k += 0.5
    return out


def check(piece, own):
    """(layer, beat, note, chord) of each note that fits nowhere."""
    bad = []
    for k, track in enumerate(piece.tracks):
        if track.grid is None:
            continue
        for at, time, sound, pitch, loud, shift, bend in track.notes:
            if sound >= gen_music.SING:
                continue
            beat = at * gen_music.BLOCK_MS / piece.beat - track.grid * tune.BEATS
            if abs(beat - round(beat)) > 0.02 or beat < 0:
                continue                 # only notes on a beat
            beat = round(beat)
            chord = tune.CHORDS[int(beat // tune.BEATS) % tune.BARS]
            pcs = tune.chord(chord)[1]
            if pitch % 12 in pcs or pitch % 12 in own.get(beat * 2 % (tune.BARS * 6), set()):
                continue
            bad.append((k, beat, pitch, chord))
    return bad


def main():
    """Check every piece built on the tune's bars and print what does not fit."""
    own = own_notes()
    pieces = [gen_music.title(), gen_music.prologue(), gen_music.hub(), gen_music.hotel(), gen_music.wheel(),
              gen_music.station(), gen_music.bridge(), gen_music.kernel(), gen_music.climax_yield(), gen_music.desk(),
              gen_music.after()]
    for p in pieces:
        if p.number in SKIP:
            continue
        bad = check(p, own)
        total = sum(len(t.notes) for t in p.tracks)
        print("piece %2d: %d of %d notes on a beat fit no chord%s" % (p.number, len(bad), total, ":" if bad else ""))
        for k, beat, pitch, chord in bad[:12]:
            print("    layer %d, bar %d beat %d: %s%d over %s" % (k, beat // 3 + 1, beat % 3 + 1, NAMES[pitch % 12], pitch // 12 - 1, chord))


if __name__ == "__main__":
    main()
