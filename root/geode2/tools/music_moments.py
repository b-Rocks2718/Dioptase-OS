"""The ten immediate musical moments of GEODE 2.

Every moment begins on block 0 with zero lead-in delay. World-keyed moments
(lamp catch, sun wake, heart wake) use NOTE_WORLD_PITCH / NOTE_WORLD_INST so
each world answers in its own note and voice from the eight-note chord.
"""
from music_theme import (
    Moment, REED, GLASS, WHISTLE, BOX, HUM, BRONZE, PLUCK, BOW,
    SUB_PAD, CHOIR_PAD, FELT, MARIMBA, CHIME, WATER_HARP,
    MOMENT_LAMP, MOMENT_SUN, MOMENT_HEART, MOMENT_SHARD_START, MOMENT_SHARD_END,
    MOMENT_MOTE, MOMENT_FOUND, MOMENT_PICK, MOMENT_HURT, MOMENT_LAMP_OUT,
    NOTE_WORLD_PITCH, NOTE_WORLD_INST, SEVEN_NOTES, EIGHT_INSTS,
)

WP = NOTE_WORLD_PITCH
WI = NOTE_WORLD_INST
WPI = NOTE_WORLD_PITCH | NOTE_WORLD_INST


def moment_lamp():
    """Lamp post catches (0.8 s): warm catch + resonant bloom on the world's note."""
    m = Moment(MOMENT_LAMP, 1.4, duck=3800)
    # Immediate delicate glint on the world's own note + harmonic fifth above.
    m.play(CHIME, 0.00, 0.65, 60, 118, spare=WP)
    m.play(FELT, 0.02, 0.78, 60, 128, spare=WPI)
    m.play(GLASS, 0.08, 0.75, 67, 88, spare=WP)      # fifth above world note
    m.play(CHIME, 0.20, 0.60, 72, 72, spare=WP)      # octave halo
    return m


def moment_sun():
    """A sun wakes (12 s): the defining cathedral dawn swell of the game.

    0..1s: crystalline catch on the world's note;
    1..5s: warm stacked fifths rise from below while sparks climb into the sky;
    5..9s: luminous Dmaj13 cathedral bloom crowning on the world's voice;
    9..12s: golden exhale handing seamlessly back to the newly lit world layer.
    """
    m = Moment(MOMENT_SUN, 12.2, duck=1700)
    # 0.0 s: The crystal catches—immediate, clear, intimate.
    m.play(CHIME, 0.00, 2.2, 60, 125, spare=WP)
    m.play(GLASS, 0.05, 3.6, 72, 95, spare=WP)
    m.play(BOX, 0.14, 1.8, 67, 86, spare=WP)

    # 0.8..4.5 s: Subterranean warmth rises underneath (F#2 -> C#3 -> A3 -> E4).
    m.play(SUB_PAD, 0.7, 4.2, 42, 112)               # F#2
    m.play(SUB_PAD, 1.2, 3.8, 49, 96)                # C#3
    m.play(CHOIR_PAD, 1.6, 3.6, 57, 94)              # A3
    m.play(CHOIR_PAD, 2.1, 3.4, 64, 88)              # E4
    # Rising sparks climbing toward the ceiling crystal.
    sparks = [(1.1, 66), (1.65, 69), (2.2, 71), (2.8, 73), (3.4, 76), (4.05, 78)]
    for t, p in sparks:
        m.play(CHIME, t, 1.8, p, 84)
        m.play(WATER_HARP, t + 0.12, 1.4, p - 12, 66)

    # 4.5..9.2 s: The cavern floods with morning light — Dmaj13 bloom.
    m.play(BRONZE, 4.6, 5.2, 50, 138)                # warm low D3 bell
    m.play(BOW, 4.7, 4.6, 50, 118)                   # warm bowed D3 living breath
    m.play(SUB_PAD, 4.6, 5.0, 38, 126)               # deep D2 foundation
    m.play(SUB_PAD, 4.7, 4.8, 45, 108)               # A2 open fifth
    m.play(CHOIR_PAD, 4.8, 4.8, 54, 118)             # F#3
    m.play(CHOIR_PAD, 4.95, 4.6, 61, 112)            # C#4
    m.play(CHOIR_PAD, 5.1, 4.5, 66, 116)             # F#4
    m.play(CHOIR_PAD, 5.3, 4.4, 69, 112)             # A4
    m.play(HUM, 5.2, 4.0, 71, 92)                    # warm human hum on B4
    m.play(GLASS, 5.4, 4.8, 73, 104)                 # C#5 luminous maj7
    m.play(GLASS, 5.7, 4.6, 76, 98)                  # E5 warm 9th
    m.play(GLASS, 6.0, 4.4, 78, 92)                  # F#5 halo

    # 5.6..8.8 s: The world's own voice sings across the peak.
    m.play(REED, 5.6, 3.4, 60, 132, spare=WPI)
    m.play(CHIME, 6.4, 2.8, 81, 88)                  # A5 shimmer
    m.play(CHIME, 6.8, 2.8, 85, 82)                  # C#6 high light
    m.play(CHIME, 7.25, 3.2, 90, 76)                 # F#6 crown sparkle
    m.play(PLUCK, 7.4, 2.6, 74, 92)                  # D5 warm bell-harp touch
    m.play(PLUCK, 7.9, 2.6, 73, 86)                  # C#5
    m.play(PLUCK, 8.45, 3.0, 69, 84)                 # A4

    # 9.0..12.0 s: Golden cathedral exhale into the newly lit region.
    m.play(FELT, 9.2, 2.6, 66, 86)                   # F#4
    m.play(GLASS, 9.5, 2.5, 60, 72, spare=WP)
    m.play(CHIME, 10.1, 2.0, 78, 58)                 # quiet fading glint
    return m


