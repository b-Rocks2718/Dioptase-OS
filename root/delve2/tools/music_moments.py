"""All sixteen immediate musical moments of DELVE 2.

Every moment starts on block 0 with zero lead-in delay. Moments flagged with
NOTE_KEY_DEG automatically transpose from C-major template pitches (C4=60, E4=64,
G4=67, A4=69, C5=72) into the active place's major or minor scale so every
pickup, counter, secret, and bed sounds in tune with the room.
"""
from music_theme import (
    Moment, STAFF, STONE_CHOIR, ORGAN_PIPE, CAVE_HUM, DUST_BOX, HARMONIUM,
    BOWED_SAW, MEN_CHOIR, CLAPPER_BELL, WOOD_FLUTE, UPRIGHT_PIANO, ONE_STRING,
    SUN_BRASS, STONE_PERC, BREATH_PAD,
    MOMENT_CRYSTAL_0, MOMENT_CRYSTAL_1, MOMENT_CRYSTAL_2, MOMENT_CRYSTAL_3,
    MOMENT_CRYSTAL_4, MOMENT_FLAME, MOMENT_RING, MOMENT_HURT, MOMENT_DIE,
    MOMENT_BREAK_SIGN, MOMENT_GREAT_WORD, MOMENT_DOOR_FIRST, MOMENT_SECRET,
    MOMENT_BED, MOMENT_KIND, MOMENT_SCENE, NOTE_KEY_DEG, NOTE_CLEAR,
)

KD = NOTE_KEY_DEG
KDC = NOTE_KEY_DEG | NOTE_CLEAR


def moment_crystal(step):
    """Five rising crystal-taken moments (steps 0..4); step 4 blooms as the staff grows."""
    m = Moment(MOMENT_CRYSTAL_0 + step, 1.5 if step < 4 else 2.8, duck=3800 if step < 4 else 2600)
    # Climbing diatonic steps in the active place's key: 1, 3, 5, 6, then 1-3-5-8 bloom.
    pitches = [60, 64, 67, 69, 72]
    p = pitches[step]
    m.play(DUST_BOX, 0.00, 0.55, p + 12, 118, spare=KD)
    m.play(STAFF, 0.02, 0.72, p, 128, spare=KD)
    if step >= 1:
        m.play(STAFF, 0.10, 0.65, pitches[step - 1], 88, spare=KD)
    if step >= 3:
        m.play(WOOD_FLUTE, 0.14, 0.85, p + 12, 74, spare=KD)
    if step == 4:
        # Fifth crystal: the staff answers with a resonant green chord (1 - 5 - 8).
        m.play(CLAPPER_BELL, 0.04, 1.9, 60, 120, spare=KD)
        m.play(STAFF, 0.12, 1.8, 67, 112, spare=KD)
        m.play(STAFF, 0.22, 2.0, 72, 122, spare=KD)
        m.play(ONE_STRING, 0.18, 2.2, 64, 92, spare=KD)
        m.play(DUST_BOX, 0.34, 1.5, 84, 86, spare=KD)
    return m


def moment_flame():
    """A flame of life gained: warm rising hearth chord blooming upward."""
    m = Moment(MOMENT_FLAME, 3.4, duck=2500)
    m.play(HARMONIUM, 0.00, 2.4, 48, 116, spare=KD)
    m.play(HARMONIUM, 0.08, 2.3, 55, 108, spare=KD)
    m.play(ONE_STRING, 0.14, 2.5, 60, 112, spare=KD)
    m.play(WOOD_FLUTE, 0.28, 1.6, 64, 106, spare=KD)
    m.play(STAFF, 0.48, 1.9, 67, 118, spare=KD)
    m.play(STAFF, 0.72, 2.1, 72, 124, spare=KD)
    m.play(CLAPPER_BELL, 0.76, 2.2, 60, 102, spare=KD)
    return m


def moment_ring():
    """Second ring for the staff: two opposite arcs (8 5 1 and 1 5 8) locking together."""
    m = Moment(MOMENT_RING, 4.4, duck=2000)
    # Descending line (OPEN: 8 5 1) against ascending line (WAKE: 1 5 8).
    m.play(STAFF, 0.00, 1.4, 72, 124, spare=KDC)
    m.play(ORGAN_PIPE, 0.00, 1.5, 48, 118, spare=KD)
    m.play(STAFF, 0.42, 1.4, 67, 120, spare=KDC)
    m.play(WOOD_FLUTE, 0.42, 1.4, 55, 110, spare=KD)
    m.play(STAFF, 0.85, 2.6, 60, 130, spare=KDC)
    m.play(STAFF, 0.85, 2.8, 72, 126, spare=KDC)
    m.play(CLAPPER_BELL, 0.88, 3.0, 67, 114, spare=KD)
    m.play(STONE_CHOIR, 1.05, 2.6, 64, 96, spare=KD)
    m.play(DUST_BOX, 1.25, 2.2, 84, 88, spare=KD)
    return m


def moment_hurt():
    """Player hurt: dull hollow weight and a descending bowed-saw wince."""
    m = Moment(MOMENT_HURT, 1.3, duck=3400)
    m.play(STONE_PERC, 0.00, 0.25, 43, 145, spare=KD)
    m.play(BOWED_SAW, 0.00, 0.62, 57, 124, bend=-3, spare=KD)
    m.play(UPRIGHT_PIANO, 0.02, 0.55, 53, 112, spare=KD)
    m.play(BREATH_PAD, 0.00, 0.85, 48, 104, spare=KD)
    return m


def moment_die():
    """Player dies: soft slow exhale into darkness before CALL_WAKE_BED."""
    m = Moment(MOMENT_DIE, 2.8, duck=1500)
    m.play(ONE_STRING, 0.00, 1.5, 67, 104, bend=-3, spare=KD)
    m.play(HARMONIUM, 0.25, 1.8, 60, 96, bend=-2, spare=KD)
    m.play(CAVE_HUM, 0.55, 2.0, 48, 114, spare=KD)
    m.play(BREATH_PAD, 0.40, 2.2, 36, 108, spare=KD)
    return m


def moment_break_sign():
    """Enemy sign broken by its answer: the best sound of the game.

    A tight suspended snap immediately locks into a luminous tonic-fifth-octave
    chord (paired with SFX_GLASS bursting in synth.c) while the room briefly
    holds its breath beneath it.
    """
    m = Moment(MOMENT_BREAK_SIGN, 2.4, duck=1300)
    # 0.00 s: Crisp high-tension snap (2nd/7th resolving in 48 ms into pure lock).
    m.play(DUST_BOX, 0.00, 0.24, 74, 138, spare=KDC)
    m.play(STAFF, 0.00, 0.14, 71, 132, bend=1, spare=KDC)
    # 0.048 s: The chord locks cleanly into place — luminous, resonant, unmistakable.
    m.play(STAFF, 0.048, 1.65, 60, 148, spare=KDC)
    m.play(STAFF, 0.056, 1.70, 67, 142, spare=KDC)
    m.play(STAFF, 0.064, 1.85, 72, 152, spare=KDC)
    m.play(CLAPPER_BELL, 0.052, 2.05, 60, 128, spare=KDC)
    m.play(STONE_CHOIR, 0.080, 1.55, 72, 102, spare=KDC)
    m.play(DUST_BOX, 0.072, 1.15, 84, 106, spare=KDC)
    return m


def moment_great_word():
    """Two opposite signs in one breath: monumental dual-register lock."""
    m = Moment(MOMENT_GREAT_WORD, 3.2, duck=1600)
    m.play(ORGAN_PIPE, 0.00, 2.5, 48, 144, spare=KDC)
    m.play(ORGAN_PIPE, 0.02, 2.4, 55, 132, spare=KDC)
    m.play(SUN_BRASS, 0.06, 2.2, 60, 124, spare=KDC)
    m.play(STAFF, 0.04, 2.0, 67, 136, spare=KDC)
    m.play(STAFF, 0.08, 2.2, 72, 140, spare=KDC)
    m.play(CLAPPER_BELL, 0.10, 2.6, 72, 118, spare=KDC)
    return m