def moment_heart():
    """A world's heart wakes (25 s): deep bronze toll, slow seven-note awakening,
    luminous cathedral chord that settles in peaceful warmth."""
    m = Moment(MOMENT_HEART, 25.5, duck=1200)
    # 0..3 s: Deep bronze toll and crystal hush.
    m.play(BRONZE, 0.00, 6.0, 54, 142)               # F#3 bronze
    m.play(SUB_PAD, 0.20, 7.5, 42, 118)              # F#2
    m.play(GLASS, 0.30, 5.5, 60, 96, spare=WP)
    m.play(CHIME, 0.80, 3.0, 78, 82)

    # 3.0..12.0 s: The seven notes unfold slowly, one voice answering another.
    mel_times = [3.0, 4.3, 5.7, 7.1, 8.4, 9.8, 11.2]
    for k in range(7):
        inst = EIGHT_INSTS[k]
        p = SEVEN_NOTES[k]
        m.play(inst, mel_times[k], 3.4, p, 116 if k != 2 else 98)
        if k in (0, 2, 4, 6):
            m.play(FELT, mel_times[k] + 0.05, 3.2, p - 12 if p >= 66 else p, 72)

    # 12.2..20.5 s: Full warm F#m11 -> Dmaj9 cathedral resonance bloom.
    m.play(BRONZE, 12.2, 7.0, 54, 130)               # F#3
    m.play(SUB_PAD, 12.4, 8.0, 42, 116)              # F#2
    m.play(SUB_PAD, 12.8, 7.6, 49, 98)               # C#3
    m.play(CHOIR_PAD, 13.0, 7.2, 57, 108)            # A3
    m.play(CHOIR_PAD, 13.4, 6.8, 64, 104)            # E4
    m.play(CHOIR_PAD, 13.8, 6.6, 66, 106)            # F#4
    m.play(CHOIR_PAD, 14.3, 6.2, 71, 98)             # B4 (the tender ache)
    m.play(GLASS, 14.8, 6.5, 73, 96)                 # C#5
    m.play(GLASS, 15.3, 6.2, 76, 92)                 # E5
    m.play(WHISTLE, 15.9, 4.8, 78, 86)               # F#5
    # World's own voice enters serenely above the chord.
    m.play(REED, 15.6, 5.2, 60, 126, spare=WPI)
    m.play(CHIME, 16.5, 3.2, 81, 78)
    m.play(CHIME, 17.4, 3.4, 85, 72)
    m.play(PLUCK, 18.2, 3.6, 69, 86)
    m.play(PLUCK, 19.2, 3.8, 66, 82)

    # 20.5..25.0 s: Quiet settling breath back into the lit world.
    m.play(FELT, 20.6, 4.2, 54, 78)
    m.play(FELT, 20.8, 4.0, 61, 72)
    m.play(GLASS, 21.4, 3.6, 66, 68)
    m.play(CHIME, 22.4, 2.8, 78, 56)
    return m