def moment_door_first():
    """A door opens for the first time: solemn OPEN (8 5 1) over deep stone fifth."""
    m = Moment(MOMENT_DOOR_FIRST, 3.8, duck=2400)
    m.play(ORGAN_PIPE, 0.00, 3.1, 48, 120, spare=KD)
    m.play(MEN_CHOIR, 0.05, 3.0, 55, 106, spare=KD)
    m.play(CLAPPER_BELL, 0.00, 2.2, 72, 122, spare=KD)
    m.play(STAFF, 0.34, 2.0, 67, 116, spare=KD)
    m.play(STAFF, 0.72, 2.6, 60, 124, spare=KD)
    m.play(ONE_STRING, 0.76, 2.7, 64, 98, spare=KD)
    return m


def moment_secret():
    """A hidden place, trace, or newly learnt sign: clear wondering lullaby fragment."""
    m = Moment(MOMENT_SECRET, 3.0, duck=2600)
    # LIGHT -> DARK opening notes (8 5 - 3 1) on the clear bus so slow-time never dulls it.
    m.play(DUST_BOX, 0.00, 1.1, 72, 124, spare=KDC)
    m.play(STAFF, 0.00, 1.1, 72, 108, spare=KDC)
    m.play(DUST_BOX, 0.36, 1.1, 67, 118, spare=KDC)
    m.play(DUST_BOX, 0.78, 1.3, 64, 122, spare=KDC)
    m.play(DUST_BOX, 1.16, 1.6, 60, 118, spare=KDC)
    m.play(STAFF, 1.16, 1.7, 60, 104, spare=KDC)
    m.play(ONE_STRING, 0.04, 2.5, 55, 86, spare=KD)
    m.play(WOOD_FLUTE, 0.80, 1.9, 72, 82, spare=KDC)
    return m


def moment_bed():
    """Restored at a bed: gentle warm lullaby cadence."""
    m = Moment(MOMENT_BED, 3.0, duck=2600)
    m.play(CAVE_HUM, 0.00, 2.5, 48, 106, spare=KD)
    m.play(UPRIGHT_PIANO, 0.00, 1.4, 60, 108, spare=KD)
    m.play(UPRIGHT_PIANO, 0.38, 1.5, 64, 104, spare=KD)
    m.play(UPRIGHT_PIANO, 0.76, 1.9, 67, 108, spare=KD)
    m.play(ONE_STRING, 0.42, 2.2, 72, 90, spare=KD)
    return m


def moment_kind():
    """A creature calmed kindly: tender quiet two-note sigh of relief."""
    m = Moment(MOMENT_KIND, 2.4, duck=3200)
    m.play(WOOD_FLUTE, 0.00, 1.1, 69, 104, spare=KD)
    m.play(WOOD_FLUTE, 0.42, 1.6, 67, 100, spare=KD)
    m.play(ONE_STRING, 0.04, 2.0, 60, 86, spare=KD)
    m.play(DUST_BOX, 0.46, 1.4, 72, 78, spare=KD)
    return m


def moment_scene():
    """A pale scene of BEFORE shimmers into view: hollow inverted motif (1 5 8 3)."""
    m = Moment(MOMENT_SCENE, 3.8, duck=2200)
    m.play(BREATH_PAD, 0.00, 3.2, 48, 102, spare=KD)
    m.play(BOWED_SAW, 0.00, 1.6, 60, 88, spare=KD)
    m.play(DUST_BOX, 0.30, 1.5, 67, 94, spare=KD)
    m.play(DUST_BOX, 0.68, 1.7, 72, 98, spare=KD)
    m.play(WOOD_FLUTE, 1.10, 2.2, 64, 96, spare=KD)
    m.play(ONE_STRING, 1.15, 2.4, 60, 88, spare=KD)
    return m


def all_moments():
    """Build and return all sixteen DELVE 2 moments."""
    return [
        moment_crystal(0),
        moment_crystal(1),
        moment_crystal(2),
        moment_crystal(3),
        moment_crystal(4),
        moment_flame(),
        moment_ring(),
        moment_hurt(),
        moment_die(),
        moment_break_sign(),
        moment_great_word(),
        moment_door_first(),
        moment_secret(),
        moment_bed(),
        moment_kind(),
        moment_scene(),
    ]