def moment_shard_start():
    """A shard begins: glass, a wet finger circling a crystal rim."""
    m = Moment(MOMENT_SHARD_START, 3.6, duck=2200)
    m.play(GLASS, 0.00, 3.2, 73, 108)                # C#5 rim
    m.play(GLASS, 0.25, 3.0, 78, 96)                 # F#5 fifth above
    m.play(GLASS, 0.65, 2.7, 85, 72)                 # C#6 pure overtone
    m.play(CHIME, 0.08, 1.4, 90, 56)                 # faint initial glass touch
    return m


def moment_shard_end():
    """A shard ends: the crystal rim settles gently back into quiet air."""
    m = Moment(MOMENT_SHARD_END, 3.2, duck=3200)
    m.play(GLASS, 0.00, 2.2, 78, 96)
    m.play(GLASS, 0.18, 2.5, 73, 92)
    m.play(GLASS, 0.45, 2.5, 66, 86)                 # resolves down to F#4
    m.play(FELT, 0.85, 2.0, 54, 64)
    return m


def moment_mote():
    """A mote is gathered: bright tiny constellation of three crystalline drops."""
    m = Moment(MOMENT_MOTE, 2.0, duck=4096)
    m.play(CHIME, 0.00, 0.9, 78, 112)                # F#5
    m.play(CHIME, 0.11, 1.0, 81, 106)                # A5
    m.play(CHIME, 0.22, 1.4, 85, 114)                # C#6
    m.play(GLASS, 0.16, 1.2, 73, 72)
    return m


def moment_found():
    """A keepsake or hidden thing is found: warm wondering four-note recollection."""
    m = Moment(MOMENT_FOUND, 3.2, duck=3200)
    # First four notes of the melody, soft and tender on music box + felt.
    m.play(BOX, 0.00, 1.2, 69, 114)                  # A4
    m.play(BOX, 0.28, 1.3, 73, 110)                  # C#5
    m.play(BOX, 0.58, 1.5, 78, 116)                  # F#5
    m.play(BOX, 0.92, 1.8, 76, 104)                  # E5
    m.play(FELT, 0.02, 2.4, 54, 84)                  # F#3 warm base
    m.play(GLASS, 0.62, 2.2, 71, 74)                 # B4 quiet harmonic bloom
    return m


def moment_pick():
    """A new pick is gained: resonant bronze strike rising into bright clarity."""
    m = Moment(MOMENT_PICK, 3.2, duck=3000)
    m.play(BRONZE, 0.00, 2.2, 54, 128)               # F#3 solid metal
    m.play(CHIME, 0.14, 1.2, 69, 104)                # A4
    m.play(CHIME, 0.30, 1.3, 73, 108)                # C#5
    m.play(CHIME, 0.48, 2.0, 78, 118)                # F#5
    m.play(GLASS, 0.52, 2.2, 85, 86)                 # C#6 ring
    return m


def moment_hurt():
    """Player hurt: a sudden soft dim—descending muted harmonic sigh."""
    m = Moment(MOMENT_HURT, 1.5, duck=3600)
    m.play(BOW, 0.00, 0.65, 57, 132, bend=-3)        # A3 gliding down to F#3
    m.play(FELT, 0.00, 0.55, 61, 116)                # C#4
    m.play(FELT, 0.12, 0.80, 59, 104)                # B3 minor-second-free dark drop
    m.play(SUB_PAD, 0.00, 0.90, 42, 112)
    return m


def moment_lamp_out():
    """The player's lamp goes out: slow hollow extinguishing fall into dark silence."""
    m = Moment(MOMENT_LAMP_OUT, 3.0, duck=2000)
    m.play(GLASS, 0.00, 1.4, 73, 102, bend=-2)       # C#5 sinking to B4
    m.play(FELT, 0.25, 1.6, 66, 94)                  # F#4
    m.play(BOW, 0.55, 2.1, 54, 118, bend=-4)         # F#3 sinking softly to D3
    m.play(SUB_PAD, 0.40, 2.3, 42, 110)              # F#2 deep dark exhale
    return m


def all_moments():
    """Build and return all 10 moments."""
    return [
        moment_lamp(),
        moment_sun(),
        moment_heart(),
        moment_shard_start(),
        moment_shard_end(),
        moment_mote(),
        moment_found(),
        moment_pick(),
        moment_hurt(),
        moment_lamp_out(),
    ]
